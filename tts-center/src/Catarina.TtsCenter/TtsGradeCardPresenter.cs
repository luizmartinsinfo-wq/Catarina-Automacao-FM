namespace Catarina.TtsCenter;

/// <summary>
/// Layout-neutral, read-only TTS identification for the V41 playlist cards.
/// This does not alter scheduling, playback or existing queue records.
/// A status is tied to an exact occurrence/work key, NOT just @TTS_CODE,
/// because the same daily command may occur many times with different text.
/// </summary>
public enum TtsGradeIndicatorState
{
    AwaitingFacts, Scheduled, WritingText, Generating,
    Ready, Reused, Failed, Unverified
}

public sealed record TtsGradeCardModel(
    string OccurrenceId,
    string Code,
    string Program,
    string SpeechName,
    string Locutor,
    TtsGradeIndicatorState State,
    string StateText,
    string StateIcon,
    string? Error,
    TimeSpan? MeasuredDuration,
    bool IsTts = true)
{
    public string DisplayHeader => "TTS · " + Program + " · " + SpeechName;
    public string DisplaySubline => "Locutor: " + Locutor + " · " + Code;
    public string DisplayDuration => MeasuredDuration is TimeSpan d && d>TimeSpan.Zero
        ? "Duração: " + (d.TotalHours>=1?d.ToString(@"hh\:mm\:ss"):d.ToString(@"mm\:ss"))
        : "Duração: ainda não disponível";
}

public static class TtsGradeCardPresenter
{
    public static TtsGradeCardModel ForScheduledOccurrence(
        string occurrenceId, string expectedKey, string code,
        string program, string speechName, string locutor,
        TtsPreparationStatus? state)
    {
        if (string.IsNullOrWhiteSpace(occurrenceId))
            throw new ArgumentException("Ocorrência da grade sem ID",nameof(occurrenceId));
        if (string.IsNullOrWhiteSpace(expectedKey))
            throw new ArgumentException("Identificador da preparação não fornecido",nameof(expectedKey));
        if (state is null || !string.Equals(state.Key,expectedKey,StringComparison.Ordinal) ||
            !string.Equals(state.Command,code,StringComparison.OrdinalIgnoreCase))
            return new(occurrenceId,code,program,speechName,locutor,
                TtsGradeIndicatorState.Unverified,"NÃO VERIFICADO","?",
                "Sem confirmação da geração para esta ocorrência.",null);

        var (indicator,text,symbol)=state.State switch
        {
            TtsPreparationState.WaitingForFacts =>
                (TtsGradeIndicatorState.AwaitingFacts,"AGUARDANDO DADOS","◷"),
            TtsPreparationState.Scheduled =>
                (TtsGradeIndicatorState.Scheduled,"AGUARDANDO GERAÇÃO","◷"),
            TtsPreparationState.WritingText =>
                (TtsGradeIndicatorState.WritingText,"CRIANDO TEXTO","✎"),
            TtsPreparationState.GeneratingVoice =>
                (TtsGradeIndicatorState.Generating,"GERANDO VOZ","◌"),
            TtsPreparationState.Ready =>
                (TtsGradeIndicatorState.Ready,"TTS PRONTO","✓"),
            TtsPreparationState.Reused =>
                (TtsGradeIndicatorState.Reused,"ÁUDIO REUTILIZADO","✓"),
            TtsPreparationState.Failed =>
                (TtsGradeIndicatorState.Failed,"FALHA NA GERAÇÃO","!"),
            _=>(TtsGradeIndicatorState.Unverified,"ESTADO NÃO VERIFICADO","?")
        };

        // Never claim READY from a persisted state alone. Verify the expected
        // voice file exists; the duration is measured by the audio pipeline,
        // never guessed from projected clock time.
        TimeSpan? duration=null;
        if(indicator is TtsGradeIndicatorState.Ready or TtsGradeIndicatorState.Reused)
        {
            if(!ValidVerifiedMedia(state.ReadyFile,state.DurationSeconds))
                return new(occurrenceId,code,program,speechName,locutor,
                    TtsGradeIndicatorState.Unverified,"ÁUDIO NÃO DISPONÍVEL","!",
                    "A geração estava registrada, mas o arquivo não está confirmado.",null);
            duration=TimeSpan.FromSeconds(state.DurationSeconds!.Value);
        }
        return new(occurrenceId,code,program,speechName,locutor,
            indicator,text,symbol,state.Error,duration);
    }

    private static bool ValidVerifiedMedia(string? fullPath,double? seconds)
    {
        if(string.IsNullOrWhiteSpace(fullPath) ||
            !Path.IsPathFullyQualified(fullPath) ||
            seconds is null || !double.IsFinite(seconds.Value) ||
            seconds<=0 || seconds>10800) return false;
        try { return File.Exists(fullPath) && new FileInfo(fullPath).Length>=128; }
        catch(IOException) { return false; }
        catch(UnauthorizedAccessException) { return false; }
        catch(ArgumentException) { return false; }
    }
}
