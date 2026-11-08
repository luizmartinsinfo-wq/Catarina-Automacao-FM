using System.Collections.ObjectModel;
using System.Collections.Concurrent;
using System.ComponentModel;
using System.Globalization;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Data;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Threading;
using Catarina.Native.Models;
using Catarina.Native.Services;
using Microsoft.Win32;
using NAudio.CoreAudioApi;
using NAudio.Wave;

namespace Catarina.Native;

public partial class MainWindow : Window
{
    public static readonly DependencyProperty CurrentAirProgressProperty =
        DependencyProperty.Register(nameof(CurrentAirProgress), typeof(double),
            typeof(MainWindow), new PropertyMetadata(0d));

    public double CurrentAirProgress
    {
        get => (double)GetValue(CurrentAirProgressProperty);
        private set => SetValue(CurrentAirProgressProperty, value);
    }

    private static readonly HashSet<string> AudioExtensions =
        new(StringComparer.OrdinalIgnoreCase) { ".mp3", ".wav" };

    private readonly StudioPlaybackEngine _engine = new();
    private readonly ObservableCollection<QueueEntry> _queue = [];
    private readonly ObservableCollection<QueueEntry> _library = [];
    private readonly ConcurrentDictionary<string, TimeSpan> _durationCache = new(StringComparer.OrdinalIgnoreCase);
    private readonly CatalogSnapshotCache _catalogCache = new();
    private int _forecastRevision;
    private readonly List<string> _recentMusic = [];
    private QueueEntry? _lastStarted;
    private readonly List<AudioDeviceOption> _devices = [];
    private Point _dragStart;
    private Point _queueDragStart;
    private string? _queueDragEntryId;
    private Point _operationalDragStart;
    private Point _pauseMarkerDragStart;
    private bool _pauseMarkerDragArmed;
    private bool _pauseMarkerDragged;
    private string? _operationalDragEntryId;
    private string? _selectedOperationalKey;
    private bool _restoringOperationalSelection;
    private FuturePlanMoveDrag? _operationalDragFuture;
    private DataGridRow? _operationalDropHighlightRow;
    private sealed record QueueMoveDrag(string Id);
    private sealed record PauseMarkerDrag;
    private sealed record FuturePlanMoveDrag(string BlockKey, int Position, string Codes);
    private bool _loading = true;
    private string _libraryFolder = "";
    private string _legacyAcervoRoot = "";
    private string _legacyAcervoCurrent = "";
    private int _legacyAcervoBrowseRevision;
    private sealed record LegacyFolderShortcut(string Name, string Path, string Glyph);
    private string _txtGradeFolder = "";
    private string _txtMapFolder = "";
    private string _catalogFile = "";
    private string _hourBankFolder = "";
    private readonly DispatcherTimer _checkpointTimer = new() { Interval = TimeSpan.FromSeconds(15) };
    private readonly DispatcherTimer _autoTxtTimer = new() { Interval = TimeSpan.FromSeconds(12) };
    private readonly DispatcherTimer _mainTimelineTimer = new() { Interval = TimeSpan.FromMinutes(1) };
    private int _mainTimelineRevision;
    private string _mainTimelineSignature = "";
    private string _mainHoursSignature = "";
    private IReadOnlyList<PlannedTxtBlock> _mainAllBlocks = [];
    private IReadOnlyList<PlannedAudioRow> _mainAllRows = [];
    private string _operationalScheduleSignature = "";
    private readonly HashSet<string> _airedTimelineRows = new(StringComparer.OrdinalIgnoreCase);
    private string? _currentTimelineRowKey;
    private string _selectedTimelineCode = "";
    private readonly TimelineDraftWorkspace _timelineDraft = new();
    private readonly OperatorPlanJournal _operatorJournal = new();
    private int _operatorPlanRevision;
    private PlannedTxtBlock? _draftBlock;
    private PlannedTxtBlock? _inlineDraftBlock;
    private Point _draftDragStart;
    private sealed record DraftMoveDrag(int Position);
    private Point _inlineDraftDragStart;
    private sealed record InlineDraftMoveDrag(string BlockKey, int Position);
    private readonly HashSet<string> _preparedKeys = new(StringComparer.OrdinalIgnoreCase);
    // Session-only: never resume yesterday's/earlier blocks after a restart.
    // A started MAPA slot may still accept its GRADE partner until the next
    // TXT timestamp, preserving MAPA -> GRADE at 12:00 / 12:15 / etc.
    private readonly HashSet<DateTime> _startedTxtSlots = [];
    private bool _autoScanBusy;
    private readonly DispatcherTimer _clockTimer = new() { Interval = TimeSpan.FromSeconds(1) };
    // Replace the whole snapshot atomically. A clock tick may resume after
    // awaiting TTS while a newer TXT read is completing on the dispatcher.
    private PlannedTxtBlock[] _clockBlocks = [];
    private readonly HashSet<string> _hardStartInProgress = new(StringComparer.OrdinalIgnoreCase);
    private bool _clockRefreshing;
    private bool _autoContinueArmed;
    private readonly TtsPrewarmTracker _ttsPrewarmAttempts = new();
    private readonly TtsRetryCooldown _ttsRetryCooldown = new();
    private readonly Dictionary<string, DateTime> _pendingWarningsLogged = new(StringComparer.OrdinalIgnoreCase);
    private bool _ttsPrewarming;
    private DateTime _lastClockRefresh = DateTime.MinValue;
    private int _legacyWaveRevision;
    private double[] _legacyWavePeaks = [];
    private bool _cueSeeking;

    public MainWindow()
    {
        InitializeComponent();
        InitializeNativeQuickPads();
        RehostLegacyStudioGrids();
        QueueGrid.ItemsSource = _queue;
        LibraryGrid.ItemsSource = _library;
        CollectionViewSource.GetDefaultView(_library).Filter = LegacyLibraryMatchesSearch;
        _engine.QueueChanged += () => OnUi(() =>
        {
            RefreshQueue();
            UpdateTimelineExecutionState();
            TryContinueAir();
        });
        _engine.NowPlayingChanged += entry => OnUi(() =>
        {
            // Crossfade and hard-clock callbacks can reach the dispatcher
            // after a newer deck has started. Ignore obsolete notifications.
            if (entry?.Id != _engine.CurrentEntrySnapshot()?.Id) return;
            if (entry is null) _currentTimelineRowKey = null;
            else if (_lastStarted?.Id != entry.Id)
            {
                var matched = TimelineExecutionProjection.Match(entry, _mainAllRows,
                    _airedTimelineRows);
                _currentTimelineRowKey = matched is null ? null :
                    TimelineExecutionProjection.RowKey(matched);
                if (_currentTimelineRowKey is not null)
                    _airedTimelineRows.Add(_currentTimelineRowKey);
            }
            if (entry is not null && HardClockQueuePolicy.TryReadTime(entry.BlockKey,
                    out var scheduledSlot)) _startedTxtSlots.Add(scheduledSlot);
            NowPlayingText.Text = entry?.Title ?? "Nenhum áudio em reprodução";
            if (entry is not null && _lastStarted is not null && IsMusic(_lastStarted) &&
                entry.Id != _lastStarted.Id)
            {
                _recentMusic.Add(_lastStarted.Title);
                if (_recentMusic.Count > 5) _recentMusic.RemoveAt(0);
            }
            _lastStarted = entry;
            RefreshLegacyWaveform(entry);
            UpdateTimelineExecutionState();
            StudioEventLog.Write(entry is null ? "AR_SEM_AUDIO" : "AR_INICIO", entry?.Code);
            var nextMusic = _engine.QueueSnapshot().FirstOrDefault(IsMusic)?.Title;
            TtsTemplateResolver.SetPlaybackContext(_recentMusic, nextMusic);
            UpdateTransport();
            // Read ahead immediately when the on-air queue becomes short.
            // The regular 12-second timer remains a safety net, and the
            // feeder's busy guard prevents overlapping reads/TTS requests.
            if (AutoTxtCheckbox.IsChecked == true &&
                AutomaticFeederCapacityPolicy.ShouldRefill(_engine.QueueSnapshot().Count))
                _ = ScanTxtAsync();
        });
        _engine.Warning += message => OnUi(() =>
        {
            SetStatus(message, true);
            StudioEventLog.Write("AVISO_AUDIO", message);
        });
        _autoTxtTimer.Tick += async (_, _) => { await ScanTxtAsync(); TryContinueAir(); };
        _mainTimelineTimer.Tick += async (_, _) => await RefreshMainTimelineAsync();
        _clockTimer.Tick += async (_, _) => await ClockTickAsync();
        _clockTimer.Tick += (_, _) =>
        {
            _engine.DiscardExpiredWaiting(DateTime.Now);
            TryContinueAir();
            UpdateLegacyTransport();
        };
        _checkpointTimer.Tick += (_, _) =>
        {
            SaveSession(silent: true);
            SaveNativeSurface();
        };
    }

    private async void Window_Loaded(object sender, RoutedEventArgs e)
    {
        try
        {
            UpdateLegacyTransport();
            _devices.Add(new AudioDeviceOption("", "Padrão do Windows"));
            using (var endpoints = new MMDeviceEnumerator())
            {
                foreach (var device in endpoints.EnumerateAudioEndPoints(DataFlow.Render, DeviceState.Active))
                    _devices.Add(new AudioDeviceOption(device.ID, device.FriendlyName));
            }

            AirDeviceCombo.ItemsSource = _devices;
            CueDeviceCombo.ItemsSource = _devices;
            AuxDeviceCombo.ItemsSource = _devices;
            ButtonsDeviceCombo.ItemsSource = _devices;

            var state = PrototypeStateStore.Load();
            _timelineDraft.Restore(TimelineDraftStore.Load());
            if (_operatorJournal.IsReadOnly)
                SetStatus(_operatorJournal.LoadError, true);
            if (_timelineDraft.EditedBlockCount > 0)
                DraftBlockStatus.Text = $"{_timelineDraft.EditedBlockCount} bloco(s) de rascunho recuperado(s) " +
                    (TimelineDraftStore.UsedBackup ? "do backup." : "da sessão anterior.") +
                    " Selecione um bloco e clique em Editar bloco no rascunho.";
            foreach (var key in state.PreparedBlockKeys ?? []) _preparedKeys.Add(key);
            // An unreadable journal could contain edits expected to go on air.
            // Fail closed until the operator restores it; do not silently
            // continue with an unknown old/new sequence.
            AutoTxtCheckbox.IsChecked = state.AutoTxtEnabled && !_operatorJournal.IsReadOnly;
            AutomaticTtsCheckbox.IsChecked = state.AutomaticTtsEnabled;
            HardScheduleCheckbox.IsChecked = state.HardScheduleEnabled && !_operatorJournal.IsReadOnly;
            var recoveredQueue = StartupQueueRecovery.Filter(state.Queue ?? [], DateTime.Now);
            _engine.RestoreQueue(recoveredQueue.Items);
            AirDeviceCombo.SelectedValue = PickExistingDevice(state.AirDeviceId);
            CueDeviceCombo.SelectedValue = PickExistingDevice(state.CueDeviceId);
            AuxDeviceCombo.SelectedValue = PickExistingDevice(state.AuxiliaryDeviceId);
            _engine.SetOutput(StudioRoute.Air, (string?)AirDeviceCombo.SelectedValue);
            _engine.SetOutput(StudioRoute.Cue, (string?)CueDeviceCombo.SelectedValue);
            _engine.SetOutput(StudioRoute.Auxiliary, (string?)AuxDeviceCombo.SelectedValue);
            AirVolumeSlider.Value = Math.Clamp(state.AirVolume * 100, 0, 100);
            CueVolumeSlider.Value = Math.Clamp(state.CueVolume * 100, 0, 100);
            AuxVolumeSlider.Value = Math.Clamp(state.AuxiliaryVolume * 100, 0, 100);
            _engine.SetVolume(StudioRoute.Air, (float)AirVolumeSlider.Value / 100);
            _engine.SetVolume(StudioRoute.Cue, (float)CueVolumeSlider.Value / 100);
            _engine.SetVolume(StudioRoute.Auxiliary, (float)AuxVolumeSlider.Value / 100);
            RestoreNativeQuickPads();
            RestoreNativeMixer();
            CrossfadeSlider.Value = Math.Clamp(state.CrossfadeSeconds, 0, 6);
            _engine.CrossfadeSeconds = CrossfadeSlider.Value;
            CrossfadeText.Text = $"CROSSFADE · {CrossfadeSlider.Value:0.0} s";
            SkipSilenceCheckbox.IsChecked = state.SkipSilence;
            _engine.SkipSilence = state.SkipSilence;

            _libraryFolder = state.LibraryFolder;
            _txtGradeFolder = state.TxtGradeFolder;
            _txtMapFolder = state.TxtMapFolder;
            var discovered = PlanFolderDiscovery.Find([
                AppContext.BaseDirectory,
                Path.GetDirectoryName(_libraryFolder),
                Path.GetDirectoryName(_txtGradeFolder),
                Path.GetDirectoryName(_txtMapFolder)
            ]);
            // Auto-discovery is only for a first-time setup. A saved network
            // path that disappeared must stay selected and show a source
            // error; silently switching to another GRADE/MAPA is unsafe.
            if (string.IsNullOrWhiteSpace(_txtGradeFolder) &&
                !string.IsNullOrWhiteSpace(discovered.Grade))
                _txtGradeFolder = discovered.Grade;
            if (string.IsNullOrWhiteSpace(_txtMapFolder) &&
                !string.IsNullOrWhiteSpace(discovered.Mapa))
                _txtMapFolder = discovered.Mapa;
            TxtGradeFolderText.Text = string.IsNullOrWhiteSpace(_txtGradeFolder)
                ? "Nenhuma pasta GRADE selecionada" : _txtGradeFolder;
            _hourBankFolder = state.HourClockFolder;
            HourBankStatus.Text = Directory.Exists(_hourBankFolder)
                ? _hourBankFolder : "Nenhum banco vinculado · HHmm.mp3";
            TxtMapFolderText.Text = string.IsNullOrWhiteSpace(_txtMapFolder)
                ? "Nenhuma pasta MAPA selecionada" : _txtMapFolder;
            _catalogFile = !string.IsNullOrWhiteSpace(state.LegacyCatalogFile)
                ? state.LegacyCatalogFile : LegacyCatalogReader.DefaultFile;
            CatalogFileText.Text = File.Exists(_catalogFile)
                ? _catalogFile : "Cadastro não encontrado. Clique em Vincular cadastro.";
            _loading = false;
            _autoTxtTimer.Start();
            _mainTimelineTimer.Start();
            _clockTimer.Start();
            _checkpointTimer.Start();
            AutoTxtStatus.Text = AutoTxtCheckbox.IsChecked == true
                ? "Ativado · monitorando blocos de testes." : "Desligado · não inicia o PLAY.";
            HardScheduleStatus.Text = HardScheduleCheckbox.IsChecked == true
                ? "Relógio rígido ativado · somente ambiente de teste." : "Relógio rígido desligado.";
            RefreshQueue();
            UpdateTransport();
            // Start filling the next GRADE/MAPA blocks immediately on launch.
            // The feeder only prepares the queue; the operator still decides
            // when PLAY starts the broadcast route.
            if (AutoTxtCheckbox.IsChecked == true &&
                AutomaticFeederCapacityPolicy.ShouldRefill(_engine.QueueSnapshot().Count))
                _ = ScanTxtAsync();
            if (Directory.Exists(_libraryFolder)) await LoadLibraryAsync(_libraryFolder);
            await RefreshMainTimelineAsync();
            SetStatus(PrototypeStateStore.LastLoadUnrecoverable
                ? "Configuração danificada sem backup válido: modo seguro. Reconfigure e confira a fila antes do PLAY."
                : PrototypeStateStore.LastLoadUsedBackup
                    ? "Configuração principal danificada: último backup recuperado. Confira a fila antes do PLAY."
                    : recoveredQueue.Discarded > 0
                        ? $"Recuperação: {recoveredQueue.Discarded} áudio(s) automáticos vencidos retirados. Confira a fila antes do PLAY."
                    : "Estúdio nativo pronto para testes locais. Nenhuma configuração da R4P47 foi alterada.",
                PrototypeStateStore.LastLoadUsedBackup || PrototypeStateStore.LastLoadUnrecoverable ||
                recoveredQueue.Discarded > 0);
            if (AutoTxtCheckbox.IsChecked == true) await ScanTxtAsync();
        }
        catch (Exception ex)
        {
            _loading = false;
            SetStatus("Erro ao carregar o protótipo: " + ex.Message, true);
        }
    }

    private string PickExistingDevice(string? id) =>
        _devices.Any(d => d.Id == id) ? id! : "";

    private static bool IsMusic(QueueEntry entry) =>
        entry.Kind.Equals("music", StringComparison.OrdinalIgnoreCase) ||
        entry.Kind.Equals("música", StringComparison.OrdinalIgnoreCase);

    private async void RefreshQueue()
    {
        var revision = System.Threading.Interlocked.Increment(ref _forecastRevision);
        var selected = (QueueGrid.SelectedItem as QueueEntry)?.Id;
        QueueViewSynchronizer.Apply(_queue, _engine.QueueSnapshot());
        if (selected is not null && (QueueGrid.SelectedItem as QueueEntry)?.Id != selected)
            QueueGrid.SelectedItem = _queue.FirstOrDefault(q => q.Id == selected);
        UpdateTransport();
        var items = _queue.ToArray();
        var remaining = _engine.CurrentRemaining;
        var looping = _engine.CurrentEntrySnapshot()?.Loop == true;
        try
        {
            var forecast = await Task.Run(() => QueueTimeForecast.Estimate(items,
                DateTime.Now, remaining, ReadAudioDurationCached, looping));
            if (revision != _forecastRevision) return;
            var byId = forecast.ToDictionary(x => x.Id);
            foreach (var item in _queue)
            {
                if (!byId.TryGetValue(item.Id, out var prediction)) continue;
                item.EstimatedAtLabel = prediction.EstimatedAt;
                item.DurationLabel = prediction.Duration;
            }
            RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
        }
        catch (Exception ex) { StudioEventLog.Write("PREVISAO_TEMPO_INDISPONIVEL", ex.Message); }
    }

    private TimeSpan? ReadAudioDurationCached(QueueEntry item)
    {
        if (string.IsNullOrWhiteSpace(item.Path) || !File.Exists(item.Path)) return null;
        try
        {
            var file = new FileInfo(item.Path);
            var key = $"{file.FullName}|{file.Length}|{file.LastWriteTimeUtc.Ticks}";
            if (_durationCache.TryGetValue(key, out var duration)) return duration;
            using var reader = new AudioFileReader(item.Path);
            duration = reader.TotalTime;
            if (duration <= TimeSpan.Zero) return null;
            _durationCache[key] = duration;
            return duration;
        }
        catch { return null; }
    }

    private void UpdateTransport()
    {
        var nextQueued = _engine.QueueSnapshot().FirstOrDefault(q => q.Enabled);
        DateTime nextAt = default;
        var clockWait = _autoContinueArmed && nextQueued is not null &&
            ChronologicalSchedulePolicy.Check(nextQueued, DateTime.Now) == ScheduledEntryState.Early &&
            HardClockQueuePolicy.TryReadTime(nextQueued.BlockKey, out nextAt);
        PlaybackStateText.Text = _engine.IsWaitingOnPauseCommand
            ? "Ⅱ PAUSA PROGRAMADA · PRESSIONE PLAY PARA CONTINUAR"
            : _engine.IsPaused ? "PAUSADO" :
            _engine.IsPlaying ? "Reprodução automática em andamento" :
            clockWait ? $"PLAY ARMADO · aguardando {nextAt:HH:mm} (MAPA antes de GRADE)" :
            _autoContinueArmed && AutoTxtCheckbox.IsChecked == true && nextQueued is null
                ? "PLAY ARMADO · procurando próximo bloco no MAPA e na GRADE" :
            $"Aguardando reprodução · {_queue.Count} itens na fila";
        PlayButton.Content = _engine.IsPaused ? "▶ RETOMAR" :
            clockWait ? "⏱ AGUARDANDO" : "▶ PLAY";
        LegacyPlayPauseButton.Content = _engine.IsPaused ? "▶ CONTINUAR" :
            _engine.IsPlaying ? "Ⅱ PAUSAR FILA" :
            clockWait ? "⏱ PLAY ARMADO" : "▶ PLAY";
        UpdateLegacyTransport();
    }

    private void RehostLegacyStudioGrids()
    {
        // Both areas are the original controls, not duplicate views of the
        // program. This preserves selected rows, keyboard shortcuts, scroll
        // position and the existing AR / pre-listen event handlers.
        if (OperationalScheduleGrid.Parent is Panel scheduleParent)
            scheduleParent.Children.Remove(OperationalScheduleGrid);
        LegacyQueueHost.Content = OperationalScheduleGrid;
        if (LibraryGrid.Parent is Panel libraryParent)
            libraryParent.Children.Remove(LibraryGrid);
        LegacyLibraryHost.Content = LibraryGrid;
    }

    private void LegacyToggleAdvancedButton_Click(object sender, RoutedEventArgs e)
    {
        LegacyShell.Visibility = Visibility.Collapsed;
        LegacyAdvancedShell.Visibility = Visibility.Visible;
    }

    private void LegacyReturnButton_Click(object sender, RoutedEventArgs e)
    {
        // A grade operacional ja pertence ao Estudio (foi realocada no startup).
        // ScrollIntoView era chamado sincronamente com o pai ainda invisivel e,
        // quando nao havia linha NO AR, recebia null. A virtualizacao do WPF
        // podia falhar durante essa mudanca de arvore visual, encerrando o app.
        // Preserve selecao e posicao atuais; centralizar e uma acao explicita.
        try
        {
            LegacyAdvancedShell.Visibility = Visibility.Collapsed;
            LegacyShell.Visibility = Visibility.Visible;
            StudioEventLog.Write("NAVEGACAO_VOLTOU_ESTUDIO");
        }
        catch (Exception ex)
        {
            StudioEventLog.Write("FALHA_NAVEGACAO_ESTUDIO", ex.ToString());
            SetStatus("Nao foi possivel retornar ao Estudio: " + ex.Message, true);
        }
    }

    private void UpdateLegacyTransport()
    {
        if (LegacyClockText is null) return;
        UpdateNativeAirMeters();
        var now = DateTime.Now;
        LegacyClockText.Text = now.ToString("HH:mm:ss", CultureInfo.InvariantCulture);
        LegacyDateText.Text = now.ToString("dddd, dd 'de' MMM", new CultureInfo("pt-BR"));
        var onAir = _engine.CurrentEntrySnapshot();
        var waiting = _engine.QueueSnapshot();
        var next = waiting.FirstOrDefault(item => item.Enabled);
        LegacyNextAudioText.Text = next is null ? "Sem próximo áudio" :
            next.IsPauseCommand ? "Ⅱ PAUSA PROGRAMADA" :
            ChronologicalSchedulePolicy.Check(next, now) == ScheduledEntryState.Early &&
            HardClockQueuePolicy.TryReadTime(next.BlockKey, out var nextAt)
                ? $"{nextAt:HH:mm} · {next.Title}" : next.Title;
        var pause = waiting.FirstOrDefault(item => item.IsPauseCommand && item.Enabled);
        LegacyNextPauseText.Text = _engine.IsWaitingOnPauseCommand ? "AGUARDANDO PLAY" :
            pause is null ? "SEM PAUSA" :
            pause.EstimatedAtLabel is { Length: > 0 } time &&
            time != "—" && time != "A CONFIRMAR" && time != "APÓS PLAY"
                ? "ÀS " + time : "PROGRAMADA";
        var remaining = _engine.CurrentRemaining;
        LegacyRemainingText.Text = remaining is null ? "--:--" :
            "-" + remaining.Value.ToString(@"mm\:ss", CultureInfo.InvariantCulture);
        var duration = onAir is null ? null : ReadAudioDurationCached(onAir);
        var elapsed = remaining is not null && duration is not null
            ? duration.Value - remaining.Value : TimeSpan.Zero;
        if (elapsed < TimeSpan.Zero) elapsed = TimeSpan.Zero;
        LegacyElapsedText.Text = elapsed.ToString(@"mm\:ss", CultureInfo.InvariantCulture);
        CurrentAirProgress = duration is { TotalSeconds: > 0 }
            ? Math.Clamp(elapsed.TotalSeconds / duration.Value.TotalSeconds * 100d, 0d, 100d)
            : 0d;
        DateTime pendingAt = default;
        var awaiting = onAir is null && next is not null &&
            ChronologicalSchedulePolicy.Check(next, now) == ScheduledEntryState.Early &&
            HardClockQueuePolicy.TryReadTime(next.BlockKey, out pendingAt);
        LegacyGradeStatusText.Text = awaiting
            ? $"AGUARDANDO {pendingAt:HH:mm}" :
            AutoTxtCheckbox.IsChecked == true ? "GRADE + MAPA · ATIVO" :
            "GRADE + MAPA · MANUAL";
        RefreshCuePreviewProgress();
    }

    private static string CueTimeLabel(TimeSpan time) =>
        time.TotalHours >= 1 ? time.ToString(@"hh\:mm\:ss", CultureInfo.InvariantCulture) :
            time.ToString(@"mm\:ss", CultureInfo.InvariantCulture);

    private void RefreshCuePreviewProgress()
    {
        if (CuePreviewSlider is null) return;
        var preview = _engine.CueProgress;
        CuePreviewSlider.IsEnabled = preview.Active && preview.CanSeek;
        if (!_cueSeeking)
        {
            CuePreviewSlider.Maximum = Math.Max(1, preview.Duration.TotalSeconds);
            CuePreviewSlider.Value = Math.Clamp(preview.Position.TotalSeconds, 0,
                CuePreviewSlider.Maximum);
        }
        CuePreviewElapsedText.Text = CueTimeLabel(preview.Position);
        CuePreviewTotalText.Text = CueTimeLabel(preview.Duration);
    }

    private void CueSeekStart(object sender, MouseButtonEventArgs e) => _cueSeeking = true;

    private void CueSeekFinish(object sender, MouseButtonEventArgs e)
    {
        if (!_cueSeeking) return;
        _cueSeeking = false;
        try
        {
            if (_engine.CueProgress.CanSeek)
                _engine.SeekPreview(TimeSpan.FromSeconds(CuePreviewSlider.Value));
        }
        catch (Exception ex)
        {
            StudioEventLog.Write("FALHA_SEEK_CUE", ex.ToString());
            SetStatus("Pré-escuta: não foi possível avançar o áudio: " + ex.Message, true);
        }
        RefreshCuePreviewProgress();
    }

    private void RefreshLegacyWaveform(QueueEntry? entry)
    {
        var revision = System.Threading.Interlocked.Increment(ref _legacyWaveRevision);
        _legacyWavePeaks = [];
        LegacyWaveLine.Points.Clear();
        if (entry is null || string.IsNullOrWhiteSpace(entry.Path) || !File.Exists(entry.Path))
            return;
        var file = entry.Path;
        LegacyLastAudioText.Text = _recentMusic.LastOrDefault() ?? "Aguardando próxima música";
        _ = Task.Run(() => ReadLegacyPeaks(file, 420)).ContinueWith(task =>
        {
            if (task.IsFaulted || task.IsCanceled) return;
            OnUi(() =>
            {
                if (revision != _legacyWaveRevision) return;
                _legacyWavePeaks = task.Result;
                DrawLegacyWaveform();
            });
        });
    }

    private static double[] ReadLegacyPeaks(string path, int buckets)
    {
        using var reader = new AudioFileReader(path);
        var peaks = new double[buckets];
        var sampleBuffer = new byte[16384];
        var totalSamples = Math.Max(1L, reader.Length / sizeof(float));
        long offset = 0;
        int bytes;
        while ((bytes = reader.Read(sampleBuffer, 0, sampleBuffer.Length)) > 0)
        {
            var count = bytes / sizeof(float);
            for (var i = 0; i < count; i++)
            {
                var bucket = (int)Math.Min(buckets - 1,
                    (offset + i) * buckets / totalSamples);
                peaks[bucket] = Math.Max(peaks[bucket],
                    Math.Abs(BitConverter.ToSingle(sampleBuffer, i * sizeof(float))));
            }
            offset += count;
        }
        return peaks;
    }

    private void LegacyWaveCanvas_SizeChanged(object sender, SizeChangedEventArgs e) =>
        DrawLegacyWaveform();

    private void DrawLegacyWaveform()
    {
        var width = LegacyWaveCanvas.ActualWidth;
        var height = LegacyWaveCanvas.ActualHeight;
        if (width <= 0 || height <= 0 || _legacyWavePeaks.Length == 0) return;
        var points = new PointCollection(_legacyWavePeaks.Length * 2);
        for (var i = 0; i < _legacyWavePeaks.Length; i++)
        {
            var x = i * width / Math.Max(1, _legacyWavePeaks.Length - 1);
            var amplitude = Math.Max(1, _legacyWavePeaks[i] * height * 0.47);
            points.Add(new Point(x, height / 2 - amplitude));
            points.Add(new Point(x, height / 2 + amplitude));
        }
        LegacyWaveLine.Points = points;
    }

    private void UpdateTimelineExecutionState()
    {
        var onAir = _engine.CurrentEntrySnapshot();
        var queue = _engine.QueueSnapshot();
        if (_mainAllRows.Count > 0)
            TimelineExecutionProjection.Apply(_mainAllRows, onAir, queue,
                _airedTimelineRows, _currentTimelineRowKey);
        RefreshOperationalSchedule(onAir, queue);
    }

    private void RefreshOperationalSchedule(QueueEntry? onAir, IReadOnlyList<QueueEntry> queue)
    {
        if (OperationalScheduleGrid is null) return;
        // Forecast labels belong to the UI projection, not the playback
        // engine; transfer them only to transient copies for this view.
        var displayQueue = queue.Select(item =>
        {
            var forecast = _queue.FirstOrDefault(other => other.Id == item.Id);
            if (forecast is not null) item.EstimatedAtLabel = forecast.EstimatedAtLabel;
            return item;
        }).ToArray();
        var allRows = OperationalScheduleProjection.Create(onAir, displayQueue, _mainAllRows,
            _airedTimelineRows, _currentTimelineRowKey);
        var search = MainTimelineSearchText?.Text.Trim() ?? "";
        var onlyIssues = OnlyTimelineIssuesCheckbox?.IsChecked == true;
        var onlyEdited = OnlyEditedBlocksCheckbox?.IsChecked == true;
        var editedKeys = onlyEdited ? _timelineDraft.Snapshot().Select(draft => draft.Key)
            .ToHashSet(StringComparer.OrdinalIgnoreCase) : null;
        var rows = allRows.Where(row =>
            (!onlyIssues || row.State is ("ARQUIVO AUSENTE" or "COMANDO DINÂMICO")) &&
            (!onlyEdited || row.PlannedItem is not null &&
                editedKeys!.Contains(ManualBatchPreparationPlanner.Key(row.PlannedItem.Block))) &&
            (search.Length == 0 || row.Code.Contains(search, StringComparison.OrdinalIgnoreCase) ||
                row.Title.Contains(search, StringComparison.OrdinalIgnoreCase) ||
                row.Time.Contains(search, StringComparison.OrdinalIgnoreCase) ||
                row.Source.Contains(search, StringComparison.OrdinalIgnoreCase) ||
                row.FileName.Contains(search, StringComparison.OrdinalIgnoreCase))).ToArray();
        var signature = string.Join("\n", rows.Select(row =>
            $"{row.Key}|{row.Order}|{row.Time}|{row.State}|{row.Title}|{row.FileName}"));
        if (signature == _operationalScheduleSignature) return;

        var selectedKey = _selectedOperationalKey ??
            (OperationalScheduleGrid.SelectedItem as OperationalScheduleRow)?.Key;
        var viewer = FindTimelineScrollViewer(OperationalScheduleGrid);
        var offset = viewer?.VerticalOffset ?? 0;
        string? restoredKey = selectedKey;
        _restoringOperationalSelection = true;
        try
        {
            OperationalScheduleGrid.ItemsSource = rows;
            var restored = OperationalSelectionPolicy.FindByKey(rows, selectedKey);
            if (restored is not null)
            {
                OperationalScheduleGrid.SelectedItem = restored;
                _selectedOperationalKey = restored.Key;
                restoredKey = restored.Key;
            }
            else if (selectedKey is not null)
                _selectedOperationalKey = null;
        }
        finally { _restoringOperationalSelection = false; }
        Dispatcher.BeginInvoke(new Action(() =>
        {
            // O DataGrid virtualiza/reconstroi linhas apos ItemsSource. Se
            // isso removeu o realce, reanexar a selecao ao mesmo identificador.
            if (_selectedOperationalKey == restoredKey &&
                OperationalScheduleGrid.SelectedItem is not OperationalScheduleRow)
            {
                var found = OperationalSelectionPolicy.FindByKey(
                    OperationalScheduleGrid.ItemsSource as IEnumerable<OperationalScheduleRow>,
                    restoredKey);
                if (found is not null)
                    OperationalScheduleGrid.SelectedItem = found;
            }
            FindTimelineScrollViewer(OperationalScheduleGrid)?.ScrollToVerticalOffset(offset);
        }),
            DispatcherPriority.Loaded);
        _operationalScheduleSignature = signature;
    }

    private void SetStatus(string message, bool isError = false)
    {
        StatusText.Text = message;
        StatusText.Foreground = isError
            ? new System.Windows.Media.SolidColorBrush(System.Windows.Media.Color.FromRgb(255, 142, 148))
            : (System.Windows.Media.Brush)FindResource("MutedBrush");
    }

    private void OnUi(Action callback)
    {
        if (!Dispatcher.HasShutdownStarted)
            _ = Dispatcher.BeginInvoke(callback);
    }

    private async Task LoadLibraryAsync(string folder)
    {
        if (!Directory.Exists(folder)) return;
        if (!string.Equals(_libraryFolder, folder, StringComparison.OrdinalIgnoreCase))
            _catalogCache.Invalidate();
        _libraryFolder = folder;
        // The catalog still resolves against the configured music directory.
        // Visiting other folders in the Studio must not modify that setting.
        _legacyAcervoRoot = FindLegacyAcervoRoot(folder);
        _legacyAcervoCurrent = folder;
        RefreshLegacyFolderNavigation();
        await LoadLegacyAcervoItemsAsync(folder);
    }

    private static string FindLegacyAcervoRoot(string folder)
    {
        var parent = Directory.GetParent(folder);
        if (parent is null || !parent.Exists) return folder;
        try
        {
            var categories = new HashSet<string>(StringComparer.OrdinalIgnoreCase)
            {
                "MUSICAS", "MÚSICAS", "COMERCIAIS", "VINHETAS", "TRILHAS",
                "CHAMADAS", "SPOTS", "JINGLES", "LOCUCOES", "LOCUÇÕES"
            };
            var siblingCategories = Directory.EnumerateDirectories(parent.FullName)
                .Select(Path.GetFileName).Count(name => name is not null && categories.Contains(name));
            if (siblingCategories >= 2) return parent.FullName;
        }
        catch (IOException) { }
        catch (UnauthorizedAccessException) { }
        return folder;
    }

    private static string LegacyFolderGlyph(string name) => name.ToUpperInvariant() switch
    {
        "MUSICAS" or "MÚSICAS" or "BLIZ DO DIA" or "BLITZ DO DIA" => "♫",
        "VINHETAS" => "▣",
        "TRILHAS" => "♬",
        "COMERCIAIS" or "SPOTS" => "📣",
        "CHAMADAS" or "LOCUCOES" or "LOCUÇÕES" => "◈",
        _ => "▱"
    };

    private void RefreshLegacyFolderNavigation()
    {
        if (LegacyQuickFolderList is null || LegacySubfolderList is null) return;
        if (!Directory.Exists(_legacyAcervoRoot) || !Directory.Exists(_legacyAcervoCurrent))
        {
            LegacyQuickFolderList.ItemsSource = null;
            LegacySubfolderList.ItemsSource = null;
            return;
        }
        try
        {
            var top = Directory.EnumerateDirectories(_legacyAcervoRoot)
                .OrderBy(path => Path.GetFileName(path), StringComparer.CurrentCultureIgnoreCase)
                .Select(path => new LegacyFolderShortcut(Path.GetFileName(path), path,
                    LegacyFolderGlyph(Path.GetFileName(path))))
                .ToArray();
            LegacyQuickFolderList.ItemsSource =
                new[] { new LegacyFolderShortcut("INÍCIO", _legacyAcervoRoot, "⌂") }
                    .Concat(top).ToArray();
            LegacySubfolderList.ItemsSource = Directory.EnumerateDirectories(_legacyAcervoCurrent)
                .OrderBy(path => Path.GetFileName(path), StringComparer.CurrentCultureIgnoreCase)
                .Select(path => new LegacyFolderShortcut(Path.GetFileName(path), path,
                    LegacyFolderGlyph(Path.GetFileName(path))))
                .ToArray();
            LegacyFolderBreadcrumb.Text = _legacyAcervoCurrent;
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            SetStatus("Acervo: não foi possível listar algumas subpastas: " + ex.Message, true);
        }
    }

    private bool IsLegacyAcervoPath(string folder)
    {
        if (string.IsNullOrWhiteSpace(_legacyAcervoRoot)) return false;
        var root = Path.GetFullPath(_legacyAcervoRoot).TrimEnd(Path.DirectorySeparatorChar);
        var candidate = Path.GetFullPath(folder).TrimEnd(Path.DirectorySeparatorChar);
        return string.Equals(candidate, root, StringComparison.OrdinalIgnoreCase) ||
               candidate.StartsWith(root + Path.DirectorySeparatorChar,
                   StringComparison.OrdinalIgnoreCase);
    }

    private async Task NavigateLegacyAcervoAsync(string folder)
    {
        if (!IsLegacyAcervoPath(folder) || !Directory.Exists(folder))
        {
            SetStatus("Pasta indisponível ou fora do acervo escolhido.", true);
            return;
        }
        _legacyAcervoCurrent = folder;
        RefreshLegacyFolderNavigation();
        await LoadLegacyAcervoItemsAsync(folder);
    }

    private void LegacyFolderShortcutButton_Click(object sender, RoutedEventArgs e)
    {
        if (sender is FrameworkElement { Tag: string folder })
            _ = NavigateLegacyAcervoAsync(folder);
    }

    private void LegacyFolderUpButton_Click(object sender, RoutedEventArgs e)
    {
        if (string.IsNullOrWhiteSpace(_legacyAcervoCurrent)) return;
        var parent = Directory.GetParent(_legacyAcervoCurrent)?.FullName;
        if (parent is not null && IsLegacyAcervoPath(parent))
            _ = NavigateLegacyAcervoAsync(parent);
    }

    private void LegacyFolderHomeButton_Click(object sender, RoutedEventArgs e)
    {
        if (Directory.Exists(_legacyAcervoRoot))
            _ = NavigateLegacyAcervoAsync(_legacyAcervoRoot);
        else BrowseLibraryButton_Click(sender, e);
    }

    private bool LegacyLibraryMatchesSearch(object item)
    {
        if (item is not QueueEntry audio) return false;
        var search = LegacyLibrarySearch?.Text.Trim() ?? "";
        return search.Length == 0 || audio.Title.Contains(search,
            StringComparison.CurrentCultureIgnoreCase);
    }

    private void LegacyLibrarySearch_TextChanged(object sender, TextChangedEventArgs e)
    {
        if (LibraryGrid?.ItemsSource is not null)
            CollectionViewSource.GetDefaultView(_library).Refresh();
    }

    private async Task LoadLegacyAcervoItemsAsync(string folder)
    {
        var revision = System.Threading.Interlocked.Increment(ref _legacyAcervoBrowseRevision);
        LibraryFolderText.Text = folder;
        SetStatus("Carregando biblioteca…");
        try
        {
            // Scan outside the UI thread; never freeze the on-air transport.
            var files = await Task.Run(() => Directory.EnumerateFiles(folder)
                .Where(path => AudioExtensions.Contains(Path.GetExtension(path)))
                .OrderBy(Path.GetFileName)
                .Take(5000)
                .Select(QueueEntry.FromFile)
                .ToArray());
            if (revision != _legacyAcervoBrowseRevision) return;
            _library.Clear();
            foreach (var audio in files) _library.Add(audio);
            SetStatus($"Acervo: {_library.Count} áudios em {Path.GetFileName(folder)}. Dois cliques inserem após a seleção.");
        }
        catch (Exception ex) { SetStatus("Falha ao carregar biblioteca: " + ex.Message, true); }
    }

    private void BrowseLibraryButton_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new OpenFolderDialog
        {
            Title = "Selecione uma pasta de áudios para o protótipo Catarina Nativo",
            InitialDirectory = Directory.Exists(_libraryFolder) ? _libraryFolder : "",
            Multiselect = false
        };
        if (dialog.ShowDialog(this) == true)
            _ = LoadLibraryAsync(dialog.FolderName);
    }

    private void ChooseTxtFolderButton_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new OpenFolderDialog
        {
            Title = "Selecionar pasta GRADE TXT (somente leitura)",
            InitialDirectory = Directory.Exists(_txtGradeFolder) ? _txtGradeFolder : "",
            Multiselect = false
        };
        if (dialog.ShowDialog(this) != true) return;
        _txtGradeFolder = dialog.FolderName;
        TxtGradeFolderText.Text = _txtGradeFolder;
        SetStatus("Pasta GRADE TXT selecionada para consulta. Nenhum arquivo foi alterado.");
        _ = RefreshMainTimelineAsync();
    }

    private void ChooseMapFolderButton_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new OpenFolderDialog
        {
            Title = "Selecionar pasta MAPA TXT (somente leitura)",
            InitialDirectory = Directory.Exists(_txtMapFolder) ? _txtMapFolder : "",
            Multiselect = false
        };
        if (dialog.ShowDialog(this) != true) return;
        _txtMapFolder = dialog.FolderName;
        _catalogCache.Invalidate();
        TxtMapFolderText.Text = _txtMapFolder;
        SetStatus("Pasta MAPA TXT selecionada para consulta, sem editar comerciais.");
        _ = RefreshMainTimelineAsync();
    }

    private void ChooseHourBankButton_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new OpenFolderDialog
        {
            Title = "Banco de hora certa (0000.mp3 até 2359.mp3)",
            InitialDirectory = Directory.Exists(_hourBankFolder) ? _hourBankFolder : "",
            Multiselect = false
        };
        if (dialog.ShowDialog(this) != true) return;
        _hourBankFolder = dialog.FolderName;
        HourBankStatus.Text = _hourBankFolder;
        var found = HourClockBank.Resolve(_hourBankFolder, DateTime.Now);
        SetStatus(found is not null
            ? "Banco HC vinculado; arquivo do minuto atual encontrado."
            : "Banco HC vinculado; minuto atual ausente (confira HHmm.mp3).", found is null);
        SaveSession(silent: true);
    }

    private void OpenTtsStudioButton_Click(object sender, RoutedEventArgs e)
    {
        new TtsStudioWindow(entry =>
        {
            if (!TryGetStudioInsertionPoint(out var afterId)) return;
            _engine.Insert(entry, afterId);
            SaveSession(silent: true);
        }) { Owner = this }.Show();
    }

    private void InsertHourClockButton_Click(object sender, RoutedEventArgs e)
    {
        if (!Directory.Exists(_hourBankFolder))
        {
            SetStatus("Escolha primeiro a pasta do banco de hora certa.", true);
            return;
        }
        if (!TryGetStudioInsertionPoint(out var afterId)) return;
        _engine.Insert(new QueueEntry
        {
            Code = "+HC", Title = "HORA CERTA · momento da execução",
            Kind = "clock", ClockFolder = _hourBankFolder
        }, afterId);
        SaveSession(silent: true);
        SetStatus("+HC inserido: selecionará HHmm.mp3 quando chegar a vez de tocar.");
    }

    private void ChooseLegacyCatalogButton_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new OpenFileDialog
        {
            Title = "Selecionar cadastro.json da R4P47 (somente leitura)",
            Filter = "Cadastro da automação|cadastro.json|Arquivos JSON|*.json",
            FileName = "cadastro.json",
            InitialDirectory = Path.GetDirectoryName(_catalogFile) is { } dir && Directory.Exists(dir)
                ? dir : Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),
            CheckFileExists = true
        };
        if (dialog.ShowDialog(this) != true) return;
        _catalogFile = dialog.FileName;
        _catalogCache.Invalidate();
        CatalogFileText.Text = _catalogFile;
        SetStatus("Cadastro selecionado em modo de consulta. Não será alterado.");
        _ = RefreshMainTimelineAsync();
    }

    private async void RefreshMainTimelineButton_Click(object sender, RoutedEventArgs e) =>
        await RefreshMainTimelineAsync();

    private void MainTimelineSearchText_TextChanged(object sender, TextChangedEventArgs e) =>
        ApplyMainTimelineSearch();

    private void ClearMainTimelineSearchButton_Click(object sender, RoutedEventArgs e) =>
        MainTimelineSearchText.Clear();

    private void OnlyTimelineIssuesCheckbox_Click(object sender, RoutedEventArgs e) =>
        ApplyMainTimelineSearch();

    private void OnlyEditedBlocksCheckbox_Click(object sender, RoutedEventArgs e) =>
        ApplyMainTimelineSearch();

    private void GoToCurrentHourButton_Click(object sender, RoutedEventArgs e)
    {
        var now = DateTime.Now;
        var current = _mainAllRows.LastOrDefault(row => row.ScheduledAt <= now) ??
            _mainAllRows.FirstOrDefault();
        if (current is null)
        {
            _ = RefreshMainTimelineAsync();
            SetStatus("Atualizando as 24 horas para localizar o áudio atual.");
            return;
        }
        SelectTimelineRow(current);
        SetStatus($"Posicionado em {current.ScheduledAt:dd/MM HH:mm}: {current.Origin} · {current.Code}.");
    }

    private void GoToOnAirTimelineButton_Click(object sender, RoutedEventArgs e)
    {
        var current = _engine.CurrentEntrySnapshot();
        var row = current is null ? null :
            _mainAllRows.FirstOrDefault(item =>
                TimelineExecutionProjection.RowKey(item) == _currentTimelineRowKey) ??
            TimelineExecutionProjection.Match(current, _mainAllRows);
        if (row is null)
        {
            SetStatus("Nenhum item do TXT está tocando no AR neste momento; o áudio pode ser manual.");
            return;
        }
        SelectTimelineRow(row);
        SetStatus($"No AR: {row.Code} · {row.Origin} {row.ScheduledAt:dd/MM HH:mm}.");
    }

    private OperationalScheduleRow? SelectedOperationalRow() =>
        OperationalScheduleGrid.SelectedItem as OperationalScheduleRow ??
        OperationalSelectionPolicy.FindByKey(
            OperationalScheduleGrid.ItemsSource as IEnumerable<OperationalScheduleRow>,
            _selectedOperationalKey);

    private void OperationalScheduleGrid_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (_restoringOperationalSelection) return;
        if (OperationalScheduleGrid.SelectedItem is OperationalScheduleRow selected)
            _selectedOperationalKey = selected.Key;
        // SelectedItem pode ficar temporariamente null durante a renovacao
        // da grade. Nesse caso manter a escolha do operador.
    }

    private void OperationalGoToAirButton_Click(object sender, RoutedEventArgs e)
    {
        var first = (OperationalScheduleGrid.ItemsSource as IEnumerable<OperationalScheduleRow>)?
            .FirstOrDefault(row => row.State == "NO AR") ??
            (OperationalScheduleGrid.ItemsSource as IEnumerable<OperationalScheduleRow>)?.FirstOrDefault();
        if (first is null) { SetStatus("Ainda não há áudio no AR ou na programação."); return; }
        OperationalScheduleGrid.SelectedItem = first;
        _selectedOperationalKey = first.Key;
        OperationalScheduleGrid.ScrollIntoView(first);
    }

    private void OperationalPreviewButton_Click(object sender, RoutedEventArgs e) =>
        PreviewSelectedOperationalAudio();

    private bool SelectOperationalCard(object sender)
    {
        if (sender is not FrameworkElement { Tag: OperationalScheduleRow row }) return false;
        // The cards are rows of the SAME operational projection used by AR.
        // Reuse the existing selected-row handlers, including CUE isolation.
        OperationalScheduleGrid.SelectedItem = row;
        _selectedOperationalKey = row.Key;
        return true;
    }

    private void OperationalCardPreviewButton_Click(object sender, RoutedEventArgs e)
    {
        if (SelectOperationalCard(sender)) PreviewSelectedOperationalAudio();
    }

    private void OperationalCardMoveUpButton_Click(object sender, RoutedEventArgs e)
    {
        if (SelectOperationalCard(sender)) OperationalMoveUpButton_Click(sender, e);
    }

    private void OperationalCardMoveDownButton_Click(object sender, RoutedEventArgs e)
    {
        if (SelectOperationalCard(sender)) OperationalMoveDownButton_Click(sender, e);
    }

    private void OperationalCardRemoveButton_Click(object sender, RoutedEventArgs e)
    {
        if (SelectOperationalCard(sender)) OperationalRemoveButton_Click(sender, e);
    }

    private static bool IsMouseInsideButton(DependencyObject? source, DependencyObject stop)
    {
        for (var node = source; node is not null && !ReferenceEquals(node, stop);)
        {
            if (node is System.Windows.Controls.Primitives.ButtonBase) return true;
            node = node is Visual or System.Windows.Media.Media3D.Visual3D
                ? System.Windows.Media.VisualTreeHelper.GetParent(node)
                : LogicalTreeHelper.GetParent(node);
        }
        return false;
    }

    private void OperationalScheduleGrid_PreviewMouseLeftButtonDown(object sender, MouseButtonEventArgs e)
    {
        _operationalDragEntryId = null;
        _operationalDragFuture = null;
        var row = ItemsControl.ContainerFromElement(OperationalScheduleGrid,
            e.OriginalSource as DependencyObject) as DataGridRow;
        if (row?.Item is OperationalScheduleRow selected)
        {
            OperationalScheduleGrid.SelectedItem = selected;
            _selectedOperationalKey = selected.Key;
        }
        if (IsMouseInsideButton(e.OriginalSource as DependencyObject, OperationalScheduleGrid)) return;
        if (row?.Item is OperationalScheduleRow { CanEditQueue: true, QueuedItem: { } queued })
        {
            _operationalDragStart = e.GetPosition(OperationalScheduleGrid);
            _operationalDragEntryId = queued.Id;
        }
        else if (row?.Item is OperationalScheduleRow { CanEditFuture: true,
                     PlannedItem: { } planned })
        {
            _operationalDragStart = e.GetPosition(OperationalScheduleGrid);
            _operationalDragFuture = new FuturePlanMoveDrag(
                ManualBatchPreparationPlanner.Key(planned.Block),
                planned.Position, planned.Block.Codes);
        }
    }

    private void OperationalScheduleGrid_PreviewMouseMove(object sender, MouseEventArgs e)
    {
        if (e.LeftButton != MouseButtonState.Pressed ||
            (_operationalDragEntryId is null && _operationalDragFuture is null)) return;
        var current = e.GetPosition(OperationalScheduleGrid);
        if (Math.Abs(current.X - _operationalDragStart.X) < SystemParameters.MinimumHorizontalDragDistance &&
            Math.Abs(current.Y - _operationalDragStart.Y) < SystemParameters.MinimumVerticalDragDistance) return;
        var moving = _operationalDragEntryId;
        var future = _operationalDragFuture;
        _operationalDragEntryId = null;
        _operationalDragFuture = null;
        if (moving is not null)
            DragDrop.DoDragDrop(OperationalScheduleGrid,
                new DataObject(typeof(QueueMoveDrag), new QueueMoveDrag(moving)), DragDropEffects.Move);
        else if (future is not null)
            DragDrop.DoDragDrop(OperationalScheduleGrid,
                new DataObject(typeof(FuturePlanMoveDrag), future), DragDropEffects.Move);
    }

    private void OperationalScheduleGrid_DragOver(object sender, DragEventArgs e)
    {
        var row = ItemsControl.ContainerFromElement(OperationalScheduleGrid,
            e.OriginalSource as DependencyObject) as DataGridRow;
        var target = row?.Item as OperationalScheduleRow;
        if (e.Data.GetData(typeof(FuturePlanMoveDrag)) is FuturePlanMoveDrag future)
            e.Effects = target is { CanEditFuture: true, PlannedItem: { } planned } &&
                string.Equals(ManualBatchPreparationPlanner.Key(planned.Block),
                    future.BlockKey, StringComparison.OrdinalIgnoreCase) &&
                string.Equals(planned.Block.Codes, future.Codes, StringComparison.Ordinal)
                    ? DragDropEffects.Move : DragDropEffects.None;
        else
        {
            var valid = target is null || target.CanEditQueue;
            e.Effects = !valid ? DragDropEffects.None :
                e.Data.GetDataPresent(typeof(QueueMoveDrag)) ? DragDropEffects.Move :
                e.Data.GetDataPresent(typeof(PauseMarkerDrag)) ? DragDropEffects.Copy :
                AudioPathFromDrop(e.Data) is { } audioPath && File.Exists(audioPath)
                    ? DragDropEffects.Copy : DragDropEffects.None;
        }
        HighlightOperationalDropRow(e.Effects != DragDropEffects.None &&
            (target?.CanEditQueue == true || target?.CanEditFuture == true) ? row : null);
        e.Handled = true;
    }

    private void HighlightOperationalDropRow(DataGridRow? row)
    {
        if (ReferenceEquals(_operationalDropHighlightRow, row)) return;
        if (_operationalDropHighlightRow is { } prior) prior.Tag = null;
        _operationalDropHighlightRow = row;
        if (row is not null) row.Tag = true;
    }

    private void OperationalScheduleGrid_DragLeave(object sender, DragEventArgs e) =>
        HighlightOperationalDropRow(null);

    private void OperationalScheduleGrid_Drop(object sender, DragEventArgs e)
    {
        var row = ItemsControl.ContainerFromElement(OperationalScheduleGrid,
            e.OriginalSource as DependencyObject) as DataGridRow;
        var target = row?.Item as OperationalScheduleRow;
        HighlightOperationalDropRow(null);
        if (e.Data.GetData(typeof(FuturePlanMoveDrag)) is FuturePlanMoveDrag future)
        {
            if (target is { CanEditFuture: true, PlannedItem: { } planned } &&
                string.Equals(ManualBatchPreparationPlanner.Key(planned.Block),
                    future.BlockKey, StringComparison.OrdinalIgnoreCase) &&
                string.Equals(planned.Block.Codes, future.Codes, StringComparison.Ordinal))
                TryMoveFutureCode(planned.Block, future.Position - 1, planned.Position - 1);
            else SetStatus("Solte dentro do mesmo bloco futuro da GRADE ou MAPA.", true);
            e.Handled = true;
            return;
        }
        if (target is not null && !target.CanEditQueue)
        {
            SetStatus("Arraste sobre um áudio já carregado NA FILA. O planejamento futuro não é alterado.", true);
            e.Handled = true;
            return;
        }
        if (e.Data.GetData(typeof(QueueMoveDrag)) is QueueMoveDrag moving)
        {
            _engine.MoveToAfter(moving.Id, target?.QueuedItem?.Id);
            SetStatus("Áudio movido na mesma fila contínua do AR.");
        }
        else if (e.Data.GetDataPresent(typeof(PauseMarkerDrag)))
            InsertPauseAfter(target?.QueuedItem?.Id);
        else if (e.Data.GetData(typeof(QueueEntry)) is QueueEntry audio)
            AddLibraryAudio(audio, target?.QueuedItem?.Id);
        else if (AudioPathFromDrop(e.Data) is { } localAudio && File.Exists(localAudio))
            AddLibraryAudio(QueueEntry.FromFile(localAudio), target?.QueuedItem?.Id);
        e.Handled = true;
    }

    private void OperationalScheduleGrid_MouseDoubleClick(object sender, MouseButtonEventArgs e)
    {
        var row = ItemsControl.ContainerFromElement(OperationalScheduleGrid,
            e.OriginalSource as DependencyObject) as DataGridRow;
        if (row?.Item is OperationalScheduleRow) PreviewSelectedOperationalAudio();
    }

    private void PreviewSelectedOperationalAudio()
    {
        var selected = SelectedOperationalRow();
        if (selected is null) { SetStatus("Selecione um áudio na grade única."); return; }
        var path = selected.QueuedItem?.Path ?? selected.PlannedItem?.AudioPath;
        if (string.IsNullOrWhiteSpace(path) || !File.Exists(path))
        {
            SetStatus("Este item ainda não possui MP3/WAV disponível para pré-escuta.", true);
            return;
        }
        try
        {
            _engine.Preview(path);
            SetStatus("Pré-escuta: " + selected.Title + " (somente canal CUE).");
        }
        catch (Exception ex) { SetStatus("Pré-escuta indisponível: " + ex.Message, true); }
    }

    private void OperationalPreviewChorusButton_Click(object sender, RoutedEventArgs e)
    {
        var selected = SelectedOperationalRow();
        if (selected is null)
        {
            SetStatus("Selecione primeiro uma música na programação.", true);
            return;
        }
        PreviewChorus(selected.QueuedItem?.Path ?? selected.PlannedItem?.AudioPath,
            selected.Title);
    }

    private void PreviewChorusButton_Click(object sender, RoutedEventArgs e)
    {
        if (LibraryGrid.SelectedItem is QueueEntry audio)
            PreviewChorus(audio.Path, audio.Title);
        else
            OperationalPreviewChorusButton_Click(sender, e);
    }

    private void PreviewChorus(string? path, string title)
    {
        if (string.IsNullOrWhiteSpace(path) || !File.Exists(path))
        {
            SetStatus("Selecione um MP3/WAV existente para ouvir um trecho de refrão.", true);
            return;
        }
        try
        {
            _engine.PreviewChorus(path);
            SetStatus("Play Refrão: " + title + " · trecho aproximado de 20 s, somente na CUE.");
        }
        catch (Exception ex) { SetStatus("Play Refrão indisponível: " + ex.Message, true); }
    }

    private QueueEntry? SelectedEditableOperationalQueueItem()
    {
        var selected = SelectedOperationalRow();
        if (selected is not null &&
            (selected.State == "NA FILA" || selected.State == "DESATIVADO") &&
            selected.QueuedItem is not null)
            return selected.QueuedItem;
        SetStatus("Selecione um item que já está NA FILA. O áudio no AR e as previsões TXT não são editados por esses botões.", true);
        return null;
    }

    private void OperationalMoveUpButton_Click(object sender, RoutedEventArgs e)
    {
        if (SelectedOperationalRow() is { CanEditFuture: true, PlannedItem: { } planned })
            TryMoveFutureCode(planned.Block, planned.Position - 1, planned.Position - 2);
        else if (SelectedEditableOperationalQueueItem() is { } item) _engine.Move(item.Id, -1);
    }

    private void OperationalMoveDownButton_Click(object sender, RoutedEventArgs e)
    {
        if (SelectedOperationalRow() is { CanEditFuture: true, PlannedItem: { } planned })
            TryMoveFutureCode(planned.Block, planned.Position - 1, planned.Position);
        else if (SelectedEditableOperationalQueueItem() is { } item) _engine.Move(item.Id, 1);
    }

    private void OperationalToggleEnabledButton_Click(object sender, RoutedEventArgs e)
    {
        if (SelectedEditableOperationalQueueItem() is { } item) _engine.ToggleEnabled(item.Id);
    }

    private void OperationalToggleBlockButton_Click(object sender, RoutedEventArgs e)
    {
        if (SelectedEditableOperationalQueueItem() is not { } item) return;
        var key = item.BlockKey;
        if (string.IsNullOrWhiteSpace(key) ||
            !(key.StartsWith("GRADE|", StringComparison.OrdinalIgnoreCase) ||
              key.StartsWith("MAPA|", StringComparison.OrdinalIgnoreCase)))
        {
            SetStatus("Selecione um item de bloco GRADE ou MAPA já carregado na fila.", true);
            return;
        }
        var nextEnabled = QueuedBlockControls.ShouldEnable(_engine.QueueSnapshot(), key);
        if (!nextEnabled && MessageBox.Show(this,
                "Desativar todos os áudios restantes deste bloco, mantendo suas posições? " +
                "O bloco será ignorado quando chegar sua vez, inclusive se for comercial.",
                "Confirmar desativação do bloco", MessageBoxButton.YesNo,
                MessageBoxImage.Warning, MessageBoxResult.No) != MessageBoxResult.Yes) return;
        var affected = _engine.SetQueuedBlockEnabled(key, nextEnabled);
        SetStatus(affected > 0
            ? $"Bloco {(nextEnabled ? "REATIVADO" : "DESATIVADO")} · {affected} itens, sem mover a programação."
            : "O bloco não está mais na fila; nenhuma alteração realizada.");
    }

    private void PauseMarkerButton_PreviewMouseLeftButtonDown(object sender, MouseButtonEventArgs e)
    {
        _pauseMarkerDragStart = e.GetPosition(this);
        _pauseMarkerDragArmed = true;
        _pauseMarkerDragged = false;
    }

    private void PauseMarkerButton_PreviewMouseMove(object sender, MouseEventArgs e)
    {
        if (!_pauseMarkerDragArmed || e.LeftButton != MouseButtonState.Pressed ||
            sender is not UIElement element) return;
        var current = e.GetPosition(this);
        if (Math.Abs(current.X - _pauseMarkerDragStart.X) < SystemParameters.MinimumHorizontalDragDistance &&
            Math.Abs(current.Y - _pauseMarkerDragStart.Y) < SystemParameters.MinimumVerticalDragDistance) return;
        _pauseMarkerDragArmed = false;
        _pauseMarkerDragged = true;
        DragDrop.DoDragDrop(element, new DataObject(typeof(PauseMarkerDrag),
            new PauseMarkerDrag()), DragDropEffects.Copy);
    }

    private void InsertPauseMarkerButton_Click(object sender, RoutedEventArgs e)
    {
        _pauseMarkerDragArmed = false;
        if (_pauseMarkerDragged) { _pauseMarkerDragged = false; return; }
        if (!TryGetStudioInsertionPoint(out var afterId)) return;
        InsertPauseAfter(afterId);
    }

    private void InsertPauseAfter(string? afterId)
    {
        _engine.Insert(QueueEntry.PauseMarker(), afterId);
        SetStatus("Ⅱ PAUSA incluída após o item escolhido. A grade aguardará PLAY ao chegar nela.");
        StudioEventLog.Write("PAUSA_INSERIDA", afterId ?? "FIM_DA_FILA");
    }

    private void OperationalRemoveButton_Click(object sender, RoutedEventArgs e)
    {
        if (SelectedOperationalRow() is { CanEditFuture: true, PlannedItem: { } planned })
        {
            var items = PlanDraftEditor.Tokens(planned.Block).ToList();
            if (planned.Position >= 1 && planned.Position <= items.Count)
            {
                items.RemoveAt(planned.Position - 1);
                TryCommitFutureCodes(planned.Block, items, "Item futuro removido");
            }
        }
        else if (SelectedEditableOperationalQueueItem() is { } item) _engine.Remove(item.Id);
    }

    private void OperationalScheduleGrid_PreviewKeyDown(object sender, KeyEventArgs e)
    {
        if (e.Key != Key.Delete) return;
        OperationalRemoveButton_Click(sender, new RoutedEventArgs());
        e.Handled = true;
    }

    // A future TXT row is not a queued entry. Commit its operator sequence to a
    // separate atomic journal, then let the regular feeder/clock read it. AR,
    // queued blocks and the official Maker/Mapa files are never rewritten.
    private bool TryCommitFutureCodes(PlannedTxtBlock block, IReadOnlyList<string> codes,
        string description)
    {
        try
        {
            var key = ManualBatchPreparationPlanner.Key(block);
            if (_operatorJournal.IsReadOnly)
                throw new InvalidOperationException(_operatorJournal.LoadError);
            if (block.ScheduledAt <= DateTime.Now.AddMinutes(block.HardStart ? 4 : 1))
                throw new InvalidOperationException("O bloco está próximo demais da execução. " +
                    "Edite a fila já carregada; horários rígidos exigem antecedência de 4 minutos.");
            if (_preparedKeys.Contains(key) || _hardStartInProgress.Contains(key) ||
                _engine.QueueSnapshot().Any(item => string.Equals(item.BlockKey, key,
                    StringComparison.OrdinalIgnoreCase)))
                throw new InvalidOperationException("Este bloco já foi preparado ou entrou na fila. " +
                    "Faça a alteração diretamente na fila de reprodução.");
            var read = ReadOnlyTxtPlanReader.ReadStationSources(_txtGradeFolder,
                _txtMapFolder, block.ScheduledAt.AddSeconds(-1));
            if (read.Errors.Count > 0 && read.Errors.Any(error =>
                    error.StartsWith(block.Source + ":", StringComparison.OrdinalIgnoreCase)))
                throw new InvalidOperationException("Não foi possível conferir o TXT oficial: " +
                    string.Join("; ", read.Errors.Where(error =>
                        error.StartsWith(block.Source + ":", StringComparison.OrdinalIgnoreCase))));
            var latest = read.Blocks.FirstOrDefault(item => string.Equals(
                ManualBatchPreparationPlanner.Key(item), key,
                StringComparison.OrdinalIgnoreCase));
            if (latest is null)
                throw new InvalidOperationException("O bloco não foi localizado no TXT oficial atualizado.");
            _operatorJournal.Commit(block, codes, latest, _txtGradeFolder, _txtMapFolder);
            System.Threading.Interlocked.Increment(ref _operatorPlanRevision);
            _lastClockRefresh = DateTime.MinValue;
            _mainTimelineSignature = "";
            _operationalScheduleSignature = "";
            _ = RefreshMainTimelineAsync();
            SetStatus($"{description}: {block.Source} {block.ScheduledAt:dd/MM HH:mm}. " +
                "Alteração operacional salva; GRADE/MAPA TXT preservados.");
            return true;
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or
            InvalidOperationException or ArgumentException or FormatException)
        {
            SetStatus("Edição futura não aplicada: " + ex.Message, true);
            return false;
        }
    }

    private void TryMoveFutureCode(PlannedTxtBlock block, int from, int to)
    {
        if (_timelineDraft.IsChanged(block))
        {
            SetStatus("Há um rascunho não aplicado neste bloco. Conclua ou descarte-o antes " +
                "de arrastar diretamente na programação.", true);
            return;
        }
        var tokens = PlanDraftEditor.Tokens(block).ToList();
        if (from < 0 || from >= tokens.Count || to < 0 || to >= tokens.Count || from == to)
            return;
        var moving = tokens[from];
        tokens.RemoveAt(from);
        tokens.Insert(to, moving);
        TryCommitFutureCodes(block, tokens, "Ordem futura atualizada");
    }

    private void InlineDraftApplyToAirButton_Click(object sender, RoutedEventArgs e)
    {
        if (!TryInlineDraft(out var block, out _, requireSelection: false)) return;
        var tokens = _timelineDraft.Items(block).Select(item => item.Code).ToArray();
        if (MessageBox.Show(this,
                $"Aplicar {tokens.Length} código(s) a {block.Source} {block.ScheduledAt:dd/MM HH:mm}? " +
                "A próxima execução utilizará esta sequência. O TXT oficial não será modificado.",
                "Catarina Nativo · aplicar na programação", MessageBoxButton.YesNo,
                MessageBoxImage.Question, MessageBoxResult.No) != MessageBoxResult.Yes) return;
        if (!TryCommitFutureCodes(block, tokens, "Rascunho aplicado à programação")) return;
        _timelineDraft.Reset(block);
        SaveDrafts(silent: true);
    }

    private void InlineDraftRestoreOfficialButton_Click(object sender, RoutedEventArgs e)
    {
        if (_inlineDraftBlock is not { } block) return;
        if (!_operatorJournal.HasChange(block))
        {
            SetStatus("Este bloco não possui alteração operacional aplicada.");
            return;
        }
        if (MessageBox.Show(this,
                $"Voltar {block.Source} {block.ScheduledAt:dd/MM HH:mm} ao conteúdo do TXT oficial?",
                "Catarina Nativo · restaurar sequência", MessageBoxButton.YesNo,
                MessageBoxImage.Question, MessageBoxResult.No) != MessageBoxResult.Yes) return;
        try
        {
            var key = ManualBatchPreparationPlanner.Key(block);
            if (block.ScheduledAt <= DateTime.Now.AddMinutes(block.HardStart ? 4 : 1) ||
                _preparedKeys.Contains(key) || _hardStartInProgress.Contains(key) ||
                _engine.QueueSnapshot().Any(item => string.Equals(item.BlockKey, key,
                    StringComparison.OrdinalIgnoreCase)))
                throw new InvalidOperationException("Bloco já próximo da execução ou carregado na fila.");
            _operatorJournal.Reset(block);
            _timelineDraft.Reset(block);
            SaveDrafts(silent: true);
            System.Threading.Interlocked.Increment(ref _operatorPlanRevision);
            _lastClockRefresh = DateTime.MinValue;
            _mainTimelineSignature = "";
            _operationalScheduleSignature = "";
            _ = RefreshMainTimelineAsync();
            SetStatus("Alteração local removida. A programação volta a seguir o TXT oficial.");
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or
            InvalidOperationException or ArgumentException)
        {
            SetStatus("Não foi possível restaurar o TXT: " + ex.Message, true);
        }
    }

    private void OperationalOpenBlockButton_Click(object sender, RoutedEventArgs e)
    {
        var planned = SelectedOperationalRow()?.PlannedItem;
        if (planned is null)
        {
            SetStatus("Esta entrada é manual ou está fora do TXT consultado. Selecione um item da GRADE/MAPA para editar o rascunho.", true);
            return;
        }
        SelectTimelineRow(planned);
        InlineDraftExpander.IsExpanded = true;
        OpenInlineDraftForRow(planned);
        SetStatus("Bloco selecionado no rascunho. A fila e os TXT oficiais permanecem intactos.");
    }

    private void SelectTimelineRow(PlannedAudioRow row)
    {
        MainTimelineSearchText.Clear();
        OnlyTimelineIssuesCheckbox.IsChecked = false;
        OnlyEditedBlocksCheckbox.IsChecked = false;
        ApplyMainTimelineSearch();
        MainTimelineTabs.SelectedIndex = 2;
        MainAudioTimelineGrid.SelectedItem = row;
        MainAudioTimelineGrid.ScrollIntoView(row);
    }

    private void MainAudioTimelineGrid_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (MainAudioDetailText is null) return;
        var row = MainAudioTimelineGrid.SelectedItem as PlannedAudioRow;
        _selectedTimelineCode = row?.Code ?? "";
        UpdateCodeOccurrenceHighlight();
        if (InlineDraftExpander?.IsExpanded == true)
        {
            if (row is not null) OpenInlineDraftForRow(row);
            else
            {
                _inlineDraftBlock = null;
                InlineDraftGrid.ItemsSource = null;
                InlineDraftStatus.Text = "Selecione um áudio para editar o bloco no rascunho.";
                InlineDraftOriginalText.Text = "";
                InlineDraftRevisedText.Text = "";
            }
        }
    }

    private void UpdateCodeOccurrenceHighlight()
    {
        var matches = TimelineOccurrenceIndex.Find(_mainAllRows, _selectedTimelineCode);
        foreach (var item in _mainAllRows)
            item.IsRelatedCode = matches.Count > 0 &&
                string.Equals(item.Code, _selectedTimelineCode, StringComparison.OrdinalIgnoreCase);
        if (MainAudioDetailText is null) return;
        if (matches.Count == 0)
        {
            MainAudioDetailText.Text = "";
            MainAudioDetailText.ToolTip = null;
            return;
        }
        var row = MainAudioTimelineGrid.SelectedItem as PlannedAudioRow;
        var times = string.Join(", ", matches.Take(4).Select(item =>
            $"{item.ScheduledAt:dd/MM HH:mm}"));
        MainAudioDetailText.Text = $"{_selectedTimelineCode}: {matches.Count}x · {times}" +
            (matches.Count > 4 ? "…" : "");
        MainAudioDetailText.ToolTip = TimelineOccurrenceIndex.Report(_mainAllRows, _selectedTimelineCode) +
            (row?.CanPreview == true ? "\nPré-escuta: " + row.AudioFileName : "");
    }

    private void PreviousCodeOccurrenceButton_Click(object sender, RoutedEventArgs e) =>
        NavigateCodeOccurrence(-1);

    private void NextCodeOccurrenceButton_Click(object sender, RoutedEventArgs e) =>
        NavigateCodeOccurrence(1);

    private void NavigateCodeOccurrence(int direction)
    {
        var row = MainAudioTimelineGrid.SelectedItem as PlannedAudioRow;
        if (row is null)
        {
            SetStatus("Selecione um código da programação para localizar outras ocorrências.", true);
            return;
        }
        var next = TimelineOccurrenceIndex.Navigate(_mainAllRows, row.Code, row, direction);
        if (next is null) return;
        SelectTimelineRow(next);
        var count = TimelineOccurrenceIndex.Find(_mainAllRows, next.Code).Count;
        SetStatus($"{next.Code}: {count} ocorrência(s) nas 24 horas · {next.ScheduledAt:dd/MM HH:mm}.");
    }

    private void CopyCodeOccurrencesButton_Click(object sender, RoutedEventArgs e)
    {
        var row = MainAudioTimelineGrid.SelectedItem as PlannedAudioRow;
        if (row is null) { SetStatus("Selecione um código antes de copiar as ocorrências.", true); return; }
        try
        {
            Clipboard.SetText(TimelineOccurrenceIndex.Report(_mainAllRows, row.Code));
            SetStatus($"Ocorrências de {row.Code} copiadas para conferência. Nenhum TXT alterado.");
        }
        catch (Exception ex) { SetStatus("Falha ao copiar as ocorrências: " + ex.Message, true); }
    }

    private void OpenInlineDraftButton_Click(object sender, RoutedEventArgs e)
    {
        if (MainTimelineTabs.SelectedIndex == 0 &&
            SelectedOperationalRow()?.PlannedItem is PlannedAudioRow operational)
        {
            SelectTimelineRow(operational);
            InlineDraftExpander.IsExpanded = true;
            OpenInlineDraftForRow(operational);
            return;
        }
        if (MainAudioTimelineGrid.SelectedItem is not PlannedAudioRow row)
        {
            MainTimelineTabs.SelectedIndex = 2;
            SetStatus("Selecione um áudio da programação antes de editar o rascunho.", true);
            return;
        }
        InlineDraftExpander.IsExpanded = true;
        OpenInlineDraftForRow(row);
        SetStatus($"Edição rápida: {row.Origin} {row.ScheduledAt:dd/MM HH:mm}. TXT e AR preservados.");
    }

    private void InlineDraftExpander_Expanded(object sender, RoutedEventArgs e)
    {
        if (MainAudioTimelineGrid?.SelectedItem is PlannedAudioRow row)
            OpenInlineDraftForRow(row);
    }

    private void OpenInlineDraftForRow(PlannedAudioRow row)
    {
        _inlineDraftBlock = row.Block;
        RefreshInlineDraftView(original: row);
    }

    private void RefreshInlineDraftView(int selectedIndex = -1, PlannedAudioRow? original = null)
    {
        if (InlineDraftGrid is null || InlineDraftStatus is null || _inlineDraftBlock is null)
            return;
        var oldIndex = (InlineDraftGrid.SelectedItem as TimelineDraftToken)?.Position - 1 ?? -1;
        var items = _timelineDraft.Items(_inlineDraftBlock);
        InlineDraftGrid.ItemsSource = items;
        var at = original is not null
            ? TimelineDraftSelection.Match(items, original.Code, original.Position)
            : selectedIndex >= 0 ? selectedIndex : oldIndex;
        if (items.Count > 0 && at >= 0)
        {
            var selected = items[Math.Clamp(at, 0, items.Count - 1)];
            InlineDraftGrid.SelectedItem = selected;
            InlineDraftGrid.ScrollIntoView(selected);
        }
        var current = _mainAllBlocks.FirstOrDefault(item =>
            ManualBatchPreparationPlanner.Key(item) ==
            ManualBatchPreparationPlanner.Key(_inlineDraftBlock));
        var stale = current is not null && _timelineDraft.IsStale(current);
        var originalCodes = PlanDraftEditor.Tokens(_inlineDraftBlock).ToArray();
        var revisedCodes = items.Select(item => item.Code).ToArray();
        var changed = !originalCodes.SequenceEqual(revisedCodes);
        InlineDraftOriginalText.Text = (_inlineDraftBlock.IsOperatorEdited
            ? "EDIÇÃO APLICADA · " : "TXT ORIGINAL · ") + string.Join(" ", originalCodes);
        InlineDraftOriginalText.ToolTip = InlineDraftOriginalText.Text;
        InlineDraftRevisedText.Text = "RASCUNHO · " + string.Join(" ", revisedCodes);
        InlineDraftRevisedText.ToolTip = InlineDraftRevisedText.Text;
        InlineDraftStatus.Text = $"{_inlineDraftBlock.Source} · {_inlineDraftBlock.ScheduledAt:dd/MM HH:mm} · " +
            $"{items.Count} código(s) no rascunho · " +
            (_inlineDraftBlock.OperatorConflict ? "⚠ Conflito com TXT: restaure o oficial." :
            stale ? "⚠ TXT alterado externamente: edição bloqueada." :
            changed ? "✎ ALTERADO · somente rascunho salvo." : "SEM ALTERAÇÕES · arraste para reordenar.");
    }

    private bool TryInlineDraft(out PlannedTxtBlock block, out int index, bool requireSelection = true)
    {
        block = _inlineDraftBlock!;
        index = (InlineDraftGrid.SelectedItem as TimelineDraftToken)?.Position - 1 ?? -1;
        if (_inlineDraftBlock is null)
        {
            SetStatus("Selecione um áudio para abrir o rascunho rápido.", true);
            return false;
        }
        if (block.OperatorConflict)
        {
            SetStatus("Conflito: o Catarina Grade/Mapa alterou este horário. " +
                "Restaure o TXT oficial para voltar a editar.", true);
            return false;
        }
        var blockKey = ManualBatchPreparationPlanner.Key(block);
        var current = _mainAllBlocks.FirstOrDefault(item =>
            ManualBatchPreparationPlanner.Key(item) == blockKey);
        if (current is not null && _timelineDraft.IsStale(current))
        {
            SetStatus("TXT original alterado: descarte o rascunho no editor completo para continuar.", true);
            return false;
        }
        if (requireSelection && index < 0)
        {
            SetStatus("Selecione um código da lista de edição rápida.", true);
            return false;
        }
        return true;
    }

    private void FinishInlineDraftEdit(int selectedIndex)
    {
        RefreshInlineDraftView(selectedIndex);
        if (_draftBlock is not null && _inlineDraftBlock is not null &&
            ManualBatchPreparationPlanner.Key(_draftBlock) ==
            ManualBatchPreparationPlanner.Key(_inlineDraftBlock))
            RefreshDraftView(selectedIndex);
        SaveDrafts();
    }

    private void InlineDraftMoveUpButton_Click(object sender, RoutedEventArgs e)
    {
        if (!TryInlineDraft(out var block, out var index)) return;
        if (_timelineDraft.Move(block, index, index - 1)) FinishInlineDraftEdit(index - 1);
    }

    private void InlineDraftMoveDownButton_Click(object sender, RoutedEventArgs e)
    {
        if (!TryInlineDraft(out var block, out var index)) return;
        if (_timelineDraft.Move(block, index, index + 1)) FinishInlineDraftEdit(index + 1);
    }

    private void InlineDraftDuplicateButton_Click(object sender, RoutedEventArgs e)
    {
        if (!TryInlineDraft(out var block, out var index)) return;
        try
        {
            var code = _timelineDraft.Items(block)[index].Code;
            FinishInlineDraftEdit(_timelineDraft.InsertCodes(block, index, code));
        }
        catch (Exception ex) { SetStatus("Não foi possível duplicar: " + ex.Message, true); }
    }

    private void InlineDraftRemoveButton_Click(object sender, RoutedEventArgs e)
    {
        if (!TryInlineDraft(out var block, out var index)) return;
        if (_timelineDraft.Remove(block, index)) FinishInlineDraftEdit(index);
    }

    private void InlineDraftInsertButton_Click(object sender, RoutedEventArgs e)
    {
        if (!TryInlineDraft(out var block, out var index, requireSelection: false)) return;
        try
        {
            var inserted = _timelineDraft.InsertCodes(block, index, InlineDraftNewCodesText.Text);
            InlineDraftNewCodesText.Clear();
            FinishInlineDraftEdit(inserted);
        }
        catch (Exception ex) { SetStatus("Não foi possível inserir: " + ex.Message, true); }
    }

    private void InlineDraftUndoButton_Click(object sender, RoutedEventArgs e)
    {
        if (!TryInlineDraft(out var block, out var index, requireSelection: false)) return;
        if (_timelineDraft.Undo(block)) FinishInlineDraftEdit(index);
        else SetStatus("Não há alterações deste bloco para desfazer.");
    }

    private void InlineDraftCopyButton_Click(object sender, RoutedEventArgs e)
    {
        if (!TryInlineDraft(out var block, out _, requireSelection: false)) return;
        try
        {
            var latest = _mainAllBlocks.FirstOrDefault(item =>
                ManualBatchPreparationPlanner.Key(item) == ManualBatchPreparationPlanner.Key(block));
            Clipboard.SetText($"# RASCUNHO PARA CONFERÊNCIA · {block.Source} " +
                $"{block.ScheduledAt:dd/MM/yyyy}\n" +
                _timelineDraft.CopyBlockLine(latest ?? block));
            SetStatus("Bloco de rascunho copiado para conferência. TXT e AR intocados.");
        }
        catch (Exception ex) { SetStatus("Não foi possível copiar o bloco: " + ex.Message, true); }
    }

    private void InlineDraftOpenFullButton_Click(object sender, RoutedEventArgs e)
    {
        if (_inlineDraftBlock is null) return;
        _draftBlock = _inlineDraftBlock;
        var index = (InlineDraftGrid.SelectedItem as TimelineDraftToken)?.Position - 1 ?? -1;
        RefreshDraftView(index);
        MainTimelineTabs.SelectedIndex = 4;
        SetStatus("Editor completo aberto no mesmo bloco de rascunho. TXT e AR preservados.");
    }

    private void InlineDraftGrid_PreviewMouseLeftButtonDown(object sender, MouseButtonEventArgs e)
    {
        _inlineDraftDragStart = e.GetPosition(InlineDraftGrid);
        var row = ItemsControl.ContainerFromElement(InlineDraftGrid,
            e.OriginalSource as DependencyObject) as DataGridRow;
        if (row?.Item is TimelineDraftToken token) InlineDraftGrid.SelectedItem = token;
    }

    private void InlineDraftGrid_MouseMove(object sender, MouseEventArgs e)
    {
        if (_inlineDraftBlock is null || e.LeftButton != MouseButtonState.Pressed ||
            Math.Abs(e.GetPosition(InlineDraftGrid).Y - _inlineDraftDragStart.Y) <
            SystemParameters.MinimumVerticalDragDistance) return;
        if (InlineDraftGrid.SelectedItem is not TimelineDraftToken selected) return;
        DragDrop.DoDragDrop(InlineDraftGrid,
            new InlineDraftMoveDrag(ManualBatchPreparationPlanner.Key(_inlineDraftBlock),
                selected.Position), DragDropEffects.Move);
    }

    private void InlineDraftGrid_DragOver(object sender, DragEventArgs e)
    {
        var moved = e.Data.GetData(typeof(InlineDraftMoveDrag)) as InlineDraftMoveDrag;
        var row = ItemsControl.ContainerFromElement(InlineDraftGrid,
            e.OriginalSource as DependencyObject) as DataGridRow;
        var blockKey = _inlineDraftBlock is null ? null :
            ManualBatchPreparationPlanner.Key(_inlineDraftBlock);
        var count = InlineDraftGrid.ItemsSource?.Cast<TimelineDraftToken>().Count() ?? 0;
        e.Effects = moved is not null && row?.Item is TimelineDraftToken target &&
            TimelineDraftDragPolicy.CanMove(moved.BlockKey, blockKey, moved.Position,
                target.Position, count) ? DragDropEffects.Move : DragDropEffects.None;
        e.Handled = true;
    }

    private void InlineDraftGrid_Drop(object sender, DragEventArgs e)
    {
        if (e.Data.GetData(typeof(InlineDraftMoveDrag)) is not InlineDraftMoveDrag moved)
            return;
        var row = ItemsControl.ContainerFromElement(InlineDraftGrid,
            e.OriginalSource as DependencyObject) as DataGridRow;
        if (row?.Item is not TimelineDraftToken target ||
            !TryInlineDraft(out var block, out _, requireSelection: false)) return;
        var count = _timelineDraft.Items(block).Count;
        if (!TimelineDraftDragPolicy.CanMove(moved.BlockKey,
                ManualBatchPreparationPlanner.Key(block), moved.Position, target.Position, count))
            return;
        if (_timelineDraft.Move(block, moved.Position - 1, target.Position - 1))
            FinishInlineDraftEdit(target.Position - 1);
    }

    private void InlineDraftGrid_PreviewKeyDown(object sender, KeyEventArgs e)
    {
        if (e.Key == Key.Delete && Keyboard.Modifiers == ModifierKeys.None)
            InlineDraftRemoveButton_Click(sender, new RoutedEventArgs());
        else if (e.Key == Key.Z && Keyboard.Modifiers.HasFlag(ModifierKeys.Control))
            InlineDraftUndoButton_Click(sender, new RoutedEventArgs());
        else return;
        e.Handled = true;
    }

    private void MainAudioTimelineGrid_MouseDoubleClick(object sender, MouseButtonEventArgs e)
    {
        var gridRow = ItemsControl.ContainerFromElement(MainAudioTimelineGrid,
            e.OriginalSource as DependencyObject) as DataGridRow;
        if (gridRow?.Item is PlannedAudioRow row) PreviewPlannedAudio(row);
    }

    private void PreviewPlannedAudioButton_Click(object sender, RoutedEventArgs e)
    {
        if (MainTimelineTabs.SelectedIndex == 0)
        {
            PreviewSelectedOperationalAudio();
            return;
        }
        if (MainTimelineTabs.SelectedIndex != 2)
        {
            MainTimelineTabs.SelectedIndex = 2;
            SetStatus("Selecione um áudio na linha do tempo para pré-escutar.");
            return;
        }
        if (MainAudioTimelineGrid.SelectedItem is PlannedAudioRow row)
            PreviewPlannedAudio(row);
        else SetStatus("Selecione um áudio na linha do tempo para pré-escutar.", true);
    }

    private void PreviewPlannedAudio(PlannedAudioRow row)
    {
        if (!row.CanPreview)
        {
            SetStatus($"{row.Code}: MP3/WAV ainda não disponível para pré-escuta.", true);
            return;
        }
        try
        {
            _engine.Preview(row.AudioPath);
            SetStatus($"Pré-escuta: {row.AudioFileName} · saída CUE independente do AR.");
        }
        catch (Exception ex) { SetStatus("Pré-escuta indisponível: " + ex.Message, true); }
    }

    private void NextTimelineIssueButton_Click(object sender, RoutedEventArgs e)
    {
        var current = MainAudioTimelineGrid.SelectedItem as PlannedAudioRow;
        var index = -1;
        for (var i = 0; i < _mainAllRows.Count; i++)
            if (ReferenceEquals(_mainAllRows[i], current)) { index = i; break; }
        var issue = _mainAllRows.Skip(index + 1).Concat(_mainAllRows.Take(index + 1))
            .FirstOrDefault(row => row.Status is "PENDENTE" or "SEM CADASTRO" or "DINÂMICO");
        if (issue is null)
        {
            SetStatus("Nenhuma pendência identificada na última leitura das 24 horas.");
            return;
        }
        MainTimelineSearchText.Clear();
        OnlyTimelineIssuesCheckbox.IsChecked = true;
        OnlyEditedBlocksCheckbox.IsChecked = false;
        ApplyMainTimelineSearch();
        MainTimelineTabs.SelectedIndex = 2;
        MainAudioTimelineGrid.SelectedItem = issue;
        MainAudioTimelineGrid.ScrollIntoView(issue);
        SetStatus($"Pendência: {issue.Origin} {issue.ScheduledAt:dd/MM HH:mm} · {issue.Code}.");
    }

    private void CopyMainTimelineIssuesButton_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            var issues = _mainAllRows.Where(row =>
                row.Status is "PENDENTE" or "SEM CADASTRO" or "DINÂMICO").ToArray();
            var lines = new List<string>
            {
                "CATARINA NATIVO · DIAGNÓSTICO GRADE/MAPA · 24 HORAS",
                $"Gerado em {DateTime.Now:dd/MM/yyyy HH:mm}",
                $"GRADE: {(Directory.Exists(_txtGradeFolder) ? "CONECTADA" : "AUSENTE")}",
                $"MAPA: {(Directory.Exists(_txtMapFolder) ? "CONECTADO" : "AUSENTE")}",
                $"CADASTRO: {(File.Exists(_catalogFile) ? "VINCULADO" : "AUSENTE")}",
                $"PENDÊNCIAS: {issues.Length}",
                ""
            };
            lines.AddRange(issues.Select(row =>
                $"{row.ScheduledAt:dd/MM HH:mm} | {row.Origin} | {row.Code} | " +
                $"{row.Status} | {row.Description}"));
            if (issues.Length == 0) lines.Add("Nenhuma pendência identificada na última leitura.");
            Clipboard.SetText(string.Join(Environment.NewLine, lines));
            SetStatus($"Diagnóstico copiado: {issues.Length} pendência(s). Nenhum arquivo ou áudio alterado.");
        }
        catch (Exception ex)
        {
            SetStatus("Não foi possível copiar para a área de transferência: " + ex.Message, true);
        }
    }

    private void ApplyMainTimelineSearch()
    {
        // TextChanged can fire while InitializeComponent is still building the controls.
        if (MainTimelineSearchText is null || MainAudioTimelineGrid is null ||
            MainBlocksGrid is null || MainTimelineFilterStatus is null) return;
        var search = MainTimelineSearchText.Text.Trim();
        var onlyIssues = OnlyTimelineIssuesCheckbox?.IsChecked == true;
        var onlyEdited = OnlyEditedBlocksCheckbox?.IsChecked == true;
        var editedKeys = onlyEdited ? _timelineDraft.Snapshot().Select(x => x.Key)
            .ToHashSet(StringComparer.OrdinalIgnoreCase) : null;
        var issueKeys = onlyIssues ? _mainAllRows.Where(row =>
            row.Status is "PENDENTE" or "SEM CADASTRO" or "DINÂMICO")
            .Select(row => ManualBatchPreparationPlanner.Key(row.Block))
            .ToHashSet(StringComparer.OrdinalIgnoreCase) : null;
        var audio = _mainAllRows.Where(row =>
            (!onlyIssues || row.Status is "PENDENTE" or "SEM CADASTRO" or "DINÂMICO") &&
            (!onlyEdited || editedKeys!.Contains(ManualBatchPreparationPlanner.Key(row.Block))) &&
            (search.Length == 0 ||
                row.Code.Contains(search, StringComparison.OrdinalIgnoreCase) ||
                row.Description.Contains(search, StringComparison.OrdinalIgnoreCase) ||
                row.Origin.Contains(search, StringComparison.OrdinalIgnoreCase) ||
                row.Time.Contains(search, StringComparison.OrdinalIgnoreCase) ||
                row.Block.Program.Contains(search, StringComparison.OrdinalIgnoreCase))).ToArray();
        var blocks = _mainAllBlocks.Where(block =>
            (!onlyIssues || issueKeys!.Contains(ManualBatchPreparationPlanner.Key(block))) &&
            (!onlyEdited || editedKeys!.Contains(ManualBatchPreparationPlanner.Key(block))) &&
            (search.Length == 0 ||
                block.Source.Contains(search, StringComparison.OrdinalIgnoreCase) ||
                block.Start.Contains(search, StringComparison.OrdinalIgnoreCase) ||
                block.Codes.Contains(search, StringComparison.OrdinalIgnoreCase) ||
                block.Program.Contains(search, StringComparison.OrdinalIgnoreCase) ||
                block.SourceFile.Contains(search, StringComparison.OrdinalIgnoreCase))).ToArray();
        MainAudioTimelineGrid.ItemsSource = audio;
        MainBlocksGrid.ItemsSource = blocks;
        RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
        MainTimelineFilterStatus.Text = search.Length == 0 && !onlyIssues && !onlyEdited ? "" :
            $"{audio.Length} áudio(s) · {blocks.Length} bloco(s)";
    }

    private async void PrepareNextBlocksButton_Click(object sender, RoutedEventArgs e) =>
        await ReviewNextBlocksAsync(true);

    private async void ReviewNextBlocksButton_Click(object sender, RoutedEventArgs e) =>
        await ReviewNextBlocksAsync(false);

    private async Task ReviewNextBlocksAsync(bool insertIntoQueue)
    {
        if (insertIntoQueue && (_engine.IsPlaying || _engine.IsPaused ||
            AutoTxtCheckbox.IsChecked == true || HardScheduleCheckbox.IsChecked == true))
        {
            SetStatus("Para o lote manual, pare o AR e desative o alimentador TXT e os horários rígidos.", true);
            return;
        }
        if (!File.Exists(_catalogFile) ||
            (!Directory.Exists(_txtGradeFolder) && !Directory.Exists(_txtMapFolder)))
        {
            SetStatus("Vincule o cadastro.json e ao menos uma pasta GRADE/MAPA para preparar o lote.", true);
            return;
        }
        try
        {
            SetStatus("Conferindo os próximos blocos, arquivos e capacidade da fila...");
            var now = DateTime.Now;
            var gradeFolder = _txtGradeFolder;
            var mapFolder = _txtMapFolder;
            var catalogFile = _catalogFile;
            var musicLibrary = _libraryFolder;
            var hourBank = _hourBankFolder;
            var preparedKeys = _preparedKeys.ToArray();
            var currentQueue = _engine.QueueSnapshot();
            var plan = await Task.Run(() =>
            {
                var from = now.AddMinutes(-5);
                var sourceRead = ReadOnlyTxtPlanReader.ReadStationSources(gradeFolder, mapFolder, from);
                var catalog = _catalogCache.Get(catalogFile, mapFolder, musicLibrary);
                var batch = ManualBatchPreparationPlanner.Create(sourceRead.Blocks, now,
                    preparedKeys, currentQueue, block =>
                    {
                        var staticError = catalog.StaticCodesError(block, hourBank);
                        return string.IsNullOrWhiteSpace(staticError)
                            ? catalog.PrepareTestBlock(block, clockFolder: hourBank)
                            : new BlockPreparation([], staticError);
                    });
                return batch with { Skipped = sourceRead.Errors.Select(e => "TXT: " + e)
                    .Concat(batch.Skipped).ToArray() };
            });
            if (insertIntoQueue && (_engine.IsPlaying || _engine.IsPaused ||
                AutoTxtCheckbox.IsChecked == true || HardScheduleCheckbox.IsChecked == true))
            {
                SetStatus("O estado do AR ou do alimentador mudou. Lote cancelado sem alterações.", true);
                return;
            }
            var warnings = string.Join("\n", plan.Skipped.Take(4));
            if (plan.Ready.Count == 0)
            {
                MessageBox.Show(this, "Nenhum bloco completo disponível na próxima sequência.\n\n" +
                    (warnings.Length > 0 ? warnings : "Não há novos blocos nas próximas 4 horas."),
                    "Catarina Nativo · fila preservada",
                    MessageBoxButton.OK, MessageBoxImage.Information);
                return;
            }
            var selected = string.Join("\n", plan.Ready.Select(item =>
                $"{item.Block.Source} {item.Block.ScheduledAt:dd/MM HH:mm} · {item.Items.Count} áudio(s)"));
            if (!insertIntoQueue)
            {
                MessageBox.Show(this,
                    $"CONFERÊNCIA · PRÓXIMOS BLOCOS\n\n{selected}\n\n" +
                    $"Total: {plan.Ready.Count} bloco(s), {plan.AudioCount} áudio(s).\n" +
                    "Esta simulação não altera o AR, a fila ou os TXT." +
                    (warnings.Length > 0 ? "\n\nItens ignorados:\n" + warnings : ""),
                    "Catarina Nativo · sequência conferida",
                    MessageBoxButton.OK, MessageBoxImage.Information);
                SetStatus($"Conferência: {plan.Ready.Count} bloco(s) aptos. Nenhuma alteração realizada.");
                return;
            }
            var message = $"Preparar {plan.Ready.Count} bloco(s), {plan.AudioCount} áudio(s), " +
                $"na fila de TESTES?\n\n{selected}\n\n" +
                "Horários rígidos e blocos incompletos ficam de fora. " +
                "TTS novo não é gerado por esta função. O AR não será iniciado. " +
                "GRADE, MAPA e cadastro não serão modificados." +
                (warnings.Length > 0 ? "\n\nItens ignorados:\n" + warnings : "");
            if (MessageBox.Show(this, message, "Confirmar próximo lote",
                    MessageBoxButton.YesNo, MessageBoxImage.Question, MessageBoxResult.No)
                != MessageBoxResult.Yes) return;
            if (_engine.IsPlaying || _engine.IsPaused) return;
            var inserted = 0;
            var count = 0;
            foreach (var item in plan.Ready)
            {
                if (item.Block.ScheduledAt < DateTime.Now) continue;
                if (_preparedKeys.Contains(item.Key)) continue;
                if (!_engine.TryAppendTestBlock(item.Items, item.Key)) continue;
                _preparedKeys.Add(item.Key);
                inserted++;
                count += item.Items.Count;
            }
            if (inserted == 0)
            {
                SetStatus("Os blocos já estavam preparados ou a fila mudou. Nada foi duplicado.", true);
                return;
            }
            SaveSession(silent: true);
            SetStatus($"Lote manual: {inserted} bloco(s), {count} áudio(s) adicionados. PLAY não iniciado.");
            StudioProgramTabs.SelectedIndex = 1;
            _ = RefreshMainTimelineAsync();
        }
        catch (Exception ex)
        {
            SetStatus("Lote não preparado: " + ex.Message, true);
            StudioEventLog.Write("FALHA_LOTE_MANUAL", ex.Message);
        }
    }

    private void MainHoursGrid_MouseDoubleClick(object sender, MouseButtonEventArgs e)
    {
        var row = ItemsControl.ContainerFromElement(MainHoursGrid,
            e.OriginalSource as DependencyObject) as DataGridRow;
        if (row?.Item is not HourTimelineSlot slot) return;
        var first = _mainAllRows.FirstOrDefault(item =>
            item.ScheduledAt >= slot.Start && item.ScheduledAt < slot.End);
        if (first is null)
        {
            SetStatus($"{slot.Label}: não há áudios programados nesta faixa.");
            return;
        }
        MainTimelineSearchText.Clear();
        OnlyTimelineIssuesCheckbox.IsChecked = false;
        OnlyEditedBlocksCheckbox.IsChecked = false;
        ApplyMainTimelineSearch();
        MainTimelineTabs.SelectedIndex = 2;
        MainAudioTimelineGrid.SelectedItem = first;
        MainAudioTimelineGrid.ScrollIntoView(first);
    }

    private void EditMainBlockDraftButton_Click(object sender, RoutedEventArgs e)
    {
        var block = MainTimelineTabs.SelectedIndex switch
        {
            0 => SelectedOperationalRow()?.PlannedItem?.Block,
            1 => (MainHoursGrid.SelectedItem as HourTimelineSlot)?.Items.FirstOrDefault()?.Block,
            2 => (MainAudioTimelineGrid.SelectedItem as PlannedAudioRow)?.Block,
            3 => MainBlocksGrid.SelectedItem as PlannedTxtBlock,
            4 => _draftBlock,
            _ => null
        };
        if (block is null)
        {
            SetStatus("Selecione um áudio ou bloco antes de abrir o rascunho.", true);
            return;
        }
        _draftBlock = block;
        RefreshDraftView();
        MainTimelineTabs.SelectedIndex = 4;
        SetStatus($"Rascunho aberto: {block.Source} {block.ScheduledAt:dd/MM HH:mm}. TXT e AR preservados.");
    }

    private void RefreshDraftView(int selectedIndex = -1)
    {
        if (DraftCodesGrid is null || DraftBlockStatus is null || _draftBlock is null) return;
        var items = _timelineDraft.Items(_draftBlock);
        DraftCodesGrid.ItemsSource = items;
        if (selectedIndex >= 0 && items.Count > 0)
        {
            var at = Math.Clamp(selectedIndex, 0, items.Count - 1);
            DraftCodesGrid.SelectedItem = items[at];
            DraftCodesGrid.ScrollIntoView(items[at]);
        }
        var current = _mainAllBlocks.FirstOrDefault(block =>
            ManualBatchPreparationPlanner.Key(block) == ManualBatchPreparationPlanner.Key(_draftBlock));
        var stale = current is not null && _timelineDraft.IsStale(current);
        DraftBlockStatus.Text = $"{_draftBlock.Source} · {_draftBlock.ScheduledAt:dd/MM HH:mm} · " +
            $"{items.Count} código(s) · {_timelineDraft.EditedBlockCount} bloco(s) alterado(s) neste rascunho. " +
            (stale ? "⚠ O TXT original mudou: descarte este bloco para atualizar." :
                "Salvo automaticamente em CatarinaNative; não modifica a execução nem o TXT.");
    }

    private bool SaveDrafts(bool silent = true)
    {
        try
        {
            TimelineDraftStore.Save(_timelineDraft.Snapshot());
            UpdateDraftMarkers();
            if (InlineDraftExpander?.IsExpanded == true && _inlineDraftBlock is not null)
                RefreshInlineDraftView();
            if (OnlyEditedBlocksCheckbox?.IsChecked == true) ApplyMainTimelineSearch();
            if (!silent) SetStatus($"{_timelineDraft.EditedBlockCount} rascunho(s) salvo(s) " +
                "separadamente dos TXT e do AR.");
            return true;
        }
        catch (Exception ex)
        {
            SetStatus("Falha ao salvar os rascunhos: " + ex.Message, true);
            return false;
        }
    }

    private void DraftSaveButton_Click(object sender, RoutedEventArgs e) => SaveDrafts(false);

    private void UpdateDraftMarkers()
    {
        var edited = _timelineDraft.Snapshot().Select(item => item.Key)
            .ToHashSet(StringComparer.OrdinalIgnoreCase);
        foreach (var row in _mainAllRows)
            row.DraftState = row.Block.OperatorConflict ? "⚠ CONFLITO" :
                edited.Contains(ManualBatchPreparationPlanner.Key(row.Block))
                    ? "✎ RASCUNHO" : row.Block.IsOperatorEdited ? "✓ APLICADO" : "";
    }

    private void DraftReportCopyButton_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            var drafts = _timelineDraft.Snapshot();
            if (drafts.Count == 0) { SetStatus("Não há blocos alterados para conferir."); return; }
            Clipboard.SetText(TimelineDraftReview.Build(drafts, _mainAllBlocks, DateTime.Now));
            SetStatus($"Relatório de {drafts.Count} bloco(s) copiado. AR e TXT originais intactos.");
        }
        catch (Exception ex) { SetStatus("Não foi possível copiar o relatório: " + ex.Message, true); }
    }

    private void DraftReportExportButton_Click(object sender, RoutedEventArgs e)
    {
        var drafts = _timelineDraft.Snapshot();
        if (drafts.Count == 0) { SetStatus("Não há rascunhos alterados para exportar."); return; }
        var dialog = new SaveFileDialog
        {
            Title = "Exportar relatório para revisão — não é arquivo de programação",
            Filter = "Relatório TXT|*.txt",
            FileName = $"CATARINA_REVISAO_RASCUNHOS_{DateTime.Now:yyyyMMdd_HHmm}.txt",
            InitialDirectory = Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),
            OverwritePrompt = true,
            AddExtension = true
        };
        if (dialog.ShowDialog(this) != true) return;
        if (!TimelineDraftReview.IsSafeReviewPath(dialog.FileName, _txtGradeFolder, _txtMapFolder))
        {
            SetStatus("Exportação bloqueada: escolha uma pasta fora da GRADE/MAPA oficial.", true);
            return;
        }
        try
        {
            File.WriteAllText(dialog.FileName,
                TimelineDraftReview.Build(drafts, _mainAllBlocks, DateTime.Now));
            SetStatus($"Relatório de {drafts.Count} bloco(s) exportado para conferência. TXT oficiais não alterados.");
        }
        catch (Exception ex) { SetStatus("Não foi possível exportar o relatório: " + ex.Message, true); }
    }

    private bool TryEditDraft(out PlannedTxtBlock block, out int index)
    {
        index = (DraftCodesGrid.SelectedItem as TimelineDraftToken)?.Position - 1 ?? -1;
        if (!TryOpenDraft(out block)) return false;
        if (index < 0)
        {
            SetStatus("Selecione um código na lista do rascunho.", true);
            return false;
        }
        return true;
    }

    private bool TryOpenDraft(out PlannedTxtBlock block)
    {
        block = _draftBlock!;
        if (_draftBlock is null)
        {
            SetStatus("Abra um bloco no rascunho antes de inserir códigos.", true);
            return false;
        }
        var currentBlockKey = ManualBatchPreparationPlanner.Key(block);
        var latest = _mainAllBlocks.FirstOrDefault(x =>
            ManualBatchPreparationPlanner.Key(x) == currentBlockKey);
        if (latest is not null && _timelineDraft.IsStale(latest))
        {
            SetStatus("O TXT mudou enquanto você editava. Descarte este bloco e abra novamente.", true);
            return false;
        }
        return true;
    }

    private void DraftInsertButton_Click(object sender, RoutedEventArgs e)
    {
        if (!TryOpenDraft(out var block)) return;
        try
        {
            var after = (DraftCodesGrid.SelectedItem as TimelineDraftToken)?.Position - 1 ?? -1;
            var insertedAt = _timelineDraft.InsertCodes(block, after, DraftNewCodesText.Text);
            DraftNewCodesText.Clear();
            RefreshDraftView(insertedAt);
            SaveDrafts();
        }
        catch (Exception ex) { SetStatus("Código não inserido: " + ex.Message, true); }
    }

    private void DraftDuplicateButton_Click(object sender, RoutedEventArgs e)
    {
        if (!TryEditDraft(out var block, out var index)) return;
        try
        {
            var selected = _timelineDraft.Items(block)[index];
            var insertedAt = _timelineDraft.InsertCodes(block, index, selected.Code);
            RefreshDraftView(insertedAt);
            SaveDrafts();
        }
        catch (Exception ex) { SetStatus("Código não duplicado: " + ex.Message, true); }
    }

    private void DraftMoveUpButton_Click(object sender, RoutedEventArgs e)
    {
        if (!TryEditDraft(out var block, out var i)) return;
        if (_timelineDraft.Move(block, i, i - 1)) { RefreshDraftView(i - 1); SaveDrafts(); }
    }

    private void DraftMoveDownButton_Click(object sender, RoutedEventArgs e)
    {
        if (!TryEditDraft(out var block, out var i)) return;
        if (_timelineDraft.Move(block, i, i + 1)) { RefreshDraftView(i + 1); SaveDrafts(); }
    }

    private void DraftRemoveButton_Click(object sender, RoutedEventArgs e)
    {
        if (!TryEditDraft(out var block, out var i)) return;
        if (_timelineDraft.Remove(block, i)) { RefreshDraftView(i); SaveDrafts(); }
    }

    private void DraftUndoButton_Click(object sender, RoutedEventArgs e)
    {
        if (_draftBlock is null || !_timelineDraft.Undo(_draftBlock))
        {
            SetStatus("Não há alterações para desfazer neste bloco.");
            return;
        }
        RefreshDraftView();
        SaveDrafts();
    }

    private void DraftResetButton_Click(object sender, RoutedEventArgs e)
    {
        if (_draftBlock is null) return;
        if (_timelineDraft.IsChanged(_draftBlock) && MessageBox.Show(this,
                "Descartar todas as alterações deste bloco no rascunho? A fila e o TXT não serão afetados.",
                "Descartar rascunho", MessageBoxButton.YesNo, MessageBoxImage.Question,
                MessageBoxResult.No) != MessageBoxResult.Yes) return;
        var latest = _mainAllBlocks.FirstOrDefault(x =>
            ManualBatchPreparationPlanner.Key(x) == ManualBatchPreparationPlanner.Key(_draftBlock));
        _timelineDraft.Reset(_draftBlock);
        _draftBlock = latest ?? _draftBlock;
        RefreshDraftView();
        SaveDrafts();
    }

    private void DraftCopyButton_Click(object sender, RoutedEventArgs e)
    {
        if (_draftBlock is null) return;
        try
        {
            var latest = _mainAllBlocks.FirstOrDefault(x =>
                ManualBatchPreparationPlanner.Key(x) == ManualBatchPreparationPlanner.Key(_draftBlock));
            var line = _timelineDraft.CopyBlockLine(latest ?? _draftBlock);
            Clipboard.SetText($"# RASCUNHO PARA REVISÃO · {_draftBlock.Source} " +
                $"{_draftBlock.ScheduledAt:dd/MM/yyyy}\n{line}");
            SetStatus("Bloco revisado copiado para a área de transferência. Nenhum TXT foi gravado.");
        }
        catch (Exception ex) { SetStatus("Rascunho não copiado: " + ex.Message, true); }
    }

    private void DraftCodesGrid_PreviewMouseLeftButtonDown(object sender, MouseButtonEventArgs e)
    {
        _draftDragStart = e.GetPosition(DraftCodesGrid);
        var row = ItemsControl.ContainerFromElement(DraftCodesGrid,
            e.OriginalSource as DependencyObject) as DataGridRow;
        if (row?.Item is TimelineDraftToken token) DraftCodesGrid.SelectedItem = token;
    }

    private void DraftCodesGrid_MouseMove(object sender, MouseEventArgs e)
    {
        if (e.LeftButton != MouseButtonState.Pressed ||
            Math.Abs(e.GetPosition(DraftCodesGrid).Y - _draftDragStart.Y) < SystemParameters.MinimumVerticalDragDistance)
            return;
        if (DraftCodesGrid.SelectedItem is TimelineDraftToken selected)
            DragDrop.DoDragDrop(DraftCodesGrid, new DraftMoveDrag(selected.Position), DragDropEffects.Move);
    }

    private void DraftCodesGrid_DragOver(object sender, DragEventArgs e)
    {
        e.Effects = e.Data.GetDataPresent(typeof(DraftMoveDrag)) ? DragDropEffects.Move : DragDropEffects.None;
        e.Handled = true;
    }

    private void DraftCodesGrid_Drop(object sender, DragEventArgs e)
    {
        if (_draftBlock is null || e.Data.GetData(typeof(DraftMoveDrag)) is not DraftMoveDrag moved)
            return;
        var target = ItemsControl.ContainerFromElement(DraftCodesGrid,
            e.OriginalSource as DependencyObject) as DataGridRow;
        if (target?.Item is not TimelineDraftToken dest) return;
        DraftCodesGrid.SelectedItem = dest;
        if (!TryEditDraft(out var block, out _)) return;
        if (_timelineDraft.Move(block, moved.Position - 1, dest.Position - 1))
        {
            RefreshDraftView(dest.Position - 1);
            SaveDrafts();
        }
    }

    private void DraftCodesGrid_PreviewKeyDown(object sender, KeyEventArgs e)
    {
        if (e.Key == Key.Delete)
            DraftRemoveButton_Click(sender, new RoutedEventArgs());
        else if (e.Key == Key.Z && Keyboard.Modifiers.HasFlag(ModifierKeys.Control))
            DraftUndoButton_Click(sender, new RoutedEventArgs());
        else return;
        e.Handled = true;
    }

    private void PrepareSelectedMainBlockButton_Click(object sender, RoutedEventArgs e)
    {
        var block = MainTimelineTabs.SelectedIndex switch
        {
            0 => SelectedOperationalRow()?.PlannedItem?.Block,
            2 => (MainAudioTimelineGrid.SelectedItem as PlannedAudioRow)?.Block,
            3 => MainBlocksGrid.SelectedItem as PlannedTxtBlock,
            _ => null
        };
        if (block is null)
        {
            SetStatus("Selecione um bloco na grade única, em ÁUDIOS ou em BLOCOS antes de preparar.", true);
            return;
        }
        if (_engine.IsPlaying || _engine.IsPaused)
        {
            SetStatus("A preparação manual de blocos exige o AR completamente parado, não pausado.", true);
            return;
        }
        var answer = MessageBox.Show(this,
            $"Preparar {block.Source} {block.ScheduledAt:dd/MM HH:mm} na fila de TESTES? " +
            "A lista TXT original não será modificada.",
            "Catarina Nativo · confirmar preparação", MessageBoxButton.YesNo,
            MessageBoxImage.Question, MessageBoxResult.No);
        if (answer == MessageBoxResult.Yes) PreparePlannedTestBlock(block);
    }

    // Read-only projection: never inserts into the AR queue or touches playback.
    // Work is off the dispatcher; a newer request discards older snapshots.
    private async Task RefreshMainTimelineAsync()
    {
        var revision = System.Threading.Interlocked.Increment(ref _mainTimelineRevision);
        var gradeFolder = _txtGradeFolder;
        var mapFolder = _txtMapFolder;
        var catalogFile = _catalogFile;
        var libraryFolder = _libraryFolder;
        if (!Directory.Exists(gradeFolder) && !Directory.Exists(mapFolder))
        {
            _mainAllBlocks = [];
            _mainAllRows = [];
            UpdateTimelineExecutionState();
            ApplyMainTimelineSearch();
            MainHoursGrid.ItemsSource = HourTimelineProjection.Create(DateTime.Now, [], []);
            _mainTimelineSignature = "";
            _mainHoursSignature = "";
            MainTimelineStatus.Text = "Selecione GRADE e MAPA para carregar a sequência contínua de programação.";
            return;
        }
        try
        {
            MainTimelineStatus.Text = "Consolidando GRADE, MAPA e cadastro em segundo plano...";
            var queuedKeys = _engine.QueueSnapshot().Select(item => item.BlockKey)
                .Where(key => !string.IsNullOrWhiteSpace(key)).Distinct(StringComparer.OrdinalIgnoreCase).ToArray();
            var preparedKeys = _preparedKeys.ToArray();
            var result = await Task.Run(() =>
            {
                var now = DateTime.Now;
                var from = HourTimelineProjection.WindowStart(now);
                var plan = ReadOnlyTxtPlanReader.ReadStationSources(gradeFolder, mapFolder, from);
                var catalog = File.Exists(catalogFile)
                    ? _catalogCache.Get(catalogFile, mapFolder, libraryFolder) : null;
                var resolved = plan.Blocks.Select(original =>
                {
                    var block = _operatorJournal.Apply(original, gradeFolder, mapFolder);
                    if (catalog is null) return block;
                    var info = catalog.Resolve(block.Codes);
                    return block with { Resolution = info.Summary, ResolutionDetails = info.Details };
                }).OrderBy(x => x.ScheduledAt)
                  .ThenBy(x => x.Source == "MAPA" ? 0 : 1).ToArray();
                Func<string, CodePreview>? resolver = catalog is null ? null : catalog.Resolve;
                Func<PlannedTxtBlock, BlockPreparation>? prepare = catalog is null ? null :
                    block => catalog.PrepareTestBlock(block, allowHardStart: true);
                var rows = PlannedAudioProjection.Create(resolved, resolver, prepare);
                var hours = HourTimelineProjection.Create(from, resolved, rows,
                    queuedKeys, preparedKeys);
                return (Blocks: resolved, Rows: rows, Hours: hours,
                    CatalogCount: catalog?.RegisteredCodes ?? 0,
                    UpdatedAt: now, From: from, Errors: plan.Errors);
            });
            if (revision != _mainTimelineRevision || Dispatcher.HasShutdownStarted) return;
            var signature = result.From.ToString("O") + "\n" +
                string.Join("\n", result.Errors) + "\n" +
                string.Join("\n", result.Blocks.Select(block =>
                    $"{block.ScheduledAt:O}|{block.Source}|{block.Codes}|{block.Program}|" +
                    $"{block.Resolution}|{block.ResolutionDetails}|{block.HardStart}|" +
                    $"{block.IsOperatorEdited}|{block.OperatorConflict}")) + "\n" +
                string.Join("\n", result.Rows.Select(row =>
                    $"{row.ScheduledAt:O}|{row.Origin}|{row.Code}|{row.Description}|{row.Status}"));
            // AR queue occupancy changes frequently; it must not force a
            // complete rebind of the editable 24-hour audio/block lists.
            var hoursSignature = string.Join("\n", result.Hours.Select(hour =>
                $"{hour.Start:O}|{hour.QueuedBlocks}|{hour.PreparedBlocks}|{hour.Status}"));
            if (_mainTimelineSignature != signature)
            {
                var audioScroll = FindTimelineScrollViewer(MainAudioTimelineGrid);
                var blockScroll = FindTimelineScrollViewer(MainBlocksGrid);
                var hoursScroll = FindTimelineScrollViewer(MainHoursGrid);
                var audioOffset = audioScroll?.VerticalOffset ?? 0;
                var blockOffset = blockScroll?.VerticalOffset ?? 0;
                var hoursOffset = hoursScroll?.VerticalOffset ?? 0;
                var selectedHour = (MainHoursGrid.SelectedItem as HourTimelineSlot)?.Start;
                var audioKey = (MainAudioTimelineGrid.SelectedItem as PlannedAudioRow) is { } selectedAudio
                    ? $"{selectedAudio.ScheduledAt:O}|{selectedAudio.Origin}|{selectedAudio.Position}" : null;
                var blockKey = (MainBlocksGrid.SelectedItem as PlannedTxtBlock) is { } selectedBlock
                    ? $"{selectedBlock.ScheduledAt:O}|{selectedBlock.Source}" : null;
                _mainAllBlocks = result.Blocks;
                _mainAllRows = result.Rows;
                UpdateDraftMarkers();
                UpdateCodeOccurrenceHighlight();
                RefreshDraftView();
                _airedTimelineRows.IntersectWith(result.Rows.Select(TimelineExecutionProjection.RowKey));
                if (_currentTimelineRowKey is not null &&
                    !result.Rows.Any(row => TimelineExecutionProjection.RowKey(row) == _currentTimelineRowKey))
                    _currentTimelineRowKey = null;
                UpdateTimelineExecutionState();
                MainHoursGrid.ItemsSource = result.Hours;
                ApplyMainTimelineSearch();
                if (selectedHour is not null)
                    MainHoursGrid.SelectedItem = result.Hours.FirstOrDefault(hour => hour.Start == selectedHour);
                if (audioKey is not null)
                    MainAudioTimelineGrid.SelectedItem = result.Rows.FirstOrDefault(row =>
                        $"{row.ScheduledAt:O}|{row.Origin}|{row.Position}" == audioKey);
                if (blockKey is not null)
                    MainBlocksGrid.SelectedItem = result.Blocks.FirstOrDefault(block =>
                        $"{block.ScheduledAt:O}|{block.Source}" == blockKey);
                Dispatcher.BeginInvoke(new Action(() =>
                {
                    FindTimelineScrollViewer(MainAudioTimelineGrid)?.ScrollToVerticalOffset(audioOffset);
                    FindTimelineScrollViewer(MainBlocksGrid)?.ScrollToVerticalOffset(blockOffset);
                    FindTimelineScrollViewer(MainHoursGrid)?.ScrollToVerticalOffset(hoursOffset);
                }), DispatcherPriority.Loaded);
                _mainTimelineSignature = signature;
                _mainHoursSignature = hoursSignature;
            }
            else if (_mainHoursSignature != hoursSignature)
            {
                var hoursOffset = FindTimelineScrollViewer(MainHoursGrid)?.VerticalOffset ?? 0;
                var selectedHour = (MainHoursGrid.SelectedItem as HourTimelineSlot)?.Start;
                MainHoursGrid.ItemsSource = result.Hours;
                if (selectedHour is not null)
                    MainHoursGrid.SelectedItem = result.Hours.FirstOrDefault(hour => hour.Start == selectedHour);
                Dispatcher.BeginInvoke(new Action(() =>
                    FindTimelineScrollViewer(MainHoursGrid)?.ScrollToVerticalOffset(hoursOffset)),
                    DispatcherPriority.Loaded);
                _mainHoursSignature = hoursSignature;
            }
            UpdateTimelineExecutionState();
            var pending = result.Rows.Count(row => row.Status is "PENDENTE" or "DINÂMICO" or "SEM CADASTRO");
            // A connected folder without a matching day plan is not an OK
            // source. Warn visibly rather than suggesting that music is ready
            // when only MAPA files were found for the 24-hour window.
            var gradeCount = result.Blocks.Count(block => block.Source == "GRADE");
            var mapCount = result.Blocks.Length - gradeCount;
            var gradeFailed = result.Errors.Any(e => e.StartsWith("GRADE:", StringComparison.Ordinal));
            var mapFailed = result.Errors.Any(e => e.StartsWith("MAPA:", StringComparison.Ordinal));
            var gradeState = !Directory.Exists(gradeFolder) ? "AUSENTE" :
                gradeFailed ? "ERRO NO TXT" :
                gradeCount == 0 ? "SEM BLOCOS" : $"{gradeCount} BLOCOS";
            var mapState = !Directory.Exists(mapFolder) ? "AUSENTE" :
                mapFailed ? "ERRO NO TXT" :
                mapCount == 0 ? "SEM BLOCOS" : $"{mapCount} BLOCOS";
            var incomplete = (Directory.Exists(gradeFolder) && gradeCount == 0 && !gradeFailed) ||
                (Directory.Exists(mapFolder) && mapCount == 0 && !mapFailed);
            var sources = $"GRADE {gradeState} · " +
                $"MAPA {mapState} · " +
                $"CADASTRO {(File.Exists(catalogFile) ? "OK" : "AUSENTE")}";
            var sourceFailure = result.Errors.Count == 0 ? "" :
                "⚠ FALHA DE LEITURA: " + string.Join(" · ", result.Errors.Take(2)) + " · ";
            MainTimelineStatus.Text = sourceFailure +
                (incomplete ? "⚠ PASTA CONECTADA SEM PROGRAMAÇÃO DO DIA · " : "") +
                $"24 horas · {result.Blocks.Length} blocos · {result.Rows.Count} áudios/referências · " +
                $"{pending} pendente(s) · {result.CatalogCount} códigos no cadastro · {sources} · atualização {result.UpdatedAt:HH:mm}. " +
                "A grade contínua acompanha a execução do AR; os próximos áudios são preparados em segundo plano.";
        }
        catch (Exception ex)
        {
            if (revision != _mainTimelineRevision || Dispatcher.HasShutdownStarted) return;
            MainTimelineStatus.Text = "Falha na leitura GRADE/MAPA: " + ex.Message +
                ". Confira os TXT; a fila do AR não foi modificada.";
            StudioEventLog.Write("FALHA_VISUALIZACAO_24H", ex.Message);
        }
    }

    private static System.Windows.Controls.ScrollViewer? FindTimelineScrollViewer(DependencyObject root)
    {
        if (root is System.Windows.Controls.ScrollViewer viewer) return viewer;
        for (var i = 0; i < System.Windows.Media.VisualTreeHelper.GetChildrenCount(root); i++)
        {
            var child = FindTimelineScrollViewer(System.Windows.Media.VisualTreeHelper.GetChild(root, i));
            if (child is not null) return child;
        }
        return null;
    }

    private async void PreviewTxtButton_Click(object sender, RoutedEventArgs e)
    {
        if (!Directory.Exists(_txtGradeFolder) && !Directory.Exists(_txtMapFolder))
        {
            SetStatus("Escolha uma pasta GRADE TXT ou MAPA TXT na barra lateral.", true);
            return;
        }
        try
        {
            SetStatus("Lendo os próximos blocos TXT em segundo plano…");
            var gradeFolder = _txtGradeFolder;
            var mapFolder = _txtMapFolder;
            var catalogFile = _catalogFile;
            var musicLibrary = _libraryFolder;
            var now = DateTime.Now;
            var preview = await Task.Run(() =>
            {
                var rows = ReadOnlyTxtPlanReader.ReadStationSources(gradeFolder, mapFolder, now);

                LegacyCatalogReader? catalog = File.Exists(catalogFile)
                    ? _catalogCache.Get(catalogFile, mapFolder, musicLibrary) : null;
                var resolved = rows.Blocks.Select(block =>
                {
                    if (catalog is null) return block;
                    var result = catalog.Resolve(block.Codes);
                    return block with
                    {
                        Resolution = result.Summary,
                        ResolutionDetails = result.Details
                    };
                }).OrderBy(x => x.ScheduledAt)
                  .ThenBy(x => x.Source == "MAPA" ? 0 : 1).ToArray();
                return (Blocks: resolved, CatalogCount: catalog?.RegisteredCodes ?? 0,
                    Catalog: catalog, Errors: rows.Errors);
            });
            var paths = $"GRADE: {gradeFolder}\nMAPA: {mapFolder}\nCadastro: {catalogFile}";
            new TxtPreviewWindow(paths, preview.Blocks, PreparePlannedTestBlock, preview.Catalog)
                { Owner = this }.Show();
            SetStatus($"Prévia: {preview.Blocks.Length} blocos e {preview.CatalogCount} códigos cadastrados. AR intacto." +
                (preview.Errors.Count > 0 ? " Falha de leitura: " + string.Join(" · ", preview.Errors) : ""),
                preview.Errors.Count > 0);
        }
        catch (Exception ex) { SetStatus("Não foi possível ler GRADE TXT: " + ex.Message, true); }
    }

    private void DiagnosticsButton_Click(object sender, RoutedEventArgs e)
    {
        new ScheduleDiagnosticsWindow(_txtGradeFolder, _txtMapFolder,
            _catalogFile, _hourBankFolder, _libraryFolder) { Owner = this }.Show();
        StudioEventLog.Write("DIAGNOSTICO_24H_ABERTO");
    }

    private async void PreparePlannedTestBlock(PlannedTxtBlock block)
    {
        if (_engine.IsPlaying || _engine.IsPaused)
        {
            MessageBox.Show(this, "Pare completamente o AR antes de preparar um bloco nesta versão de testes.",
                "Catarina Nativo", MessageBoxButton.OK, MessageBoxImage.Warning);
            return;
        }
        try
        {
            if (block.HardStart)
                throw new InvalidOperationException("Bloco com horário rígido: use apenas o agendador de teste.");
            if (block.ScheduledAt < DateTime.Now)
                throw new InvalidOperationException("O horario deste bloco TXT ja passou. Selecione um bloco futuro.");
            var key = ManualBatchPreparationPlanner.Key(block);
            if (_preparedKeys.Contains(key) ||
                _engine.QueueSnapshot().Any(item => item.BlockKey == key))
            {
                SetStatus($"Bloco {block.Source} {block.Start} já preparado: nenhuma duplicação.", true);
                return;
            }
            if (!File.Exists(_catalogFile))
                throw new FileNotFoundException("Vincule primeiro o cadastro.json da automação.");
            var catalog = _catalogCache.Get(_catalogFile, _txtMapFolder, _libraryFolder);
            var nonTts = PlanDraftEditor.Tokens(block)
                .Where(code => !code.StartsWith("@TTS_", StringComparison.OrdinalIgnoreCase)).ToArray();
            if (nonTts.Length > 0)
            {
                var preflight = catalog.PrepareTestBlock(block with
                {
                    Codes = string.Join(" ", nonTts)
                }, clockFolder: _hourBankFolder);
                if (!preflight.IsReady && !MissingAudioBlockPolicy.HasOnlyMissingAudio(preflight))
                    throw new InvalidOperationException(preflight.Error);
            }
            var generated = await TtsCommandStore.PrepareCodesAsync(block.Codes,
                AutomaticTtsCheckbox.IsChecked == true, block);
            if (block.ScheduledAt < DateTime.Now)
            {
                SetStatus($"Bloco {block.Source} {block.Start}: horario passou durante a preparacao; descartado.", true);
                return;
            }
            if (_engine.IsPlaying || _engine.IsPaused)
            {
                SetStatus("AR ativado durante o preparo. Bloco não inserido.", true);
                return;
            }
            var prepared = MissingAudioBlockPolicy.Recover(catalog.PrepareTestBlock(block,
                clockFolder: _hourBankFolder, generatedTts: generated));
            if (!prepared.IsReady)
            {
                MessageBox.Show(this, "Bloco não inserido:\n\n" + prepared.Error,
                    "Códigos pendentes", MessageBoxButton.OK, MessageBoxImage.Warning);
                return;
            }
            var removed = prepared.PreviewErrors.Count == 0 ? "" :
                $"\n\nARQUIVOS IGNORADOS ({prepared.PreviewErrors.Count}):\n" +
                string.Join("\n", prepared.PreviewErrors.Values.Take(6)) +
                "\nConfira antes de confirmar. Os demais itens mantêm a ordem do TXT.";
            var answer = MessageBox.Show(this,
                $"Adicionar {prepared.Items.Count} áudio(s) do bloco {block.Source} de {block.Start} à grade de TESTES?\n\n" +
                "Nenhum arquivo TXT ou cadastro será modificado. O bloco não será iniciado automaticamente." +
                removed,
                "Confirmar bloco", MessageBoxButton.YesNo, MessageBoxImage.Question);
            if (answer != MessageBoxResult.Yes) return;
            if (block.ScheduledAt < DateTime.Now)
            {
                SetStatus($"Bloco {block.Source} {block.Start}: horario passou antes da confirmacao; descartado.", true);
                return;
            }
            var validUntil = ChronologicalSchedulePolicy.Expiration(block, _mainAllBlocks);
            var fingerprint = FutureTxtRefreshPolicy.Fingerprint(block);
            foreach (var audio in prepared.Items)
            {
                audio.ValidUntil = validUntil;
                audio.PlanFingerprint = fingerprint;
            }
            if (!_engine.TryAppendTestBlock(prepared.Items, key))
            {
                MessageBox.Show(this, "O bloco já foi incluído ou a grade começou a tocar. Nada foi duplicado.",
                    "Catarina Nativo", MessageBoxButton.OK, MessageBoxImage.Information);
                return;
            }
            _preparedKeys.Add(key);
            if (prepared.PreviewErrors.Count > 0)
                StudioEventLog.Write("TXT_AUDIO_AUSENTE_IGNORADO",
                    $"Preparação manual: {block.Source} {block.Start}, " +
                    $"{prepared.PreviewErrors.Count} arquivo(s) ausente(s).");
            SaveSession();
            SetStatus($"Bloco {block.Source} {block.Start}: {prepared.Items.Count} itens inseridos na fila de testes.");
            StudioProgramTabs.SelectedIndex = 1;
            _ = RefreshMainTimelineAsync();
        }
        catch (Exception ex)
        {
            MessageBox.Show(this, ex.Message, "Não foi possível preparar o bloco",
                MessageBoxButton.OK, MessageBoxImage.Error);
        }
    }

    private void AddFilesButton_Click(object sender, RoutedEventArgs e)
    {
        if (!TryGetStudioInsertionPoint(out var afterId)) return;
        var dialog = new OpenFileDialog
        {
            Title = "Inserir áudio na grade nativa",
            Filter = "Áudio MP3 e WAV|*.mp3;*.wav",
            Multiselect = true,
            CheckFileExists = true
        };
        if (dialog.ShowDialog(this) != true) return;
        foreach (var path in dialog.FileNames)
        {
            var entry = QueueEntry.FromFile(path);
            _engine.Insert(entry, afterId);
            afterId = entry.Id;
        }
        SetStatus($"{dialog.FileNames.Length} arquivo(s) inserido(s) na grade.");
    }

    private void LibraryGrid_MouseDoubleClick(object sender, MouseButtonEventArgs e)
    {
        if (LibraryGrid.SelectedItem is QueueEntry audio) AddLibraryAudio(audio);
    }

    private bool TryGetStudioInsertionPoint(out string? afterId)
    {
        var selected = SelectedOperationalRow();
        afterId = selected?.QueuedItem?.Id;
        if (selected is not null && selected.QueuedItem is null)
        {
            SetStatus("Este item futuro ainda não está na fila carregada. " +
                "Selecione um áudio no AR ou NA FILA para inserir após ele.", true);
            return false;
        }
        return true;
    }

    private void AddLibraryAudio(QueueEntry audio, string? afterId = null)
    {
        // The Studio's card selection is the operator's insertion point.
        // The hidden technical QueueGrid must not override that decision.
        if (afterId is null && !TryGetStudioInsertionPoint(out afterId)) return;
        _engine.Insert(QueueEntry.FromFile(audio.Path), afterId);
        SetStatus("Áudio incluído na grade: " + audio.Title);
    }

    private void LibraryGrid_PreviewMouseLeftButtonDown(object sender, MouseButtonEventArgs e)
    {
        _dragStart = e.GetPosition(LibraryGrid);
    }

    private void LibraryGrid_PreviewMouseMove(object sender, MouseEventArgs e)
    {
        if (e.LeftButton != MouseButtonState.Pressed || LibraryGrid.SelectedItem is not QueueEntry audio)
            return;
        var position = e.GetPosition(LibraryGrid);
        if (Math.Abs(position.X - _dragStart.X) < SystemParameters.MinimumHorizontalDragDistance &&
            Math.Abs(position.Y - _dragStart.Y) < SystemParameters.MinimumVerticalDragDistance)
            return;
        DragDrop.DoDragDrop(LibraryGrid, new DataObject(typeof(QueueEntry), audio), DragDropEffects.Copy);
    }

    private void QueueGrid_DragOver(object sender, DragEventArgs e)
    {
        e.Effects = e.Data.GetDataPresent(typeof(QueueMoveDrag)) ? DragDropEffects.Move :
            e.Data.GetDataPresent(typeof(PauseMarkerDrag)) ? DragDropEffects.Copy :
            e.Data.GetDataPresent(typeof(QueueEntry)) ? DragDropEffects.Copy : DragDropEffects.None;
        e.Handled = true;
    }

    private void QueueGrid_Drop(object sender, DragEventArgs e)
    {
        var row = ItemsControl.ContainerFromElement(QueueGrid, e.OriginalSource as DependencyObject) as DataGridRow;
        if (e.Data.GetData(typeof(QueueMoveDrag)) is QueueMoveDrag moving)
        {
            _engine.MoveToAfter(moving.Id, (row?.Item as QueueEntry)?.Id);
            SetStatus("Posição do áudio alterada na grade. O arquivo em execução não foi interrompido.");
            e.Handled = true;
            return;
        }
        if (e.Data.GetDataPresent(typeof(PauseMarkerDrag)))
        {
            InsertPauseAfter((row?.Item as QueueEntry)?.Id);
            e.Handled = true;
            return;
        }
        if (e.Data.GetData(typeof(QueueEntry)) is not QueueEntry audio) return;
        AddLibraryAudio(audio, (row?.Item as QueueEntry)?.Id);
        e.Handled = true;
    }

    private void QueueGrid_PreviewMouseLeftButtonDown(object sender, MouseButtonEventArgs e)
    {
        _queueDragStart = e.GetPosition(QueueGrid);
        var row = ItemsControl.ContainerFromElement(QueueGrid, e.OriginalSource as DependencyObject) as DataGridRow;
        _queueDragEntryId = (row?.Item as QueueEntry)?.Id;
    }

    private void QueueGrid_PreviewMouseMove(object sender, MouseEventArgs e)
    {
        if (e.LeftButton != MouseButtonState.Pressed ||
            string.IsNullOrEmpty(_queueDragEntryId)) return;
        var current = e.GetPosition(QueueGrid);
        if (Math.Abs(current.X - _queueDragStart.X) < SystemParameters.MinimumHorizontalDragDistance &&
            Math.Abs(current.Y - _queueDragStart.Y) < SystemParameters.MinimumVerticalDragDistance) return;
        DragDrop.DoDragDrop(QueueGrid, new DataObject(typeof(QueueMoveDrag),
            new QueueMoveDrag(_queueDragEntryId)), DragDropEffects.Move);
        _queueDragEntryId = null;
    }

    private void QueueGrid_MouseDoubleClick(object sender, MouseButtonEventArgs e)
    {
        var row = ItemsControl.ContainerFromElement(QueueGrid, e.OriginalSource as DependencyObject) as DataGridRow;
        if (row?.Item is QueueEntry entry && File.Exists(entry.Path))
            Execute(() => _engine.Preview(entry.Path));
    }

    private void QueueGrid_PreviewKeyDown(object sender, KeyEventArgs e)
    {
        if (QueueGrid.SelectedItem is not QueueEntry entry) return;
        if (e.Key == Key.Delete)
        {
            _engine.Remove(entry.Id);
            e.Handled = true;
        }
        else if (Keyboard.Modifiers.HasFlag(ModifierKeys.Control) &&
                 e.Key is Key.Up or Key.Down)
        {
            _engine.Move(entry.Id, e.Key == Key.Up ? -1 : 1);
            e.Handled = true;
        }
    }

    private void Window_PreviewKeyDown(object sender, KeyEventArgs e)
    {
        if (TryHandleQuickPadHotkey(e)) { e.Handled = true; return; }
        if (e.Key == Key.T && Keyboard.Modifiers == ModifierKeys.None &&
            LegacyShell.Visibility == Visibility.Visible &&
            e.OriginalSource is not (TextBox or PasswordBox or ComboBox))
        {
            OperationalGoToAirButton_Click(sender, new RoutedEventArgs());
            e.Handled = true;
            return;
        }
        if (e.Key != Key.P || Keyboard.Modifiers.HasFlag(ModifierKeys.Alt)) return;
        // P alone should not interrupt text entry; Ctrl+P always operates the
        // transport, as requested by the studio keyboard layout.
        if (!Keyboard.Modifiers.HasFlag(ModifierKeys.Control) &&
            (e.OriginalSource is TextBox or PasswordBox or ComboBox)) return;
        if (_engine.IsPlaying && !_engine.IsPaused) Execute(_engine.Pause);
        else PlayButton_Click(sender, new RoutedEventArgs());
        e.Handled = true;
    }

    private void MoveUpButton_Click(object sender, RoutedEventArgs e) => MoveSelected(-1);
    private void MoveDownButton_Click(object sender, RoutedEventArgs e) => MoveSelected(1);
    private void MoveSelected(int direction)
    {
        if (QueueGrid.SelectedItem is QueueEntry entry) _engine.Move(entry.Id, direction);
    }

    private void RemoveButton_Click(object sender, RoutedEventArgs e)
    {
        if (QueueGrid.SelectedItem is QueueEntry entry) _engine.Remove(entry.Id);
    }

    private void ToggleLoopButton_Click(object sender, RoutedEventArgs e)
    {
        if (QueueGrid.SelectedItem is not QueueEntry entry) return;
        _engine.ToggleLoop(entry.Id);
        SetStatus("Repetição do áudio atualizada. O botão Próximo sempre avança a grade.");
    }

    private void ToggleEnabledButton_Click(object sender, RoutedEventArgs e)
    {
        if (QueueGrid.SelectedItem is not QueueEntry entry) return;
        _engine.ToggleEnabled(entry.Id);
        SetStatus(entry.Enabled
            ? "Item desativado: permanece na posição, mas será ignorado quando chegar sua vez."
            : "Item reativado: permanece na mesma posição da fila.");
    }

    private void PlayButton_Click(object sender, RoutedEventArgs e)
    {
        var readyForTxt = File.Exists(_catalogFile) &&
            (Directory.Exists(_txtGradeFolder) || Directory.Exists(_txtMapFolder));
        if (AutomaticStartPolicy.EnableTxtOnPlay(AutoTxtCheckbox.IsChecked == true,
                readyForTxt, _operatorJournal.IsReadOnly, _engine.QueueSnapshot()))
        {
            AutoTxtCheckbox.IsChecked = true;
            AutoTxtStatus.Text = "GRADE/MAPA contínua ativada pelo PLAY.";
            SaveSession(silent: true);
        }
        Execute(_engine.Play);
        // PLAY arms the continuous station schedule even if the background
        // feeder is still loading its first block. Only STOP disarms it.
        _autoContinueArmed = true;
        StudioEventLog.Write("OPERADOR_PLAY");
        if (AutoTxtCheckbox.IsChecked == true)
            _ = ScanTxtAsync();
        UpdateTransport();
    }
    private void PauseButton_Click(object sender, RoutedEventArgs e) => Execute(_engine.Pause);
    private void LegacyPausePlayButton_Click(object sender, RoutedEventArgs e)
    {
        if (_engine.IsPlaying && !_engine.IsPaused) PauseButton_Click(sender, e);
        else PlayButton_Click(sender, e);
    }
    private void NextButton_Click(object sender, RoutedEventArgs e)
    {
        Execute(_engine.Next);
        _autoContinueArmed = true;
        UpdateTransport();
    }
    private void StopButton_Click(object sender, RoutedEventArgs e)
    {
        if ((_engine.IsPlaying || _quickPads.Any(p => p.IsPlaying)) && MessageBox.Show(this,
                "Parar imediatamente a reprodução do AR, botões e pré-escuta?",
                "Confirmar STOP geral", MessageBoxButton.YesNo,
                MessageBoxImage.Warning, MessageBoxResult.No) != MessageBoxResult.Yes)
            return;
        _autoContinueArmed = false;
        Execute(_engine.Stop);
        _quickPadPlayer.StopAll();
        Execute(_engine.StopPreview);
        Execute(_engine.StopAuxiliary);
        StudioEventLog.Write("OPERADOR_STOP");
    }

    private void TryContinueAir()
    {
        var waiting = _engine.QueueSnapshot();
        if (_loading || !_autoContinueArmed ||
            _engine.IsPlaying || _engine.IsPaused ||
            _engine.RequiresManualAudioRecovery ||
            waiting.Count == 0 || string.IsNullOrWhiteSpace(waiting[0].BlockKey)) return;
        // Never call PlayNext every second before the scheduled timestamp:
        // doing so flooded the UI with empty 'NowPlaying' notifications.
        if (ChronologicalSchedulePolicy.Check(waiting[0], DateTime.Now) ==
            ScheduledEntryState.Early) return;
        try
        {
            if (!_engine.TryPlayAutomatically()) return;
            StudioEventLog.Write("RETOMADA_AUTOMATICA", "fila alimentada após ficar vazia");
            SetStatus("Fila de testes retomada automaticamente após receber um bloco TXT.");
        }
        catch (Exception ex) { SetStatus("Retomada bloqueada: " + ex.Message, true); }
    }
    private void PreviewButton_Click(object sender, RoutedEventArgs e)
    {
        if (LibraryGrid.SelectedItem is QueueEntry audio) Execute(() => _engine.Preview(audio.Path));
    }
    private void StopPreviewButton_Click(object sender, RoutedEventArgs e) => Execute(_engine.StopPreview);
    private void AuxiliaryButton_Click(object sender, RoutedEventArgs e)
    {
        if (LibraryGrid.SelectedItem is QueueEntry audio)
            Execute(() => _engine.TriggerAuxiliary(audio.Path));
    }
    private void StopAuxiliaryButton_Click(object sender, RoutedEventArgs e) => Execute(_engine.StopAuxiliary);

    private void Execute(Action action)
    {
        try { action(); UpdateTransport(); }
        catch (Exception ex) { SetStatus(ex.Message, true); }
    }

    private void DeviceCombo_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (_loading || sender is not ComboBox combo ||
            !Enum.TryParse<StudioRoute>(combo.Tag as string, out var route)) return;
        try
        {
            var id = combo.SelectedValue as string;
            _engine.SetOutput(route, string.IsNullOrWhiteSpace(id) ? null : id);
            SetStatus("Saída de áudio configurada para " + route + ".");
        }
        catch (Exception ex)
        {
            SetStatus(ex.Message, true);
            _loading = true;
            combo.SelectedValue = _engine.GetOutput(route) ?? "";
            _loading = false;
        }
    }

    private void VolumeSlider_ValueChanged(object sender, RoutedPropertyChangedEventArgs<double> e)
    {
        if (_loading || sender is not Slider slider ||
            !Enum.TryParse<StudioRoute>(slider.Tag as string, out var route)) return;
        // The master controls store their non-muted levels. A mute only
        // affects the matching channel and never the independent CUE route.
        ApplyNativeMixerVolumes();
    }

    private void CrossfadeSlider_ValueChanged(object sender, RoutedPropertyChangedEventArgs<double> e)
    {
        if (_loading || CrossfadeText is null) return;
        _engine.CrossfadeSeconds = CrossfadeSlider.Value;
        CrossfadeText.Text = $"CROSSFADE · {CrossfadeSlider.Value:0.0} s";
    }

    private void SkipSilenceCheckbox_Click(object sender, RoutedEventArgs e)
    {
        if (_loading) return;
        _engine.SkipSilence = SkipSilenceCheckbox.IsChecked == true;
        SetStatus(_engine.SkipSilence
            ? "Analisando inícios e finais em segundo plano. A análise vale para os próximos áudios."
            : "Análise de silêncio desativada.");
    }

    private void SaveButton_Click(object sender, RoutedEventArgs e) => SaveSession();

    private async void AutoTxtCheckbox_Click(object sender, RoutedEventArgs e)
    {
        if (_loading) return;
        if (_operatorJournal.IsReadOnly && AutoTxtCheckbox.IsChecked == true)
        {
            AutoTxtCheckbox.IsChecked = false;
            SetStatus("Alimentador automático bloqueado: " + _operatorJournal.LoadError, true);
            return;
        }
        AutoTxtStatus.Text = AutoTxtCheckbox.IsChecked == true
            ? "Ativado · verificando blocos…" : "Desligado · fila atual preservada.";
        if (AutoTxtCheckbox.IsChecked == true && _engine.IsPlaying)
            _autoContinueArmed = true;
        SaveSession();
        if (AutoTxtCheckbox.IsChecked == true) await ScanTxtAsync();
    }

    private void AutomaticTtsCheckbox_Click(object sender, RoutedEventArgs e)
    {
        if (_loading) return;
        if (AutomaticTtsCheckbox.IsChecked == true && MessageBox.Show(this,
                "Permitir geração automática de novas locuções TTS? Cada áudio diferente pode consumir créditos do Google ou ElevenLabs. Áudios idênticos já gerados serão reutilizados.",
                "Autorizar TTS automático", MessageBoxButton.YesNo, MessageBoxImage.Question) != MessageBoxResult.Yes)
            AutomaticTtsCheckbox.IsChecked = false;
        SaveSession(silent: true);
    }

    private async void ScanTxtButton_Click(object sender, RoutedEventArgs e) => await ScanTxtAsync(true);

    private async void HardScheduleCheckbox_Click(object sender, RoutedEventArgs e)
    {
        if (_loading) return;
        if (_operatorJournal.IsReadOnly && HardScheduleCheckbox.IsChecked == true)
        {
            HardScheduleCheckbox.IsChecked = false;
            SetStatus("Relógio rígido bloqueado: " + _operatorJournal.LoadError, true);
            return;
        }
        HardScheduleStatus.Text = HardScheduleCheckbox.IsChecked == true
            ? "Relógio rígido ativado · aguardando leitura TXT." : "Relógio rígido desligado.";
        _lastClockRefresh = DateTime.MinValue;
        if (HardScheduleCheckbox.IsChecked != true) _clockBlocks = [];
        SaveSession();
        if (HardScheduleCheckbox.IsChecked == true) await ClockTickAsync();
    }

    // Never await a folder scan on the one-second deadline path. A slow MAPA,
    // GRADE or catalogue read must not postpone a hard-timed commercial.
    private async Task RefreshClockBlocksAsync()
    {
        if (_clockRefreshing || HardScheduleCheckbox.IsChecked != true) return;
        _clockRefreshing = true;
        _lastClockRefresh = DateTime.Now;
        try
        {
            var grade = _txtGradeFolder;
            var map = _txtMapFolder;
            var catalog = _catalogFile;
            var musicLibrary = _libraryFolder;
            var operatorRevision = _operatorPlanRevision;
            var snapshot = await Task.Run(() =>
            {
                var result = ReadOnlyTxtPlanReader.ReadStationSources(
                    grade, map, DateTime.Now.AddMinutes(-1));
                // Preload catalogue off the WPF thread, ahead of a hard
                // deadline: file/folder enumeration never belongs in PLAY.
                if (File.Exists(catalog))
                {
                    try { _catalogCache.Get(catalog, map, musicLibrary); }
                    catch (Exception ex) { StudioEventLog.Write("CATALOGO_NAO_CARREGADO", ex.Message); }
                }
                return (Blocks: result.Blocks.Where(x => x.HardStart)
                            .Select(x => _operatorJournal.Apply(x, grade, map)).ToArray(),
                    Errors: result.Errors);
            });
            if (HardScheduleCheckbox.IsChecked != true) return;
            if (operatorRevision != _operatorPlanRevision ||
                grade != _txtGradeFolder || map != _txtMapFolder ||
                catalog != _catalogFile || musicLibrary != _libraryFolder)
            {
                // A path changed while reading. Keep the current schedule
                // until the next tick loads the newly configured paths.
                _lastClockRefresh = DateTime.MinValue;
                return;
            }
            _clockBlocks = snapshot.Blocks;
            if (snapshot.Errors.Count > 0)
            {
                foreach (var error in snapshot.Errors)
                    StudioEventLog.Write("HORARIO_RIGIDO_TXT_INVALIDO", error);
                HardScheduleStatus.Text = "⚠ Falha em uma fonte TXT: " +
                    string.Join(" · ", snapshot.Errors.Take(2)) +
                    ". Horários válidos da outra fonte preservados.";
            }
        }
        catch (Exception ex) { HardScheduleStatus.Text = "Erro na leitura de horário: " + ex.Message; }
        finally { _clockRefreshing = false; }
    }

    private async Task PrewarmClockTtsAsync(PlannedTxtBlock upcoming, string keyToWarm)
    {
        _ttsPrewarming = true;
        _ttsPrewarmAttempts.Started(keyToWarm, DateTime.Now);
        try
        {
            await TtsCommandStore.PrepareCodesAsync(upcoming.Codes, true, upcoming);
            _ttsPrewarmAttempts.Completed(keyToWarm, true);
            if (HardScheduleCheckbox.IsChecked == true)
                HardScheduleStatus.Text = $"TTS do bloco {upcoming.Start} preparado antecipadamente.";
        }
        catch (Exception ex)
        {
            _ttsPrewarmAttempts.Completed(keyToWarm, false);
            if (HardScheduleCheckbox.IsChecked == true)
                HardScheduleStatus.Text = "TTS antecipado indisponível: " + ex.Message;
        }
        finally { _ttsPrewarming = false; }
    }

    // One-second UI clock, with a periodically refreshed 24h snapshot. Missed
    // deadlines are reported, never silently executed several minutes late.
    private async Task ClockTickAsync()
    {
        // STOP must disarm the entire station schedule, including the
        // exact-time commercial clock. A saved checkbox alone cannot start AR.
        if (_loading || _operatorJournal.IsReadOnly || !_autoContinueArmed ||
            HardScheduleCheckbox.IsChecked != true) return;
        var now = DateTime.Now;
        if (!_clockRefreshing && now - _lastClockRefresh > TimeSpan.FromSeconds(20))
            _ = RefreshClockBlocksAsync();
        // Each asynchronous tick retains the same immutable array even if a
        // newer GRADE/MAPA snapshot arrives before its TTS await completes.
        var clockBlocks = _clockBlocks;
        var operatorRevision = _operatorPlanRevision;
        foreach (var block in clockBlocks)
        {
            var key = $"{block.Source}|{block.ScheduledAt:yyyy-MM-ddTHH:mm}|{block.SourceFile}";
            // A second clock tick can enter while the first is awaiting a
            // cached TTS lookup. Never execute or mark this block twice.
            if (_preparedKeys.Contains(key) || _hardStartInProgress.Contains(key)) continue;
            var deadline = HardDeadlinePolicy.Check(block.ScheduledAt, DateTime.Now);
            if (deadline == HardDeadlineState.Early) continue;
            if (clockBlocks.Count(x => x.ScheduledAt == block.ScheduledAt) > 1)
            {
                _preparedKeys.Add(key);
                HardScheduleStatus.Text = $"CONFLITO {block.Start}: dois blocos rígidos no mesmo horário; execução bloqueada.";
                StudioEventLog.Write("HORARIO_RIGIDO_CONFLITO", key);
                SaveSession();
                continue;
            }
            if (deadline == HardDeadlineState.Missed)
            {
                _preparedKeys.Add(key);
                HardScheduleStatus.Text = $"{block.Source} {block.Start}: horário perdido; não executado fora da hora.";
                StudioEventLog.Write("HORARIO_RIGIDO_PERDIDO", key);
                SaveSession();
                continue;
            }
            if (!File.Exists(_catalogFile))
            {
                HardScheduleStatus.Text = "Cadastro ausente: horário rígido bloqueado.";
                return;
            }
            if (!_hardStartInProgress.Add(key)) continue;
            try
            {
                // At the exact clock boundary only cached TTS is accepted.
                // Network generation on a hard deadline could delay commercials.
                var generated = await TtsCommandStore.PrepareCodesAsync(block.Codes, false, block);
                // An asynchronous cache lookup may finish after the eight-
                // second tolerance. Never interrupt the AR with a late spot.
                // Also honour a manual switch-off while the lookup was pending.
                if (!_autoContinueArmed || HardScheduleCheckbox.IsChecked != true)
                {
                    HardScheduleStatus.Text = "Transmissão ou relógio rígido desativado durante a preparação; sem disparo.";
                    return;
                }
                var afterPreparation = HardDeadlinePolicy.Check(block.ScheduledAt, DateTime.Now);
                if (afterPreparation != HardDeadlineState.OnTime)
                {
                    if (afterPreparation == HardDeadlineState.Missed)
                    {
                        _preparedKeys.Add(key);
                        HardScheduleStatus.Text = $"{block.Source} {block.Start}: horário expirou durante a preparação; não executado atrasado.";
                        StudioEventLog.Write("HORARIO_RIGIDO_PERDIDO", key);
                        SaveSession();
                    }
                    continue;
                }
                // A missing legacy MP3 must not cancel a whole commercial
                // break at its clock boundary. Use the same conservative
                // recovery as the ordinary GRADE/MAPA feeder: only genuinely
                // missing files are skipped. Failed TTS, invalid clock audio
                // and ambiguous codes still block the hard cut safely.
                var prepared = MissingAudioBlockPolicy.Recover(
                    _catalogCache.Get(_catalogFile, _txtMapFolder, _libraryFolder)
                        .PrepareTestBlock(block, allowHardStart: true,
                            clockFolder: _hourBankFolder, generatedTts: generated));
                if (!prepared.IsReady)
                {
                    _preparedKeys.Add(key);
                    HardScheduleStatus.Text = $"BLOQUEADO {block.Source} {block.Start}: {prepared.Error}";
                    SaveSession();
                    continue;
                }
                // The catalog can also take time to resolve a large block.
                // Validate the deadline again immediately before starting AR.
                if (!_autoContinueArmed || HardScheduleCheckbox.IsChecked != true) return;
                if (operatorRevision != _operatorPlanRevision)
                {
                    _lastClockRefresh = DateTime.MinValue;
                    return; // Never play a superseded operator sequence.
                }
                var beforeStart = HardDeadlinePolicy.Check(block.ScheduledAt, DateTime.Now);
                if (beforeStart != HardDeadlineState.OnTime)
                {
                    if (beforeStart == HardDeadlineState.Missed)
                    {
                        _preparedKeys.Add(key);
                        HardScheduleStatus.Text = $"{block.Source} {block.Start}: preparação ultrapassou o horário; bloco não disparado.";
                        StudioEventLog.Write("HORARIO_RIGIDO_PERDIDO", key);
                        SaveSession();
                    }
                    continue;
                }
                if (!_engine.TryStartHardBlock(prepared.Items, key))
                {
                    HardScheduleStatus.Text = _engine.RequiresManualAudioRecovery
                        ? "Horário rígido não executado: saída AR indisponível. Confira a placa e pressione PLAY."
                        : "Horário rígido bloqueado: áudio manual, bloco inválido ou nenhum áudio conseguiu iniciar.";
                    return;
                }
                _preparedKeys.Add(key);
                var ignored = prepared.PreviewErrors.Count;
                if (ignored > 0)
                    StudioEventLog.Write("HORARIO_RIGIDO_ARQUIVO_AUSENTE_IGNORADO",
                        $"{block.Source} {block.Start}: {ignored} arquivo(s) ausente(s), " +
                        $"{prepared.Items.Count} áudio(s) válido(s) preservado(s).");
                HardScheduleStatus.Text = $"EXECUTADO {block.Source} {block.Start}: {prepared.Items.Count} áudio(s)" +
                    (ignored > 0 ? $" · {ignored} arquivo(s) ignorado(s)" : "") + " · TESTE.";
                SaveSession();
            }
            catch (Exception ex) { HardScheduleStatus.Text = "Agendador bloqueado: " + ex.Message; }
            finally { _hardStartInProgress.Remove(key); }
        }
        if (!_autoContinueArmed || HardScheduleCheckbox.IsChecked != true) return;
        now = DateTime.Now;
        // TTS generation is deliberately detached from the hard-clock tick:
        // API latency cannot delay checking another exact-time deadline.
        if (AutomaticTtsCheckbox.IsChecked == true && !_ttsPrewarming)
        {
            _ttsPrewarmAttempts.Prune(now);
            var upcoming = clockBlocks.FirstOrDefault(x =>
                x.ScheduledAt > now && x.ScheduledAt - now <= TimeSpan.FromMinutes(3) &&
                x.Codes.Contains("@TTS_", StringComparison.OrdinalIgnoreCase) &&
                _ttsPrewarmAttempts.CanStart(
                    $"{x.Source}|{x.ScheduledAt:yyyy-MM-ddTHH:mm}|{x.SourceFile}", now));
            if (upcoming is not null)
            {
                var keyToWarm = $"{upcoming.Source}|{upcoming.ScheduledAt:yyyy-MM-ddTHH:mm}|{upcoming.SourceFile}";
                _ = PrewarmClockTtsAsync(upcoming, keyToWarm);
            }
        }
        var next = clockBlocks.FirstOrDefault(x => x.ScheduledAt > now &&
            !_preparedKeys.Contains($"{x.Source}|{x.ScheduledAt:yyyy-MM-ddTHH:mm}|{x.SourceFile}"));
        if (next is not null && !HardScheduleStatus.Text.StartsWith("BLOQUEADO") &&
            !HardScheduleStatus.Text.StartsWith("EXECUTADO"))
            HardScheduleStatus.Text = $"Próximo horário rígido: {next.Source} {next.ScheduledAt:dd/MM HH:mm}.";
    }

    // Conservative experimental feeder: never triggers playback or a hard-time
    // cut. Missing MP3/WAV positions may be skipped, but unsafe commands cannot.
    // Commercial Cxxx rotations remain frozen per time slot.
    private async Task ScanTxtAsync(bool manual = false)
    {
        if (_operatorJournal.IsReadOnly)
        {
            AutoTxtStatus.Text = "BLOQUEADO · " + _operatorJournal.LoadError;
            return;
        }
        if (_loading || _autoScanBusy || (!manual && AutoTxtCheckbox.IsChecked != true)) return;
        if (!File.Exists(_catalogFile) ||
            (!Directory.Exists(_txtGradeFolder) && !Directory.Exists(_txtMapFolder)))
        {
            AutoTxtStatus.Text = "Vincule cadastro.json e pelo menos uma pasta TXT.";
            return;
        }
        _autoScanBusy = true;
        try
        {
            var queue = _engine.QueueSnapshot();
            // Include the running slot even after its minute has passed:
            // MAPA can have started while its GRADE partner is still being
            // generated or waiting for capacity. Old slots are still rejected.
            var from = DateTime.Now.AddHours(-1);
            var gradeFolder = _txtGradeFolder;
            var mapFolder = _txtMapFolder;
            var catalogFile = _catalogFile;
            var musicLibrary = _libraryFolder;
            var hourBankFolder = _hourBankFolder;
            var operatorRevision = _operatorPlanRevision;
            var rows = await Task.Run(() =>
            {
                var plan = ReadOnlyTxtPlanReader.ReadStationSources(gradeFolder, mapFolder, from);
                var catalog = _catalogCache.Get(catalogFile, mapFolder, musicLibrary);
                return (Blocks: ChronologicalSchedulePolicy.InOrder(plan.Blocks.Select(block =>
                        _operatorJournal.Apply(block, gradeFolder, mapFolder))),
                    Errors: plan.Errors, Catalog: catalog);
            });
            // The user can select another GRADE/MAPA or catalogue while this
            // asynchronous read is in flight. Never append songs or spots
            // from the old installation into the newly selected schedule.
            bool SourcesChanged() =>
                gradeFolder != _txtGradeFolder || mapFolder != _txtMapFolder ||
                catalogFile != _catalogFile || musicLibrary != _libraryFolder ||
                hourBankFolder != _hourBankFolder;
            if (SourcesChanged() || operatorRevision != _operatorPlanRevision)
            {
                AutoTxtStatus.Text = "GRADE/MAPA alterados durante a leitura; aguardando programação atualizada.";
                return;
            }
            // Reload TXT changes even with a full queue. Only blocks whose
            // scheduled start is still in the future may be replaced.
            // Never remove already-playing audio, manual items or a source
            // that reported an unreadable/corrupted TXT.
            var refreshed = 0;
            var obsolete = FutureTxtRefreshPolicy.ObsoleteFutureBlocks(
                queue, rows.Blocks, rows.Errors, DateTime.Now);
            foreach (var key in obsolete)
            {
                var removed = _engine.RemoveFutureTxtBlock(key, DateTime.Now);
                if (removed == 0) continue;
                refreshed++;
                _preparedKeys.Remove(key);
                StudioEventLog.Write("TXT_FUTURO_ATUALIZADO",
                    $"Bloco futuro {key} removido ({removed} itens); será relido do TXT.");
            }
            if (refreshed > 0) SaveSession(silent: true);
            queue = _engine.QueueSnapshot();
            if (queue.Count >= 12)
            {
                AutoTxtStatus.Text = $"Fila com {queue.Count} itens · aguarda espaço (limite de 12). " +
                    (refreshed > 0 ? $"{refreshed} bloco(s) TXT atualizado(s)." : "");
                return;
            }
            var inserted = 0;
            var total = queue.Count;
            var barrier = "Sem blocos novos nas próximas 4 horas.";
            var skipped = 0;
            var ignoredFiles = 0;
            var firstSkippedReason = "";
            void Skip(string reason)
            {
                skipped++;
                if (firstSkippedReason.Length == 0) firstSkippedReason = reason;
                var at = DateTime.UtcNow;
                if (!_pendingWarningsLogged.TryGetValue(reason, out var previous) ||
                    at - previous >= TimeSpan.FromMinutes(5))
                {
                    _pendingWarningsLogged[reason] = at;
                    StudioEventLog.Write("BLOCO_TXT_PENDENTE", reason);
                }
            }
            foreach (var error in rows.Errors)
                Skip("FALHA NO TXT · " + error);
            foreach (var block in rows.Blocks)
            {
                if (!manual && AutoTxtCheckbox.IsChecked != true)
                {
                    barrier = "Alimentador desligado durante a leitura.";
                    break;
                }
                if (block.ScheduledAt > DateTime.Now.AddHours(4)) break;
                // A manual insertion, removal or playback advance can occur
                // while TTS was awaited for the preceding block. Use the
                // current queue for every new admission decision.
                queue = _engine.QueueSnapshot();
                total = queue.Count;
                var key = $"{block.Source}|{block.ScheduledAt:yyyy-MM-ddTHH:mm}|{block.SourceFile}";
                if (_preparedKeys.Contains(key) || queue.Any(q =>
                        string.Equals(q.BlockKey, key, StringComparison.OrdinalIgnoreCase))) continue;
                var validUntil = ChronologicalSchedulePolicy.Expiration(block, rows.Blocks);
                if (!ScheduledSlotAdmissionPolicy.CanPrepare(block, DateTime.Now,
                        _startedTxtSlots, validUntil))
                {
                    // O leitor pode reiniciar depois de uma queda de energia
                    // ou de horas de fila cheia. Nunca resgatar um horario
                    // que ja passou e coloca-lo apos blocos futuros.
                    _preparedKeys.Add(key);
                    Skip($"{block.Source} {block.Start}: horario TXT perdido; bloco descartado.");
                    continue;
                }
                if (!manual && !_ttsRetryCooldown.CanTry(key, DateTime.Now))
                {
                    Skip($"{block.Source} {block.Start}: TTS aguardando nova tentativa controlada.");
                    continue;
                }
                if (block.HardStart)
                {
                    // Clock-bound blocks belong to the separate one-second
                    // scheduler; they must not starve all later soft blocks.
                    continue;
                }
                if (inserted >= 2 || total >= 12)
                {
                    barrier = "Limite da fila atingido: 2 blocos ou 12 itens.";
                    break;
                }
                var allTokens = PlanDraftEditor.Tokens(block);
                var ttsCount = allTokens.Count(code =>
                    code.StartsWith("@TTS_", StringComparison.OrdinalIgnoreCase));
                var staticTokens = allTokens
                    .Where(code => !code.StartsWith("@TTS_", StringComparison.OrdinalIgnoreCase))
                    .ToArray();
                var availableStatic = 0;
                // Resolve actual MP3/WAV paths before reserving queue space or
                // spending on TTS. An unavailable legacy code is not an audio
                // item, but unsafe commands still reject the whole block.
                if (staticTokens.Length > 0)
                {
                    var preflight = rows.Catalog.PrepareTestBlock(block with
                    {
                        Codes = string.Join(" ", staticTokens)
                    }, clockFolder: hourBankFolder);
                    if (!preflight.IsReady && !MissingAudioBlockPolicy.HasOnlyMissingAudio(preflight))
                    {
                        Skip($"{block.Source} {block.Start}: {preflight.Error}");
                        continue;
                    }
                    availableStatic = preflight.IsReady ? preflight.Items.Count :
                        preflight.PreviewItems.Count(item => item is not null);
                }
                // A waiting block is a barrier: never jump ahead to a later
                // small commercial just because it fits the remaining slots.
                var expected = availableStatic + ttsCount;
                switch (AutomaticFeederCapacityPolicy.Check(expected, total))
                {
                    case AutomaticFeederCapacityStatus.Empty:
                        Skip($"{block.Source} {block.Start}: nenhum áudio disponível no bloco.");
                        continue;
                    case AutomaticFeederCapacityStatus.PermanentlyOversized:
                        Skip($"{block.Source} {block.Start}: {expected} áudios reais previstos excedem 12 itens.");
                        continue;
                    case AutomaticFeederCapacityStatus.WaitForSpace:
                        barrier = $"Aguardando espaço para {block.Source} {block.Start}: " +
                            $"{expected} áudios, {12 - total} vagas na fila. Ordem preservada.";
                        break;
                }
                if (expected > 12 - total) break;
                BlockPreparation prepared;
                try
                {
                    var generated = await TtsCommandStore.PrepareCodesAsync(block.Codes,
                        AutomaticTtsCheckbox.IsChecked == true, block);
                    prepared = MissingAudioBlockPolicy.Recover(rows.Catalog.PrepareTestBlock(
                        block, clockFolder: hourBankFolder, generatedTts: generated));
                }
                catch (Exception ex)
                {
                    var retryIn = AutomaticTtsCheckbox.IsChecked == true &&
                        block.Codes.Contains("@TTS_", StringComparison.OrdinalIgnoreCase)
                        ? _ttsRetryCooldown.Failed(key, DateTime.Now) : TimeSpan.Zero;
                    Skip($"{block.Source} {block.Start}: {ex.Message}" +
                        (retryIn > TimeSpan.Zero ? $" Nova tentativa em {retryIn.TotalSeconds:0}s." : ""));
                    continue;
                }
                if (SourcesChanged() || operatorRevision != _operatorPlanRevision)
                {
                    barrier = "Fonte TXT, cadastro ou edição do operador alterada durante a preparação; " +
                        "bloco antigo descartado. Aguardando a próxima leitura.";
                    break;
                }
                if (!prepared.IsReady)
                {
                    Skip($"{block.Source} {block.Start}: {prepared.Error}");
                    continue;
                }
                if (!ScheduledSlotAdmissionPolicy.CanPrepare(block, DateTime.Now,
                        _startedTxtSlots, validUntil))
                {
                    _preparedKeys.Add(key);
                    Skip($"{block.Source} {block.Start}: preparacao terminou depois da hora; descartado.");
                    continue;
                }
                var fingerprint = FutureTxtRefreshPolicy.Fingerprint(block);
                foreach (var audio in prepared.Items)
                {
                    audio.ValidUntil = validUntil;
                    audio.PlanFingerprint = fingerprint;
                }
                // A manual edit or playback transition may change the queue
                // while an asynchronous TTS request is in progress.
                var liveQueue = _engine.QueueSnapshot();
                if (_preparedKeys.Contains(key) || liveQueue.Any(item =>
                        string.Equals(item.BlockKey, key, StringComparison.OrdinalIgnoreCase)))
                {
                    barrier = $"Bloco {block.Source} {block.Start} já estava na fila após a geração.";
                    continue;
                }
                if (inserted >= 2 || liveQueue.Count + prepared.Items.Count > 12)
                {
                    barrier = $"Aguardando espaço para {block.Source} {block.Start} após o TTS: " +
                        $"{prepared.Items.Count} áudios, {12 - liveQueue.Count} vagas. Ordem preservada.";
                    // Never add a subsequent block ahead of the one that did not fit.
                    break;
                }
                if (!manual && AutoTxtCheckbox.IsChecked != true)
                {
                    barrier = "Alimentador desligado durante a preparação; bloco não incluído.";
                    break;
                }
                if (!_engine.TryAppendTestBlock(prepared.Items, key, allowWhilePlaying: true))
                {
                    // The engine checks capacity under its own lock. If a
                    // concurrent manual action filled the queue after our
                    // last snapshot, preserve this block's place in order.
                    var afterReject = _engine.QueueSnapshot();
                    if (afterReject.Count + prepared.Items.Count >
                        AtomicQueueAdmissionPolicy.AutomaticQueueLimit)
                    {
                        barrier = $"Fila alterada durante a inserção de {block.Source} {block.Start}; " +
                            "aguardando vagas sem inverter a programação.";
                        break;
                    }
                    Skip($"Bloco {block.Source} {block.Start} já presente ou não disponível.");
                    continue;
                }
                if (prepared.PreviewErrors.Count > 0)
                {
                    ignoredFiles += prepared.PreviewErrors.Count;
                    var note = $"{block.Source} {block.Start}: " +
                        $"{prepared.PreviewErrors.Count} áudio(s) ausente(s) ignorado(s); " +
                        $"{prepared.Items.Count} válido(s) preservado(s).";
                    StudioEventLog.Write("TXT_AUDIO_AUSENTE_IGNORADO", note);
                    if (firstSkippedReason.Length == 0) firstSkippedReason = note;
                }
                inserted++;
                _ttsRetryCooldown.Succeeded(key);
                total = liveQueue.Count + prepared.Items.Count;
                _preparedKeys.Add(key);
                SaveSession();
            }
            if (_pendingWarningsLogged.Count > 500)
                foreach (var old in _pendingWarningsLogged.OrderBy(x => x.Value)
                             .Take(_pendingWarningsLogged.Count - 400).Select(x => x.Key).ToArray())
                    _pendingWarningsLogged.Remove(old);
            AutoTxtStatus.Text = $"{inserted} bloco(s) preparado(s) · {refreshed} atualizado(s) · {skipped} bloqueado(s) · " +
                $"{ignoredFiles} áudio(s) ausente(s) ignorado(s). " +
                (firstSkippedReason.Length > 0 ? firstSkippedReason : barrier) + " Não inicia o PLAY.";
        }
        catch (Exception ex)
        {
            AutoTxtStatus.Text = "Leitura TXT interrompida: " + ex.Message;
        }
        finally { _autoScanBusy = false; }
    }

    private void SaveSession(bool silent = false)
    {
        try
        {
            PrototypeStateStore.Save(new PrototypeState
            {
                LibraryFolder = _libraryFolder,
                TxtGradeFolder = _txtGradeFolder,
                TxtMapFolder = _txtMapFolder,
                LegacyCatalogFile = _catalogFile,
                HourClockFolder = _hourBankFolder,
                AirDeviceId = _engine.GetOutput(StudioRoute.Air),
                CueDeviceId = _engine.GetOutput(StudioRoute.Cue),
                AuxiliaryDeviceId = _engine.GetOutput(StudioRoute.Auxiliary),
                AirVolume = (float)AirVolumeSlider.Value / 100,
                CueVolume = (float)CueVolumeSlider.Value / 100,
                AuxiliaryVolume = (float)AuxVolumeSlider.Value / 100,
                CrossfadeSeconds = _engine.CrossfadeSeconds,
                SkipSilence = _engine.SkipSilence,
                AutoTxtEnabled = AutoTxtCheckbox.IsChecked == true,
                AutoContinueEnabled = true, // Compatibilidade com o estado anterior; PLAY controla a continuidade.
                HardScheduleEnabled = HardScheduleCheckbox.IsChecked == true,
                AutomaticTtsEnabled = AutomaticTtsCheckbox.IsChecked == true,
                PreparedBlockKeys = _preparedKeys.TakeLast(5000).ToList(),
                Queue = _engine.QueueSnapshot().ToList()
            });
            if (!silent) SetStatus("Grade do protótipo salva separadamente, sem alterar a automação atual.");
        }
        catch (Exception ex) { SetStatus("Não foi possível salvar: " + ex.Message, true); }
    }

    private void Window_Closing(object? sender, CancelEventArgs e)
    {
        if (!SaveDrafts() && _timelineDraft.EditedBlockCount > 0 && MessageBox.Show(this,
                "Não foi possível salvar os rascunhos. Encerrar e perder as alterações desta sessão?",
                "Falha no salvamento", MessageBoxButton.YesNo,
                MessageBoxImage.Warning, MessageBoxResult.No) != MessageBoxResult.Yes)
        {
            e.Cancel = true;
            return;
        }
        _autoTxtTimer.Stop();
        _mainTimelineTimer.Stop();
        _clockTimer.Stop();
        _checkpointTimer.Stop();
        _gradeFadeTimer.Stop();
        SaveSession();
        SaveNativeSurface();
        _quickPadPlayer.Dispose();
        _engine.Dispose();
    }
}
