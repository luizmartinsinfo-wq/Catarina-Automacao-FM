import pathlib, shutil

# CATARINA AUDIO ANALYZER AUTOMATICO
# Copia os servicos de analise para a fonte reconstruida e integra ao Acervo.

services = root / "Services"
staging = pathlib.Path(__file__).parent
for name in [
    "AudioAnalysisModels.cs",
    "AudioAnalysisProfilePolicy.cs",
    "IntelligentAudioAnalyzer.cs",
    "BackgroundAudioAnalyzer.cs",
]:
    src = staging / name
    if not src.exists():
        raise SystemExit(f"{name} não encontrado")
    shutil.copy2(src, services / name)

def must_analyzer(text, old, new, label):
    if old not in text:
        raise SystemExit(label + " não encontrado")
    return text.replace(old, new, 1)

# Metadados AUTO/MANUAL no perfil compartilhado.
profile_file = services / "AudioCueProfileStore.cs"
profile = profile_file.read_text(encoding="utf-8")
profile = must_analyzer(profile,
'''    public string MixMode { get; init; } = "AUTO";
    public double OverlapSeconds { get; init; } = 2.0;''',
'''    public string MixMode { get; init; } = "AUTO";
    public double OverlapSeconds { get; init; } = 2.0;
    public string MarkerOrigin { get; init; } = "";
    public double AnalysisConfidence { get; init; }
    public int AnalyzerVersion { get; init; }
    public DateTime AnalyzedAtUtc { get; init; }''',
"metadados do perfil AUTO/MANUAL")
profile_file.write_text(profile, encoding="utf-8")

# Integração ao painel ACERVO.
settings_file = root / "MainWindow.Settings.cs"
settings = settings_file.read_text(encoding="utf-8")
anchor = '''    private ScrollViewer BuildLibrarySettings()
    {'''
helpers = r'''    private IReadOnlyList<string> AudioAnalyzerFolders()
    {
        var paths = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        if (Directory.Exists(_libraryFolder)) paths.Add(Path.GetFullPath(_libraryFolder));
        if (Directory.Exists(_legacyAcervoRoot)) paths.Add(Path.GetFullPath(_legacyAcervoRoot));
        foreach (var path in _extraQuickFolderPaths)
            if (Directory.Exists(path)) paths.Add(Path.GetFullPath(path));
        foreach (var item in AcervoCodeStore.Folders())
            if (Directory.Exists(item.Path)) paths.Add(Path.GetFullPath(item.Path));
        return paths.ToArray();
    }

    private void ConfigureAudioAnalyzer()
    {
        BackgroundAudioAnalyzer.ConfigureFolders(AudioAnalyzerFolders());
    }

    private void AudioAnalyzerStatusChanged(AudioAnalyzerStatus status)
    {
        if (status.State.Equals("ERROR", StringComparison.OrdinalIgnoreCase))
            OnUi(() => SetStatus(status.Message, true));
        StudioEventLog.Write("AUDIO_ANALYZER_" + status.State, status.Path ?? status.Message);
    }

'''
if anchor not in settings:
    raise SystemExit("âncora BuildLibrarySettings não encontrada")
settings = settings.replace(anchor, helpers + anchor, 1)

settings = must_analyzer(settings,
'''        var refresh = new Button { Content = "↻ Atualizar", MinWidth = 90 };
        actions.Children.Add(create); actions.Children.Add(existing);
        actions.Children.Add(edit); actions.Children.Add(visibility);
        actions.Children.Add(remove); actions.Children.Add(refresh);''',
'''        var refresh = new Button { Content = "↻ Atualizar", MinWidth = 90 };
        var analyze = new Button
        {
            Content = "✨ ANALISAR ACERVO",
            MinWidth = 150,
            ToolTip = "Analisa MP3/WAV em segundo plano. Ajustes MANUAIS do Catarina Marcadores nunca são sobrescritos."
        };
        actions.Children.Add(create); actions.Children.Add(existing);
        actions.Children.Add(edit); actions.Children.Add(visibility);
        actions.Children.Add(remove); actions.Children.Add(refresh);''',
"botão ANALISAR ACERVO")

settings = must_analyzer(settings,
'''        panel.Children.Add(toolbar);

        var grid = new DataGrid''',
'''        panel.Children.Add(toolbar);

        var analyzerBar = new DockPanel
        {
            Margin = new Thickness(7, 0, 7, 8),
            LastChildFill = true
        };
        analyze.HorizontalAlignment = HorizontalAlignment.Left;
        analyze.Margin = new Thickness(0, 0, 10, 0);
        DockPanel.SetDock(analyze, Dock.Left);
        analyzerBar.Children.Add(analyze);
        analyzerBar.Children.Add(new TextBlock
        {
            Text = "CATARINA AUDIO ANALYZER · novos MP3/WAV são analisados automaticamente em segundo plano. " +
                   "Use este botão uma vez para preparar os arquivos já existentes. Perfis MANUAIS ficam protegidos.",
            Foreground = new SolidColorBrush(Color.FromRgb(144, 230, 203)),
            TextWrapping = TextWrapping.Wrap,
            VerticalAlignment = VerticalAlignment.Center
        });
        panel.Children.Add(analyzerBar);

        var grid = new DataGrid''',
"explicação Analyzer")

settings = must_analyzer(settings,
'''            info.Text = $"{rows.Length} pasta(s) no cadastro · finalidade define o comportamento da grade.";
            RefreshLegacyFolderNavigation();''',
'''            var analyzer = BackgroundAudioAnalyzer.Snapshot;
            info.Text = $"{rows.Length} pasta(s) no cadastro · finalidade define o comportamento da grade.  " +
                        $"Analyzer: {analyzer.Completed} concluído(s), {analyzer.Pending} pendente(s), " +
                        $"{analyzer.Skipped} ignorado(s), {analyzer.Failed} falha(s).";
            RefreshLegacyFolderNavigation();''',
"status do Analyzer no Acervo")

settings = must_analyzer(settings,
'''            SaveNativeSurface();
            Refresh();
        }

        create.Click += (_, _) =>''',
'''            SaveNativeSurface();
            ConfigureAudioAnalyzer();
            Refresh();
        }

        create.Click += (_, _) =>''',
"reconfigurar após editar cadastro")

# Há dois blocos SaveNativeSurface/Refresh após criar e cadastrar existente.
settings = settings.replace(
'''            SaveNativeSurface();
            Refresh();
        };

        existing.Click += (_, _) =>''',
'''            SaveNativeSurface();
            ConfigureAudioAnalyzer();
            Refresh();
        };

        existing.Click += (_, _) =>''', 1)

settings = settings.replace(
'''            SaveNativeSurface();
            Refresh();
        };

        edit.Click += (_, _) => EditSelected();''',
'''            SaveNativeSurface();
            ConfigureAudioAnalyzer();
            Refresh();
        };

        edit.Click += (_, _) => EditSelected();''', 1)

settings = must_analyzer(settings,
'''            AcervoCodeStore.Remove(selected.Path);
            _hiddenQuickFolderPaths.Remove(selected.Path);
            SaveNativeSurface();
            Refresh();''',
'''            AcervoCodeStore.Remove(selected.Path);
            _hiddenQuickFolderPaths.Remove(selected.Path);
            SaveNativeSurface();
            ConfigureAudioAnalyzer();
            Refresh();''',
"reconfigurar após remover cadastro")

settings = must_analyzer(settings,
'''        refresh.Click += (_, _) => Refresh();
        search.TextChanged += (_, _) => Refresh();''',
'''        refresh.Click += (_, _) =>
        {
            ConfigureAudioAnalyzer();
            Refresh();
        };
        analyze.Click += (_, _) =>
        {
            ConfigureAudioAnalyzer();
            BackgroundAudioAnalyzer.QueueFullScan(AudioAnalyzerFolders());
            var snapshot = BackgroundAudioAnalyzer.Snapshot;
            info.Text = "Varredura enviada ao Catarina Audio Analyzer · trabalho em segundo plano, sem bloquear o AR. " +
                        $"Pendentes agora: {snapshot.Pending}.";
            SetStatus("Catarina Audio Analyzer: varredura do Acervo iniciada em segundo plano.");
        };
        search.TextChanged += (_, _) => Refresh();''',
"ações do Analyzer")
settings_file.write_text(settings, encoding="utf-8")

# Inicialização / acompanhamento / encerramento.
main_file = root / "MainWindow.xaml.cs"
main = main_file.read_text(encoding="utf-8")
main = must_analyzer(main,
'''        InitializeReadingModule();
        RefreshIntelligentTtsSummary();''',
'''        InitializeReadingModule();
        BackgroundAudioAnalyzer.StatusChanged += AudioAnalyzerStatusChanged;
        RefreshIntelligentTtsSummary();''',
"assinar status do Analyzer")

main = must_analyzer(main,
'''            _libraryFolder = state.LibraryFolder;
            _txtGradeFolder = state.TxtGradeFolder;''',
'''            _libraryFolder = state.LibraryFolder;
            ConfigureAudioAnalyzer();
            _txtGradeFolder = state.TxtGradeFolder;''',
"configurar Analyzer no carregamento")

main = must_analyzer(main,
'''        _legacyAcervoRoot = FindLegacyAcervoRoot(folder);
        _legacyAcervoCurrent = folder;
        RefreshLegacyFolderNavigation();''',
'''        _legacyAcervoRoot = FindLegacyAcervoRoot(folder);
        _legacyAcervoCurrent = folder;
        ConfigureAudioAnalyzer();
        RefreshLegacyFolderNavigation();''',
"reconfigurar Analyzer ao trocar Acervo")

main = must_analyzer(main,
'''        _quickPadPlayer.Dispose();
        _engine.Dispose();''',
'''        BackgroundAudioAnalyzer.StatusChanged -= AudioAnalyzerStatusChanged;
        BackgroundAudioAnalyzer.Stop();
        _quickPadPlayer.Dispose();
        _engine.Dispose();''',
"encerrar Analyzer")
main_file.write_text(main, encoding="utf-8")

# Testes da política de proteção MANUAL e criação AUTO, sem abrir áudio real.
tests_csproj = root / "tests" / "TimelineSmoke.csproj"
tests_proj = tests_csproj.read_text(encoding="utf-8")
insert_before = '''    <Compile Include="../Models/QueueEntry.cs" Link="QueueEntry.cs" />'''
tests_proj = must_analyzer(tests_proj, insert_before,
'''    <Compile Include="../Services/AudioCueProfileStore.cs" Link="AudioCueProfileStore.cs" />
    <Compile Include="../Services/AudioAnalysisModels.cs" Link="AudioAnalysisModels.cs" />
    <Compile Include="../Services/AudioAnalysisProfilePolicy.cs" Link="AudioAnalysisProfilePolicy.cs" />
''' + insert_before,
"arquivos de teste Analyzer")
tests_csproj.write_text(tests_proj, encoding="utf-8")

tests_file = root / "tests" / "Program.cs"
tests = tests_file.read_text(encoding="utf-8")
test_anchor = '''var zero = new DateTime(2026, 11, 7, 23, 58, 0);'''
test_code = r'''var autoAnalysis = new IntelligentAudioAnalysis
{
    DurationSeconds = 200,
    UsefulStartSeconds = 0.25,
    UsefulEndSeconds = 198.5,
    ChorusStartSeconds = 62,
    ChorusEndSeconds = 80,
    TransitionStartSeconds = 196,
    ChorusConfidence = 82,
    TransitionConfidence = 90,
    AnalyzerVersion = IntelligentAudioAnalysis.CurrentAnalyzerVersion,
    AnalyzedAtUtc = DateTime.UtcNow
};
var autoProfile = AudioAnalysisProfilePolicy.BuildAutoProfile(
    autoAnalysis, "Música", new AudioCueProfile());
Check(autoProfile.MarkerOrigin == "AUTO" &&
      Math.Abs(autoProfile.PlayStartSeconds - 0.25) < 0.001 &&
      Math.Abs(autoProfile.TransitionStartSeconds - 196) < 0.001 &&
      Math.Abs(autoProfile.TransitionInStartSeconds - 0.25) < 0.001,
    "Analyzer cria perfil musical AUTO com inicio, entrada MIX e transicao");
Check(!AudioAnalysisProfilePolicy.IsManualProtected(autoProfile),
    "perfil AUTO pode ser atualizado por nova analise");
var uncertainAnalysis = autoAnalysis with { TransitionConfidence = 48, ChorusConfidence = 30 };
var uncertainProfile = AudioAnalysisProfilePolicy.BuildAutoProfile(
    uncertainAnalysis, "Música", new AudioCueProfile());
Check(uncertainProfile.TransitionStartSeconds == 0 &&
      uncertainProfile.ChorusStartSeconds == 0,
    "baixa confianca nao inventa marcador de transicao ou refrao");
var uncertainFallback = CueTransitionPolicy.Evaluate(
    uncertainProfile, 180, 198.5, 1.5, 2);
Check(!uncertainFallback.UsesMarker && uncertainFallback.Ready,
    "sem marcador confiavel, transicao usa politica automatica existente");
var manualProfile = autoProfile with { MarkerOrigin = "MANUAL", TransitionStartSeconds = 190 };
Check(AudioAnalysisProfilePolicy.IsManualProtected(manualProfile),
    "ajuste MANUAL do Marcadores fica protegido do Analyzer");
var legacyManual = new AudioCueProfile { TransitionStartSeconds = 123 };
Check(AudioAnalysisProfilePolicy.IsManualProtected(legacyManual),
    "perfil antigo com marcador real e tratado como MANUAL por seguranca");

'''
tests = must_analyzer(tests, test_anchor, test_code + test_anchor,
"testes Analyzer")
tests_file.write_text(tests, encoding="utf-8")

print("Catarina Audio Analyzer automatico integrado.")
