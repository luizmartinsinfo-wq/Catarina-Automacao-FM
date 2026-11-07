using System.IO;
using System.Text;
using System.Windows;
using Catarina.Native.Services;
using Microsoft.Win32;

namespace Catarina.Native;

public sealed record DiagnosticRow(string When, string Source, string StartType,
    string Status, string Codes, string Details);

public partial class ScheduleDiagnosticsWindow : Window
{
    private readonly string _gradeFolder, _mapFolder, _catalogFile, _hourBankFolder;
    private IReadOnlyList<DiagnosticRow> _rows = [];
    private bool _busy;

    public ScheduleDiagnosticsWindow(string gradeFolder, string mapFolder,
        string catalogFile, string hourBankFolder)
    {
        InitializeComponent();
        _gradeFolder = gradeFolder;
        _mapFolder = mapFolder;
        _catalogFile = catalogFile;
        _hourBankFolder = hourBankFolder;
    }

    private async void Window_Loaded(object sender, RoutedEventArgs e) => await RefreshAsync();
    private async void RefreshButton_Click(object sender, RoutedEventArgs e) => await RefreshAsync();

    private async Task RefreshAsync()
    {
        if (_busy) return;
        _busy = true;
        SummaryText.Text = "Verificando os próximos 24 horas sem executar áudio…";
        try
        {
            var now = DateTime.Now;
            var result = await Task.Run(async () =>
            {
                var blocks = new List<PlannedTxtBlock>();
                if (Directory.Exists(_gradeFolder))
                    blocks.AddRange(ReadOnlyTxtPlanReader.Read24Hours(_gradeFolder, now, "GRADE"));
                if (Directory.Exists(_mapFolder))
                    blocks.AddRange(ReadOnlyTxtPlanReader.Read24Hours(_mapFolder, now, "MAPA"));
                if (!File.Exists(_catalogFile))
                    throw new FileNotFoundException("Vincule cadastro.json antes de executar o diagnóstico.");
                var catalog = LegacyCatalogReader.Load(_catalogFile);
                var output = new List<DiagnosticRow>();
                foreach (var block in blocks.OrderBy(x => x.ScheduledAt))
                {
                    var status = "PRONTO";
                    var details = "Todos os códigos possuem áudio disponível.";
                    if (block.HardStart && blocks.Count(x => x.HardStart &&
                        x.ScheduledAt == block.ScheduledAt) > 1)
                    {
                        status = "CONFLITO";
                        details = "Mais de um bloco com horário rígido no mesmo minuto.";
                    }
                    else
                    {
                        try
                        {
                            // Cache check only. The diagnostic NEVER bills TTS APIs.
                            var generated = await TtsCommandStore.PrepareCodesAsync(block.Codes, false, block);
                            var prepared = catalog.PrepareTestBlock(block, allowHardStart: true,
                                clockFolder: _hourBankFolder, generatedTts: generated);
                            if (!prepared.IsReady)
                            {
                                status = "PENDENTE";
                                details = prepared.Error;
                            }
                        }
                        catch (Exception ex)
                        {
                            status = "PENDENTE";
                            details = ex.Message;
                        }
                    }
                    output.Add(new DiagnosticRow(block.ScheduledAt.ToString("dd/MM HH:mm"),
                        block.Source, block.HardStart ? "RÍGIDO" : "NORMAL", status,
                        block.Codes, details.Replace(Environment.NewLine, " · ")));
                }
                return output;
            });
            _rows = result;
            DiagnosticsGrid.ItemsSource = _rows;
            SummaryText.Text = $"{_rows.Count} blocos | {_rows.Count(x => x.Status == "PRONTO")} prontos | " +
                $"{_rows.Count(x => x.Status == "PENDENTE")} pendentes | " +
                $"{_rows.Count(x => x.Status == "CONFLITO")} conflitos. Nenhum arquivo original foi alterado.";
        }
        catch (Exception ex) { SummaryText.Text = "Diagnóstico interrompido: " + ex.Message; }
        finally { _busy = false; }
    }

    private void ExportButton_Click(object sender, RoutedEventArgs e)
    {
        if (_rows.Count == 0) return;
        var dialog = new SaveFileDialog
        {
            Title = "Exportar relatório de testes",
            Filter = "Planilha CSV|*.csv",
            DefaultExt = ".csv",
            FileName = "Catarina_Diagnostico_" + DateTime.Now.ToString("yyyyMMdd_HHmm") + ".csv"
        };
        if (dialog.ShowDialog(this) != true) return;
        static string Quoted(string value) => "\"" + value.Replace("\"", "\"\"") + "\"";
        var lines = new[] { "DATA;FONTE;INICIO;STATUS;CODIGOS;DETALHES" }
            .Concat(_rows.Select(row => string.Join(";", new[] {
                row.When, row.Source, row.StartType, row.Status, row.Codes, row.Details
            }.Select(Quoted))));
        File.WriteAllLines(dialog.FileName, lines, new UTF8Encoding(true));
        SummaryText.Text = "Relatório CSV exportado. TXT GRADE e MAPA continuam intactos.";
    }
}
