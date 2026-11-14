using System;
using System.Collections.Generic;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using System.Collections.ObjectModel;
using System.IO;
using System.Windows;
using Catarina.TtsCenter;

namespace Catarina.TtsCenter.Wpf;

/// <summary>
/// Read-only status browser; no timer, no API calls and no AR controls.
/// It can receive worker events via Dispatcher when a host attaches a worker.
/// </summary>
public partial class TtsPreparationMonitorWindow : Window
{
    private sealed record Card(string Title,string Status,string Metadata,
        string Details,string Error);
    private readonly TtsPreparationStateStore _store;
    private readonly ObservableCollection<Card> _cards = [];
    private TtsPreGenerationService? _worker;

    public TtsPreparationMonitorWindow(TtsPreparationStateStore store,
        TtsPreGenerationService? worker = null)
    {
        InitializeComponent();
        _store = store ?? throw new ArgumentNullException(nameof(store));
        Cards.ItemsSource = _cards;
        Attach(worker);
        Closed += (_,_) => Detach();
        Reload();
    }

    private void Attach(TtsPreGenerationService? worker)
    {
        Detach();
        _worker = worker;
        if (_worker is not null) _worker.StatusChanged += OnStatusChanged;
    }
    private void Detach()
    {
        if (_worker is not null) _worker.StatusChanged -= OnStatusChanged;
        _worker = null;
    }

    private void OnStatusChanged(TtsPreparationStatus status)
    {
        // The preparation worker does NOT need the WPF thread.
        if (Dispatcher.HasShutdownStarted || Dispatcher.HasShutdownFinished) return;
        if (!Dispatcher.CheckAccess())
        {
            Dispatcher.BeginInvoke((Action)Reload);
            return;
        }
        Reload();
    }

    private void ReloadButton_Click(object sender,RoutedEventArgs e) => Reload();
    public void Reload()
    {
        try
        {
            var statuses=_store.ReadAll()
                .OrderBy(s=>s.PlannedFor ?? DateTimeOffset.MaxValue)
                .ThenByDescending(s=>s.UpdatedAt).ToArray();
            _cards.Clear();
            foreach(var s in statuses)
            {
                var state=s.State switch
                {
                    TtsPreparationState.WaitingForFacts=>"AGUARDANDO DADOS",
                    TtsPreparationState.Scheduled=>"PROGRAMADA",
                    TtsPreparationState.WritingText=>"CRIANDO TEXTO",
                    TtsPreparationState.GeneratingVoice=>"GERANDO VOZ",
                    TtsPreparationState.Ready=>"PRONTA",
                    TtsPreparationState.Reused=>"REUTILIZADA",
                    TtsPreparationState.Failed=>"ERRO",
                    _=>s.State.ToString()
                };
                var when=s.PlannedFor is null
                    ? "Manual"
                    : "Prevista: "+s.PlannedFor.Value.ToLocalTime().ToString("dd/MM HH:mm");
                var duration=s.DurationSeconds is double d &&
                             d>0 ? " · Duração "+TimeSpan.FromSeconds(d).ToString(@"mm\:ss") : "";
                _cards.Add(new Card(
                    s.Program+" · "+s.SpeechName,state,
                    s.Locutor+" · "+s.Command+" · "+when,
                    "Edição: "+s.ProgramRunId+duration,
                    s.Error ?? ""));
            }
            ReadyCount.Text = statuses.Count(s=>s.State is
                TtsPreparationState.Ready or TtsPreparationState.Reused).ToString();
            WorkingCount.Text = statuses.Count(s=>s.State is
                TtsPreparationState.WritingText or TtsPreparationState.GeneratingVoice).ToString();
            WaitingCount.Text = statuses.Count(s=>s.State is
                TtsPreparationState.Scheduled or TtsPreparationState.WaitingForFacts).ToString();
            FailedCount.Text = statuses.Count(s=>
                s.State==TtsPreparationState.Failed).ToString();
            FooterStatus.Text=statuses.Length==0
                ? "Ainda não há locuções preparadas pelo novo serviço. Os comandos antigos não foram migrados."
                : statuses.Length+" locuções registradas. Consulta somente leitura; AR preservado.";
        }
        catch(Exception ex) when(ex is IOException or UnauthorizedAccessException or
            InvalidOperationException or System.Text.Json.JsonException)
        {
            FooterStatus.Text="Erro ao carregar histórico de locuções: "+
                ex.Message+". Os registros não foram apagados.";
        }
    }
}
