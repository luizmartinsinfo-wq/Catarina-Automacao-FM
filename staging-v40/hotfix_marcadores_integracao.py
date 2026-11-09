# INTEGRAÇÃO CATARINA MARCADORES
# O Catarina Nativo deixa de abrir o editor interno e chama Catarina.Marcadores.exe
# como processo isolado. O caminho é localizado automaticamente ou escolhido uma
# única vez pelo operador e fica memorizado.

def must_replace_markers(text, old, new, label):
    if old not in text:
        raise SystemExit(label + " não encontrado")
    return text.replace(old, new, 1)

# Serviço simples para localizar e memorizar o executável externo.
locator_file = root / "Services" / "CatarinaMarkersPathStore.cs"
locator_file.write_text(r'''using System.IO;

namespace Catarina.Native.Services;

public static class CatarinaMarkersPathStore
{
    private static string ConfigFile => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "Catarina.Automacao.Nativo", "catarina-marcadores-path.txt");

    public static string? Resolve()
    {
        try
        {
            if (File.Exists(ConfigFile))
            {
                var saved = File.ReadAllText(ConfigFile).Trim();
                if (File.Exists(saved)) return saved;
            }
        }
        catch { }

        var candidates = new[]
        {
            Path.Combine(AppContext.BaseDirectory, "Catarina.Marcadores.exe"),
            Path.Combine(AppContext.BaseDirectory, "Marcadores", "Catarina.Marcadores.exe"),
            Path.Combine(
                Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                "Catarina.Automacao.Nativo", "Tools", "Catarina.Marcadores.exe")
        };

        return candidates.FirstOrDefault(File.Exists);
    }

    public static void Save(string path)
    {
        if (string.IsNullOrWhiteSpace(path) || !File.Exists(path)) return;
        try
        {
            Directory.CreateDirectory(Path.GetDirectoryName(ConfigFile)!);
            File.WriteAllText(ConfigFile, Path.GetFullPath(path));
        }
        catch { }
    }
}
''', encoding="utf-8")

# O cache de marcadores passa a perceber alterações feitas por outro processo.
profile_file = root / "Services" / "AudioCueProfileStore.cs"
profile = profile_file.read_text(encoding="utf-8")
profile = must_replace_markers(profile,
'''    private static Dictionary<string, AudioCueProfile>? _cache;
    private static string FileName => Path.Combine(''',
'''    private static Dictionary<string, AudioCueProfile>? _cache;
    private static DateTime _cacheWriteUtc = DateTime.MinValue;
    private static string FileName => Path.Combine(''',
"campo do cache de marcadores")

profile = must_replace_markers(profile,
'''            File.Move(tmp, FileName, true);
            _cache = all;''',
'''            File.Move(tmp, FileName, true);
            _cache = all;
            _cacheWriteUtc = File.Exists(FileName)
                ? File.GetLastWriteTimeUtc(FileName) : DateTime.MinValue;''',
"save do cache de marcadores")

profile = must_replace_markers(profile,
'''    private static Dictionary<string, AudioCueProfile> LoadCore()
    {
        if (_cache is not null) return new Dictionary<string, AudioCueProfile>(_cache, StringComparer.OrdinalIgnoreCase);
        try
        {
            var all = File.Exists(FileName)
                ? JsonSerializer.Deserialize<Dictionary<string, AudioCueProfile>>(File.ReadAllText(FileName))
                : null;
            _cache = all is null
                ? new Dictionary<string, AudioCueProfile>(StringComparer.OrdinalIgnoreCase)
                : new Dictionary<string, AudioCueProfile>(all, StringComparer.OrdinalIgnoreCase);
        }
        catch { _cache = new Dictionary<string, AudioCueProfile>(StringComparer.OrdinalIgnoreCase); }
        return new Dictionary<string, AudioCueProfile>(_cache, StringComparer.OrdinalIgnoreCase);
    }''',
'''    public static void InvalidateCache()
    {
        lock (Sync)
        {
            _cache = null;
            _cacheWriteUtc = DateTime.MinValue;
        }
    }

    private static Dictionary<string, AudioCueProfile> LoadCore()
    {
        var diskWriteUtc = File.Exists(FileName)
            ? File.GetLastWriteTimeUtc(FileName) : DateTime.MinValue;
        if (_cache is not null && diskWriteUtc == _cacheWriteUtc)
            return new Dictionary<string, AudioCueProfile>(_cache, StringComparer.OrdinalIgnoreCase);

        try
        {
            var all = File.Exists(FileName)
                ? JsonSerializer.Deserialize<Dictionary<string, AudioCueProfile>>(File.ReadAllText(FileName))
                : null;
            _cache = all is null
                ? new Dictionary<string, AudioCueProfile>(StringComparer.OrdinalIgnoreCase)
                : new Dictionary<string, AudioCueProfile>(all, StringComparer.OrdinalIgnoreCase);
            _cacheWriteUtc = diskWriteUtc;
        }
        catch
        {
            _cache = new Dictionary<string, AudioCueProfile>(StringComparer.OrdinalIgnoreCase);
            _cacheWriteUtc = diskWriteUtc;
        }
        return new Dictionary<string, AudioCueProfile>(_cache, StringComparer.OrdinalIgnoreCase);
    }''',
"LoadCore do cache de marcadores")
profile_file.write_text(profile, encoding="utf-8")

# Substituir a janela interna pelo processo Catarina Marcadores.
features_file = root / "MainWindow.Features.cs"
features = features_file.read_text(encoding="utf-8")
old_method = '''    private void OpenAudioCueEditor(QueueEntry audio)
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
        SaveSession(silent: true);
        SetStatus("Refrão e pontos de execução/transição salvos para " + audio.Title + ".");
    }'''
new_method = '''    private void OpenAudioCueEditor(QueueEntry audio)
    {
        if (string.IsNullOrWhiteSpace(audio.Path) || !File.Exists(audio.Path))
        {
            SetStatus("O áudio selecionado não existe mais no disco.", true);
            return;
        }

        var markersExe = CatarinaMarkersPathStore.Resolve();
        if (string.IsNullOrWhiteSpace(markersExe) || !File.Exists(markersExe))
        {
            var picker = new OpenFileDialog
            {
                Title = "Localize o Catarina Marcadores",
                Filter = "Catarina Marcadores|Catarina.Marcadores.exe|Aplicativos Windows (*.exe)|*.exe",
                CheckFileExists = true,
                Multiselect = false
            };
            if (picker.ShowDialog(this) != true)
            {
                SetStatus("Catarina Marcadores não localizado. A edição foi cancelada.", true);
                return;
            }

            if (!string.Equals(Path.GetFileName(picker.FileName), "Catarina.Marcadores.exe",
                    StringComparison.OrdinalIgnoreCase))
            {
                if (MessageBox.Show(this,
                        "O arquivo selecionado não se chama Catarina.Marcadores.exe.\\n\\n" +
                        "Deseja usar este executável mesmo assim?",
                        "Confirmar editor externo",
                        MessageBoxButton.YesNo, MessageBoxImage.Question,
                        MessageBoxResult.No) != MessageBoxResult.Yes)
                    return;
            }

            markersExe = picker.FileName;
            CatarinaMarkersPathStore.Save(markersExe);
        }

        try
        {
            var start = new System.Diagnostics.ProcessStartInfo
            {
                FileName = markersExe,
                UseShellExecute = true,
                WorkingDirectory = Path.GetDirectoryName(markersExe) ?? AppContext.BaseDirectory
            };
            start.ArgumentList.Add(audio.Path);

            var process = System.Diagnostics.Process.Start(start);
            if (process is null)
            {
                SetStatus("Não foi possível iniciar o Catarina Marcadores.", true);
                return;
            }

            CatarinaMarkersPathStore.Save(markersExe);
            process.EnableRaisingEvents = true;
            process.Exited += (_, _) =>
            {
                try
                {
                    Dispatcher.BeginInvoke(() =>
                    {
                        AudioCueProfileStore.InvalidateCache();
                        _ = AudioCueProfileStore.Get(audio.Path);
                        SetStatus("Catarina Marcadores fechado · pontos atualizados para " + audio.Title + ".");
                    });
                }
                catch { }
                finally { process.Dispose(); }
            };

            SetStatus("Editando no Catarina Marcadores: " + audio.Title +
                " · o AR continua independente.");
        }
        catch (Exception ex)
        {
            SetStatus("Não foi possível abrir o Catarina Marcadores: " + ex.Message, true);
        }
    }'''
features = must_replace_markers(features, old_method, new_method, "OpenAudioCueEditor interno")
features_file.write_text(features, encoding="utf-8")

# Atualizar os textos da interface para deixar claro que o editor é externo.
xaml_file = root / "MainWindow.xaml"
xaml = xaml_file.read_text(encoding="utf-8")
xaml = xaml.replace(
    'Header="Criar / editar refrão e transição..." Click="AudioCueEditorForSelectedSchedule_Click"',
    'Header="Editar no Catarina Marcadores..." Click="AudioCueEditorForSelectedSchedule_Click"')
xaml = xaml.replace(
    'Header="Criar / editar refrão e transição..." Click="AudioCueEditorForSelectedLibrary_Click"',
    'Header="Editar no Catarina Marcadores..." Click="AudioCueEditorForSelectedLibrary_Click"')
xaml_file.write_text(xaml, encoding="utf-8")
