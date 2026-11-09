from __future__ import annotations
import pathlib
import sys

root = pathlib.Path(sys.argv[1])

features = root / "MainWindow.Features.cs"
text = features.read_text(encoding="utf-8")

old = r'''    private void OpenAudioCueEditor(QueueEntry audio)
    {
        var transitions = _engine.AudioTransitions;
        var category = AudioTransitionSettings.Category(audio);
        var transition = transitions.FileOverrides.TryGetValue(audio.Path, out var custom)
            ? custom : transitions.Categories.TryGetValue(category, out var common) ? common : new AudioTransitionProfile();
        var dialog = new AudioCueEditorWindow(audio.Path, AudioCueProfileStore.Get(audio.Path), transition,
            (start, duration) => _engine.PreviewSegment(audio.Path, start, duration)) { Owner = this };
        if (dialog.ShowDialog() != true) return;
        AudioCueProfileStore.Save(audio.Path, dialog.CueResult);
        transitions.FileOverrides[audio.Path] = dialog.TransitionResult;
        _engine.AudioTransitions = transitions;
'''

new = r'''    private void OpenAudioCueEditor(QueueEntry audio)
    {
        if (audio is null || string.IsNullOrWhiteSpace(audio.Path) || !File.Exists(audio.Path))
        {
            SetStatus("Não foi possível editar o refrão: arquivo de áudio não encontrado.", true);
            return;
        }

        try
        {
            var transitions = _engine.AudioTransitions;
            var category = AudioTransitionSettings.Category(audio);
            var transition = transitions.FileOverrides.TryGetValue(audio.Path, out var custom)
                ? custom : transitions.Categories.TryGetValue(category, out var common) ? common : new AudioTransitionProfile();

            var dialog = new AudioCueEditorWindow(audio.Path, AudioCueProfileStore.Get(audio.Path), transition,
                (start, duration) =>
                {
                    try { _engine.PreviewSegment(audio.Path, start, duration); }
                    catch (Exception ex)
                    {
                        SetStatus("Falha na pré-escuta do editor: " + ex.Message, true);
                    }
                })
            {
                Owner = this
            };

            bool? result = null;
            try
            {
                result = dialog.ShowDialog();
            }
            finally
            {
                try { _engine.StopPreview(); } catch { }
            }
            if (result != true) return;

            AudioCueProfileStore.Save(audio.Path, dialog.CueResult);
            transitions.FileOverrides[audio.Path] = dialog.TransitionResult;
            _engine.AudioTransitions = transitions;
            SetStatus("Marcações do áudio salvas.", false);
        }
        catch (Exception ex)
        {
            try { _engine.StopPreview(); } catch { }
            SetStatus("Não foi possível abrir o editor de refrão: " + ex.Message, true);
            MessageBox.Show(this,
                "Não foi possível abrir o editor de refrão para este áudio.\\n\\n" + ex.Message +
                "\\n\\nO Catarina Automação continuará aberto.",
                "Editor de refrão",
                MessageBoxButton.OK,
                MessageBoxImage.Warning);
        }
'''

if old not in text:
    raise SystemExit("Trecho OpenAudioCueEditor esperado não encontrado")
text = text.replace(old, new, 1)
features.write_text(text, encoding="utf-8")

cue_file = root / "AudioCueEditorWindow.cs"
cue = cue_file.read_text(encoding="utf-8")

cue_old = r'''        _path = path;
        _preview = preview;
        using var reader = new AudioFileReader(path);
        _total = Math.Max(0.1, reader.TotalTime.TotalSeconds);
'''

cue_new = r'''        _path = path;
        _preview = preview;
        if (string.IsNullOrWhiteSpace(path) || !File.Exists(path))
            throw new FileNotFoundException("Arquivo de áudio não encontrado para edição.", path);
        try
        {
            using var reader = new AudioFileReader(path);
            var seconds = reader.TotalTime.TotalSeconds;
            if (!double.IsFinite(seconds) || seconds <= 0)
            {
                var bytesPerSecond = reader.WaveFormat.AverageBytesPerSecond;
                if (bytesPerSecond > 0 && reader.Length > 0)
                    seconds = (double)reader.Length / bytesPerSecond;
            }
            _total = double.IsFinite(seconds) && seconds > 0 ? Math.Max(0.1, seconds) : 0.1;
        }
        catch (Exception ex)
        {
            throw new InvalidOperationException("O áudio não pôde ser aberto pelo editor de refrão.", ex);
        }
'''

if cue_old not in cue:
    raise SystemExit("Trecho de abertura do AudioCueEditorWindow esperado não encontrado")
cue = cue.replace(cue_old, cue_new, 1)

cue = cue.replace(
    '''        _wave.Height = 275;
        _wave.Background = Brushes.Transparent;''',
    '''        _wave.Width = 760;
        _wave.Height = 275;
        _wave.Background = Brushes.Transparent;''',
    1
)

cue = cue.replace(
    '''        var w = _wave.ActualWidth > 0 ? _wave.ActualWidth : _wave.Width;
        var h = _wave.ActualHeight > 0 ? _wave.ActualHeight : _wave.Height;
        if (w <= 0 || h <= 0) return;''',
    '''        var w = _wave.ActualWidth > 0 ? _wave.ActualWidth : _wave.Width;
        var h = _wave.ActualHeight > 0 ? _wave.ActualHeight : _wave.Height;
        if (!double.IsFinite(w) || !double.IsFinite(h) || w <= 0 || h <= 0) return;''',
    1
)

draw_markers_old = '''    private void DrawMarkers()
    {
        var w = _wave.ActualWidth > 0 ? _wave.ActualWidth : _wave.Width;
        var h = _wave.ActualHeight > 0 ? _wave.ActualHeight : _wave.Height;
        if (w <= 0 || h <= 0) return;'''
draw_markers_new = '''    private void DrawMarkers()
    {
        var w = _wave.ActualWidth > 0 ? _wave.ActualWidth : _wave.Width;
        var h = _wave.ActualHeight > 0 ? _wave.ActualHeight : _wave.Height;
        if (!double.IsFinite(w) || !double.IsFinite(h) || w <= 0 || h <= 0) return;'''
if draw_markers_old not in cue:
    raise SystemExit("Trecho DrawMarkers esperado não encontrado")
cue = cue.replace(draw_markers_old, draw_markers_new, 1)

seconds_old = '''    private double SecondsToX(double seconds, double width) => Math.Clamp(seconds, 0, _total) / _total * width;
    private double XToSeconds(double x) => Math.Clamp(x / Math.Max(1, _wave.ActualWidth > 0 ? _wave.ActualWidth : _wave.Width) * _total, 0, _total);'''
seconds_new = '''    private double SecondsToX(double seconds, double width)
    {
        if (!double.IsFinite(seconds) || !double.IsFinite(width) || !double.IsFinite(_total) || width <= 0 || _total <= 0)
            return 0;
        var result = Math.Clamp(seconds, 0, _total) / _total * width;
        return double.IsFinite(result) ? result : 0;
    }

    private double XToSeconds(double x)
    {
        var width = _wave.ActualWidth > 0 ? _wave.ActualWidth : _wave.Width;
        if (!double.IsFinite(x) || !double.IsFinite(width) || !double.IsFinite(_total) || width <= 0 || _total <= 0)
            return 0;
        var result = x / Math.Max(1, width) * _total;
        return double.IsFinite(result) ? Math.Clamp(result, 0, _total) : 0;
    }'''
if seconds_old not in cue:
    raise SystemExit("Trecho SecondsToX esperado não encontrado")
cue = cue.replace(seconds_old, seconds_new, 1)

cue_file.write_text(cue, encoding="utf-8")



main_file = root / "MainWindow.xaml.cs"
main = main_file.read_text(encoding="utf-8")


right_click_old = r'''    private void OperationalScheduleGrid_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (_restoringOperationalSelection) return;
        _lastOperationalInteraction = DateTime.Now;
        if (OperationalScheduleGrid.SelectedItem is OperationalScheduleRow selected)
            _selectedOperationalKey = selected.Key;
        // SelectedItem pode ficar temporariamente null durante a renovacao
        // da grade. Nesse caso manter a escolha do operador.
    }
'''
right_click_new = r'''    private void OperationalScheduleGrid_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (_restoringOperationalSelection) return;
        _lastOperationalInteraction = DateTime.Now;
        if (OperationalScheduleGrid.SelectedItem is OperationalScheduleRow selected)
            _selectedOperationalKey = selected.Key;
        // SelectedItem pode ficar temporariamente null durante a renovacao
        // da grade. Nesse caso manter a escolha do operador.
    }

    private void OperationalScheduleGrid_PreviewMouseRightButtonDown(object sender, MouseButtonEventArgs e)
    {
        // Na V40 o ContextMenu pertence ao DataGrid. O clique direito não
        // selecionava automaticamente a linha sob o mouse, então o comando
        // "Criar / editar refrão" podia receber uma seleção antiga ou nula.
        var container = ItemsControl.ContainerFromElement(
            OperationalScheduleGrid, e.OriginalSource as DependencyObject) as DataGridRow;
        if (container?.Item is not OperationalScheduleRow selected) return;

        OperationalScheduleGrid.SelectedItem = selected;
        _selectedOperationalKey = selected.Key;
        _lastOperationalInteraction = DateTime.Now;
    }
'''
if right_click_old not in main:
    raise SystemExit("Trecho SelectionChanged da grade esperado não encontrado")
main = main.replace(right_click_old, right_click_new, 1)

preview_old = r'''    private void PreviewOperationalRow(OperationalScheduleRow row)
    {
        var path = row.QueuedItem?.Path ?? row.PlannedItem?.AudioPath;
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
                SetStatus("Pré-escuta: " + row.Title + " (somente canal CUE).");
            }
            RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
        }
        catch (Exception ex) { SetStatus("Pré-escuta indisponível: " + ex.Message, true); }
    }
'''

preview_new = r'''    private void PreviewOperationalRow(OperationalScheduleRow row)
    {
        var path = row.QueuedItem?.Path ?? row.PlannedItem?.AudioPath;
        if (string.IsNullOrWhiteSpace(path) || !File.Exists(path))
        {
            SetStatus("Este item ainda não possui MP3/WAV disponível para pré-escuta.", true);
            return;
        }

        try
        {
            // Mesmo botão = OUvir/STOP. A decisão não depende de um callback
            // atrasado do WASAPI; o caminho operacional é a fonte de verdade.
            if (string.Equals(_operationalPreviewPath, path, StringComparison.OrdinalIgnoreCase))
            {
                _engine.StopPreview();
                _operationalPreviewPath = null;
                RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
                SetStatus("Pré-escuta interrompida (canal CUE).");
                return;
            }

            // Nunca misturar a prévia anterior com a nova. Isto afeta apenas CUE.
            _engine.StopPreview();

            // Reaplica explicitamente a saída/volume escolhidos para a pré-escuta.
            // Não toca nem altera os decks do AR.
            var selectedCue = CueDeviceCombo?.SelectedValue as string;
            var cueDevice = string.IsNullOrWhiteSpace(selectedCue) ? null : selectedCue;
            if (!string.Equals(_engine.GetOutput(StudioRoute.Cue), cueDevice,
                    StringComparison.OrdinalIgnoreCase))
                _engine.SetOutput(StudioRoute.Cue, cueDevice);

            var cueVolume = LegacyMuteCue?.IsChecked == true
                ? 0f : (float)Math.Clamp(CueVolumeSlider?.Value ?? 100, 0, 100) / 100f;
            _engine.SetVolume(StudioRoute.Cue, cueVolume);

            // WasapiOut pode precisar de alguns milissegundos para refletir Active.
            // Não cancelar uma reprodução válida por consultar o estado cedo demais.
            _engine.Preview(path);
            _operationalPreviewPath = path;
            RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
            SetStatus("Pré-escuta: " + row.Title + " (somente canal CUE).");
        }
        catch (Exception ex)
        {
            try { _engine.StopPreview(); } catch { }
            _operationalPreviewPath = null;
            RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
            SetStatus("Pré-escuta indisponível: " + ex.Message, true);
        }
    }
'''

if preview_old not in main:
    raise SystemExit("Trecho PreviewOperationalRow esperado não encontrado")
main = main.replace(preview_old, preview_new, 1)
main_file.write_text(main, encoding="utf-8")



# Acesso Rápido: ocupar toda a largura e quebrar o nome em linhas,
# sem o limite antigo de 64 px e sem reticências prematuras.
xaml_file = root / "MainWindow.xaml"
xaml = xaml_file.read_text(encoding="utf-8")


xaml_right_old = '''                                PreviewMouseLeftButtonDown="OperationalScheduleGrid_PreviewMouseLeftButtonDown"
                                PreviewMouseLeftButtonUp="OperationalScheduleGrid_PreviewMouseLeftButtonUp"'''
xaml_right_new = '''                                PreviewMouseLeftButtonDown="OperationalScheduleGrid_PreviewMouseLeftButtonDown"
                                PreviewMouseRightButtonDown="OperationalScheduleGrid_PreviewMouseRightButtonDown"
                                PreviewMouseLeftButtonUp="OperationalScheduleGrid_PreviewMouseLeftButtonUp"'''
if xaml_right_old not in xaml:
    raise SystemExit("Trecho de eventos da grade para clique direito não encontrado")
xaml = xaml.replace(xaml_right_old, xaml_right_new, 1)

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
if quick_old not in xaml:
    raise SystemExit("Trecho do Acesso Rápido esperado não encontrado")
xaml = xaml.replace(quick_old, quick_new, 1)
xaml_file.write_text(xaml, encoding="utf-8")

print("Hotfix do editor de refrão e pré-escuta da grade aplicado com sucesso.")
