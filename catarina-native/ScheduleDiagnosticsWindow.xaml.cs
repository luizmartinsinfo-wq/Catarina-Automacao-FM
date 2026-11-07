using System.IO;
using System.Text;
using System.Windows;
using Catarina.Native.Services;
using Microsoft.Win32;
using NAudio.Wave;

namespace Catarina.Native;

public sealed record DiagnosticRow(string When, string Source, string StartType,
    string Status, string Codes, string Details, string Duration,
    string EstimatedStart, string EstimatedEnd, string GapOrCut);

public partial class ScheduleDiagnosticsWindow : Window
{
    private readonly string _gradeFolder, _mapFolder, _catalogFile, _hourBankFolder, _musicLibrary;
    private IReadOnlyList<DiagnosticRow> _rows = [];
    private bool _busy;

    private void FilterChanged(object sender, RoutedEventArgs e) => ApplyFilters();
    private void SearchFilter_TextChanged(object sender,
        System.Windows.Controls.TextChangedEventArgs e) => ApplyFilters();

    private void ApplyFilters()
    {
        if (DiagnosticsGrid is null || OriginFilter is null || ProblemsOnlyFilter is null ||
            SearchFilter is null) return;
        var origin = (OriginFilter.SelectedItem as System.Windows.Controls.ComboBoxItem)?.Content?.ToString();
        var search = SearchFilter.Text?.Trim() ?? "";
        var filtered = _rows.Where(row =>
            (string.IsNullOrWhiteSpace(origin) || origin == "TODOS" || row.Source == origin) &&
            (ProblemsOnlyFilter.IsChecked != true || row.Status != "PRONTO") &&
            (search.Length == 0 || new[] { row.When, row.Source, row.Status, row.Codes,
                    row.Details, row.GapOrCut }.Any(value => value.Contains(search,
                        StringComparison.OrdinalIgnoreCase)))).ToArray();
        DiagnosticsGrid.ItemsSource = filtered;
        if (_rows.Count > 0) FilterCountText.Text = $"Exibindo {filtered.Length}/{_rows.Count} blocos.";
    }

    public ScheduleDiagnosticsWindow(string gradeFolder, string mapFolder,
        string catalogFile, string hourBankFolder, string musicLibrary)
    {
        InitializeComponent();
        _gradeFolder = gradeFolder;
        _mapFolder = mapFolder;
        _catalogFile = catalogFile;
        _hourBankFolder = hourBankFolder;
        _musicLibrary = musicLibrary;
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
                var catalog = LegacyCatalogReader.Load(_catalogFile, _mapFolder, _musicLibrary);
                var output = new List<DiagnosticRow>();
                var timeline = new TimelineEstimator();
                var durations = new Dictionary<string, TimeSpan>(StringComparer.OrdinalIgnoreCase);
                foreach (var block in blocks.OrderBy(x => x.ScheduledAt))
                {
                    var status = "PRONTO";
                    var details = "Todos os códigos possuem áudio disponível.";
                    TimeSpan? total = null;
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
                            else
                            {
                                var sum = TimeSpan.Zero;
                                foreach (var item in prepared.Items)
                                {
                                    var file = string.IsNullOrWhiteSpace(item.ClockFolder)
                                        ? item.Path : HourClockBank.Resolve(item.ClockFolder, block.ScheduledAt);
                                    if (string.IsNullOrWhiteSpace(file) || !File.Exists(file))
                                        throw new FileNotFoundException($"Áudio não encontrado: {item.Code}");
                                    if (!durations.TryGetValue(file, out var length))
                                    {
                                        using var audio = new AudioFileReader(file);
                                        length = audio.TotalTime;
                                        durations[file] = length;
                                    }
                                    if (length <= TimeSpan.Zero)
                                        throw new InvalidDataException($"Duração inválida: {item.Code}");
                                    sum += length;
                                }
                                total = sum;
                            }
                        }
                        catch (Exception ex)
                        {
                            status = "PENDENTE";
                            details = ex.Message;
                        }
                    }
                    var estimate = timeline.Add(block.ScheduledAt, block.HardStart, total);
                    var timingNote = estimate is null ? "Sem estimativa" :
                        !estimate.Reliable ? "Após pendência anterior" :
                        estimate.HardCut > TimeSpan.Zero ? "CORTE " + FormatDuration(estimate.HardCut) :
                        estimate.GapBefore > TimeSpan.Zero ? "LACUNA " + FormatDuration(estimate.GapBefore) :
                        estimate.EarlyBy > TimeSpan.Zero ? "ADIANTA " + FormatDuration(estimate.EarlyBy) :
                        estimate.LateBy > TimeSpan.Zero ? "ATRASA " + FormatDuration(estimate.LateBy) : "—";
                    if (status == "PRONTO" && estimate is { Reliable: true })
                    {
                        if (estimate.HardCut > TimeSpan.Zero) status = "CORTE";
                        else if (estimate.GapBefore > TimeSpan.FromSeconds(5)) status = "LACUNA";
                        else if (estimate.EarlyBy > TimeSpan.FromMinutes(1)) status = "ADIANTADO";
                        else if (estimate.LateBy > TimeSpan.FromMinutes(1)) status = "ATRASADO";
                    }
                    output.Add(new DiagnosticRow(block.ScheduledAt.ToString("dd/MM HH:mm"),
                        block.Source, block.HardStart ? "RÍGIDO" : "NORMAL", status,
                        block.Codes, details.Replace(Environment.NewLine, " · "),
                        total.HasValue ? FormatDuration(total.Value) : "—",
                        estimate?.Start.ToString("dd/MM HH:mm:ss") ?? "—",
                        estimate?.End.ToString("dd/MM HH:mm:ss") ?? "—", timingNote));
                }
                return output;
            });
            _rows = result;
            ApplyFilters();
            SummaryText.Text = $"{_rows.Count} blocos | {_rows.Count(x => x.Status == "PRONTO")} prontos | " +
                $"{_rows.Count(x => x.Status == "PENDENTE")} pendentes | " +
                $"{_rows.Count(x => x.Status == "CONFLITO")} conflitos | " +
                $"{_rows.Count(x => x.Status == "LACUNA")} lacunas | " +
                $"{_rows.Count(x => x.Status == "CORTE")} cortes | " +
                $"{_rows.Count(x => x.Status == "ADIANTADO" || x.Status == "ATRASADO")} deslocamentos. " +
                "Estimativa sem crossfade.";
        }
        catch (Exception ex) { SummaryText.Text = "Diagnóstico interrompido: " + ex.Message; }
        finally { _busy = false; }
    }

    private static string FormatDuration(TimeSpan value) =>
        $"{(int)value.TotalHours:00}:{value.Minutes:00}:{value.Seconds:00}";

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
        var lines = new[] { "DATA;FONTE;INICIO;STATUS;CODIGOS;DETALHES;DURACAO;EST_INICIO;EST_FIM;INTERVALO" }
            .Concat(_rows.Select(row => string.Join(";", new[] {
                row.When, row.Source, row.StartType, row.Status, row.Codes, row.Details,
                row.Duration, row.EstimatedStart, row.EstimatedEnd, row.GapOrCut
            }.Select(Quoted))));
        File.WriteAllLines(dialog.FileName, lines, new UTF8Encoding(true));
        SummaryText.Text = "Relatório CSV exportado. TXT GRADE e MAPA continuam intactos.";
    }
}
