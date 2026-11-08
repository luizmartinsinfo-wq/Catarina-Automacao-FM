using System.Collections.ObjectModel;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Threading;
using Catarina.Native.Models;
using Catarina.Native.Services;
using Microsoft.Win32;
using NAudio.Wave;

namespace Catarina.Native;

public partial class MainWindow
{
    public static readonly DependencyProperty QuickPadColumnsProperty =
        DependencyProperty.Register(nameof(QuickPadColumns), typeof(int),
            typeof(MainWindow), new PropertyMetadata(1));

    public int QuickPadColumns
    {
        get => (int)GetValue(QuickPadColumnsProperty);
        private set => SetValue(QuickPadColumnsProperty, value);
    }

    private readonly ObservableCollection<QuickPadSlot> _quickPads = [];
    private readonly QuickPadPlaybackManager _quickPadPlayer = new();
    private double _vuLeft;
    private double _vuRight;
    private readonly DispatcherTimer _gradeFadeTimer = new() { Interval = TimeSpan.FromMilliseconds(50) };
    private DateTime _gradeFadeStart;
    private double _gradeFadeSeconds;
    private float _gradeFadeInitial;
    private bool _gradeFaded;

    private void InitializeNativeQuickPads()
    {
        QuickPadList.ItemsSource = _quickPads;
        _quickPadPlayer.PlayingChanged += (id, playing) => OnUi(() =>
        {
            var slot = _quickPads.FirstOrDefault(pad => pad.Id == id);
            if (slot is not null) slot.IsPlaying = playing;
        });
        _gradeFadeTimer.Tick += (_, _) => TickGradeFade();
    }

    private void RestoreNativeQuickPads()
    {
        _quickPads.Clear();
        var restored = QuickPadStore.Load();
        foreach (var value in restored.Where(pad => !string.IsNullOrWhiteSpace(pad.Id)).Take(60))
        {
            var pad = new QuickPadSlot
            {
                Id = value.Id, Name = value.Name ?? "DISPARO",
                Path = value.Path ?? "", Loop = value.Loop,
                Shortcut = value.Shortcut ?? "", Color = value.Color ?? "#285A77"
            };
            _quickPads.Add(pad);
            _ = RefreshPadWaveformAsync(pad);
        }
        if (_quickPads.Count > 0) return;
        var colors = new[] { "#285A77", "#7A3562", "#44776C", "#594B84", "#684E37", "#25566C", "#595E81", "#427265" };
        for (var i = 0; i < 8; i++)
            _quickPads.Add(new QuickPadSlot
            {
                Id = $"P{i + 1:00}", Name = $"DISPARO {i + 1}",
                Shortcut = $"F{i + 1}", Color = colors[i]
            });
    }

    private async Task RefreshPadWaveformAsync(QuickPadSlot pad)
    {
        var file = pad.Path;
        if (!File.Exists(file))
        {
            pad.Waveform = pad.HasAudio ? "⚠ ARQUIVO AUSENTE" : "▁▂▃▂▁▂▃▁";
            pad.Duration = "00:00";
            return;
        }
        try
        {
            var result = await Task.Run(() =>
            {
                using var audio = new AudioFileReader(file);
                var length = audio.TotalTime;
                var peaks = ReadLegacyPeaks(file, 42);
                const string glyphs = "▁▂▃▄▅▆▇█";
                var bars = string.Concat(peaks.Select(value =>
                    glyphs[Math.Clamp((int)(value * 7), 0, 7)]));
                return (Bars: bars, Duration: length.ToString(@"mm\:ss"));
            });
            if (string.Equals(pad.Path, file, StringComparison.OrdinalIgnoreCase))
            {
                pad.Waveform = result.Bars;
                pad.Duration = result.Duration;
            }
        }
        catch (Exception)
        {
            if (pad.Path == file) pad.Waveform = "⚠ SEM PRÉVIA";
        }
    }

    private static QuickPadSlot? PadFromSender(object sender) =>
        (sender as FrameworkElement)?.Tag as QuickPadSlot;

    private void QuickPadButton_Click(object sender, RoutedEventArgs e)
    {
        var pad = PadFromSender(sender);
        if (pad is null) return;
        if (!pad.HasAudio)
        {
            QuickPadChooseFile(pad);
            return;
        }
        if (_quickPadPlayer.IsPlaying(pad.Id))
        {
            _quickPadPlayer.Stop(pad.Id);
            SetStatus("Botão parado: " + pad.Name);
            return;
        }
        try
        {
            _quickPadPlayer.Trigger(pad.Id, pad.Path, pad.Loop);
            SetStatus($"Botão {pad.Name} disparado no canal independente" +
                (pad.Loop ? " · LOOP" : ""));
        }
        catch (Exception ex) { SetStatus("Falha no botão: " + ex.Message, true); }
    }

    private void QuickPadChooseFile_Click(object sender, RoutedEventArgs e)
    {
        if (PadFromSender(sender) is { } pad) QuickPadChooseFile(pad);
    }

    private void QuickPadChooseFile(QuickPadSlot pad)
    {
        var dialog = new OpenFileDialog
        {
            Title = "Selecionar áudio para " + pad.Name,
            Filter = "Arquivos de áudio|*.mp3;*.wav",
            CheckFileExists = true,
            FileName = File.Exists(pad.Path) ? pad.Path : ""
        };
        if (dialog.ShowDialog(this) != true) return;
        AssignQuickPadAudio(pad, dialog.FileName);
    }

    private static string? AudioPathFromDrop(IDataObject data)
    {
        if (data.GetData(typeof(QueueEntry)) is QueueEntry entry) return entry.Path;
        if (data.GetDataPresent(DataFormats.FileDrop) &&
            data.GetData(DataFormats.FileDrop) is string[] files)
            return files.FirstOrDefault(path => path.EndsWith(".mp3", StringComparison.OrdinalIgnoreCase) ||
                                                path.EndsWith(".wav", StringComparison.OrdinalIgnoreCase));
        return null;
    }

    private void QuickPadButton_DragOver(object sender, DragEventArgs e)
    {
        var path = AudioPathFromDrop(e.Data);
        e.Effects = PadFromSender(sender) is not null && path is not null && File.Exists(path)
            ? DragDropEffects.Copy : DragDropEffects.None;
        e.Handled = true;
    }

    private void QuickPadButton_Drop(object sender, DragEventArgs e)
    {
        var path = AudioPathFromDrop(e.Data);
        if (PadFromSender(sender) is { } pad && path is not null && File.Exists(path))
            AssignQuickPadAudio(pad, path);
        e.Handled = true;
    }

    private void AssignQuickPadAudio(QuickPadSlot pad, string path)
    {
        var extension = System.IO.Path.GetExtension(path);
        if (!File.Exists(path) || (!extension.Equals(".mp3", StringComparison.OrdinalIgnoreCase) &&
                                   !extension.Equals(".wav", StringComparison.OrdinalIgnoreCase)))
        {
            SetStatus("Selecione um arquivo MP3 ou WAV existente.", true);
            return;
        }
        _quickPadPlayer.Stop(pad.Id);
        pad.Path = path;
        if (pad.Name.StartsWith("DISPARO", StringComparison.OrdinalIgnoreCase))
            pad.Name = System.IO.Path.GetFileNameWithoutExtension(path);
        _ = RefreshPadWaveformAsync(pad);
        SaveNativeSurface();
        SetStatus("Áudio do botão salvo: " + pad.Name);
    }

    private string? AskQuickPadText(string title, string existing)
    {
        var dialog = new Window
        {
            Owner = this, Title = title, Width = 410, Height = 153,
            WindowStartupLocation = WindowStartupLocation.CenterOwner,
            ResizeMode = ResizeMode.NoResize, Background = Brushes.White
        };
        var form = new StackPanel { Margin = new Thickness(13) };
        var entry = new TextBox { Text = existing, Padding = new Thickness(8, 5, 8, 5),
            FontSize = 14, Foreground = Brushes.Black, Background = Brushes.White };
        entry.SelectAll();
        var buttons = new StackPanel { Orientation = Orientation.Horizontal,
            HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 10, 0, 0) };
        var cancel = new Button { Content = "Cancelar", IsCancel = true, MinWidth = 83 };
        var confirm = new Button { Content = "Salvar", IsDefault = true, MinWidth = 83 };
        confirm.Click += (_, _) => { dialog.DialogResult = true; };
        buttons.Children.Add(cancel);
        buttons.Children.Add(confirm);
        form.Children.Add(entry);
        form.Children.Add(buttons);
        dialog.Content = form;
        return dialog.ShowDialog() == true ? entry.Text.Trim() : null;
    }

    private void QuickPadRename_Click(object sender, RoutedEventArgs e)
    {
        if (PadFromSender(sender) is not { } pad) return;
        var name = AskQuickPadText("Renomear botão", pad.Name);
        if (string.IsNullOrWhiteSpace(name)) return;
        pad.Name = name;
        SaveNativeSurface();
    }

    private void QuickPadShortcut_Click(object sender, RoutedEventArgs e)
    {
        if (PadFromSender(sender) is not { } pad) return;
        var input = AskQuickPadText("Atalho F1 a F12 (vazio remove)", pad.Shortcut);
        if (input is null) return;
        var normalized = input.ToUpperInvariant();
        if (normalized.Length > 0 && (!Enum.TryParse<Key>(normalized, out var shortcut) ||
            shortcut < Key.F1 || shortcut > Key.F12))
        {
            SetStatus("Escolha uma tecla entre F1 e F12 ou deixe vazio.", true);
            return;
        }
        foreach (var other in _quickPads.Where(item => item.Id != pad.Id &&
                     item.Shortcut.Equals(normalized, StringComparison.OrdinalIgnoreCase)))
            other.Shortcut = "";
        pad.Shortcut = normalized;
        SaveNativeSurface();
    }

    private void QuickPadLoop_Click(object sender, RoutedEventArgs e)
    {
        if (PadFromSender(sender) is not { } pad) return;
        pad.Loop = !pad.Loop;
        if (pad.IsPlaying)
            SetStatus("LOOP alterado. Pare e dispare novamente para aplicar ao áudio atual.");
        SaveNativeSurface();
    }

    private void QuickPadColor_Click(object sender, RoutedEventArgs e)
    {
        if (PadFromSender(sender) is not { } pad) return;
        var colors = new[] { "#285A77", "#7A3562", "#44776C", "#594B84", "#684E37", "#25566C", "#595E81", "#427265" };
        var current = Array.FindIndex(colors, color => color.Equals(pad.Color,
            StringComparison.OrdinalIgnoreCase));
        pad.Color = colors[(current + 1) % colors.Length];
        SaveNativeSurface();
    }

    private void QuickPadClear_Click(object sender, RoutedEventArgs e)
    {
        if (PadFromSender(sender) is not { } pad) return;
        if (pad.HasAudio && MessageBox.Show(this,
                "Limpar a configuração deste botão? O arquivo MP3 original será preservado.",
                "Limpar botão", MessageBoxButton.YesNo,
                MessageBoxImage.Question, MessageBoxResult.No) != MessageBoxResult.Yes) return;
        _quickPadPlayer.Stop(pad.Id);
        pad.Path = "";
        pad.Name = "DISPARO";
        pad.Loop = false;
        pad.Waveform = "▁▂▃▂▁▂▃▁";
        SaveNativeSurface();
    }

    private void QuickPadAddButton_Click(object sender, RoutedEventArgs e)
    {
        if (_quickPads.Count >= 60)
        {
            SetStatus("Limite de 60 botões nesta versão de testes.", true);
            return;
        }
        var number = _quickPads.Count + 1;
        var slot = new QuickPadSlot
        {
            Id = Guid.NewGuid().ToString("N"), Name = "DISPARO " + number,
            Shortcut = number <= 12 && _quickPads.All(p => p.Shortcut != $"F{number}")
                ? $"F{number}" : "", Color = "#285A77"
        };
        _quickPads.Add(slot);
        SaveNativeSurface();
        QuickPadChooseFile(slot);
    }

    private void QuickPadsStopButton_Click(object sender, RoutedEventArgs e)
    {
        _quickPadPlayer.StopAll();
        SetStatus("Todos os botões foram parados; programação do AR preservada.");
    }

    private void QuickPadColumnsCombo_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (QuickPadColumnsCombo is null) return;
        QuickPadColumns = Math.Clamp(QuickPadColumnsCombo.SelectedIndex + 1, 1, 3);
        if (!_loading) SaveNativeSurface();
    }

    private bool TryHandleQuickPadHotkey(KeyEventArgs e)
    {
        if (e.Key < Key.F1 || e.Key > Key.F12 || Keyboard.Modifiers != ModifierKeys.None ||
            e.OriginalSource is TextBox or PasswordBox or ComboBox) return false;
        var shortcut = e.Key.ToString();
        var pad = _quickPads.FirstOrDefault(item => item.Shortcut.Equals(shortcut,
            StringComparison.OrdinalIgnoreCase));
        if (pad is null) return false;
        QuickPadButton_Click(new Button { Tag = pad }, new RoutedEventArgs());
        return true;
    }

    private void RestoreNativeMixer()
    {
        var settings = NativeMixerSettingsStore.Load();
        LegacyGradeSlider.Value = Math.Clamp(settings.GradeVolume, 0, 100);
        LegacyButtonsSlider.Value = Math.Clamp(settings.ButtonsVolume, 0, 100);
        LegacyMuteAir.IsChecked = settings.MuteAir;
        LegacyMuteGrade.IsChecked = settings.MuteGrade;
        LegacyMuteButtons.IsChecked = settings.MuteButtons;
        LegacyMuteCue.IsChecked = settings.MuteCue;
        LegacyMuteAux.IsChecked = settings.MuteAux;
        QuickPadColumns = Math.Clamp(settings.ButtonColumns, 1, 3);
        QuickPadColumnsCombo.SelectedIndex = QuickPadColumns - 1;
        ButtonsDeviceCombo.SelectedValue = PickExistingDevice(settings.ButtonsDeviceId);
        _quickPadPlayer.OutputDeviceId = ButtonsDeviceCombo.SelectedValue as string;
        var layout = settings.PanelLayoutVersion >= 3
            ? new StudioPanelShares(settings.GradePanelShare, settings.AcervoPanelShare,
                settings.MixerPanelShare, settings.ButtonsPanelShare, settings.CommandsPanelShare)
            : settings.PanelLayoutVersion == 2
                ? StudioPanelLayoutPolicy.MigrateFourPanels(settings.GradePanelShare,
                    settings.AcervoPanelShare, settings.MixerPanelShare, settings.ButtonsPanelShare)
                : StudioPanelLayoutPolicy.MigrateThreePanels(settings.GradePanelShare,
                    settings.AcervoPanelShare, settings.MixerPanelShare);
        if (StudioPanelLayoutPolicy.IsValid(layout))
        {
            LegacyGradeColumn.Width = new GridLength(layout.Grade, GridUnitType.Star);
            LegacyAcervoColumn.Width = new GridLength(layout.Acervo, GridUnitType.Star);
            LegacyMixerColumn.Width = new GridLength(layout.Mixer, GridUnitType.Star);
            LegacyButtonsColumn.Width = new GridLength(layout.Buttons, GridUnitType.Star);
            LegacyCommandsColumn.Width = new GridLength(layout.Commands, GridUnitType.Star);
        }
        LegacyLayoutLocked.IsChecked = settings.PanelLayoutLocked;
        ApplyLegacyLayoutLock();
        ApplyNativeMixerVolumes();
    }

    private void LegacyLayoutMenu_Click(object sender, RoutedEventArgs e)
    {
        if (sender is Button { ContextMenu: { } menu } button)
        {
            menu.PlacementTarget = button;
            menu.IsOpen = true;
        }
    }

    private void LegacyLayoutPreset_Click(object sender, RoutedEventArgs e)
    {
        if (LegacyLayoutLocked.IsChecked == true)
        {
            SetStatus("Destrave o cadeado do layout antes de mudar o tamanho dos painéis.", true);
            return;
        }
        var preset = (sender as MenuItem)?.Tag as string;
        var layout = StudioPanelLayoutPolicy.Preset(preset);
        LegacyGradeColumn.Width = new GridLength(layout.Grade, GridUnitType.Star);
        LegacyAcervoColumn.Width = new GridLength(layout.Acervo, GridUnitType.Star);
        LegacyMixerColumn.Width = new GridLength(layout.Mixer, GridUnitType.Star);
        LegacyButtonsColumn.Width = new GridLength(layout.Buttons, GridUnitType.Star);
        LegacyCommandsColumn.Width = new GridLength(layout.Commands, GridUnitType.Star);
        // Persistir as larguras efetivamente calculadas, não as dimensões do preset anterior.
        UpdateLayout();
        SaveNativeSurface();
        SetStatus("Novo layout aplicado e salvo. Também é possível ajustar pelas divisórias.");
    }

    private void LegacyLayoutLock_Click(object sender, RoutedEventArgs e)
    {
        ApplyLegacyLayoutLock();
        if (_loading) return;
        SaveNativeSurface();
        SetStatus(LegacyLayoutLocked.IsChecked == true
            ? "Painéis travados. A largura será preservada." :
            "Painéis destravados. Arraste as divisórias para ajustar.");
    }

    private void ApplyLegacyLayoutLock()
    {
        var unlocked = LegacyLayoutLocked.IsChecked != true;
        LegacySplitterLeft.IsEnabled = unlocked;
        LegacySplitterRight.IsEnabled = unlocked;
        LegacySplitterButtons.IsEnabled = unlocked;
        LegacySplitterCommands.IsEnabled = unlocked;
        LegacyLayoutLocked.ToolTip = unlocked
            ? "Clique para travar o layout atual" : "Clique para destravar as divisórias";
    }

    private void LegacyColumns_DragCompleted(object sender,
        System.Windows.Controls.Primitives.DragCompletedEventArgs e)
    {
        if (_loading) return;
        SaveNativeSurface();
        SetStatus("Largura dos painéis salva para a próxima abertura.");
    }

    private void ButtonsDeviceCombo_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (_loading) return;
        try
        {
            _quickPadPlayer.OutputDeviceId = ButtonsDeviceCombo.SelectedValue as string;
            SaveNativeSurface();
            SetStatus("Saída dedicada dos botões configurada.");
        }
        catch (Exception ex)
        {
            SetStatus(ex.Message, true);
            _loading = true;
            ButtonsDeviceCombo.SelectedValue = _quickPadPlayer.OutputDeviceId ?? "";
            _loading = false;
        }
    }

    private void ApplyNativeMixerVolumes()
    {
        if (AirVolumeSlider is null || LegacyGradeSlider is null) return;
        _engine.SetVolume(StudioRoute.Air,
            LegacyMuteAir.IsChecked == true ? 0f : (float)AirVolumeSlider.Value / 100);
        _engine.GradeVolume = LegacyMuteGrade.IsChecked == true ? 0f :
            (float)LegacyGradeSlider.Value / 100;
        _engine.SetVolume(StudioRoute.Cue,
            LegacyMuteCue.IsChecked == true ? 0f : (float)CueVolumeSlider.Value / 100);
        _engine.SetVolume(StudioRoute.Auxiliary,
            LegacyMuteAux.IsChecked == true ? 0f : (float)AuxVolumeSlider.Value / 100);
        _quickPadPlayer.Volume = LegacyMuteButtons.IsChecked == true ? 0f :
            (float)LegacyButtonsSlider.Value / 100;
    }

    private void NativeMixerSlider_ValueChanged(object sender, RoutedPropertyChangedEventArgs<double> e)
    {
        if (_loading) return;
        _gradeFadeTimer.Stop();
        _gradeFaded = false;
        LegacyFadeGradeButton.Content = "↘ FADE GRADE";
        ApplyNativeMixerVolumes();
    }

    private void LegacyFadeGradeButton_Click(object sender, RoutedEventArgs e)
    {
        if (_gradeFaded)
        {
            _gradeFadeTimer.Stop();
            _gradeFaded = false;
            ApplyNativeMixerVolumes();
            LegacyFadeGradeButton.Content = "↘ FADE GRADE";
            SetStatus("Volume da grade restaurado ao fader configurado.");
            return;
        }
        _gradeFadeTimer.Stop();
        _gradeFadeSeconds = LegacyFadeDurationCombo.SelectedIndex switch
        {
            0 => 1, 1 => 2, 3 => 5, _ => 3
        };
        _gradeFadeStart = DateTime.UtcNow;
        _gradeFadeInitial = _engine.GradeVolume;
        _gradeFadeTimer.Start();
        SetStatus($"Fade da grade iniciado em {_gradeFadeSeconds:0} segundo(s).");
    }

    private void TickGradeFade()
    {
        var elapsed = (DateTime.UtcNow - _gradeFadeStart).TotalSeconds;
        var progress = Math.Clamp(elapsed / Math.Max(0.1, _gradeFadeSeconds), 0, 1);
        _engine.GradeVolume = (float)(_gradeFadeInitial * Math.Pow(1d - progress, 1.35));
        if (progress < 1) return;
        _gradeFadeTimer.Stop();
        _gradeFaded = true;
        LegacyFadeGradeButton.Content = "↗ RESTAURAR GRADE";
    }

    private void NativeMixerMute_Click(object sender, RoutedEventArgs e)
    {
        if (_loading) return;
        ApplyNativeMixerVolumes();
        SaveNativeSurface();
    }

    private void UpdateNativeAirMeters()
    {
        var peaks = _engine.GetAirPeaks();
        // Fast attack / slower release. The meter is pre-fader: MUTE AR never
        // affects CUE, and even very low AR levels remain visible.
        _vuLeft = Math.Max(Math.Sqrt(peaks.Left) * 100d, _vuLeft * 0.72);
        _vuRight = Math.Max(Math.Sqrt(peaks.Right) * 100d, _vuRight * 0.72);
        LegacyVuLeft.Value = Math.Clamp(_vuLeft, 0d, 100d);
        LegacyVuRight.Value = Math.Clamp(_vuRight, 0d, 100d);
    }

    private void SaveNativeSurface()
    {
        if (_loading) return;
        try
        {
            QuickPadStore.Save(_quickPads);
            var totalPanelWidth = LegacyGradeColumn.ActualWidth +
                LegacyAcervoColumn.ActualWidth + LegacyMixerColumn.ActualWidth +
                LegacyButtonsColumn.ActualWidth + LegacyCommandsColumn.ActualWidth;
            var panelScale = totalPanelWidth > 300 ? 100d / totalPanelWidth : 0;
            NativeMixerSettingsStore.Save(new NativeMixerSettings
            {
                GradeVolume = LegacyGradeSlider.Value,
                ButtonsVolume = LegacyButtonsSlider.Value,
                MuteAir = LegacyMuteAir.IsChecked == true,
                MuteGrade = LegacyMuteGrade.IsChecked == true,
                MuteButtons = LegacyMuteButtons.IsChecked == true,
                MuteCue = LegacyMuteCue.IsChecked == true,
                MuteAux = LegacyMuteAux.IsChecked == true,
                ButtonColumns = QuickPadColumns,
                ButtonsDeviceId = ButtonsDeviceCombo.SelectedValue as string ?? "",
                GradePanelShare = panelScale > 0 ? LegacyGradeColumn.ActualWidth * panelScale : 36,
                AcervoPanelShare = panelScale > 0 ? LegacyAcervoColumn.ActualWidth * panelScale : 28,
                MixerPanelShare = panelScale > 0 ? LegacyMixerColumn.ActualWidth * panelScale : 12,
                ButtonsPanelShare = panelScale > 0 ? LegacyButtonsColumn.ActualWidth * panelScale : 13,
                CommandsPanelShare = panelScale > 0 ? LegacyCommandsColumn.ActualWidth * panelScale : 11,
                PanelLayoutVersion = 3,
                PanelLayoutLocked = LegacyLayoutLocked.IsChecked == true
            });
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            SetStatus("Configuração dos botões não foi salva: " + ex.Message, true);
        }
    }
}
