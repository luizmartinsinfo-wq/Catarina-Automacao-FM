using System.Windows;
using System.IO;
using System.Text;
using Catarina.Native.Services;
using Microsoft.Win32;

namespace Catarina.Native;

public partial class TxtPreviewWindow : Window
{
    private readonly Action<PlannedTxtBlock> _prepareBlock;
    private readonly PlanDraftEditor _draft;
    private readonly LegacyCatalogReader? _catalog;

    public TxtPreviewWindow(string folder, IReadOnlyList<PlannedTxtBlock> blocks,
        Action<PlannedTxtBlock> prepareBlock, LegacyCatalogReader? catalog = null)
    {
        InitializeComponent();
        _prepareBlock = prepareBlock;
        _draft = new PlanDraftEditor(blocks);
        _catalog = catalog;
        SourceText.Text = folder;
        RefreshDraft();
    }

    private void RefreshDraft(PlannedTxtBlock? selected = null)
    {
        PreviewGrid.ItemsSource = null;
        PreviewGrid.ItemsSource = _draft.Blocks;
        Func<string, CodePreview>? resolver = null;
        if (_catalog is { } catalog) resolver = catalog.Resolve;
        Func<PlannedTxtBlock, BlockPreparation>? prepare = null;
        if (_catalog is { } previewCatalog)
            prepare = block => previewCatalog.PrepareTestBlock(block, allowHardStart: true);
        var items = PlannedAudioProjection.Create(_draft.Blocks, resolver, prepare);
        AudioTimelineGrid.ItemsSource = items;
        var pending = items.Count(x => x.Status is "PENDENTE" or "DINÂMICO" or "SEM CADASTRO");
        CountText.Text = $"{_draft.Blocks.Count} blocos / {items.Count} referências · " +
            $"{pending} pendente(s). Itens resolvidos em blocos pendentes não vão para a fila.";
        if (selected is not null) PreviewGrid.SelectedItem = selected;
    }

    private void AudioTimelineGrid_SelectionChanged(object sender,
        System.Windows.Controls.SelectionChangedEventArgs e)
    {
        if (AudioTimelineGrid.SelectedItem is not PlannedAudioRow row) return;
        PreviewGrid.SelectedItem = row.Block;
        DraftCodesText.Text = row.Block.Codes;
    }

    private void PreviewGrid_SelectionChanged(object sender,
        System.Windows.Controls.SelectionChangedEventArgs e)
    {
        DraftCodesText.Text = (PreviewGrid.SelectedItem as PlannedTxtBlock)?.Codes ?? "";
    }

    private void ApplyDraftButton_Click(object sender, RoutedEventArgs e)
    {
        if (PreviewGrid.SelectedItem is not PlannedTxtBlock block)
        {
            MessageBox.Show(this, "Selecione primeiro um bloco.");
            return;
        }
        try
        {
            var tokens = DraftCodesText.Text.Split([' ', '\t', '\r', '\n', ',', ';', '|'],
                StringSplitOptions.RemoveEmptyEntries);
            var modified = _draft.ReplaceCodes(block, tokens);
            RefreshDraft(modified);
            CountText.Text = $"Rascunho atualizado em {block.Source} {block.Start}. Ainda não foi salvo em TXT.";
        }
        catch (Exception ex) { MessageBox.Show(this, ex.Message, "Código inválido"); }
    }

    private void SwapTokensButton_Click(object sender, RoutedEventArgs e)
    {
        var selection = DraftCodesText.SelectedText;
        var chosen = selection.Split([' ', '\t', '\r', '\n', ',', ';', '|'],
            StringSplitOptions.RemoveEmptyEntries);
        if (chosen.Length != 2)
        {
            MessageBox.Show(this, "Selecione exatamente 2 códigos consecutivos no campo para inverter a ordem.");
            return;
        }
        var replacement = $"{chosen[1]} {chosen[0]}";
        var start = DraftCodesText.SelectionStart;
        DraftCodesText.SelectedText = replacement;
        DraftCodesText.Select(start, replacement.Length);
        DraftCodesText.Focus();
    }

    private void ExportDraftButton_Click(object sender, RoutedEventArgs e)
    {
        if (PreviewGrid.SelectedItem is not PlannedTxtBlock block)
        {
            MessageBox.Show(this, "Selecione um bloco da data e origem que deseja exportar.");
            return;
        }
        try
        {
            var content = PlanDraftEditor.ExportDay(_draft.Blocks, block.ScheduledAt, block.Source);
            var dialog = new SaveFileDialog
            {
                Title = $"Exportar rascunho {block.Source} para revisão",
                Filter = "Arquivo de texto|*.txt",
                FileName = $"RASCUNHO_{block.Source}_{block.ScheduledAt:dd-MM-yyyy}.txt",
                OverwritePrompt = true
            };
            if (dialog.ShowDialog(this) != true) return;
            // Never silently overwrite a source schedule. Publishing is a separate operator step.
            if (Path.GetFileName(dialog.FileName).Equals(block.SourceFile, StringComparison.OrdinalIgnoreCase))
                throw new InvalidOperationException("Escolha um nome diferente do TXT de origem.");
            if (File.Exists(dialog.FileName))
                throw new IOException("Esse arquivo já existe. Escolha um nome novo para preservar a versão anterior.");
            File.WriteAllText(dialog.FileName, content, new UTF8Encoding(false));
            CountText.Text = "Rascunho exportado. Para entrar no ar, revise e publique manualmente.";
        }
        catch (Exception ex) { MessageBox.Show(this, ex.Message, "Exportação não concluída"); }
    }

    private void PrepareBlockButton_Click(object sender, RoutedEventArgs e)
    {
        var block = (AudioTimelineGrid.SelectedItem as PlannedAudioRow)?.Block ??
            PreviewGrid.SelectedItem as PlannedTxtBlock;
        if (block is not null) _prepareBlock(block);
        else MessageBox.Show(this, "Selecione um bloco na lista primeiro.",
            "Catarina Nativo", MessageBoxButton.OK, MessageBoxImage.Information);
    }
}
