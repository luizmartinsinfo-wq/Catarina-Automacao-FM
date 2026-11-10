# MOTOR PROFISSIONAL V2
# - esquema do AudioCueProfile alinhado com Catarina Marcadores
# - ENTRADA MIX usada no áudio que entra durante a transição
# - ganho por arquivo aplicado no AR, de forma não destrutiva
# - opção "Editar MIX A → próximo" na grade, abrindo os dois áudios no Marcadores

def must_prof(text, old, new, label):
    if old not in text:
        raise SystemExit(label + " não encontrado")
    return text.replace(old, new, 1)

# 1) Perfil compartilhado com o Catarina Marcadores.
profile_file = root / "Services" / "AudioCueProfileStore.cs"
profile = profile_file.read_text(encoding="utf-8")
start = profile.index("public sealed record AudioCueProfile")
end = profile.index("public static class AudioCueProfileStore", start)
new_record = r'''public sealed record AudioCueProfile
{
    public double ChorusStartSeconds { get; init; }
    public double ChorusEndSeconds { get; init; }
    public double PlayStartSeconds { get; init; }
    public double TransitionInStartSeconds { get; init; }
    public double TransitionStartSeconds { get; init; }
    public double EndAtSeconds { get; init; }
    public double GainDb { get; init; }
    public double NormalizeTargetPeakPercent { get; init; } = 99.9;
    public bool AutoLevelEnabled { get; init; }
    public double AutoLevelTargetDbfs { get; init; } = -16.0;
    public double AutoLevelStrength { get; init; } = 0.85;
    public string MixMode { get; init; } = "AUTO";
    public double OverlapSeconds { get; init; } = 2.0;

    // Reservados para a próxima etapa do Marcadores 2 / Catarina Mix.
    // Zero = ainda não definido pelo operador.
    public double IntroEndSeconds { get; init; }
    public double OutroStartSeconds { get; init; }
    public double FadeOutStartSeconds { get; init; }
    public double FadeEndSeconds { get; init; }

    public AudioCueProfile Validated(double totalSeconds)
    {
        totalSeconds = Math.Max(0, double.IsFinite(totalSeconds) ? totalSeconds : 0);
        var playStart = Math.Clamp(double.IsFinite(PlayStartSeconds) ? PlayStartSeconds : 0, 0, totalSeconds);
        var endAt = Math.Clamp(
            double.IsFinite(EndAtSeconds) && EndAtSeconds > 0 ? EndAtSeconds : totalSeconds,
            playStart, totalSeconds);
        var chorusStart = Math.Clamp(
            double.IsFinite(ChorusStartSeconds) ? ChorusStartSeconds : 0, 0, totalSeconds);
        var chorusEnd = Math.Clamp(
            double.IsFinite(ChorusEndSeconds) && ChorusEndSeconds > chorusStart
                ? ChorusEndSeconds : Math.Min(totalSeconds, chorusStart + 20),
            chorusStart, totalSeconds);
        var transitionInStart = Math.Clamp(
            double.IsFinite(TransitionInStartSeconds) ? TransitionInStartSeconds : 0,
            0, endAt);
        var transitionStart = Math.Clamp(
            double.IsFinite(TransitionStartSeconds) && TransitionStartSeconds > 0
                ? TransitionStartSeconds : endAt,
            playStart, endAt);
        var gainDb = Math.Clamp(double.IsFinite(GainDb) ? GainDb : 0, -24, 24);
        var normalizeTarget = NormalizeTargetPeakPercent <= 0
            ? 99.9 : Math.Clamp(NormalizeTargetPeakPercent, 1, 100);
        var levelTarget = double.IsFinite(AutoLevelTargetDbfs)
            ? Math.Clamp(AutoLevelTargetDbfs, -24, -8) : -16.0;
        var levelStrength = double.IsFinite(AutoLevelStrength)
            ? Math.Clamp(AutoLevelStrength, 0, 1) : 0.85;
        var mixMode = string.Equals(MixMode, "MANUAL", StringComparison.OrdinalIgnoreCase)
            ? "MANUAL" : "AUTO";
        var overlap = Math.Clamp(double.IsFinite(OverlapSeconds) ? OverlapSeconds : 2.0, 0.1, 8.0);

        double OptionalMarker(double value, double min, double max) =>
            double.IsFinite(value) && value > 0 ? Math.Clamp(value, min, max) : 0;

        return this with
        {
            PlayStartSeconds = playStart,
            TransitionInStartSeconds = transitionInStart,
            TransitionStartSeconds = transitionStart,
            EndAtSeconds = endAt,
            ChorusStartSeconds = chorusStart,
            ChorusEndSeconds = chorusEnd,
            GainDb = gainDb,
            NormalizeTargetPeakPercent = normalizeTarget,
            AutoLevelTargetDbfs = levelTarget,
            AutoLevelStrength = levelStrength,
            MixMode = mixMode,
            OverlapSeconds = overlap,
            IntroEndSeconds = OptionalMarker(IntroEndSeconds, playStart, endAt),
            OutroStartSeconds = OptionalMarker(OutroStartSeconds, playStart, endAt),
            FadeOutStartSeconds = OptionalMarker(FadeOutStartSeconds, playStart, endAt),
            FadeEndSeconds = OptionalMarker(FadeEndSeconds, playStart, endAt)
        };
    }
}

'''
profile = profile[:start] + new_record + profile[end:]
profile_file.write_text(profile, encoding="utf-8")

# 2) Ganho não destrutivo no deck AR.
engine_file = root / "Services" / "StudioPlaybackEngine.cs"
engine = engine_file.read_text(encoding="utf-8")
engine = must_prof(engine,
'''    private float _volume = 1f;
    private float _envelope = 1f;
    private double _tailSilenceSeconds;''',
'''    private float _volume = 1f;
    private float _envelope = 1f;
    private float _profileGain = 1f;
    private double _tailSilenceSeconds;''',
"campo de ganho do perfil")

engine = must_prof(engine,
'''    private void ApplyGain()
    {
        if (_volumeProvider is not null) _volumeProvider.Volume = _volume * _envelope;
    }''',
'''    private void ApplyGain()
    {
        if (_volumeProvider is not null)
            _volumeProvider.Volume = _volume * _envelope * _profileGain;
    }''',
"ApplyGain")

engine = must_prof(engine,
'''        TimeSpan? startAt = null, double silenceThresholdDb = -48,
        double analysisWindowSeconds = 6, TimeSpan? stopAt = null,
        TimeSpan? segmentStart = null, TimeSpan? segmentDuration = null, bool continuousLoop = false)''',
'''        TimeSpan? startAt = null, double silenceThresholdDb = -48,
        double analysisWindowSeconds = 6, TimeSpan? stopAt = null,
        TimeSpan? segmentStart = null, TimeSpan? segmentDuration = null,
        bool continuousLoop = false, double gainDb = 0)''',
"assinatura AudioDeck.Play")

engine = must_prof(engine,
'''                _continuousLoop = continuousLoop;
                _shortPreview = previewLength is not null || segmentDuration is not null;''',
'''                _continuousLoop = continuousLoop;
                _profileGain = (float)Math.Pow(10d,
                    Math.Clamp(double.IsFinite(gainDb) ? gainDb : 0, -24, 24) / 20d);
                _shortPreview = previewLength is not null || segmentDuration is not null;''',
"carregar ganho do perfil")

engine = must_prof(engine,
'''        _tailSilenceSeconds = 0;
        _device?.Dispose();''',
'''        _tailSilenceSeconds = 0;
        _profileGain = 1f;
        _device?.Dispose();''',
"reset ganho do perfil")

# Na transição, ENTRADA MIX do próximo arquivo tem prioridade.
engine = must_prof(engine,
'''                            startAt: cueProfile.PlayStartSeconds > 0 ? TimeSpan.FromSeconds(cueProfile.PlayStartSeconds) : null,
                            silenceThresholdDb: decision.IncomingProfile.SilenceThresholdDb,''',
'''                            startAt: cueProfile.TransitionInStartSeconds > 0
                                ? TimeSpan.FromSeconds(cueProfile.TransitionInStartSeconds)
                                : cueProfile.PlayStartSeconds > 0
                                    ? TimeSpan.FromSeconds(cueProfile.PlayStartSeconds) : null,
                            silenceThresholdDb: decision.IncomingProfile.SilenceThresholdDb,''',
"entrada MIX no deck de transição")

engine = must_prof(engine,
'''                            continuousLoop: candidate.Loop);''',
'''                            continuousLoop: candidate.Loop,
                            gainDb: cueProfile.GainDb);''',
"ganho do candidato em transição")

# Na partida normal, usa INÍCIO ÚTIL, não ENTRADA MIX.
engine = must_prof(engine,
'''                        continuousLoop: next.Loop);''',
'''                        continuousLoop: next.Loop,
                        gainDb: cueProfile.GainDb);''',
"ganho da partida normal")

engine_file.write_text(engine, encoding="utf-8")

# 3) Abrir MIX A → B pela grade.
features_file = root / "MainWindow.Features.cs"
features = features_file.read_text(encoding="utf-8")
anchor = '''    private void OpenAudioCueEditor(QueueEntry audio'''
mix_handler = r'''    private void AudioCueMixForSelectedSchedule_Click(object sender, RoutedEventArgs e)
    {
        var selected = SelectedOperationalRow();
        var currentPath = selected?.QueuedItem?.Path ?? selected?.PlannedItem?.AudioPath;
        if (selected is null || string.IsNullOrWhiteSpace(currentPath) || !File.Exists(currentPath))
        {
            SetStatus("Selecione um áudio existente para editar a transição A → B.", true);
            return;
        }

        if (OperationalScheduleGrid.ItemsSource is not IEnumerable<OperationalScheduleRow> source)
        {
            SetStatus("A programação visual não está disponível para localizar o próximo áudio.", true);
            return;
        }

        var rows = source.ToArray();
        var index = Array.FindIndex(rows, row =>
            string.Equals(row.Key, selected.Key, StringComparison.OrdinalIgnoreCase));
        if (index < 0)
        {
            SetStatus("Não foi possível localizar o áudio selecionado na grade.", true);
            return;
        }

        string? nextPath = null;
        for (var i = index + 1; i < rows.Length; i++)
        {
            var row = rows[i];
            if (row.State == "HISTÓRICO" || row.QueuedItem?.IsPauseCommand == true) continue;
            var candidate = row.QueuedItem?.Path ?? row.PlannedItem?.AudioPath;
            if (string.IsNullOrWhiteSpace(candidate) || !File.Exists(candidate)) continue;
            nextPath = candidate;
            break;
        }

        if (string.IsNullOrWhiteSpace(nextPath))
        {
            SetStatus("Não há próximo áudio válido depois deste item para montar o MIX A → B.", true);
            return;
        }

        OpenAudioCueEditor(QueueEntry.FromFile(currentPath), nextPath);
    }

'''
if anchor not in features:
    raise SystemExit("âncora OpenAudioCueEditor não encontrada")
features = features.replace(anchor, mix_handler + anchor, 1)

features = must_prof(features,
'''    private void OpenAudioCueEditor(QueueEntry audio)
    {''',
'''    private void OpenAudioCueEditor(QueueEntry audio, string? nextAudioPath = null)
    {''',
"assinatura do editor externo")

features = must_prof(features,
'''            start.ArgumentList.Add(audio.Path);

            var process = System.Diagnostics.Process.Start(start);''',
'''            start.ArgumentList.Add(audio.Path);
            if (!string.IsNullOrWhiteSpace(nextAudioPath) && File.Exists(nextAudioPath))
                start.ArgumentList.Add(nextAudioPath);

            var process = System.Diagnostics.Process.Start(start);''',
"segundo argumento para Marcadores")

features = must_prof(features,
'''            SetStatus("Editando no Catarina Marcadores: " + audio.Title +
                " · o AR continua independente.");''',
'''            SetStatus(!string.IsNullOrWhiteSpace(nextAudioPath)
                ? "Editando MIX A → B no Catarina Marcadores · o AR continua independente."
                : "Editando no Catarina Marcadores: " + audio.Title +
                  " · o AR continua independente.");''',
"status do MIX")
features_file.write_text(features, encoding="utf-8")

xaml_file = root / "MainWindow.xaml"
xaml = xaml_file.read_text(encoding="utf-8")
xaml = must_prof(xaml,
'''                            <MenuItem Header="Editar no Catarina Marcadores..." Click="AudioCueEditorForSelectedSchedule_Click" />''',
'''                            <MenuItem Header="Editar no Catarina Marcadores..." Click="AudioCueEditorForSelectedSchedule_Click" />
                            <MenuItem Header="Editar MIX A → próximo..." Click="AudioCueMixForSelectedSchedule_Click" />''',
"menu MIX A-B")
xaml_file.write_text(xaml, encoding="utf-8")

print("Motor Profissional V2 aplicado.")


# 4) Contagem de INTRO / indicação de OUTRO no card NO AR.
engine_file = root / "Services" / "StudioPlaybackEngine.cs"
engine = engine_file.read_text(encoding="utf-8")
anchor = '''    public (TimeSpan Position, TimeSpan Duration, bool Active, bool CanSeek) AirProgress
    {'''
if anchor not in engine:
    raise SystemExit("AirProgress não encontrado")
intro_prop = '''    public double AirSourcePositionSeconds
    {
        get
        {
            lock (_sync)
                return _currentDeck.SourcePositionSeconds;
        }
    }

'''
engine = engine.replace(anchor, intro_prop + anchor, 1)
engine_file.write_text(engine, encoding="utf-8")

xaml_file = root / "MainWindow.xaml"
xaml = xaml_file.read_text(encoding="utf-8")
xaml = must_prof(xaml,
'''                <TextBlock Text="Reprodução automática no ar" Foreground="#DAB98B" FontSize="9" />''',
'''                <TextBlock x:Name="LegacyOnAirCueText" Text="Reprodução automática no ar"
                           Foreground="#DAB98B" FontSize="9" />''',
"texto de INTRO no card NO AR")
xaml_file.write_text(xaml, encoding="utf-8")

main_file = root / "MainWindow.xaml.cs"
main = main_file.read_text(encoding="utf-8")
needle = '''        if (LegacyLastAudioText is not null)
            LegacyLastAudioText.Text = LastMusicTitle();

        var paused = _engine.IsPaused || _engine.IsWaitingOnPauseCommand;'''
replacement = '''        if (LegacyLastAudioText is not null)
            LegacyLastAudioText.Text = LastMusicTitle();

        if (LegacyOnAirCueText is not null)
        {
            var cueText = "Reprodução automática no ar";
            if (onAir is not null && !string.IsNullOrWhiteSpace(onAir.Path))
            {
                var profile = AudioCueProfileStore.Get(onAir.Path);
                var sourcePosition = _engine.AirSourcePositionSeconds;
                if (double.IsFinite(sourcePosition))
                {
                    if (profile.IntroEndSeconds > sourcePosition + 0.05)
                    {
                        var introRemaining = TimeSpan.FromSeconds(
                            Math.Max(0, profile.IntroEndSeconds - sourcePosition));
                        cueText = "INTRO  " + CountdownLabel(introRemaining);
                    }
                    else if (profile.OutroStartSeconds > 0 &&
                             sourcePosition >= profile.OutroStartSeconds)
                        cueText = "OUTRO · janela de saída";
                }
            }
            LegacyOnAirCueText.Text = cueText;
        }

        var paused = _engine.IsPaused || _engine.IsWaitingOnPauseCommand;'''
if needle not in main:
    raise SystemExit("ponto UpdateLegacyTransport para INTRO não encontrado")
main = main.replace(needle, replacement, 1)
main_file.write_text(main, encoding="utf-8")


# 5) Testes de regressão do motor profissional.
tests_file = root / "tests" / "Program.cs"
tests = tests_file.read_text(encoding="utf-8")
needle = '''    File.WriteAllText(v28JournalPath, "{ arquivo quebrado");
    var v28Corrupt = new OperatorPlanJournal(v28JournalPath);'''
replacement = '''    var markerCue = new AudioCueProfile
    {
        PlayStartSeconds = 0,
        TransitionStartSeconds = 8,
        EndAtSeconds = 10,
        TransitionInStartSeconds = 1.25,
        GainDb = 2.5
    };
    var beforeMarker = CueTransitionPolicy.Evaluate(markerCue, 7.98, 10, 2.02, 2);
    var onMarker = CueTransitionPolicy.Evaluate(markerCue, 8.00, 10, 2.00, 2);
    Check(!beforeMarker.Ready && onMarker.Ready && onMarker.UsesMarker &&
        Math.Abs(onMarker.WindowSeconds - 2) < 0.001,
        "marcador TRANSICAO governa o disparo exato, sem antecipacao por silencio");

    var validatedProfessional = markerCue.Validated(12);
    Check(Math.Abs(validatedProfessional.TransitionInStartSeconds - 1.25) < 0.001 &&
        Math.Abs(validatedProfessional.GainDb - 2.5) < 0.001,
        "ENTRADA MIX e ganho por arquivo sobrevivem a validacao compartilhada");

    var fallbackTransition = CueTransitionPolicy.Evaluate(
        new AudioCueProfile(), 5, 10, 1.5, 2);
    Check(fallbackTransition.Ready && !fallbackTransition.UsesMarker,
        "sem marcador explicito, motor conserva fallback automatico");

    File.WriteAllText(v28JournalPath, "{ arquivo quebrado");
    var v28Corrupt = new OperatorPlanJournal(v28JournalPath);'''
if needle not in tests:
    raise SystemExit("ponto de testes profissionais não encontrado")
tests = tests.replace(needle, replacement, 1)
tests_file.write_text(tests, encoding="utf-8")
