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

            if (dialog.ShowDialog() != true) return;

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
            _total = Math.Max(0.1, reader.TotalTime.TotalSeconds);
        }
        catch (Exception ex)
        {
            throw new InvalidOperationException("O áudio não pôde ser aberto pelo editor de refrão.", ex);
        }
'''

if cue_old not in cue:
    raise SystemExit("Trecho de abertura do AudioCueEditorWindow esperado não encontrado")
cue = cue.replace(cue_old, cue_new, 1)
cue_file.write_text(cue, encoding="utf-8")

print("Hotfix do editor de refrão aplicado com sucesso.")
