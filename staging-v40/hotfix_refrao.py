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

print("Hotfix do editor de refrão aplicado com sucesso.")
