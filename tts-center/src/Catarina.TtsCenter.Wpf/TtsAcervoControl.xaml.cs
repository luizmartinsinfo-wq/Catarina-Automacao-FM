using System;
using System.Collections.Generic;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using System.IO;
using System.Collections.ObjectModel;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using Catarina.TtsCenter;

namespace Catarina.TtsCenter.Wpf;

public sealed record TtsAcervoShortcut(
    string PresetId,
    string Command,
    string Title,
    string Subtitle,
    string Program,
    string Locutor,
    AutomationMode Mode);

public sealed class TtsCommandInsertRequestedEventArgs(TtsAcervoShortcut shortcut)
    : EventArgs
{
    public TtsAcervoShortcut Shortcut { get; } = shortcut;
}

/// <summary>
/// Operator-facing TTS acervo only emits requests. It never modifies a
/// playlist, makes TTS API calls or attempts to bypass edit permissions.
/// The host application must accept/reject the insertion transaction.
/// </summary>
public partial class TtsAcervoControl : UserControl
{
    public const string DragDataFormat = "Catarina.TtsCenter.Command.V1";
    private readonly ObservableCollection<TtsAcervoShortcut> _visible = [];
    private List<TtsAcervoShortcut> _all = [];
    private Point _dragStart;

    public event EventHandler<TtsCommandInsertRequestedEventArgs>? InsertRequested;

    public TtsAcervoControl()
    {
        InitializeComponent();
        ShortcutList.ItemsSource = _visible;
    }

    public void LoadCatalogue(TtsProductionCatalogue catalogue)
    {
        var errors = catalogue.Validate();
        if (errors.Count != 0)
            throw new InvalidDataException("Catálogo TTS inválido: " + string.Join("; ", errors));
        var programs = catalogue.Programs.ToDictionary(x=>x.Id,StringComparer.OrdinalIgnoreCase);
        var voices = catalogue.Voices.ToDictionary(x=>x.Id,StringComparer.OrdinalIgnoreCase);
        _all = catalogue.Presets
            .Where(p => p.AutomationMode != AutomationMode.Scheduled)
            .Select(p => new TtsAcervoShortcut(
                p.Id,
                CommandCode.ForPreset(p.Id),
                p.Name,
                programs[p.ProgramId].Name + " · " + voices[p.VoiceId].StageName +
                    " · " + p.Kind,
                programs[p.ProgramId].Name,
                voices[p.VoiceId].StageName,
                p.AutomationMode))
            .OrderBy(p=>p.Program,StringComparer.CurrentCultureIgnoreCase)
            .ThenBy(p=>p.Title,StringComparer.CurrentCultureIgnoreCase)
            .ToList();
        ApplySearch();
    }

    private void SearchBox_TextChanged(object sender, TextChangedEventArgs e) =>
        ApplySearch();

    private void ApplySearch()
    {
        if (_visible is null || ShortcutList is null) return;
        var term = (SearchBox?.Text ?? "").Trim();
        _visible.Clear();
        foreach (var item in _all.Where(x =>
            x.Title.Contains(term,StringComparison.CurrentCultureIgnoreCase) ||
            x.Subtitle.Contains(term,StringComparison.CurrentCultureIgnoreCase) ||
            x.Command.Contains(term,StringComparison.OrdinalIgnoreCase) ||
            x.PresetId.Contains(term,StringComparison.OrdinalIgnoreCase)))
            _visible.Add(item);
        InsertButton.IsEnabled = false;
        StatusText.Text = _visible.Count == 0
            ? "Nenhum comando encontrado."
            : $"{_visible.Count} comandos disponíveis. Selecione um para inserir.";
    }

    private void ShortcutList_SelectionChanged(object sender,
        SelectionChangedEventArgs e)
    {
        var selected = ShortcutList.SelectedItem as TtsAcervoShortcut;
        InsertButton.IsEnabled = selected is not null;
        if (selected is not null)
            StatusText.Text = selected.Command + " · " + selected.Locutor +
                " · " + selected.Program;
    }

    private void InsertButton_Click(object sender,RoutedEventArgs e)
    {
        if (ShortcutList.SelectedItem is TtsAcervoShortcut selected)
        {
            InsertRequested?.Invoke(this,new TtsCommandInsertRequestedEventArgs(selected));
            // The real Studio is responsible for reporting success/failure.
        }
    }

    private void ShortcutList_PreviewMouseLeftButtonDown(object sender,
        MouseButtonEventArgs e) => _dragStart = e.GetPosition(ShortcutList);

    private void ShortcutList_MouseMove(object sender,MouseEventArgs e)
    {
        if (e.LeftButton != MouseButtonState.Pressed ||
            ShortcutList.SelectedItem is not TtsAcervoShortcut selected) return;
        var pos = e.GetPosition(ShortcutList);
        if (Math.Abs(pos.X-_dragStart.X) < SystemParameters.MinimumHorizontalDragDistance &&
            Math.Abs(pos.Y-_dragStart.Y) < SystemParameters.MinimumVerticalDragDistance)
            return;

        // No DataFormats.Text: a TXT/audio drop target must never mistake an
        // @TTS command for a physical file path.
        var data=new DataObject(DragDataFormat,selected.Command);
        DragDrop.DoDragDrop(ShortcutList,data,DragDropEffects.Copy);
    }
}
