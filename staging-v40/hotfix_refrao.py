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


# O editor novo só inicia zoom/waveform depois do Loaded. Isso evita qualquer
# cálculo de layout antes de o WPF ter medidas reais da janela.
editor_start_old = '''        Content = root;
        Loaded += (_, _) => ApplyZoom(true);
        _ = LoadWaveAsync();
        UpdateMarkers();'''
editor_start_new = '''        Content = root;
        Loaded += async (_, _) =>
        {
            try
            {
                ApplyZoom(true);
                UpdateMarkers();
                await LoadWaveAsync();
            }
            catch (Exception ex)
            {
                _summary.Text = "Falha ao carregar waveform: " + ex.Message;
            }
        };'''
if editor_start_old not in cue:
    raise SystemExit("Inicialização do editor novo não encontrada")
cue = cue.replace(editor_start_old, editor_start_new, 1)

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

cue_menu_methods = r'''
    private void OperationalCueSelected_Click(object sender, RoutedEventArgs e)
    {
        var row = SelectedOperationalRow();
        var path = row?.QueuedItem?.Path ?? row?.PlannedItem?.AudioPath;
        if (string.IsNullOrWhiteSpace(path) || !File.Exists(path))
        {
            SetStatus("Selecione um áudio existente para CUE / Pré-escuta.", true);
            return;
        }

        try
        {
            var cueDevice = CueDeviceCombo?.SelectedValue as string;
            if (string.IsNullOrWhiteSpace(cueDevice))
            {
                SetStatus("Configure uma placa em Ajustes > Mixer de saídas > Pré-escuta.", true);
                return;
            }

            _engine.StopPreview();
            if (!string.Equals(_engine.GetOutput(StudioRoute.Cue), cueDevice,
                    StringComparison.OrdinalIgnoreCase))
                _engine.SetOutput(StudioRoute.Cue, cueDevice);

            var volume = LegacyMuteCue?.IsChecked == true
                ? 0f : (float)Math.Clamp(CueVolumeSlider?.Value ?? 100, 0, 100) / 100f;
            _engine.SetVolume(StudioRoute.Cue, volume);
            _engine.Preview(path);
            _operationalPreviewPath = path;
            RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
            SetStatus("CUE / Pré-escuta: " + row!.Title);
        }
        catch (Exception ex)
        {
            try { _engine.StopPreview(); } catch { }
            _operationalPreviewPath = null;
            SetStatus("CUE indisponível: " + ex.Message, true);
        }
    }

    private void OperationalStopCue_Click(object sender, RoutedEventArgs e)
    {
        try { _engine.StopPreview(); } catch { }
        _operationalPreviewPath = null;
        RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
        SetStatus("CUE / Pré-escuta parado.");
    }

'''
if "private void OperationalCueSelected_Click" not in main:
    insert_before = "    private void OperationalCardMoveUpButton_Click"
    pos = main.find(insert_before)
    if pos < 0:
        insert_before = "    private void PreviewSelectedOperationalAudio()"
        pos = main.find(insert_before)
    if pos < 0:
        raise SystemExit("Ponto de inserção do CUE na grade não encontrado")
    main = main[:pos] + cue_menu_methods + main[pos:]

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

context_old = '''                        <DataGrid.ContextMenu>
                          <ContextMenu>
                            <MenuItem Header="Criar / editar refrão e transição..." Click="AudioCueEditorForSelectedSchedule_Click" />
                          </ContextMenu>
                        </DataGrid.ContextMenu>'''
context_new = '''                        <DataGrid.ContextMenu>
                          <ContextMenu>
                            <MenuItem Header="▶ CUE / Pré-escuta" Click="OperationalCueSelected_Click" />
                            <MenuItem Header="■ STOP CUE" Click="OperationalStopCue_Click" />
                            <Separator />
                            <MenuItem Header="Criar / editar refrão e transição..." Click="AudioCueEditorForSelectedSchedule_Click" />
                          </ContextMenu>
                        </DataGrid.ContextMenu>'''
if context_old not in xaml:
    raise SystemExit("ContextMenu da grade não encontrado")
xaml = xaml.replace(context_old, context_new, 1)

preview_button = '''                                    <Button Grid.Column="4" Content="{Binding PreviewButtonLabel}"
                                            VerticalAlignment="Center" Padding="1,4" Margin="3,0,0,0"
                                            FontSize="10" ToolTip="Ouvir ou parar apenas na pré-escuta"
                                            Tag="{Binding}" IsEnabled="{Binding CanPreview}"
                                            Click="OperationalCardPreviewButton_Click" />'''
if preview_button in xaml:
    xaml = xaml.replace(preview_button, '''                                    <Border Grid.Column="4" Width="1" />''', 1)

xaml_file.write_text(xaml, encoding="utf-8")


# Cadastro persistente de códigos do Acervo e política de TRILHA/LOOP.
store_file = root / "Services" / "AcervoCodeStore.cs"
store_file.write_text(r'''using System.IO;
using System.Text.Json;
using Catarina.Native.Models;

namespace Catarina.Native.Services;

public sealed record AcervoCodeAssignment
{
    public string Path { get; init; } = "";
    public string Code { get; init; } = "";
    public bool IsFolder { get; init; }
}

public static class AcervoCodeStore
{
    private static string FileName => System.IO.Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "Catarina.Automacao.Nativo", "acervo-codes.json");

    public static List<AcervoCodeAssignment> Load()
    {
        try
        {
            if (!File.Exists(FileName)) return [];
            return JsonSerializer.Deserialize<List<AcervoCodeAssignment>>(File.ReadAllText(FileName)) ?? [];
        }
        catch { return []; }
    }

    public static void Save(IEnumerable<AcervoCodeAssignment> items)
    {
        Directory.CreateDirectory(System.IO.Path.GetDirectoryName(FileName)!);
        var tmp = FileName + ".tmp";
        File.WriteAllText(tmp, JsonSerializer.Serialize(items.OrderBy(x => x.Code).ToArray(),
            new JsonSerializerOptions { WriteIndented = true }));
        File.Move(tmp, FileName, true);
    }

    public static void Upsert(string path, string code, bool isFolder)
    {
        path = Normalize(path);
        code = (code ?? "").Trim().ToUpperInvariant();
        if (string.IsNullOrWhiteSpace(path) || string.IsNullOrWhiteSpace(code)) return;
        var list = Load();
        list.RemoveAll(x => string.Equals(Normalize(x.Path), path, StringComparison.OrdinalIgnoreCase));
        list.Add(new AcervoCodeAssignment { Path = path, Code = code, IsFolder = isFolder });
        Save(list);
    }

    public static void Remove(string path)
    {
        path = Normalize(path);
        var list = Load();
        list.RemoveAll(x => string.Equals(Normalize(x.Path), path, StringComparison.OrdinalIgnoreCase));
        Save(list);
    }

    public static string ResolveCode(string path)
    {
        path = Normalize(path);
        if (string.IsNullOrWhiteSpace(path)) return "";
        var all = Load();
        var exact = all.FirstOrDefault(x => !x.IsFolder &&
            string.Equals(Normalize(x.Path), path, StringComparison.OrdinalIgnoreCase));
        if (exact is not null) return exact.Code;

        return all.Where(x => x.IsFolder && IsInside(path, Normalize(x.Path)))
            .OrderByDescending(x => Normalize(x.Path).Length)
            .Select(x => x.Code)
            .FirstOrDefault() ?? "";
    }

    private static bool IsInside(string path, string folder)
    {
        if (string.IsNullOrWhiteSpace(folder)) return false;
        var prefix = folder.TrimEnd(System.IO.Path.DirectorySeparatorChar,
            System.IO.Path.AltDirectorySeparatorChar) + System.IO.Path.DirectorySeparatorChar;
        return path.StartsWith(prefix, StringComparison.OrdinalIgnoreCase);
    }

    private static string Normalize(string path)
    {
        try { return System.IO.Path.GetFullPath(path ?? ""); }
        catch { return path ?? ""; }
    }
}

public static class AcervoEntryPolicy
{
    public static QueueEntry Apply(QueueEntry entry)
    {
        if (entry is null || string.IsNullOrWhiteSpace(entry.Path)) return entry;
        var code = AcervoCodeStore.ResolveCode(entry.Path);
        if (!string.IsNullOrWhiteSpace(code)) entry.Code = code;

        if (TryResolveTrack(entry.Path, out var loop))
        {
            entry.Kind = "Trilha";
            entry.Loop = loop;
        }
        return entry;
    }

    private static bool TryResolveTrack(string path, out bool loop)
    {
        loop = true;
        string full;
        try { full = System.IO.Path.GetFullPath(path); } catch { return false; }

        foreach (var profile in TrackProfileStore.Load())
        {
            if (string.IsNullOrWhiteSpace(profile.Folder)) continue;
            string folder;
            try { folder = System.IO.Path.GetFullPath(profile.Folder).TrimEnd(
                System.IO.Path.DirectorySeparatorChar, System.IO.Path.AltDirectorySeparatorChar); }
            catch { continue; }
            var prefix = folder + System.IO.Path.DirectorySeparatorChar;
            if (!full.StartsWith(prefix, StringComparison.OrdinalIgnoreCase)) continue;
            loop = profile.Loop;
            return true;
        }

        for (var dir = System.IO.Path.GetDirectoryName(full);
             !string.IsNullOrWhiteSpace(dir);
             dir = System.IO.Path.GetDirectoryName(dir))
        {
            var name = System.IO.Path.GetFileName(dir);
            if (name.StartsWith("TRILHA", StringComparison.OrdinalIgnoreCase))
            {
                loop = true;
                return true;
            }
        }
        return false;
    }
}
''', encoding="utf-8")

queue_file = root / "Models" / "QueueEntry.cs"
queue = queue_file.read_text(encoding="utf-8")
if "using Catarina.Native.Services;" not in queue:
    queue = queue.replace("using System.Runtime.CompilerServices;",
                          "using System.Runtime.CompilerServices;\nusing Catarina.Native.Services;", 1)
queue_old = '''    public static QueueEntry FromFile(string path) => new()
    {
        Title = System.IO.Path.GetFileNameWithoutExtension(path),
        Path = System.IO.Path.GetFullPath(path)
    };'''
queue_new = '''    public static QueueEntry FromFile(string path)
    {
        var entry = new QueueEntry
        {
            Title = System.IO.Path.GetFileNameWithoutExtension(path),
            Path = System.IO.Path.GetFullPath(path)
        };
        return AcervoEntryPolicy.Apply(entry);
    }'''
if queue_old not in queue:
    raise SystemExit("QueueEntry.FromFile esperado não encontrado")
queue = queue.replace(queue_old, queue_new, 1)
queue_file.write_text(queue, encoding="utf-8")

engine_file = root / "Services" / "StudioPlaybackEngine.cs"
engine = engine_file.read_text(encoding="utf-8")
engine = engine.replace(
    '''            else if (!_deferTransition &&
                     PauseMarkerPolicy.MayPreload(_current, nextEnabled) &&''',
    '''            else if (!_deferTransition && _current?.Loop != true &&
                     PauseMarkerPolicy.MayPreload(_current, nextEnabled) &&''', 1)
engine = engine.replace(
    '''            else if (!_deferTransition && _skipSilence && _crossfadeSeconds == 0 &&''',
    '''            else if (!_deferTransition && _current?.Loop != true &&
                     _skipSilence && _crossfadeSeconds == 0 &&''', 1)
engine_file.write_text(engine, encoding="utf-8")


# Ajustes: renomear BIBLIOTECA para ACERVO e incluir gerenciador de códigos.
settings_file = root / "MainWindow.Settings.cs"
settings = settings_file.read_text(encoding="utf-8")
settings = settings.replace(
    'tabs.Items.Add(new TabItem { Header = "BIBLIOTECA", Content = BuildLibrarySettings() });',
    'tabs.Items.Add(new TabItem { Header = "ACERVO", Content = BuildLibrarySettings() });', 1)

library_end_old = '''        panel.Children.Add(scroll);
        RefreshQuickFolderSettingsList();
        return WrapSettings(panel);
    }

    private ScrollViewer BuildIntelligentTtsSettings()'''
library_end_new = '''        panel.Children.Add(scroll);
        RefreshQuickFolderSettingsList();

        panel.Children.Add(SettingsTitle("Códigos do Acervo"));
        panel.Children.Add(new TextBlock
        {
            Text = "Associe um código a uma pasta, áudio, TXT ou outro arquivo. O código da pasta é herdado pelos itens dentro dela; um código específico do arquivo tem prioridade.",
            Foreground = Brushes.LightGray, TextWrapping = TextWrapping.Wrap,
            Margin = new Thickness(7, 0, 7, 8)
        });
        panel.Children.Add(BuildAcervoCodeManager());
        return WrapSettings(panel);
    }

    private FrameworkElement BuildAcervoCodeManager()
    {
        var host = new StackPanel { Margin = new Thickness(7, 2, 7, 10) };

        void Refresh()
        {
            host.Children.Clear();
            var actions = new StackPanel { Orientation = Orientation.Horizontal };
            var addFolder = new Button { Content = "＋ Código para pasta...", MinWidth = 150 };
            var addFile = new Button { Content = "＋ Código para arquivo...", MinWidth = 150 };
            actions.Children.Add(addFolder); actions.Children.Add(addFile); host.Children.Add(actions);

            addFolder.Click += (_, _) =>
            {
                var dlg = new OpenFolderDialog { Title = "Pasta do Acervo", Multiselect = false };
                if (dlg.ShowDialog(this) != true) return;
                var code = AskQuickPadText("Código da pasta", AcervoCodeStore.ResolveCode(dlg.FolderName));
                if (string.IsNullOrWhiteSpace(code)) return;
                AcervoCodeStore.Upsert(dlg.FolderName, code, true);
                Refresh();
            };

            addFile.Click += (_, _) =>
            {
                var dlg = new OpenFileDialog
                {
                    Title = "Arquivo do Acervo",
                    Filter = "Itens do acervo|*.mp3;*.wav;*.txt|Todos os arquivos|*.*",
                    CheckFileExists = true
                };
                if (dlg.ShowDialog(this) != true) return;
                var code = AskQuickPadText("Código do item", AcervoCodeStore.ResolveCode(dlg.FileName));
                if (string.IsNullOrWhiteSpace(code)) return;
                AcervoCodeStore.Upsert(dlg.FileName, code, false);
                Refresh();
            };

            foreach (var item in AcervoCodeStore.Load()
                         .OrderBy(x => x.Code, StringComparer.OrdinalIgnoreCase))
            {
                var row = new DockPanel { Margin = new Thickness(2, 3, 2, 3) };
                var remove = new Button { Content = "✕", Tag = item, Padding = new Thickness(7, 3, 7, 3) };
                remove.Click += (_, _) =>
                {
                    if (remove.Tag is AcervoCodeAssignment current)
                        AcervoCodeStore.Remove(current.Path);
                    Refresh();
                };
                DockPanel.SetDock(remove, Dock.Right); row.Children.Add(remove);

                var edit = new Button
                {
                    Content = $"{item.Code} · {(item.IsFolder ? "PASTA" : "ITEM")} · {item.Path}",
                    Tag = item, HorizontalContentAlignment = HorizontalAlignment.Left,
                    ToolTip = item.Path, Padding = new Thickness(8, 5, 8, 5)
                };
                edit.Click += (_, _) =>
                {
                    if (edit.Tag is not AcervoCodeAssignment current) return;
                    var code = AskQuickPadText("Editar código", current.Code);
                    if (string.IsNullOrWhiteSpace(code)) return;
                    AcervoCodeStore.Upsert(current.Path, code, current.IsFolder);
                    Refresh();
                };
                row.Children.Add(edit); host.Children.Add(row);
            }
        }

        Refresh();
        return host;
    }

    private ScrollViewer BuildIntelligentTtsSettings()'''
if library_end_old not in settings:
    raise SystemExit("Final do BuildLibrarySettings não encontrado")
settings = settings.replace(library_end_old, library_end_new, 1)
settings_file.write_text(settings, encoding="utf-8")

print("Hotfix do editor de refrão e pré-escuta da grade aplicado com sucesso.")
