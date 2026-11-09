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
    private DateTime _operationalPreviewStartedAt = DateTime.MinValue;''',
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

xaml_file.write_text(xaml, encoding="utf-8")

print("V40: editor e pre-escuta restaurados da V39; Acesso Rapido preservado.")
