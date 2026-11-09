from __future__ import annotations
import pathlib
import re
import sys

root = pathlib.Path(sys.argv[1])

# 1) Restaurar exatamente o Editor de Refrão estável da V39.
editor = r'''using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Shapes;
using Catarina.Native.Services;
using NAudio.Wave;

namespace Catarina.Native;

public sealed class AudioCueEditorWindow : Window
{
    private readonly string _path;
    private readonly double _total;
    private readonly Action<TimeSpan, TimeSpan> _preview;
    private readonly Canvas _wave = new();
    private readonly Polygon _shape = new();
    private readonly Line _chorusStartLine = Marker(Brushes.Gold);
    private readonly Line _chorusEndLine = Marker(Brushes.Orange);
    private readonly Line _playStartLine = Marker(Brushes.LightGreen);
    private readonly Line _endLine = Marker(Brushes.IndianRed);
    private readonly Slider _chorusStart;
    private readonly Slider _chorusEnd;
    private readonly Slider _playStart;
    private readonly Slider _endAt;
    private readonly Slider _overlap;
    private readonly CheckBox _fade;
    private readonly TextBlock _summary = new();
    public AudioCueProfile CueResult { get; private set; }
    public AudioTransitionProfile TransitionResult { get; private set; }

    public AudioCueEditorWindow(string path, AudioCueProfile cue, AudioTransitionProfile transition,
        Action<TimeSpan, TimeSpan> preview)
    {
        _path = path; _preview = preview;
        using var reader = new AudioFileReader(path); _total = Math.Max(0.1, reader.TotalTime.TotalSeconds);
        cue = cue.Validated(_total);
        if (cue.ChorusEndSeconds <= cue.ChorusStartSeconds + .1)
            cue = cue with { ChorusStartSeconds = Math.Min(_total * .35, Math.Max(0, _total - 20)), ChorusEndSeconds = Math.Min(_total, Math.Min(_total * .35, Math.Max(0, _total - 20)) + 20) };
        CueResult = cue; TransitionResult = transition.Validated();
        Title = "Editor da música · Refrão e transição"; Width = 980; Height = 720; MinWidth = 760; MinHeight = 600;
        WindowStartupLocation = WindowStartupLocation.CenterOwner; Background = new SolidColorBrush(Color.FromRgb(15,25,37)); Foreground = Brushes.White;

        _chorusStart = SliderFor(cue.ChorusStartSeconds); _chorusEnd = SliderFor(cue.ChorusEndSeconds);
        _playStart = SliderFor(cue.PlayStartSeconds); _endAt = SliderFor(cue.EndAtSeconds <= 0 ? _total : cue.EndAtSeconds);
        _overlap = new Slider { Minimum = 0, Maximum = 10, Value = transition.OverlapSeconds, TickFrequency = .1, IsSnapToTickEnabled = false };
        _fade = new CheckBox { Content = "Usar fade/crossfade nesta música", IsChecked = transition.Fade, Margin = new Thickness(3,8,3,8) };
        foreach (var slider in new[] { _chorusStart, _chorusEnd, _playStart, _endAt, _overlap }) slider.ValueChanged += (_, _) => UpdateMarkers();

        var root = new Grid { Margin = new Thickness(14) };
        root.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto }); root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(250) });
        root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) }); root.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
        var head = new StackPanel();
        head.Children.Add(new TextBlock { Text = System.IO.Path.GetFileNameWithoutExtension(path), FontSize = 21, FontWeight = FontWeights.Bold, Foreground = new SolidColorBrush(Color.FromRgb(126,235,209)) });
        head.Children.Add(new TextBlock { Text = "O MP3 original não é cortado. O sistema salva apenas pontos de execução, refrão e transição.", Foreground = Brushes.LightGray, Margin = new Thickness(0,4,0,10) });
        root.Children.Add(head);

        var waveBorder = new Border { Background = new SolidColorBrush(Color.FromRgb(13,34,50)), CornerRadius = new CornerRadius(8), Padding = new Thickness(8), Margin = new Thickness(0,4,0,8) };
        _wave.ClipToBounds = true; _wave.SizeChanged += (_, _) => DrawWave();
        _shape.Fill = new SolidColorBrush(Color.FromArgb(70,70,207,190)); _shape.Stroke = new SolidColorBrush(Color.FromRgb(102,226,208)); _shape.StrokeThickness = 1.2;
        _wave.Children.Add(_shape); _wave.Children.Add(_chorusStartLine); _wave.Children.Add(_chorusEndLine); _wave.Children.Add(_playStartLine); _wave.Children.Add(_endLine);
        waveBorder.Child = _wave; Grid.SetRow(waveBorder,1); root.Children.Add(waveBorder);

        var controls = new Grid(); controls.ColumnDefinitions.Add(new ColumnDefinition()); controls.ColumnDefinitions.Add(new ColumnDefinition());
        var left = new StackPanel { Margin = new Thickness(0,0,12,0) };
        left.Children.Add(TitleText("REFRÃO")); left.Children.Add(Row("Início do refrão", _chorusStart)); left.Children.Add(Row("Fim do refrão", _chorusEnd));
        var chorusPreview = NewButton("▶ Ouvir refrão"); chorusPreview.Click += (_, _) => PreviewChorus(); left.Children.Add(chorusPreview);
        var right = new StackPanel { Margin = new Thickness(12,0,0,0) };
        right.Children.Add(TitleText("EXECUÇÃO / TRANSIÇÃO INDIVIDUAL")); right.Children.Add(Row("Início útil", _playStart)); right.Children.Add(Row("Fim útil / cortar final", _endAt)); right.Children.Add(Row("Sobreposição", _overlap)); right.Children.Add(_fade);
        var tailPreview = NewButton("▶ Ouvir final útil"); tailPreview.Click += (_, _) => PreviewTail(); right.Children.Add(tailPreview);
        controls.Children.Add(left); Grid.SetColumn(right,1); controls.Children.Add(right); Grid.SetRow(controls,2); root.Children.Add(controls);

        var bottom = new DockPanel { Margin = new Thickness(0,8,0,0) };
        _summary.Foreground = Brushes.LightGray; _summary.VerticalAlignment = VerticalAlignment.Center; bottom.Children.Add(_summary);
        var buttons = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right };
        var cancel = NewButton("Cancelar"); cancel.IsCancel = true; var save = NewButton("Salvar pontos"); save.IsDefault = true; save.Background = new SolidColorBrush(Color.FromRgb(31,103,84)); save.Click += (_, _) => Save();
        buttons.Children.Add(cancel); buttons.Children.Add(save); DockPanel.SetDock(buttons,Dock.Right); bottom.Children.Add(buttons); Grid.SetRow(bottom,3); root.Children.Add(bottom);
        Content = root;
        _ = LoadWaveAsync(); UpdateMarkers();
    }

    private Slider SliderFor(double value) => new() { Minimum = 0, Maximum = _total, Value = Math.Clamp(value,0,_total), Margin = new Thickness(7,3,7,3), IsMoveToPointEnabled = true };
    private static Line Marker(Brush brush) => new() { Stroke = brush, StrokeThickness = 2, Opacity = .9 };
    private static TextBlock TitleText(string text) => new() { Text = text, FontWeight = FontWeights.Bold, Foreground = new SolidColorBrush(Color.FromRgb(139,218,200)), Margin = new Thickness(3,6,3,7) };
    private static Button NewButton(string text) => new() { Content = text, Padding = new Thickness(10,6,10,6), Margin = new Thickness(3), MinWidth = 110 };
    private static FrameworkElement Row(string label, Slider slider) { var p=new StackPanel{Margin=new Thickness(3,2,3,2)}; p.Children.Add(new TextBlock{Text=label,Foreground=Brushes.LightGray}); p.Children.Add(slider); return p; }

    private void NormalizeValues()
    {
        if (_chorusEnd.Value < _chorusStart.Value + .2) _chorusEnd.Value = Math.Min(_total, _chorusStart.Value + .2);
        if (_endAt.Value < _playStart.Value + .2) _endAt.Value = Math.Min(_total, _playStart.Value + .2);
    }

    private void UpdateMarkers()
    {
        NormalizeValues(); var w=_wave.ActualWidth; var h=_wave.ActualHeight;
        if (w > 0) { SetLine(_chorusStartLine,_chorusStart.Value,w,h); SetLine(_chorusEndLine,_chorusEnd.Value,w,h); SetLine(_playStartLine,_playStart.Value,w,h); SetLine(_endLine,_endAt.Value,w,h); }
        _summary.Text = $"Refrão {_chorusStart.Value:0.0}s → {_chorusEnd.Value:0.0}s · execução {_playStart.Value:0.0}s → {_endAt.Value:0.0}s · transição {_overlap.Value:0.0}s";
    }
    private void SetLine(Line line,double seconds,double width,double height){ var x=seconds/_total*width; line.X1=line.X2=x; line.Y1=0; line.Y2=height; }
    private async Task LoadWaveAsync(){ var peaks=await Task.Run(()=>ReadPeaks(_path,360)); _peaks=peaks; DrawWave(); }
    private double[] _peaks=[];
    private static double[] ReadPeaks(string path,int buckets){ using var r=new AudioFileReader(path); var p=new double[buckets]; var b=new float[4096]; long offset=0; var total=Math.Max(1L,r.Length/sizeof(float)); int n; while((n=r.Read(b.AsSpan()))>0){ for(var i=0;i<n;i++){ var k=(int)Math.Min(buckets-1,(offset+i)*buckets/total); p[k]=Math.Max(p[k],Math.Abs(b[i])); } offset+=n;} return p; }
    private void DrawWave(){ var w=_wave.ActualWidth; var h=_wave.ActualHeight; if(w<=0||h<=0||_peaks.Length==0)return; var pts=new PointCollection(_peaks.Length*2); var max=Math.Max(.001,_peaks.Max()); for(int i=0;i<_peaks.Length;i++){var x=i*w/Math.Max(1,_peaks.Length-1);var a=Math.Pow(_peaks[i]/max,.65)*h*.32;pts.Add(new Point(x,h/2-a));} for(int i=_peaks.Length-1;i>=0;i--){var x=i*w/Math.Max(1,_peaks.Length-1);var a=Math.Pow(_peaks[i]/max,.65)*h*.32;pts.Add(new Point(x,h/2+a));} _shape.Points=pts; UpdateMarkers(); }
    private void PreviewChorus(){ NormalizeValues(); _preview(TimeSpan.FromSeconds(_chorusStart.Value),TimeSpan.FromSeconds(Math.Max(.2,_chorusEnd.Value-_chorusStart.Value))); }
    private void PreviewTail(){ NormalizeValues(); var start=Math.Max(_playStart.Value,_endAt.Value-12); _preview(TimeSpan.FromSeconds(start),TimeSpan.FromSeconds(Math.Max(.2,_endAt.Value-start))); }
    private void Save(){ NormalizeValues(); CueResult=new AudioCueProfile{ChorusStartSeconds=_chorusStart.Value,ChorusEndSeconds=_chorusEnd.Value,PlayStartSeconds=_playStart.Value,EndAtSeconds=_endAt.Value}.Validated(_total); TransitionResult=new AudioTransitionProfile{Mode=TransitionResult.Mode,OverlapSeconds=_overlap.Value,SilenceThresholdDb=TransitionResult.SilenceThresholdDb,AnalysisWindowSeconds=TransitionResult.AnalysisWindowSeconds,Fade=_fade.IsChecked==true,ProtectSpeechTail=TransitionResult.ProtectSpeechTail}.Validated(); DialogResult=true; }
}
'''
(root / "AudioCueEditorWindow.cs").write_text(editor, encoding="utf-8")

# 2) Restaurar o fluxo Ouvir/Stop da grade exatamente como na V39.
main_file = root / "MainWindow.xaml.cs"
main = main_file.read_text(encoding="utf-8")

card_pattern = re.compile(
    r'''    private void OperationalCardPreviewButton_Click\(object sender, RoutedEventArgs e\)\n    \{.*?\n    \}\n\n    private void OperationalCardMoveUpButton_Click''',
    re.S
)
card_replacement = r'''    private void OperationalCardPreviewButton_Click(object sender, RoutedEventArgs e)
    {
        if (SelectOperationalCard(sender)) PreviewSelectedOperationalAudio();
    }

    private void OperationalCardMoveUpButton_Click'''
main, count = card_pattern.subn(card_replacement, main, count=1)
if count != 1:
    raise SystemExit("Não foi possível restaurar OperationalCardPreviewButton_Click da V39")

preview_pattern = re.compile(
    r'''    private void PreviewSelectedOperationalAudio\(\)\n    \{.*?\n    private void OperationalPreviewChorusButton_Click''',
    re.S
)
preview_replacement = r'''    private void PreviewSelectedOperationalAudio()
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
            if (string.Equals(_operationalPreviewPath, path,
                    StringComparison.OrdinalIgnoreCase) && _engine.CueProgress.Active)
            {
                _engine.StopPreview();
                _operationalPreviewPath = null;
                SetStatus("Pré-escuta interrompida (canal CUE).");
            }
            else
            {
                _engine.Preview(path);
                _operationalPreviewPath = path;
                SetStatus("Pré-escuta: " + selected.Title + " (somente canal CUE).");
            }
            RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
        }
        catch (Exception ex) { SetStatus("Pré-escuta indisponível: " + ex.Message, true); }
    }

    private void OperationalPreviewChorusButton_Click'''
main, count = preview_pattern.subn(preview_replacement, main, count=1)
if count != 1:
    raise SystemExit("Não foi possível restaurar PreviewSelectedOperationalAudio da V39")


# CUE operacional: um único comando CUE/STOP no botão direito.
# Não toca no AR e evita a corrida do WASAPI logo após o Play().
main = main.replace(
    '''    private string? _operationalPreviewPath;''',
    '''    private string? _operationalPreviewPath;
    private DateTime _operationalPreviewStartedAt = DateTime.MinValue;
    private IReadOnlyList<OperationalScheduleRow>? _operationalBrowseRows;
    private IReadOnlyList<PlannedAudioRow> _operationalBrowsePlanRows = [];''',
    1
)

progress_old = '''        if (!preview.Active && _operationalPreviewPath is not null)
        {
            _operationalPreviewPath = null;
            RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
        }'''
progress_new = '''        if (!preview.Active && _operationalPreviewPath is not null &&
            (DateTime.UtcNow - _operationalPreviewStartedAt).TotalMilliseconds > 900)
        {
            _operationalPreviewPath = null;
            RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
        }'''
if progress_old not in main:
    raise SystemExit("Trecho de atualização do CUE não encontrado")
main = main.replace(progress_old, progress_new, 1)

toggle_method = r'''
    private void OperationalCueToggle_Click(object sender, RoutedEventArgs e)
    {
        var selected = SelectedOperationalRow();
        if (selected is null)
        {
            SetStatus("Selecione um áudio na grade para CUE.", true);
            return;
        }

        var path = selected.QueuedItem?.Path ?? selected.PlannedItem?.AudioPath;
        if (string.IsNullOrWhiteSpace(path) || !File.Exists(path))
        {
            SetStatus("Este item não possui MP3/WAV disponível para CUE.", true);
            return;
        }

        try
        {
            var sameItem = string.Equals(_operationalPreviewPath, path,
                StringComparison.OrdinalIgnoreCase);
            var cue = _engine.CueProgress;
            var startingNow = (DateTime.UtcNow - _operationalPreviewStartedAt)
                .TotalMilliseconds <= 900;

            // Mesmo comando: se este item está tocando (ou acabou de iniciar), STOP.
            if (sameItem && (cue.Active || startingNow))
            {
                _engine.StopPreview();
                _operationalPreviewPath = null;
                _operationalPreviewStartedAt = DateTime.MinValue;
                RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
                SetStatus("CUE parado.");
                return;
            }

            // Outro item: encerra a prévia anterior e inicia esta no CUE.
            _engine.StopPreview();

            var cueDevice = CueDeviceCombo?.SelectedValue as string;
            if (!string.IsNullOrWhiteSpace(cueDevice) &&
                !string.Equals(_engine.GetOutput(StudioRoute.Cue), cueDevice,
                    StringComparison.OrdinalIgnoreCase))
                _engine.SetOutput(StudioRoute.Cue, cueDevice);

            var cueVolume = LegacyMuteCue?.IsChecked == true
                ? 0f : (float)Math.Clamp(CueVolumeSlider?.Value ?? 100, 0, 100) / 100f;
            _engine.SetVolume(StudioRoute.Cue, cueVolume);

            _engine.Preview(path);
            _operationalPreviewPath = path;
            _operationalPreviewStartedAt = DateTime.UtcNow;
            RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
            SetStatus("CUE: " + selected.Title);
        }
        catch (Exception ex)
        {
            try { _engine.StopPreview(); } catch { }
            _operationalPreviewPath = null;
            _operationalPreviewStartedAt = DateTime.MinValue;
            SetStatus("CUE indisponível: " + ex.Message, true);
        }
    }

    private void OperationalScheduleGrid_PreviewMouseRightButtonDown(object sender, MouseButtonEventArgs e)
    {
        var row = ItemsControl.ContainerFromElement(
            OperationalScheduleGrid, e.OriginalSource as DependencyObject) as DataGridRow;
        if (row?.Item is not OperationalScheduleRow selected) return;
        OperationalScheduleGrid.SelectedItem = selected;
        _selectedOperationalKey = selected.Key;
        _lastOperationalInteraction = DateTime.Now;
    }

'''
if "private void OperationalCueToggle_Click" not in main:
    anchor = "    private void OperationalCardMoveUpButton_Click"
    pos = main.find(anchor)
    if pos < 0:
        raise SystemExit("Ponto de inserção do CUE/STOP não encontrado")
    main = main[:pos] + toggle_method + main[pos:]


# IR PARA histórico + INICIAR DAQUI, sem alterar a regra automática do relógio.
go_to_old = r'''    private void OperationalGoToTimeButton_Click(object sender, RoutedEventArgs e)
    {
        _lastOperationalInteraction = DateTime.Now;
        var now = DateTime.Now;

        var dialog = new Window
        {
            Title = "Ir para...",
            Owner = this,
            WindowStartupLocation = WindowStartupLocation.CenterOwner,
            SizeToContent = SizeToContent.WidthAndHeight,
            ResizeMode = ResizeMode.NoResize,
            ShowInTaskbar = false,
            Background = new SolidColorBrush(Color.FromRgb(24, 34, 36)),
            Foreground = Brushes.White
        };

        var root = new StackPanel { Margin = new Thickness(16), MinWidth = 330 };
        root.Children.Add(new TextBlock
        {
            Text = "Escolha a data e o horário da programação:",
            FontWeight = FontWeights.SemiBold,
            Margin = new Thickness(0, 0, 0, 10)
        });

        var datePicker = new DatePicker
        {
            SelectedDate = now.Date,
            DisplayDateStart = now.Date.AddDays(-1),
            DisplayDateEnd = now.Date.AddDays(2),
            Margin = new Thickness(0, 0, 0, 10)
        };
        root.Children.Add(datePicker);

        var timeRow = new StackPanel { Orientation = Orientation.Horizontal };
        var hourBox = new ComboBox { Width = 76, SelectedIndex = now.Hour };
        for (var hour = 0; hour < 24; hour++) hourBox.Items.Add(hour.ToString("00"));
        var minuteBox = new ComboBox { Width = 76, Margin = new Thickness(8, 0, 0, 0) };
        for (var minute = 0; minute < 60; minute += 5) minuteBox.Items.Add(minute.ToString("00"));
        minuteBox.SelectedIndex = Math.Clamp((int)Math.Round(now.Minute / 5d), 0, 11);
        timeRow.Children.Add(hourBox);
        timeRow.Children.Add(new TextBlock
        {
            Text = ":",
            VerticalAlignment = VerticalAlignment.Center,
            FontSize = 18,
            Margin = new Thickness(8, 0, 0, 0)
        });
        timeRow.Children.Add(minuteBox);
        root.Children.Add(timeRow);

        root.Children.Add(new TextBlock
        {
            Text = "A playlist irá ao primeiro item nesse horário ou ao próximo disponível.",
            Foreground = new SolidColorBrush(Color.FromRgb(170, 190, 190)),
            FontSize = 11,
            TextWrapping = TextWrapping.Wrap,
            Margin = new Thickness(0, 10, 0, 12)
        });

        var buttons = new StackPanel
        {
            Orientation = Orientation.Horizontal,
            HorizontalAlignment = HorizontalAlignment.Right
        };
        var cancel = new Button { Content = "Cancelar", MinWidth = 82, Margin = new Thickness(0, 0, 8, 0) };
        var go = new Button { Content = "Ir para", MinWidth = 92, IsDefault = true };
        cancel.Click += (_, _) => dialog.DialogResult = false;
        go.Click += (_, _) => dialog.DialogResult = true;
        buttons.Children.Add(cancel);
        buttons.Children.Add(go);
        root.Children.Add(buttons);
        dialog.Content = root;

        if (dialog.ShowDialog() != true || datePicker.SelectedDate is not DateTime date) return;
        var hourValue = hourBox.SelectedItem?.ToString() ?? now.Hour.ToString("00");
        var minuteValue = minuteBox.SelectedItem?.ToString() ?? "00";
        if (!int.TryParse(hourValue, out var selectedHour) ||
            !int.TryParse(minuteValue, out var selectedMinute)) return;

        var targetTime = date.Date.AddHours(selectedHour).AddMinutes(selectedMinute);
        GoToOperationalTime(targetTime);
    }

    private void GoToOperationalTime(DateTime targetTime)
    {
        if (OperationalScheduleGrid.ItemsSource is not IEnumerable<OperationalScheduleRow> source)
        {
            SetStatus("A playlist ainda não está disponível.", true);
            return;
        }

        var rows = source.Where(row => row.State != "ESPACAMENTO").ToArray();
        if (rows.Length == 0)
        {
            SetStatus("A playlist está vazia.", true);
            return;
        }

        var candidates = rows
            .Select((row, index) => new { row, index, moment = OperationalRowMoment(row, targetTime) })
            .Where(x => x.moment.HasValue)
            .ToArray();
        if (candidates.Length == 0)
        {
            SetStatus("Não encontrei horários navegáveis nessa projeção da playlist.", true);
            return;
        }

        var chosen = candidates
            .Where(x => x.moment!.Value >= targetTime)
            .OrderBy(x => x.moment)
            .FirstOrDefault() ?? candidates.OrderByDescending(x => x.moment).First();

        OperationalScheduleGrid.SelectedItem = chosen.row;
        _selectedOperationalKey = chosen.row.Key;
        _lastOperationalInteraction = DateTime.Now;

        var viewer = FindTimelineScrollViewer(OperationalScheduleGrid);
        if (viewer?.CanContentScroll == true)
        {
            var offset = Math.Max(0, chosen.index - 2);
            var available = Math.Max(0, viewer.ExtentHeight - viewer.ViewportHeight);
            viewer.ScrollToVerticalOffset(Math.Min(offset, available));
        }
        else
        {
            OperationalScheduleGrid.ScrollIntoView(chosen.row);
        }

        var foundAt = chosen.moment!.Value;
        SetStatus($"Ir para: {targetTime:dd/MM HH:mm} · posicionado em {foundAt:dd/MM HH:mm}.");
    }
'''

go_to_new = r'''    private async void OperationalGoToTimeButton_Click(object sender, RoutedEventArgs e)
    {
        _lastOperationalInteraction = DateTime.Now;
        var now = DateTime.Now;
        var action = "";

        var dialog = new Window
        {
            Title = "Ir para...",
            Owner = this,
            WindowStartupLocation = WindowStartupLocation.CenterOwner,
            SizeToContent = SizeToContent.WidthAndHeight,
            ResizeMode = ResizeMode.NoResize,
            ShowInTaskbar = false,
            Background = new SolidColorBrush(Color.FromRgb(24, 34, 36)),
            Foreground = Brushes.White
        };

        var root = new StackPanel { Margin = new Thickness(16), MinWidth = 390 };
        root.Children.Add(new TextBlock
        {
            Text = "Escolha qualquer ponto da programação, inclusive horários que já passaram:",
            FontWeight = FontWeights.SemiBold,
            TextWrapping = TextWrapping.Wrap,
            Margin = new Thickness(0, 0, 0, 10)
        });

        var datePicker = new DatePicker
        {
            SelectedDate = now.Date,
            Margin = new Thickness(0, 0, 0, 10)
        };
        root.Children.Add(datePicker);

        var timeRow = new StackPanel { Orientation = Orientation.Horizontal };
        var hourBox = new ComboBox { Width = 76, SelectedIndex = now.Hour };
        for (var hour = 0; hour < 24; hour++) hourBox.Items.Add(hour.ToString("00"));
        var minuteBox = new ComboBox { Width = 76, Margin = new Thickness(8, 0, 0, 0) };
        for (var minute = 0; minute < 60; minute += 5) minuteBox.Items.Add(minute.ToString("00"));
        minuteBox.SelectedIndex = Math.Clamp((int)Math.Round(now.Minute / 5d), 0, 11);
        timeRow.Children.Add(hourBox);
        timeRow.Children.Add(new TextBlock
        {
            Text = ":",
            VerticalAlignment = VerticalAlignment.Center,
            FontSize = 18,
            Margin = new Thickness(8, 0, 0, 0)
        });
        timeRow.Children.Add(minuteBox);
        root.Children.Add(timeRow);

        root.Children.Add(new TextBlock
        {
            Text = "IR PARA apenas navega. INICIAR DAQUI aparece somente com o AR totalmente parado " +
                   "e reposiciona manualmente a execução no bloco escolhido.",
            Foreground = new SolidColorBrush(Color.FromRgb(170, 190, 190)),
            FontSize = 11,
            TextWrapping = TextWrapping.Wrap,
            Margin = new Thickness(0, 10, 0, 12)
        });

        var buttons = new StackPanel
        {
            Orientation = Orientation.Horizontal,
            HorizontalAlignment = HorizontalAlignment.Right
        };
        var cancel = new Button { Content = "Cancelar", MinWidth = 82, Margin = new Thickness(0, 0, 8, 0) };
        var go = new Button { Content = "Ir para", MinWidth = 92, IsDefault = true, Margin = new Thickness(0, 0, 8, 0) };
        var start = new Button
        {
            Content = "▶ INICIAR DAQUI",
            MinWidth = 132,
            IsEnabled = !_engine.IsPlaying && !_engine.IsPaused,
            Background = new SolidColorBrush(Color.FromRgb(32, 103, 84))
        };
        cancel.Click += (_, _) => dialog.DialogResult = false;
        go.Click += (_, _) => { action = "go"; dialog.DialogResult = true; };
        start.Click += (_, _) => { action = "start"; dialog.DialogResult = true; };
        buttons.Children.Add(cancel);
        buttons.Children.Add(go);
        buttons.Children.Add(start);
        root.Children.Add(buttons);
        dialog.Content = root;

        if (dialog.ShowDialog() != true || datePicker.SelectedDate is not DateTime date) return;
        var hourValue = hourBox.SelectedItem?.ToString() ?? now.Hour.ToString("00");
        var minuteValue = minuteBox.SelectedItem?.ToString() ?? "00";
        if (!int.TryParse(hourValue, out var selectedHour) ||
            !int.TryParse(minuteValue, out var selectedMinute)) return;

        var targetTime = date.Date.AddHours(selectedHour).AddMinutes(selectedMinute);
        await GoToOperationalTimeAsync(targetTime, action == "start");
    }

    private async Task GoToOperationalTimeAsync(DateTime targetTime, bool startFromHere)
    {
        try
        {
            var planRows = await LoadOperationalBrowseRowsAsync(targetTime.Date);
            if (planRows.Count == 0)
            {
                SetStatus($"Não encontrei programação TXT para {targetTime:dd/MM}.", true);
                return;
            }

            var browse = OperationalScheduleProjection.Create(null, [], planRows,
                currentTime: null).Select(row =>
            {
                if (row.PlannedItem is { } planned && planned.ScheduledAt < DateTime.Now)
                    return row with { State = "PASSADO" };
                return row;
            }).ToArray();

            _operationalBrowsePlanRows = planRows;
            _operationalBrowseRows = browse;
            _operationalScheduleSignature = "";
            RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());

            var candidates = browse
                .Select((row, index) => new { row, index, moment = OperationalRowMoment(row, targetTime) })
                .Where(x => x.moment.HasValue)
                .ToArray();
            if (candidates.Length == 0)
            {
                SetStatus("Não encontrei horários navegáveis para a data escolhida.", true);
                return;
            }

            var chosen = candidates
                .Where(x => x.moment!.Value >= targetTime)
                .OrderBy(x => x.moment)
                .ThenBy(x => x.row.Source == "MAPA" ? 0 : 1)
                .FirstOrDefault() ?? candidates.OrderByDescending(x => x.moment).First();

            OperationalScheduleGrid.SelectedItem = chosen.row;
            _selectedOperationalKey = chosen.row.Key;
            _lastOperationalInteraction = DateTime.Now;

            var viewer = FindTimelineScrollViewer(OperationalScheduleGrid);
            if (viewer?.CanContentScroll == true)
            {
                var offset = Math.Max(0, chosen.index - 2);
                var available = Math.Max(0, viewer.ExtentHeight - viewer.ViewportHeight);
                viewer.ScrollToVerticalOffset(Math.Min(offset, available));
            }
            else OperationalScheduleGrid.ScrollIntoView(chosen.row);

            if (startFromHere)
                await StartOperationalFromHereAsync(chosen.row);
            else
                SetStatus($"Ir para: {targetTime:dd/MM HH:mm} · mostrando {chosen.moment!.Value:dd/MM HH:mm}. " +
                    "CENTRALIZAR volta ao ponto atual.");
        }
        catch (Exception ex)
        {
            SetStatus("Não foi possível abrir esse ponto da programação: " + ex.Message, true);
        }
    }

    private async Task<IReadOnlyList<PlannedAudioRow>> LoadOperationalBrowseRowsAsync(DateTime day)
    {
        var gradeFolder = _txtGradeFolder;
        var mapFolder = _txtMapFolder;
        var catalogFile = _catalogFile;
        var libraryFolder = _libraryFolder;
        var hourBank = _hourBankFolder;

        return await Task.Run(() =>
        {
            var plan = ReadOnlyTxtPlanReader.ReadStationSources(gradeFolder, mapFolder, day.Date);
            var catalog = File.Exists(catalogFile)
                ? _catalogCache.Get(catalogFile, mapFolder, libraryFolder) : null;
            var blocks = plan.Blocks.Select(original =>
            {
                var block = _operatorJournal.Apply(original, gradeFolder, mapFolder);
                if (catalog is null) return block;
                var info = catalog.Resolve(block.Codes);
                return block with { Resolution = info.Summary, ResolutionDetails = info.Details };
            }).OrderBy(x => x.ScheduledAt)
              .ThenBy(x => x.Source == "MAPA" ? 0 : 1).ToArray();

            Func<string, CodePreview>? resolver = catalog is null ? null : catalog.Resolve;
            Func<PlannedTxtBlock, BlockPreparation>? prepare = catalog is null ? null :
                block => catalog.PrepareTestBlock(block, allowHardStart: true, clockFolder: hourBank);
            return (IReadOnlyList<PlannedAudioRow>)PlannedAudioProjection.Create(blocks, resolver, prepare);
        });
    }

    private async Task StartOperationalFromHereAsync(OperationalScheduleRow selected)
    {
        if (_engine.IsPlaying || _engine.IsPaused)
        {
            SetStatus("INICIAR DAQUI exige a playlist totalmente parada, não pausada.", true);
            return;
        }
        if (selected.PlannedItem is not { } planned)
        {
            SetStatus("Selecione um item de GRADE/MAPA para iniciar dali.", true);
            return;
        }
        if (!File.Exists(_catalogFile))
        {
            SetStatus("Vincule o cadastro.json antes de usar INICIAR DAQUI.", true);
            return;
        }

        var block = planned.Block;
        var catalog = _catalogCache.Get(_catalogFile, _txtMapFolder, _libraryFolder);
        var generated = await TtsCommandStore.PrepareCodesAsync(block.Codes,
            AutomaticTtsCheckbox.IsChecked == true, block);
        var prepared = MissingAudioBlockPolicy.Recover(catalog.PrepareTestBlock(block,
            allowHardStart: true, clockFolder: _hourBankFolder, generatedTts: generated));
        if (!prepared.IsReady)
        {
            MessageBox.Show(this, "Não foi possível iniciar deste bloco:\n\n" + prepared.Error,
                "INICIAR DAQUI", MessageBoxButton.OK, MessageBoxImage.Warning);
            return;
        }

        // O operador está explicitamente sobrescrevendo o relógio neste primeiro
        // bloco. Mantemos BlockKey/Source para a interface, mas a janela temporal
        // não pode descartar o bloco antes do PLAY.
        foreach (var item in prepared.Items)
        {
            item.OperatorStartOverride = true;
            item.IsHardSchedule = false;
            item.ValidUntil = null;
        }

        var startAt = block.ScheduledAt;
        var resetBlocks = _mainAllBlocks
            .Concat(_operationalBrowsePlanRows.Select(row => row.Block))
            .Where(item => item.ScheduledAt >= startAt)
            .GroupBy(ManualBatchPreparationPlanner.Key, StringComparer.OrdinalIgnoreCase)
            .Select(group => group.First()).ToArray();
        var resetBlockKeys = resetBlocks.Select(ManualBatchPreparationPlanner.Key)
            .ToHashSet(StringComparer.OrdinalIgnoreCase);
        _preparedKeys.RemoveWhere(key => resetBlockKeys.Contains(key));
        _hardStartInProgress.RemoveWhere(key => resetBlockKeys.Contains(key));

        var resetRowKeys = _mainAllRows
            .Concat(_operationalBrowsePlanRows)
            .Where(row => row.ScheduledAt >= startAt)
            .Select(TimelineExecutionProjection.RowKey)
            .ToHashSet(StringComparer.OrdinalIgnoreCase);
        _airedTimelineRows.RemoveWhere(key => resetRowKeys.Contains(key));
        _currentTimelineRowKey = null;

        _engine.RestoreQueue(prepared.Items);
        _preparedKeys.Add(ManualBatchPreparationPlanner.Key(block));
        _operationalBrowseRows = null;
        _operationalBrowsePlanRows = [];
        _operationalScheduleSignature = "";
        _selectedOperationalKey = null;
        SaveSession();
        RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());

        _engine.Play();
        SetStatus($"INICIAR DAQUI: {block.Source} {block.ScheduledAt:dd/MM HH:mm} iniciado manualmente. " +
            "A sequência seguinte volta a seguir a programação.");
    }
'''

if go_to_old not in main:
    raise SystemExit("Trecho IR PARA original não encontrado")
main = main.replace(go_to_old, go_to_new, 1)

# Browse mode must survive timer refreshes until CENTRALIZAR / INICIAR DAQUI.
refresh_old = '''        var allRows = OperationalScheduleProjection.Create(onAir, displayQueue, _mainAllRows,
            _airedTimelineRows, _currentTimelineRowKey, DateTime.Now, _playedHistory,
            _currentAirStartedAt, _operatorSuppressedPlanKeys,
            _engine.ActivePauseSnapshot());'''
refresh_new = '''        var allRows = _operationalBrowseRows ??
            OperationalScheduleProjection.Create(onAir, displayQueue, _mainAllRows,
                _airedTimelineRows, _currentTimelineRowKey, DateTime.Now, _playedHistory,
                _currentAirStartedAt, _operatorSuppressedPlanKeys,
                _engine.ActivePauseSnapshot());'''
if refresh_old not in main:
    raise SystemExit("RefreshOperationalSchedule não encontrado")
main = main.replace(refresh_old, refresh_new, 1)

follow_old = '''    private void FollowOperationalAir(bool force)
    {
        if (OperationalScheduleGrid is null || _operationalDragging || _airSeeking ||
            OperationalScheduleGrid.ActualHeight <= 0) return;'''
follow_new = '''    private void FollowOperationalAir(bool force)
    {
        if (!force && _operationalBrowseRows is not null) return;
        if (OperationalScheduleGrid is null || _operationalDragging || _airSeeking ||
            OperationalScheduleGrid.ActualHeight <= 0) return;'''
if follow_old not in main:
    raise SystemExit("FollowOperationalAir não encontrado")
main = main.replace(follow_old, follow_new, 1)

center_old = '''    private void OperationalGoToAirButton_Click(object sender, RoutedEventArgs e)
    {
        var first = (OperationalScheduleGrid.ItemsSource as IEnumerable<OperationalScheduleRow>)?'''
center_new = '''    private void OperationalGoToAirButton_Click(object sender, RoutedEventArgs e)
    {
        if (_operationalBrowseRows is not null)
        {
            _operationalBrowseRows = null;
            _operationalBrowsePlanRows = [];
            _operationalScheduleSignature = "";
            RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
        }
        var first = (OperationalScheduleGrid.ItemsSource as IEnumerable<OperationalScheduleRow>)?'''
if center_old not in main:
    raise SystemExit("Centralizar operacional não encontrado")
main = main.replace(center_old, center_new, 1)


# Acesso Rápido arrastável: soltar uma pasta na grade sorteia 1 áudio e fixa o resultado.
quick_drag_fields_old = '''    private IReadOnlyList<OperationalScheduleRow>? _operationalBrowseRows;
    private IReadOnlyList<PlannedAudioRow> _operationalBrowsePlanRows = [];'''
quick_drag_fields_new = '''    private IReadOnlyList<OperationalScheduleRow>? _operationalBrowseRows;
    private IReadOnlyList<PlannedAudioRow> _operationalBrowsePlanRows = [];
    private Point _quickFolderDragStart;
    private string? _quickFolderDragPath;
    private bool _quickFolderDragPerformed;'''
if quick_drag_fields_old not in main:
    raise SystemExit("Campos de navegação operacional para drag do Acesso Rápido não encontrados")
main = main.replace(quick_drag_fields_old, quick_drag_fields_new, 1)

quick_click_old = '''    private void LegacyFolderShortcutButton_Click(object sender, RoutedEventArgs e)
    {
        if (sender is FrameworkElement { Tag: string folder })
            _ = NavigateLegacyAcervoAsync(folder);
    }'''
quick_click_new = '''    private void LegacyFolderShortcutButton_Click(object sender, RoutedEventArgs e)
    {
        if (_quickFolderDragPerformed)
        {
            _quickFolderDragPerformed = false;
            e.Handled = true;
            return;
        }

        if (sender is FrameworkElement { Tag: string folder })
            _ = NavigateLegacyAcervoAsync(folder);
    }

    private void LegacyFolderShortcutButton_PreviewMouseLeftButtonDown(object sender, MouseButtonEventArgs e)
    {
        if (sender is not FrameworkElement { Tag: string folder } || !Directory.Exists(folder))
            return;

        _quickFolderDragPath = folder;
        _quickFolderDragStart = e.GetPosition(sender as IInputElement);
        _quickFolderDragPerformed = false;
    }

    private void LegacyFolderShortcutButton_PreviewMouseMove(object sender, MouseEventArgs e)
    {
        if (e.LeftButton != MouseButtonState.Pressed ||
            sender is not FrameworkElement element ||
            string.IsNullOrWhiteSpace(_quickFolderDragPath) ||
            !Directory.Exists(_quickFolderDragPath))
            return;

        var position = e.GetPosition(element);
        if (Math.Abs(position.X - _quickFolderDragStart.X) < SystemParameters.MinimumHorizontalDragDistance &&
            Math.Abs(position.Y - _quickFolderDragStart.Y) < SystemParameters.MinimumVerticalDragDistance)
            return;

        var folder = _quickFolderDragPath;
        _quickFolderDragPath = null;
        _quickFolderDragPerformed = true;

        var data = new DataObject();
        data.SetData("Catarina.QuickFolderPath", folder);
        DragDrop.DoDragDrop(element, data, DragDropEffects.Copy);
    }'''
if quick_click_old not in main:
    raise SystemExit("Clique da pasta do Acesso Rápido não encontrado")
main = main.replace(quick_click_old, quick_click_new, 1)

drag_over_old = '''            else if (e.Data.GetDataPresent(typeof(PauseMarkerDrag))) e.Effects = DragDropEffects.Copy;
            else if (e.Data.GetData(typeof(ReadingItem)) is ReadingItem) e.Effects = DragDropEffects.Copy;'''
drag_over_new = '''            else if (e.Data.GetDataPresent(typeof(PauseMarkerDrag))) e.Effects = DragDropEffects.Copy;
            else if (e.Data.GetData("Catarina.QuickFolderPath") is string quickFolder &&
                     Directory.Exists(quickFolder))
                e.Effects = (target is null || target.CanEditQueue)
                    ? DragDropEffects.Copy : DragDropEffects.None;
            else if (e.Data.GetData(typeof(ReadingItem)) is ReadingItem) e.Effects = DragDropEffects.Copy;'''
if drag_over_old not in main:
    raise SystemExit("DragOver da grade não encontrado para pasta do Acesso Rápido")
main = main.replace(drag_over_old, drag_over_new, 1)

drop_sig_old = '''    private void OperationalScheduleGrid_Drop(object sender, DragEventArgs e)'''
drop_sig_new = '''    private async void OperationalScheduleGrid_Drop(object sender, DragEventArgs e)'''
if drop_sig_old not in main:
    raise SystemExit("Drop da grade não encontrado")
main = main.replace(drop_sig_old, drop_sig_new, 1)

drop_audio_old = '''        else if (e.Data.GetData(typeof(QueueEntry)) is QueueEntry audio)
        {
            if (CanDropAcrossOperationalCategories(null, target, audio)) AddLibraryAudio(audio, ResolveInsertionAfterId(target));
            else SetStatus("Inserção bloqueada pelas permissões de categoria em Ajustes > Programação.", true);
        }'''
drop_audio_new = '''        else if (e.Data.GetData("Catarina.QuickFolderPath") is string quickFolder &&
                 Directory.Exists(quickFolder))
        {
            SetStatus("Sorteando áudio da pasta " + Path.GetFileName(quickFolder) + "…");
            try
            {
                var picked = await Task.Run(() =>
                {
                    try
                    {
                        var candidates = Directory.EnumerateFiles(quickFolder, "*.*",
                                SearchOption.AllDirectories)
                            .Where(file => AudioExtensions.Contains(Path.GetExtension(file)))
                            .ToArray();
                        if (candidates.Length == 0) return null;
                        return candidates[Random.Shared.Next(candidates.Length)];
                    }
                    catch
                    {
                        return null;
                    }
                });

                if (string.IsNullOrWhiteSpace(picked) || !File.Exists(picked))
                {
                    SetStatus("Nenhum MP3/WAV encontrado na pasta " +
                        Path.GetFileName(quickFolder) + ".", true);
                }
                else
                {
                    var randomAudio = QueueEntry.FromFile(picked);
                    if (CanDropAcrossOperationalCategories(null, target, randomAudio))
                    {
                        AddLibraryAudio(randomAudio, ResolveInsertionAfterId(target));
                        SetStatus("🎲 " + Path.GetFileName(quickFolder) + ": " +
                            randomAudio.Title + " · sorteado e fixado na grade.");
                    }
                    else
                    {
                        SetStatus("Inserção bloqueada pelas permissões de categoria em Ajustes > Programação.", true);
                    }
                }
            }
            catch (Exception ex)
            {
                SetStatus("Não foi possível sortear a pasta: " + ex.Message, true);
            }
        }
        else if (e.Data.GetData(typeof(QueueEntry)) is QueueEntry audio)
        {
            if (CanDropAcrossOperationalCategories(null, target, audio)) AddLibraryAudio(audio, ResolveInsertionAfterId(target));
            else SetStatus("Inserção bloqueada pelas permissões de categoria em Ajustes > Programação.", true);
        }'''
if drop_audio_old not in main:
    raise SystemExit("Trecho de inserção de áudio no Drop não encontrado")
main = main.replace(drop_audio_old, drop_audio_new, 1)

main_file.write_text(main, encoding="utf-8")

# 3) Manter somente a correção já aprovada do Acesso Rápido.
xaml_file = root / "MainWindow.xaml"
xaml = xaml_file.read_text(encoding="utf-8")
quick_old = '''                          <Button Tag="{Binding Path}" Click="LegacyFolderShortcutButton_Click"
                                  HorizontalContentAlignment="Left" Padding="4,9" Margin="3,1"
                                  Background="#1B4053" ToolTip="{Binding Path}">
                            <StackPanel Orientation="Horizontal">
                              <TextBlock Text="{Binding Glyph}" FontSize="15"
                                         Foreground="#CFABF4" Margin="0,0,5,0" />
                              <TextBlock Text="{Binding Name}" TextTrimming="CharacterEllipsis"
                                         FontSize="9" MaxWidth="64" VerticalAlignment="Center" />
                            </StackPanel>
                          </Button>'''
quick_new = '''                          <Button Tag="{Binding Path}" Click="LegacyFolderShortcutButton_Click"
                                  HorizontalContentAlignment="Stretch" Padding="4,7" Margin="3,1"
                                  Background="#1B4053" ToolTip="{Binding Path}">
                            <Grid>
                              <Grid.ColumnDefinitions>
                                <ColumnDefinition Width="Auto" />
                                <ColumnDefinition Width="*" />
                              </Grid.ColumnDefinitions>
                              <TextBlock Grid.Column="0" Text="{Binding Glyph}" FontSize="15"
                                         Foreground="#CFABF4" Margin="0,0,5,0"
                                         VerticalAlignment="Center" />
                              <TextBlock Grid.Column="1" Text="{Binding Name}"
                                         TextWrapping="Wrap" TextTrimming="None"
                                         FontSize="10" VerticalAlignment="Center" />
                            </Grid>
                          </Button>'''
if quick_old in xaml:
    xaml = xaml.replace(quick_old, quick_new, 1)

# Botão Ouvir sai do cartão. CUE/STOP fica num único comando no botão direito.
events_old = '''                                PreviewMouseLeftButtonDown="OperationalScheduleGrid_PreviewMouseLeftButtonDown"
                                PreviewMouseLeftButtonUp="OperationalScheduleGrid_PreviewMouseLeftButtonUp"'''
events_new = '''                                PreviewMouseLeftButtonDown="OperationalScheduleGrid_PreviewMouseLeftButtonDown"
                                PreviewMouseRightButtonDown="OperationalScheduleGrid_PreviewMouseRightButtonDown"
                                PreviewMouseLeftButtonUp="OperationalScheduleGrid_PreviewMouseLeftButtonUp"'''
if events_old not in xaml:
    raise SystemExit("Eventos da grade para botão direito não encontrados")
xaml = xaml.replace(events_old, events_new, 1)

context_old = '''                        <DataGrid.ContextMenu>
                          <ContextMenu>
                            <MenuItem Header="Criar / editar refrão e transição..." Click="AudioCueEditorForSelectedSchedule_Click" />
                          </ContextMenu>
                        </DataGrid.ContextMenu>'''
context_new = '''                        <DataGrid.ContextMenu>
                          <ContextMenu>
                            <MenuItem Header="▶/■ CUE / STOP" Click="OperationalCueToggle_Click" />
                            <Separator />
                            <MenuItem Header="Criar / editar refrão e transição..." Click="AudioCueEditorForSelectedSchedule_Click" />
                          </ContextMenu>
                        </DataGrid.ContextMenu>'''
if context_old not in xaml:
    raise SystemExit("Menu de contexto da grade não encontrado")
xaml = xaml.replace(context_old, context_new, 1)

preview_button = '''                                    <Button Grid.Column="4" Content="{Binding PreviewButtonLabel}"
                                            VerticalAlignment="Center" Padding="1,4" Margin="3,0,0,0"
                                            FontSize="10" ToolTip="Ouvir ou parar apenas na pré-escuta"
                                            Tag="{Binding}" IsEnabled="{Binding CanPreview}"
                                            Click="OperationalCardPreviewButton_Click" />'''
if preview_button not in xaml:
    raise SystemExit("Botão Ouvir da grade não encontrado")
xaml = xaml.replace(preview_button,
    '''                                    <Border Grid.Column="4" Width="1" />''', 1)

# Retira a largura reservada ao botão antigo neste cartão.
card_cols_old = '''                                      <ColumnDefinition Width="21" />
                                      <ColumnDefinition Width="*" />
                                      <ColumnDefinition Width="69" />'''
card_cols_new = '''                                      <ColumnDefinition Width="21" />
                                      <ColumnDefinition Width="*" />
                                      <ColumnDefinition Width="1" />'''
if card_cols_old in xaml:
    xaml = xaml.replace(card_cols_old, card_cols_new, 1)


# Pastas do Acesso Rápido podem ser arrastadas para a playlist.
quick_drag_xaml_old = '''                          <Button Tag="{Binding Path}" Click="LegacyFolderShortcutButton_Click"
                                  HorizontalContentAlignment="Stretch" Padding="4,7" Margin="3,1"
                                  Background="#1B4053" ToolTip="{Binding Path}">'''
quick_drag_xaml_new = '''                          <Button Tag="{Binding Path}" Click="LegacyFolderShortcutButton_Click"
                                  PreviewMouseLeftButtonDown="LegacyFolderShortcutButton_PreviewMouseLeftButtonDown"
                                  PreviewMouseMove="LegacyFolderShortcutButton_PreviewMouseMove"
                                  HorizontalContentAlignment="Stretch" Padding="4,7" Margin="3,1"
                                  Background="#1B4053"
                                  ToolTip="Clique para abrir · arraste para a grade para sortear 1 áudio">'''
if quick_drag_xaml_old not in xaml:
    raise SystemExit("Botão do Acesso Rápido não encontrado para habilitar arrastar")
xaml = xaml.replace(quick_drag_xaml_old, quick_drag_xaml_new, 1)

xaml_file.write_text(xaml, encoding="utf-8")


# Override manual de horário para INICIAR DAQUI. Não persiste após reinício.
queue_file = root / "Models" / "QueueEntry.cs"
queue = queue_file.read_text(encoding="utf-8")
queue_anchor = '''    public bool IsHardSchedule { get; set; }

    public static QueueEntry FromFile'''
queue_new = '''    public bool IsHardSchedule { get; set; }

    [System.Text.Json.Serialization.JsonIgnore]
    public bool OperatorStartOverride { get; set; }

    public static QueueEntry FromFile'''
if queue_anchor not in queue:
    raise SystemExit("QueueEntry IsHardSchedule não encontrado")
queue = queue.replace(queue_anchor, queue_new, 1)
queue_file.write_text(queue, encoding="utf-8")

policy_file = root / "Services" / "ChronologicalSchedulePolicy.cs"
policy = policy_file.read_text(encoding="utf-8")
policy_anchor = '''    public static ScheduledEntryState Check(QueueEntry item, DateTime now,
        bool blockAlreadyStarted = false)
    {
        if (string.IsNullOrWhiteSpace(item.BlockKey)) return ScheduledEntryState.Manual;'''
policy_new = '''    public static ScheduledEntryState Check(QueueEntry item, DateTime now,
        bool blockAlreadyStarted = false)
    {
        if (item.OperatorStartOverride) return ScheduledEntryState.Ready;
        if (string.IsNullOrWhiteSpace(item.BlockKey)) return ScheduledEntryState.Manual;'''
if policy_anchor not in policy:
    raise SystemExit("ChronologicalSchedulePolicy.Check não encontrado")
policy = policy.replace(policy_anchor, policy_new, 1)
policy_file.write_text(policy, encoding="utf-8")

engine_file = root / "Services" / "StudioPlaybackEngine.cs"
engine = engine_file.read_text(encoding="utf-8")
discard_old = '''            removed = _queue.RemoveAll(item =>
                !string.IsNullOrWhiteSpace(item.BlockKey) &&'''
discard_new = '''            removed = _queue.RemoveAll(item =>
                !item.OperatorStartOverride &&
                !string.IsNullOrWhiteSpace(item.BlockKey) &&'''
if discard_old not in engine:
    raise SystemExit("DiscardExpiredWaiting não encontrado")
engine = engine.replace(discard_old, discard_new, 1)

hard_old = '''    private bool CanStartQueuedHardAudio(QueueEntry entry)
    {
        if (!entry.IsHardSchedule) return true;'''
hard_new = '''    private bool CanStartQueuedHardAudio(QueueEntry entry)
    {
        if (entry.OperatorStartOverride) return true;
        if (!entry.IsHardSchedule) return true;'''
if hard_old not in engine:
    raise SystemExit("CanStartQueuedHardAudio não encontrado")
engine = engine.replace(hard_old, hard_new, 1)

copy_old = '''        ClockFolder = item.ClockFolder, IsHardSchedule = item.IsHardSchedule,
        IsPauseCommand = item.IsPauseCommand, ReadingTextPath = item.ReadingTextPath,'''
copy_new = '''        ClockFolder = item.ClockFolder, IsHardSchedule = item.IsHardSchedule,
        OperatorStartOverride = item.OperatorStartOverride,
        IsPauseCommand = item.IsPauseCommand, ReadingTextPath = item.ReadingTextPath,'''
if copy_old not in engine:
    raise SystemExit("Copy QueueEntry não encontrado")
engine = engine.replace(copy_old, copy_new, 1)
engine_file.write_text(engine, encoding="utf-8")

projection_file = root / "Services" / "OperationalScheduleProjection.cs"
projection = projection_file.read_text(encoding="utf-8")
projection = projection.replace(
    '''    public string SelectionCaption => State == "HISTÓRICO"
        ? "✓ ÁUDIO JÁ EXECUTADO · SOMENTE HISTÓRICO"''',
    '''    public string SelectionCaption => State == "PASSADO"
        ? "↶ PONTO ANTERIOR · DISPONÍVEL PARA INÍCIO MANUAL COM AR PARADO"
        : State == "HISTÓRICO"
        ? "✓ ÁUDIO JÁ EXECUTADO · SOMENTE HISTÓRICO"''',
    1)
projection = projection.replace(
    '''            "HISTÓRICO" => "JÁ TOCOU",''',
    '''            "HISTÓRICO" => "JÁ TOCOU",
            "PASSADO" => "JÁ PASSOU",''',
    1)
projection = projection.replace(
    '''        "HISTÓRICO" => "✓ JÁ TOCOU",''',
    '''        "HISTÓRICO" => "✓ JÁ TOCOU",
        "PASSADO" => "↶ JÁ PASSOU · INÍCIO MANUAL DISPONÍVEL",''',
    1)
projection_file.write_text(projection, encoding="utf-8")


# CÓDIGOS DO ACERVO: cadastro direto no próprio item/pasta, sem escolher
# caminhos manualmente em Ajustes.
code_store = root / "Services" / "AcervoCodeStore.cs"
code_store.write_text(r'''using System.IO;
using System.Text.Json;

namespace Catarina.Native.Services;

public sealed record AcervoCodeAssignment
{
    public string Path { get; init; } = "";
    public string Code { get; init; } = "";
    public bool IsFolder { get; init; }
}

public static class AcervoCodeStore
{
    private static readonly object Sync = new();

    private static string StorePath => System.IO.Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "Catarina.Automacao.Nativo", "acervo-codes.json");

    public static IReadOnlyList<AcervoCodeAssignment> Load()
    {
        lock (Sync) return LoadUnlocked();
    }

    public static string ResolveDirect(string path)
    {
        var full = Normalize(path);
        return Load().FirstOrDefault(item =>
            string.Equals(Normalize(item.Path), full,
                StringComparison.OrdinalIgnoreCase))?.Code ?? "";
    }

    public static string ResolveForPath(string path)
    {
        var full = Normalize(path);
        if (string.IsNullOrWhiteSpace(full)) return "";

        var list = Load();
        var exact = list.FirstOrDefault(item => !item.IsFolder &&
            string.Equals(Normalize(item.Path), full,
                StringComparison.OrdinalIgnoreCase));
        if (exact is not null) return exact.Code;

        return list.Where(item => item.IsFolder &&
                     IsInsideOrSame(full, Normalize(item.Path)))
            .OrderByDescending(item => Normalize(item.Path).Length)
            .Select(item => item.Code)
            .FirstOrDefault() ?? "";
    }

    public static void Set(string path, string code, bool isFolder)
    {
        var full = Normalize(path);
        if (string.IsNullOrWhiteSpace(full)) return;
        var normalizedCode = (code ?? "").Trim().ToUpperInvariant();

        lock (Sync)
        {
            var list = LoadUnlocked();
            list.RemoveAll(item => string.Equals(Normalize(item.Path), full,
                StringComparison.OrdinalIgnoreCase));
            if (!string.IsNullOrWhiteSpace(normalizedCode))
                list.Add(new AcervoCodeAssignment
                {
                    Path = full,
                    Code = normalizedCode,
                    IsFolder = isFolder
                });
            SaveUnlocked(list);
        }
    }

    public static void Remove(string path)
    {
        var full = Normalize(path);
        lock (Sync)
        {
            var list = LoadUnlocked();
            list.RemoveAll(item => string.Equals(Normalize(item.Path), full,
                StringComparison.OrdinalIgnoreCase));
            SaveUnlocked(list);
        }
    }

    private static List<AcervoCodeAssignment> LoadUnlocked()
    {
        try
        {
            if (!File.Exists(StorePath)) return [];
            return JsonSerializer.Deserialize<List<AcervoCodeAssignment>>(
                File.ReadAllText(StorePath)) ?? [];
        }
        catch { return []; }
    }

    private static void SaveUnlocked(IEnumerable<AcervoCodeAssignment> items)
    {
        Directory.CreateDirectory(System.IO.Path.GetDirectoryName(StorePath)!);
        var temp = StorePath + ".tmp";
        File.WriteAllText(temp, JsonSerializer.Serialize(
            items.OrderBy(item => item.Code, StringComparer.OrdinalIgnoreCase)
                 .ThenBy(item => item.Path, StringComparer.OrdinalIgnoreCase),
            new JsonSerializerOptions { WriteIndented = true }));
        File.Move(temp, StorePath, true);
    }

    private static string Normalize(string path)
    {
        try { return System.IO.Path.GetFullPath(path ?? ""); }
        catch { return path ?? ""; }
    }

    private static bool IsInsideOrSame(string path, string folder)
    {
        if (string.Equals(path, folder, StringComparison.OrdinalIgnoreCase))
            return true;
        var prefix = folder.TrimEnd(System.IO.Path.DirectorySeparatorChar,
            System.IO.Path.AltDirectorySeparatorChar) +
            System.IO.Path.DirectorySeparatorChar;
        return path.StartsWith(prefix, StringComparison.OrdinalIgnoreCase);
    }
}
''', encoding="utf-8")

# MainWindow: mostrar código no Acervo, edição direta e seleção múltipla.
main_file = root / "MainWindow.xaml.cs"
main = main_file.read_text(encoding="utf-8")

record_old = '''    private sealed record LegacyFolderShortcut(string Name, string Path, string Glyph);'''
record_new = '''    private sealed record LegacyFolderShortcut(string Name, string Path, string Glyph, string Code = "");'''
if record_old not in main:
    raise SystemExit("LegacyFolderShortcut não encontrado")
main = main.replace(record_old, record_new, 1)

top_old = '''                .Select(path => new LegacyFolderShortcut(Path.GetFileName(path), path,
                    LegacyFolderGlyph(Path.GetFileName(path))))
                .ToArray();
            LegacyQuickFolderList.ItemsSource =
                new[] { new LegacyFolderShortcut("INÍCIO", _legacyAcervoRoot, "⌂") }
                    .Concat(top).ToArray();
            LegacySubfolderList.ItemsSource = Directory.EnumerateDirectories(_legacyAcervoCurrent)
                .OrderBy(path => Path.GetFileName(path), StringComparer.CurrentCultureIgnoreCase)
                .Select(path => new LegacyFolderShortcut(Path.GetFileName(path), path,
                    LegacyFolderGlyph(Path.GetFileName(path))))
                .ToArray();'''
top_new = '''                .Select(path => new LegacyFolderShortcut(Path.GetFileName(path), path,
                    LegacyFolderGlyph(Path.GetFileName(path)), AcervoCodeStore.ResolveDirect(path)))
                .ToArray();
            LegacyQuickFolderList.ItemsSource =
                new[] { new LegacyFolderShortcut("INÍCIO", _legacyAcervoRoot, "⌂",
                    AcervoCodeStore.ResolveDirect(_legacyAcervoRoot)) }
                    .Concat(top).ToArray();
            LegacySubfolderList.ItemsSource = Directory.EnumerateDirectories(_legacyAcervoCurrent)
                .OrderBy(path => Path.GetFileName(path), StringComparer.CurrentCultureIgnoreCase)
                .Select(path => new LegacyFolderShortcut(Path.GetFileName(path), path,
                    LegacyFolderGlyph(Path.GetFileName(path)), AcervoCodeStore.ResolveDirect(path)))
                .ToArray();'''
if top_old not in main:
    raise SystemExit("Criação de atalhos do Acervo não encontrada")
main = main.replace(top_old, top_new, 1)

load_old = '''                .OrderBy(Path.GetFileName)
                .Take(5000)
                .Select(QueueEntry.FromFile)
                .ToArray());'''
load_new = '''                .OrderBy(Path.GetFileName)
                .Take(5000)
                .Select(path =>
                {
                    var item = QueueEntry.FromFile(path);
                    item.Code = AcervoCodeStore.ResolveForPath(path);
                    return item;
                })
                .ToArray());'''
if load_old not in main:
    raise SystemExit("Carga de itens do Acervo não encontrada")
main = main.replace(load_old, load_new, 1)

add_old = '''        _engine.Insert(QueueEntry.FromFile(audio.Path), afterId);
        SetStatus("Áudio incluído na grade: " + audio.Title);'''
add_new = '''        var inserted = QueueEntry.FromFile(audio.Path);
        inserted.Code = AcervoCodeStore.ResolveForPath(audio.Path);
        _engine.Insert(inserted, afterId);
        SetStatus("Áudio incluído na grade: " + audio.Title);'''
if add_old in main:
    main = main.replace(add_old, add_new, 1)

methods = r'''
    private void LegacyAcervoSetCode_Click(object sender, RoutedEventArgs e)
    {
        var selected = LibraryGrid?.SelectedItems?.OfType<QueueEntry>().ToArray() ?? [];
        if (selected.Length == 0 && LibraryGrid?.SelectedItem is QueueEntry single)
            selected = [single];
        if (selected.Length == 0)
        {
            SetStatus("Selecione um ou mais itens do Acervo.", true);
            return;
        }

        var current = selected.Length == 1
            ? AcervoCodeStore.ResolveDirect(selected[0].Path) : "";
        var code = AskQuickPadText(
            selected.Length == 1 ? "Código do item" : $"Código para {selected.Length} itens",
            current);
        if (string.IsNullOrWhiteSpace(code)) return;

        foreach (var item in selected)
        {
            AcervoCodeStore.Set(item.Path, code, false);
            item.Code = code.Trim().ToUpperInvariant();
        }
        LibraryGrid?.Items.Refresh();
        SetStatus(selected.Length == 1
            ? $"Código {code.Trim().ToUpperInvariant()} salvo para {selected[0].Title}."
            : $"Código {code.Trim().ToUpperInvariant()} aplicado a {selected.Length} itens.");
    }

    private void LegacyAcervoRemoveCode_Click(object sender, RoutedEventArgs e)
    {
        var selected = LibraryGrid?.SelectedItems?.OfType<QueueEntry>().ToArray() ?? [];
        if (selected.Length == 0 && LibraryGrid?.SelectedItem is QueueEntry single)
            selected = [single];
        foreach (var item in selected)
        {
            AcervoCodeStore.Remove(item.Path);
            item.Code = AcervoCodeStore.ResolveForPath(item.Path);
        }
        LibraryGrid?.Items.Refresh();
        SetStatus("Código específico removido. Se houver código na pasta, ele volta a ser herdado.");
    }

    private void LegacyFolderCode_Click(object sender, RoutedEventArgs e)
    {
        if (sender is not MenuItem { Tag: LegacyFolderShortcut folder }) return;
        var current = AcervoCodeStore.ResolveDirect(folder.Path);
        var code = AskQuickPadText("Código da pasta " + folder.Name, current);
        if (string.IsNullOrWhiteSpace(code)) return;

        AcervoCodeStore.Set(folder.Path, code, true);
        RefreshLegacyFolderNavigation();
        _ = LoadLegacyAcervoItemsAsync(_legacyAcervoCurrent);
        SetStatus($"Código {code.Trim().ToUpperInvariant()} salvo na pasta {folder.Name}. " +
                  "Os itens internos herdam esse código.");
    }

    private void LegacyFolderRemoveCode_Click(object sender, RoutedEventArgs e)
    {
        if (sender is not MenuItem { Tag: LegacyFolderShortcut folder }) return;
        AcervoCodeStore.Remove(folder.Path);
        RefreshLegacyFolderNavigation();
        _ = LoadLegacyAcervoItemsAsync(_legacyAcervoCurrent);
        SetStatus("Código removido da pasta " + folder.Name + ".");
    }

'''
if "private void LegacyAcervoSetCode_Click" not in main:
    anchor = "    private void LegacyFolderShortcutButton_Click"
    pos = main.find(anchor)
    if pos < 0:
        raise SystemExit("Ponto de inserção dos códigos do Acervo não encontrado")
    main = main[:pos] + methods + main[pos:]

main_file.write_text(main, encoding="utf-8")

# XAML: seleção múltipla e menus de contexto no próprio Acervo.
xaml_file = root / "MainWindow.xaml"
xaml = xaml_file.read_text(encoding="utf-8")

quick_button_old = '''                          <Button Tag="{Binding Path}" Click="LegacyFolderShortcutButton_Click"
                                  PreviewMouseLeftButtonDown="LegacyFolderShortcutButton_PreviewMouseLeftButtonDown"
                                  PreviewMouseMove="LegacyFolderShortcutButton_PreviewMouseMove"
                                  HorizontalContentAlignment="Stretch" Padding="4,7" Margin="3,1"
                                  Background="#1B4053"
                                  ToolTip="Clique para abrir · arraste para a grade para sortear 1 áudio">'''
quick_button_new = '''                          <Button Tag="{Binding Path}" Click="LegacyFolderShortcutButton_Click"
                                  PreviewMouseLeftButtonDown="LegacyFolderShortcutButton_PreviewMouseLeftButtonDown"
                                  PreviewMouseMove="LegacyFolderShortcutButton_PreviewMouseMove"
                                  HorizontalContentAlignment="Stretch" Padding="4,7" Margin="3,1"
                                  Background="#1B4053"
                                  ToolTip="Clique para abrir · arraste para a grade para sortear 1 áudio">
                            <Button.ContextMenu>
                              <ContextMenu DataContext="{Binding PlacementTarget.DataContext, RelativeSource={RelativeSource Self}}">
                                <MenuItem Header="Código..." Tag="{Binding}" Click="LegacyFolderCode_Click" />
                                <MenuItem Header="Remover código específico" Tag="{Binding}" Click="LegacyFolderRemoveCode_Click" />
                              </ContextMenu>
                            </Button.ContextMenu>'''
if quick_button_old not in xaml:
    raise SystemExit("Botão de pasta rápida com arrastar não encontrado")
xaml = xaml.replace(quick_button_old, quick_button_new, 1)

sub_button_old = '''                        <Button Tag="{Binding Path}" Click="LegacyFolderShortcutButton_Click"
                                ToolTip="{Binding Path}" Padding="8,8" Margin="3"
                                Width="125" MinHeight="77" Background="#274A65"
                                BorderBrush="#426B85">'''
sub_button_new = '''                        <Button Tag="{Binding Path}" Click="LegacyFolderShortcutButton_Click"
                                ToolTip="{Binding Path}" Padding="8,8" Margin="3"
                                Width="125" MinHeight="77" Background="#274A65"
                                BorderBrush="#426B85">
                          <Button.ContextMenu>
                            <ContextMenu DataContext="{Binding PlacementTarget.DataContext, RelativeSource={RelativeSource Self}}">
                              <MenuItem Header="Código..." Tag="{Binding}" Click="LegacyFolderCode_Click" />
                              <MenuItem Header="Remover código específico" Tag="{Binding}" Click="LegacyFolderRemoveCode_Click" />
                            </ContextMenu>
                          </Button.ContextMenu>'''
if sub_button_old in xaml:
    xaml = xaml.replace(sub_button_old, sub_button_new, 1)

# Mostrar código nas pastas.
folder_name_old = '''                            <TextBlock Text="{Binding Name}" FontSize="10" MaxWidth="112"
                                       HorizontalAlignment="Center" FontWeight="Bold"
                                       TextTrimming="CharacterEllipsis" />'''
folder_name_new = '''                            <TextBlock Text="{Binding Name}" FontSize="10" MaxWidth="112"
                                       HorizontalAlignment="Center" FontWeight="Bold"
                                       TextTrimming="CharacterEllipsis" />
                            <TextBlock Text="{Binding Code, StringFormat=[{0}]}" FontSize="9"
                                       HorizontalAlignment="Center" Foreground="#90E6CB" />'''
if folder_name_old in xaml:
    xaml = xaml.replace(folder_name_old, folder_name_new, 1)

# DataGrid do acervo principal: seleção múltipla e integração com o menu
# de contexto que a V40 já possui.
grid_old = '''              <DataGrid x:Name="LibraryGrid" AlternationCount="2"
                        HeadersVisibility="None" RowHeaderWidth="0"
                        HorizontalScrollBarVisibility="Disabled"
                        MouseDoubleClick="LibraryGrid_MouseDoubleClick"
                        PreviewMouseLeftButtonDown="LibraryGrid_PreviewMouseLeftButtonDown"
                        PreviewMouseMove="LibraryGrid_PreviewMouseMove">'''
grid_new = '''              <DataGrid x:Name="LibraryGrid" AlternationCount="2"
                        HeadersVisibility="None" RowHeaderWidth="0"
                        SelectionMode="Extended" SelectionUnit="FullRow"
                        HorizontalScrollBarVisibility="Disabled"
                        MouseDoubleClick="LibraryGrid_MouseDoubleClick"
                        PreviewMouseLeftButtonDown="LibraryGrid_PreviewMouseLeftButtonDown"
                        PreviewMouseMove="LibraryGrid_PreviewMouseMove">'''
if grid_old not in xaml:
    raise SystemExit("LibraryGrid não encontrado")
xaml = xaml.replace(grid_old, grid_new, 1)

library_menu_old = '''                <DataGrid.ContextMenu>
                  <ContextMenu>
                    <MenuItem Header="➜ Adicionar à grade" Click="LibraryAddSelectedButton_Click" />
                    <Separator />
                    <MenuItem Header="Criar / editar refrão e transição..." Click="AudioCueEditorForSelectedLibrary_Click" />
                  </ContextMenu>
                </DataGrid.ContextMenu>'''
library_menu_new = '''                <DataGrid.ContextMenu>
                  <ContextMenu>
                    <MenuItem Header="➜ Adicionar à grade" Click="LibraryAddSelectedButton_Click" />
                    <Separator />
                    <MenuItem Header="Criar / editar refrão e transição..." Click="AudioCueEditorForSelectedLibrary_Click" />
                    <Separator />
                    <MenuItem Header="Código..." Click="LegacyAcervoSetCode_Click" />
                    <MenuItem Header="Remover código específico" Click="LegacyAcervoRemoveCode_Click" />
                  </ContextMenu>
                </DataGrid.ContextMenu>'''
if library_menu_old not in xaml:
    raise SystemExit("Menu existente do LibraryGrid não encontrado")
xaml = xaml.replace(library_menu_old, library_menu_new, 1)

# Mostrar o código junto do nome no cartão do acervo.
library_cell_old = '''                          <TextBlock DockPanel.Dock="Right" Text="{Binding DurationLabel}" FontFamily="Consolas" FontSize="10"
                                     Foreground="#9DC9D9" Margin="8,0,2,0" VerticalAlignment="Center" />
                          <TextBlock Text="{Binding Title}" FontSize="12"
                                     TextTrimming="CharacterEllipsis" VerticalAlignment="Center" />'''
library_cell_new = '''                          <TextBlock DockPanel.Dock="Right" Text="{Binding DurationLabel}" FontFamily="Consolas" FontSize="10"
                                     Foreground="#9DC9D9" Margin="8,0,2,0" VerticalAlignment="Center" />
                          <TextBlock DockPanel.Dock="Right" Text="{Binding Code, StringFormat=[{0}]}" FontSize="10"
                                     Foreground="#90E6CB" FontWeight="Bold" Margin="4,0,4,0"
                                     VerticalAlignment="Center" />
                          <TextBlock Text="{Binding Title}" FontSize="12"
                                     TextTrimming="CharacterEllipsis" VerticalAlignment="Center" />'''
if library_cell_old not in xaml:
    raise SystemExit("Cartão do LibraryGrid não encontrado")
xaml = xaml.replace(library_cell_old, library_cell_new, 1)

xaml_file.write_text(xaml, encoding="utf-8")

print("V40: editor e pre-escuta restaurados da V39; Acesso Rapido preservado.")
