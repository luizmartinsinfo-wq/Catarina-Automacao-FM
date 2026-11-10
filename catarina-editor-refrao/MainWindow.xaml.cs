using System.Globalization;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Threading;
using Catarina.Editor.Refrao.Controls;
using Catarina.Editor.Refrao.Services;
using Microsoft.Win32;
using NAudio.Wave;

namespace Catarina.Editor.Refrao;

public partial class MainWindow : Window
{
    private readonly PreviewPlayer _preview = new();
    private readonly TransitionPreviewPlayer _transitionPreview = new();
    private readonly DispatcherTimer _progressTimer;
    private readonly string? _initialPath;
    private readonly string? _initialNextPath;
    private string? _audioPath;
    private double _duration;
    private bool _syncing;
    private bool _audioLoaded;
    private PeakGainAnalysis? _peakAnalysis;
    private string? _nextAudioPath;

    public MainWindow(string? initialPath = null, string? initialNextPath = null)
    {
        _initialPath = initialPath;
        _initialNextPath = initialNextPath;
        InitializeComponent();

        Timeline.MarkerChanged += Timeline_MarkerChanged;
        _preview.PlaybackStopped += () => Dispatcher.BeginInvoke(() =>
        {
            Timeline.SetPlayhead(double.NaN);
            StatusText.Text = "CUE parado.";
        });
        _transitionPreview.PlaybackStopped += () => Dispatcher.BeginInvoke(() =>
        {
            Timeline.SetPlayhead(double.NaN);
            StatusText.Text = "Pré-escuta MIX finalizada.";
        });

        _progressTimer = new DispatcherTimer
        {
            Interval = TimeSpan.FromMilliseconds(80)
        };
        _progressTimer.Tick += (_, _) =>
        {
            if (_preview.IsActive)
                Timeline.SetPlayhead(_preview.PositionSeconds);
        };
        _progressTimer.Start();

        Loaded += MainWindow_Loaded;
        ProfilePathText.Text = AudioCueProfileStore.FileName;
    }

    private async void MainWindow_Loaded(object sender, RoutedEventArgs e)
    {
        LoadDevices();
        UpdateTimelineWidth();
        UpdateGainPanel();

        if (!string.IsNullOrWhiteSpace(_initialPath) && File.Exists(_initialPath))
            await OpenAudioAsync(_initialPath);

        if (!string.IsNullOrWhiteSpace(_initialNextPath) && File.Exists(_initialNextPath))
        {
            _nextAudioPath = Path.GetFullPath(_initialNextPath);
            NextAudioText.Text = Path.GetFileName(_nextAudioPath);
            StatusText.Text = "MIX A → B carregado pela grade. Use OUVIR MIX A → B para conferir a passagem.";
        }
    }

    private void LoadDevices()
    {
        try
        {
            var devices = PreviewPlayer.GetDevices();
            DeviceCombo.ItemsSource = devices;
            var defaultId = PreviewPlayer.DefaultDeviceId();

            if (!string.IsNullOrWhiteSpace(defaultId) &&
                devices.Any(x => string.Equals(x.Id, defaultId, StringComparison.OrdinalIgnoreCase)))
                DeviceCombo.SelectedValue = defaultId;
            else if (devices.Count > 0)
                DeviceCombo.SelectedIndex = 0;

            _preview.OutputDeviceId = DeviceCombo.SelectedValue as string;
            _preview.Volume = (float)(VolumeSlider.Value / 100d);
        }
        catch (Exception ex)
        {
            StatusText.Text = "Não foi possível listar as saídas de CUE: " + ex.Message;
        }
    }

    private async Task OpenAudioAsync(string path)
    {
        if (!File.Exists(path))
        {
            StatusText.Text = "Arquivo não encontrado.";
            return;
        }

        var extension = Path.GetExtension(path);
        if (!extension.Equals(".mp3", StringComparison.OrdinalIgnoreCase) &&
            !extension.Equals(".wav", StringComparison.OrdinalIgnoreCase))
        {
            MessageBox.Show(this, "Este editor aceita MP3 e WAV.",
                "CATARINA MARCADORES",
                MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }

        try
        {
            StopPreview();
            _audioLoaded = false;
            StatusText.Text = "Carregando waveform…";
            AudioTitleText.Text = Path.GetFileNameWithoutExtension(path);
            AudioPathText.Text = path;

            var duration = await Timeline.LoadAudioAsync(path);
            if (!double.IsFinite(duration) || duration <= 0)
                throw new InvalidDataException("O áudio não possui duração válida.");

            _audioPath = Path.GetFullPath(path);
            _duration = duration;
            DurationText.Text = FormatTime(duration);

            var stored = AudioCueProfileStore.Get(_audioPath);
            var profile = IsEmpty(stored)
                ? SuggestedProfile(duration)
                : stored.Validated(duration);

            StatusText.Text = "Medindo pico e ganho…";
            _peakAnalysis = await Task.Run(() =>
                PeakGainAnalyzer.Analyze(_audioPath, profile.NormalizeTargetPeakPercent));

            SetControls(profile);
            _audioLoaded = true;
            UpdateGainPanel();
            UpdateTimelineWidth();

            var savedAnalysis = IntelligentAudioAnalysisStore.Get(_audioPath);
            AnalysisSummaryText.Text = savedAnalysis is null
                ? "Clique em ANALISAR COM IA para receber sugestões de início, refrão, BPM e transição."
                : FormatAnalysis(savedAnalysis);

            StatusText.Text = "Áudio carregado. Arraste os marcadores ou use os controles abaixo.";
        }
        catch (Exception ex)
        {
            _audioPath = null;
            _duration = 0;
            _audioLoaded = false;
            _peakAnalysis = null;
            AudioTitleText.Text = "Falha ao abrir áudio";
            StatusText.Text = ex.Message;
            MessageBox.Show(this,
                "Não foi possível abrir este áudio:\n\n" + ex.Message,
                "CATARINA MARCADORES",
                MessageBoxButton.OK, MessageBoxImage.Error);
        }
    }

    private void SetControls(AudioCueProfile profile)
    {
        profile = profile.Validated(_duration);

        _syncing = true;
        try
        {
            foreach (var slider in MarkerSliders())
            {
                slider.Minimum = 0;
                slider.Maximum = Math.Max(0.05, _duration);
            }

            PlayStartSlider.Value = profile.PlayStartSeconds;
            IntroEndSlider.Value = profile.IntroEndSeconds;
            TransitionInSlider.Value = profile.TransitionInStartSeconds;
            ChorusStartSlider.Value = profile.ChorusStartSeconds;
            ChorusEndSlider.Value = profile.ChorusEndSeconds;
            OutroStartSlider.Value = profile.OutroStartSeconds;
            TransitionStartSlider.Value = profile.TransitionStartSeconds;
            EndAtSlider.Value = profile.EndAtSeconds <= 0 ? _duration : profile.EndAtSeconds;
            GainSlider.Value = profile.GainDb;
            AutoLevelCheckbox.IsChecked = profile.AutoLevelEnabled;
            SelectNormalizeTarget(profile.NormalizeTargetPeakPercent);
            SelectMixSettings(profile.MixMode, profile.OverlapSeconds);

            Timeline.SetMarkers(
                PlayStartSlider.Value,
                IntroEndSlider.Value,
                TransitionInSlider.Value,
                ChorusStartSlider.Value,
                ChorusEndSlider.Value,
                OutroStartSlider.Value,
                TransitionStartSlider.Value,
                EndAtSlider.Value);

            SyncControlsFromTimeline();
        }
        finally
        {
            _syncing = false;
        }
    }

    private IEnumerable<Slider> MarkerSliders()
    {
        yield return PlayStartSlider;
        yield return IntroEndSlider;
        yield return TransitionInSlider;
        yield return ChorusStartSlider;
        yield return ChorusEndSlider;
        yield return OutroStartSlider;
        yield return TransitionStartSlider;
        yield return EndAtSlider;
    }

    private void MarkerSlider_ValueChanged(object sender, RoutedPropertyChangedEventArgs<double> e)
    {
        if (_syncing || !_audioLoaded || sender is not Slider slider ||
            slider.Tag is not string markerName ||
            !Enum.TryParse<CueMarker>(markerName, out var marker))
            return;

        Timeline.SetMarker(marker, slider.Value);
        SyncControlsFromTimeline();
    }

    private void Timeline_MarkerChanged(object? sender, CueMarkersChangedEventArgs e)
    {
        if (!_audioLoaded) return;
        SyncControlsFromTimeline();
    }

    private void SyncControlsFromTimeline()
    {
        if (_duration <= 0) return;

        _syncing = true;
        try
        {
            PlayStartSlider.Value = Timeline.GetMarker(CueMarker.PlayStart);
            IntroEndSlider.Value = Timeline.GetMarker(CueMarker.IntroEnd);
            TransitionInSlider.Value = Timeline.GetMarker(CueMarker.TransitionIn);
            ChorusStartSlider.Value = Timeline.GetMarker(CueMarker.ChorusStart);
            ChorusEndSlider.Value = Timeline.GetMarker(CueMarker.ChorusEnd);
            OutroStartSlider.Value = Timeline.GetMarker(CueMarker.OutroStart);
            TransitionStartSlider.Value = Timeline.GetMarker(CueMarker.TransitionStart);
            EndAtSlider.Value = Timeline.GetMarker(CueMarker.EndAt);

            PlayStartValue.Text = FormatTime(PlayStartSlider.Value);
            IntroEndValue.Text = FormatTime(IntroEndSlider.Value);
            TransitionInValue.Text = FormatTime(TransitionInSlider.Value);
            ChorusStartValue.Text = FormatTime(ChorusStartSlider.Value);
            ChorusEndValue.Text = FormatTime(ChorusEndSlider.Value);
            OutroStartValue.Text = FormatTime(OutroStartSlider.Value);
            TransitionStartValue.Text = FormatTime(TransitionStartSlider.Value);
            EndAtValue.Text = FormatTime(EndAtSlider.Value);
        }
        finally
        {
            _syncing = false;
        }
    }

    private AudioCueProfile CurrentProfile() =>
        new AudioCueProfile
        {
            PlayStartSeconds = Timeline.GetMarker(CueMarker.PlayStart),
            IntroEndSeconds = Timeline.GetMarker(CueMarker.IntroEnd),
            TransitionInStartSeconds = Timeline.GetMarker(CueMarker.TransitionIn),
            ChorusStartSeconds = Timeline.GetMarker(CueMarker.ChorusStart),
            ChorusEndSeconds = Timeline.GetMarker(CueMarker.ChorusEnd),
            OutroStartSeconds = Timeline.GetMarker(CueMarker.OutroStart),
            TransitionStartSeconds = Timeline.GetMarker(CueMarker.TransitionStart),
            EndAtSeconds = Timeline.GetMarker(CueMarker.EndAt),
            GainDb = GainSlider.Value,
            NormalizeTargetPeakPercent = SelectedNormalizeTarget(),
            AutoLevelEnabled = AutoLevelCheckbox.IsChecked == true,
            AutoLevelTargetDbfs = -16.0,
            AutoLevelStrength = 0.85,
            MixMode = SelectedMixMode(),
            OverlapSeconds = EffectiveOverlapSeconds(),
            MarkerOrigin = "MANUAL",
            AnalyzedAtUtc = DateTime.UtcNow
        }.Validated(_duration);

    private static AudioCueProfile SuggestedProfile(double duration)
    {
        duration = Math.Max(0.05, duration);
        var chorusStart = Math.Min(duration * 0.35, Math.Max(0, duration - 20));
        var chorusEnd = Math.Min(duration, chorusStart + Math.Min(20, duration));
        var endAt = duration;
        var transition = Math.Max(0, endAt - Math.Min(2, endAt));

        return new AudioCueProfile
        {
            PlayStartSeconds = 0,
            IntroEndSeconds = 0,
            TransitionInStartSeconds = 0,
            ChorusStartSeconds = chorusStart,
            ChorusEndSeconds = chorusEnd,
            OutroStartSeconds = 0,
            TransitionStartSeconds = transition,
            EndAtSeconds = endAt,
            MixMode = "AUTO",
            OverlapSeconds = Math.Max(0.1, endAt - transition)
        }.Validated(duration);
    }

    private static bool IsEmpty(AudioCueProfile profile) =>
        profile.PlayStartSeconds == 0 &&
        profile.IntroEndSeconds == 0 &&
        profile.TransitionInStartSeconds == 0 &&
        profile.ChorusStartSeconds == 0 &&
        profile.ChorusEndSeconds == 0 &&
        profile.OutroStartSeconds == 0 &&
        profile.TransitionStartSeconds == 0 &&
        profile.EndAtSeconds == 0 &&
        Math.Abs(profile.GainDb) < 0.0001;

    private async void AnalyzeButton_Click(object sender, RoutedEventArgs e)
    {
        if (!EnsureAudio() || _audioPath is null) return;

        StopPreview();
        AnalyzeButton.IsEnabled = false;
        AnalysisSummaryText.Text = "Analisando estrutura, energia, BPM, refrão e final…";
        StatusText.Text = "Análise inteligente local em andamento…";

        try
        {
            var path = _audioPath;
            var analysis = await Task.Run(() => IntelligentAudioAnalyzer.Analyze(path));

            if (!_audioLoaded || !string.Equals(_audioPath, path, StringComparison.OrdinalIgnoreCase))
                return;

            var suggested = new AudioCueProfile
            {
                PlayStartSeconds = analysis.UsefulStartSeconds,
                TransitionInStartSeconds = 0,
                ChorusStartSeconds = analysis.ChorusStartSeconds,
                ChorusEndSeconds = analysis.ChorusEndSeconds,
                TransitionStartSeconds = analysis.TransitionStartSeconds,
                EndAtSeconds = analysis.UsefulEndSeconds,
                GainDb = GainSlider.Value,
                NormalizeTargetPeakPercent = SelectedNormalizeTarget(),
                AutoLevelEnabled = AutoLevelCheckbox.IsChecked == true,
                AutoLevelTargetDbfs = -16.0,
                AutoLevelStrength = 0.85,
                MixMode = SelectedMixMode(),
                OverlapSeconds = Math.Max(0.1, analysis.UsefulEndSeconds - analysis.TransitionStartSeconds)
            }.Validated(_duration);

            SetControls(suggested);
            IntelligentAudioAnalysisStore.Save(path, analysis);
            AnalysisSummaryText.Text = FormatAnalysis(analysis);
            StatusText.Text = "IA aplicou sugestões aos marcadores. Ouça, ajuste e só então clique em Salvar pontos.";
        }
        catch (Exception ex)
        {
            AnalysisSummaryText.Text = "Falha na análise: " + ex.Message;
            StatusText.Text = "Não foi possível concluir a análise inteligente.";
            MessageBox.Show(this,
                "Não foi possível analisar este áudio:\n\n" + ex.Message,
                "Catarina · Análise Inteligente",
                MessageBoxButton.OK, MessageBoxImage.Warning);
        }
        finally
        {
            AnalyzeButton.IsEnabled = true;
        }
    }

    private static string FormatAnalysis(IntelligentAudioAnalysis analysis)
    {
        var bpm = analysis.Bpm > 0 ? analysis.Bpm.ToString("0.0") + " BPM" : "BPM incerto";
        return $"Início {FormatTime(analysis.UsefulStartSeconds)} · " +
               $"Refrão {FormatTime(analysis.ChorusStartSeconds)} → {FormatTime(analysis.ChorusEndSeconds)} " +
               $"({analysis.ChorusConfidence:0}% confiança) · " +
               $"Transição {FormatTime(analysis.TransitionStartSeconds)} · " +
               $"Final {FormatTime(analysis.UsefulEndSeconds)} · {bpm} · " +
               $"{analysis.TransitionHint}";
    }

    private string SelectedMixMode()
    {
        if (MixModeCombo.SelectedItem is ComboBoxItem item &&
            item.Tag is string mode &&
            string.Equals(mode, "MANUAL", StringComparison.OrdinalIgnoreCase))
            return "MANUAL";
        return "AUTO";
    }

    private double SelectedOverlapSeconds()
    {
        if (OverlapCombo.SelectedItem is ComboBoxItem item &&
            item.Tag is string text &&
            double.TryParse(text, NumberStyles.Float, CultureInfo.InvariantCulture, out var value))
            return Math.Clamp(value, 0.1, 8.0);
        return 2.0;
    }

    private double EffectiveOverlapSeconds()
    {
        if (_duration <= 0) return SelectedOverlapSeconds();
        var overlap = Timeline.GetMarker(CueMarker.EndAt) -
                      Timeline.GetMarker(CueMarker.TransitionStart);
        return Math.Clamp(double.IsFinite(overlap) ? overlap : SelectedOverlapSeconds(), 0.1, 8.0);
    }

    private void SelectMixSettings(string mode, double overlap)
    {
        foreach (var raw in MixModeCombo.Items)
        {
            if (raw is ComboBoxItem item && item.Tag is string tag &&
                string.Equals(tag, mode, StringComparison.OrdinalIgnoreCase))
            {
                MixModeCombo.SelectedItem = item;
                break;
            }
        }

        var nearest = OverlapCombo.Items.OfType<ComboBoxItem>()
            .Select(item => new
            {
                Item = item,
                Value = item.Tag is string text &&
                        double.TryParse(text, NumberStyles.Float, CultureInfo.InvariantCulture, out var value)
                    ? value : 2.0
            })
            .OrderBy(x => Math.Abs(x.Value - overlap))
            .FirstOrDefault();

        if (nearest is not null)
            OverlapCombo.SelectedItem = nearest.Item;

        OverlapCombo.IsEnabled = string.Equals(SelectedMixMode(), "MANUAL",
            StringComparison.OrdinalIgnoreCase);
    }

    private void MixSettings_Changed(object sender, SelectionChangedEventArgs e)
    {
        if (_syncing || !IsLoaded) return;

        var manual = string.Equals(SelectedMixMode(), "MANUAL",
            StringComparison.OrdinalIgnoreCase);
        OverlapCombo.IsEnabled = manual;

        if (manual && _audioLoaded && _duration > 0)
        {
            var end = Timeline.GetMarker(CueMarker.EndAt);
            var overlap = SelectedOverlapSeconds();
            Timeline.SetMarker(CueMarker.TransitionStart,
                Math.Max(Timeline.GetMarker(CueMarker.PlayStart), end - overlap));
            SyncControlsFromTimeline();
            StatusText.Text = $"Mixagem manual: {overlap:0.0} s.";
        }
        else if (_audioLoaded)
        {
            StatusText.Text = "Mixagem AUTO: a IA escolherá o overlap ao testar A → B.";
        }
    }

    private void SelectNextAudioButton_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new OpenFileDialog
        {
            Title = "Escolher próximo áudio para testar a transição",
            Filter = "Áudio MP3/WAV|*.mp3;*.wav|MP3|*.mp3|WAV|*.wav",
            Multiselect = false,
            CheckFileExists = true
        };

        if (dialog.ShowDialog(this) != true) return;

        _nextAudioPath = Path.GetFullPath(dialog.FileName);
        NextAudioText.Text = Path.GetFileName(_nextAudioPath);
        StatusText.Text = "Próximo áudio selecionado. Use OUVIR MIX A → B.";
    }

    private async void PreviewMixButton_Click(object sender, RoutedEventArgs e)
    {
        if (!EnsureAudio() || _audioPath is null) return;

        if (string.IsNullOrWhiteSpace(_nextAudioPath) || !File.Exists(_nextAudioPath))
        {
            SelectNextAudioButton_Click(sender, e);
            if (string.IsNullOrWhiteSpace(_nextAudioPath) || !File.Exists(_nextAudioPath))
                return;
        }

        try
        {
            StopPreview();
            StatusText.Text = "Preparando pré-escuta MIX A → B…";

            var current = CurrentProfile();
            var nextDuration = GetAudioDurationSeconds(_nextAudioPath);
            var nextStored = AudioCueProfileStore.Get(_nextAudioPath);
            var next = IsEmpty(nextStored)
                ? SuggestedProfile(nextDuration)
                : nextStored.Validated(nextDuration);

            double overlap;
            if (string.Equals(SelectedMixMode(), "AUTO", StringComparison.OrdinalIgnoreCase))
            {
                var currentAnalysis = IntelligentAudioAnalysisStore.Get(_audioPath)
                    ?? await Task.Run(() => IntelligentAudioAnalyzer.Analyze(_audioPath));
                var nextAnalysis = IntelligentAudioAnalysisStore.Get(_nextAudioPath)
                    ?? await Task.Run(() => IntelligentAudioAnalyzer.Analyze(_nextAudioPath));

                IntelligentAudioAnalysisStore.Save(_audioPath, currentAnalysis);
                IntelligentAudioAnalysisStore.Save(_nextAudioPath, nextAnalysis);

                var recommendation = SmartTransitionAdvisor.Recommend(
                    currentAnalysis, nextAnalysis, "Música", "Música", next);
                overlap = recommendation.OverlapSeconds;

                _syncing = true;
                Timeline.SetMarker(CueMarker.TransitionStart,
                    Math.Max(current.PlayStartSeconds, current.EndAtSeconds - overlap));
                SyncControlsFromTimeline();
                _syncing = false;
                current = CurrentProfile();

                StatusText.Text =
                    $"MIX AUTO: {overlap:0.00} s · entrada B em {FormatTime(next.TransitionInStartSeconds)} · " +
                    recommendation.Style + ".";
            }
            else
            {
                overlap = SelectedOverlapSeconds();
                Timeline.SetMarker(CueMarker.TransitionStart,
                    Math.Max(current.PlayStartSeconds, current.EndAtSeconds - overlap));
                SyncControlsFromTimeline();
                current = CurrentProfile();
                StatusText.Text =
                    $"MIX MANUAL: {overlap:0.00} s · entrada B em {FormatTime(next.TransitionInStartSeconds)}.";
            }

            _transitionPreview.Play(
                _audioPath,
                current,
                _nextAudioPath,
                next,
                overlap,
                DeviceCombo.SelectedValue as string,
                (float)(VolumeSlider.Value / 100d));

            Timeline.SetPlayhead(current.TransitionStartSeconds);
        }
        catch (Exception ex)
        {
            StatusText.Text = "Falha na pré-escuta MIX: " + ex.Message;
            MessageBox.Show(this,
                "Não foi possível tocar a transição A → B:\n\n" + ex.Message,
                "CATARINA MARCADORES",
                MessageBoxButton.OK, MessageBoxImage.Warning);
        }
    }

    private static double GetAudioDurationSeconds(string path)
    {
        using var reader = new AudioFileReader(path);
        return Math.Max(0.05, reader.TotalTime.TotalSeconds);
    }

    private double SelectedNormalizeTarget()
    {
        if (NormalizeTargetCombo.SelectedItem is ComboBoxItem item &&
            item.Tag is string text &&
            double.TryParse(text, NumberStyles.Float, CultureInfo.InvariantCulture, out var value))
            return Math.Clamp(value, 1, 100);

        return 99.9;
    }

    private void SelectNormalizeTarget(double target)
    {
        target = target <= 0 ? 99.9 : Math.Clamp(target, 1, 100);

        foreach (var raw in NormalizeTargetCombo.Items)
        {
            if (raw is not ComboBoxItem item || item.Tag is not string text ||
                !double.TryParse(text, NumberStyles.Float,
                    CultureInfo.InvariantCulture, out var value))
                continue;

            if (Math.Abs(value - target) < 0.051)
            {
                NormalizeTargetCombo.SelectedItem = item;
                return;
            }
        }

        NormalizeTargetCombo.SelectedIndex = 1;
    }

    private void NormalizeTargetCombo_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        // Durante InitializeComponent o item marcado no XAML dispara SelectionChanged
        // antes de GainSlider/GainValueText/PeakCurrentText existirem.
        if (_syncing || !IsLoaded) return;
        UpdateGainPanel();
    }

    private void GainSlider_ValueChanged(object sender,
        RoutedPropertyChangedEventArgs<double> e)
    {
        // O ValueChanged também pode ocorrer enquanto o XAML ainda está criando os controles.
        if (_syncing || !IsLoaded) return;

        if (_peakAnalysis is not null)
        {
            var safeMax = PeakGainAnalyzer.MaxSafeGainDb(
                _peakAnalysis.PeakLinear, SelectedNormalizeTarget());

            if (GainSlider.Value > safeMax + 0.001)
            {
                _syncing = true;
                GainSlider.Value = safeMax;
                _syncing = false;
            }
        }

        _preview.GainDb = GainSlider.Value;
        UpdateGainPanel();
    }

    private void AutoLevelCheckbox_Changed(object sender, RoutedEventArgs e)
    {
        if (!IsLoaded) return;

        _preview.AutoLevelEnabled = AutoLevelCheckbox.IsChecked == true;
        _preview.AutoLevelTargetDbfs = -16.0;
        _preview.AutoLevelStrength = 0.85;
        _preview.CeilingPercent = SelectedNormalizeTarget();

        if (_audioLoaded)
            StatusText.Text = AutoLevelCheckbox.IsChecked == true
                ? "Nivelador automático ligado para o CUE."
                : "Nivelador desligado; apenas ganho/normalização serão usados.";
    }

    private async void NormalizeButton_Click(object sender, RoutedEventArgs e)
    {
        if (!EnsureAudio() || _audioPath is null) return;

        try
        {
            NormalizeButton.IsEnabled = false;
            var target = SelectedNormalizeTarget();

            if (_peakAnalysis is null)
            {
                StatusText.Text = "Medindo pico do áudio…";
                _peakAnalysis = await Task.Run(() =>
                    PeakGainAnalyzer.Analyze(_audioPath, target));
            }

            var gainDb = PeakGainAnalyzer.MaxSafeGainDb(
                _peakAnalysis.PeakLinear, target);

            _syncing = true;
            GainSlider.Value = gainDb;
            _syncing = false;
            AutoLevelCheckbox.IsChecked = true;
            _preview.GainDb = gainDb;
            _preview.AutoLevelEnabled = true;
            _preview.AutoLevelTargetDbfs = -16.0;
            _preview.AutoLevelStrength = 0.85;
            _preview.CeilingPercent = target;
            UpdateGainPanel();

            StatusText.Text =
                $"Normalização + nivelamento preparados para {target:0.0}% · ganho {gainDb:+0.00;-0.00;0.00} dB. " +
                "Ouça no CUE e clique em Salvar pontos para gravar no perfil.";
        }
        catch (Exception ex)
        {
            StatusText.Text = "Falha ao calcular normalização: " + ex.Message;
        }
        finally
        {
            NormalizeButton.IsEnabled = true;
        }
    }

    private void UpdateGainPanel()
    {
        // Defesa extra contra eventos disparados pelo parser XAML durante InitializeComponent.
        if (GainSlider is null || GainValueText is null ||
            PeakCurrentText is null || PredictedPeakText is null)
            return;

        var gainDb = GainSlider.Value;
        GainValueText.Text = gainDb.ToString("+0.00;-0.00;0.00", CultureInfo.InvariantCulture) + " dB";

        if (_peakAnalysis is null)
        {
            PeakCurrentText.Text = "—";
            PredictedPeakText.Text = "—";
            return;
        }

        var peak = _peakAnalysis.PeakPercent;
        var predicted = _peakAnalysis.PeakLinear *
            Math.Pow(10d, gainDb / 20d) * 100d;

        PeakCurrentText.Text = peak.ToString("0.0", CultureInfo.CurrentCulture) + "%";
        PredictedPeakText.Text = Math.Clamp(predicted, 0, 999)
            .ToString("0.0", CultureInfo.CurrentCulture) + "%";
    }

    private void OpenButton_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new OpenFileDialog
        {
            Title = "Abrir áudio no CATARINA MARCADORES",
            Filter = "Áudio MP3/WAV|*.mp3;*.wav|MP3|*.mp3|WAV|*.wav",
            Multiselect = false,
            CheckFileExists = true
        };

        if (dialog.ShowDialog(this) == true)
            _ = OpenAudioAsync(dialog.FileName);
    }

    private void Window_Drop(object sender, DragEventArgs e)
    {
        if (e.Data.GetData(DataFormats.FileDrop) is not string[] files) return;
        var file = files.FirstOrDefault(path =>
            File.Exists(path) &&
            (Path.GetExtension(path).Equals(".mp3", StringComparison.OrdinalIgnoreCase) ||
             Path.GetExtension(path).Equals(".wav", StringComparison.OrdinalIgnoreCase)));

        if (file is not null)
            _ = OpenAudioAsync(file);
    }

    private void DeviceCombo_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (!IsLoaded) return;
        try
        {
            _preview.OutputDeviceId = DeviceCombo.SelectedValue as string;
            StatusText.Text = "Saída CUE selecionada.";
        }
        catch (Exception ex)
        {
            StatusText.Text = "Falha ao trocar saída CUE: " + ex.Message;
        }
    }

    private void VolumeSlider_ValueChanged(object sender,
        RoutedPropertyChangedEventArgs<double> e)
    {
        _preview.Volume = (float)(Math.Clamp(e.NewValue, 0, 100) / 100d);
    }

    private void ZoomSlider_ValueChanged(object sender,
        RoutedPropertyChangedEventArgs<double> e)
    {
        if (!IsLoaded) return;
        UpdateTimelineWidth();
    }

    private void WaveScroll_SizeChanged(object sender, SizeChangedEventArgs e) =>
        UpdateTimelineWidth();

    private void UpdateTimelineWidth()
    {
        if (!IsLoaded) return;

        var viewport = WaveScroll.ViewportWidth;
        if (!double.IsFinite(viewport) || viewport <= 10)
            viewport = WaveScroll.ActualWidth - 18;
        if (!double.IsFinite(viewport) || viewport <= 10)
            viewport = 900;

        var zoom = ZoomSlider.Value;
        if (!double.IsFinite(zoom) || zoom < 1) zoom = 1;

        Timeline.Width = Math.Max(900, viewport) * zoom;
    }

    private void PreviewStartButton_Click(object sender, RoutedEventArgs e)
    {
        if (!EnsureAudio()) return;
        var profile = CurrentProfile();
        var seconds = Math.Min(15, Math.Max(0.2,
            profile.EndAtSeconds - profile.PlayStartSeconds));
        PlayPreview(profile.PlayStartSeconds, seconds, "CUE · início útil");
    }

    private void PreviewChorusButton_Click(object sender, RoutedEventArgs e)
    {
        if (!EnsureAudio()) return;
        var profile = CurrentProfile();
        PlayPreview(profile.ChorusStartSeconds,
            Math.Max(0.2, profile.ChorusEndSeconds - profile.ChorusStartSeconds),
            "CUE · refrão");
    }

    private void PreviewTransitionInButton_Click(object sender, RoutedEventArgs e)
    {
        if (!EnsureAudio()) return;
        var profile = CurrentProfile();
        var seconds = Math.Min(15, Math.Max(0.2,
            profile.EndAtSeconds - profile.TransitionInStartSeconds));
        PlayPreview(profile.TransitionInStartSeconds, seconds, "CUE · entrada MIX");
    }

    private void PreviewTransitionButton_Click(object sender, RoutedEventArgs e)
    {
        if (!EnsureAudio()) return;
        var profile = CurrentProfile();
        var start = Math.Clamp(profile.TransitionStartSeconds,
            profile.PlayStartSeconds, profile.EndAtSeconds);
        PlayPreview(start,
            Math.Max(0.2, profile.EndAtSeconds - start),
            "CUE · transição/final");
    }

    private void PlayPreview(double startSeconds, double durationSeconds, string label)
    {
        if (_audioPath is null) return;

        try
        {
            _preview.OutputDeviceId = DeviceCombo.SelectedValue as string;
            _preview.Volume = (float)(VolumeSlider.Value / 100d);
            _preview.GainDb = GainSlider.Value;
            _preview.AutoLevelEnabled = AutoLevelCheckbox.IsChecked == true;
            _preview.AutoLevelTargetDbfs = -16.0;
            _preview.AutoLevelStrength = 0.85;
            _preview.CeilingPercent = SelectedNormalizeTarget();
            _preview.Play(_audioPath,
                TimeSpan.FromSeconds(Math.Max(0, startSeconds)),
                TimeSpan.FromSeconds(Math.Max(0.2, durationSeconds)));
            Timeline.SetPlayhead(startSeconds);
            StatusText.Text = label;
        }
        catch (Exception ex)
        {
            StatusText.Text = "CUE indisponível: " + ex.Message;
            MessageBox.Show(this,
                "Não foi possível tocar na pré-escuta:\n\n" + ex.Message,
                "CATARINA MARCADORES",
                MessageBoxButton.OK, MessageBoxImage.Warning);
        }
    }

    private void StopPreviewButton_Click(object sender, RoutedEventArgs e) => StopPreview();

    private void StopPreview()
    {
        try { _preview.Stop(); } catch { }
        try { _transitionPreview.Stop(); } catch { }
        Timeline.SetPlayhead(double.NaN);
        if (_audioLoaded) StatusText.Text = "CUE parado.";
    }

    private void ResetButton_Click(object sender, RoutedEventArgs e)
    {
        if (!EnsureAudio()) return;
        var suggested = SuggestedProfile(_duration) with
        {
            GainDb = GainSlider.Value,
            NormalizeTargetPeakPercent = SelectedNormalizeTarget(),
            AutoLevelEnabled = AutoLevelCheckbox.IsChecked == true,
            AutoLevelTargetDbfs = -16.0,
            AutoLevelStrength = 0.85,
            MixMode = SelectedMixMode(),
            OverlapSeconds = EffectiveOverlapSeconds()
        };
        SetControls(suggested);
        StatusText.Text = "Pontos sugeridos restaurados; ganho preservado. Clique em Salvar para gravar.";
    }

    private void SaveButton_Click(object sender, RoutedEventArgs e)
    {
        if (!EnsureAudio() || _audioPath is null) return;

        try
        {
            var profile = CurrentProfile();
            AudioCueProfileStore.Save(_audioPath, profile);
            StatusText.Text =
                $"Perfil salvo · ganho {profile.GainDb:+0.00;-0.00;0.00} dB · alvo " +
                $"{profile.NormalizeTargetPeakPercent:0.0}% · nivelador " +
                $"{(profile.AutoLevelEnabled ? "LIGADO" : "DESLIGADO")} · MIX {profile.MixMode} " +
                $"{profile.OverlapSeconds:0.00} s.";
        }
        catch (Exception ex)
        {
            StatusText.Text = "Falha ao salvar: " + ex.Message;
            MessageBox.Show(this,
                "Não foi possível salvar o perfil:\n\n" + ex.Message,
                "CATARINA MARCADORES",
                MessageBoxButton.OK, MessageBoxImage.Error);
        }
    }

    private bool EnsureAudio()
    {
        if (_audioLoaded && _audioPath is not null && File.Exists(_audioPath))
            return true;

        MessageBox.Show(this, "Abra um MP3 ou WAV primeiro.",
            "CATARINA MARCADORES",
            MessageBoxButton.OK, MessageBoxImage.Information);
        return false;
    }

    private void Window_Closing(object? sender,
        System.ComponentModel.CancelEventArgs e)
    {
        _progressTimer.Stop();
        _preview.Dispose();
        _transitionPreview.Dispose();
    }

    private static string FormatTime(double seconds)
    {
        if (!double.IsFinite(seconds)) seconds = 0;
        var t = TimeSpan.FromSeconds(Math.Max(0, seconds));
        return t.TotalHours >= 1
            ? t.ToString(@"h\:mm\:ss\.f")
            : t.ToString(@"m\:ss\.f");
    }
}
