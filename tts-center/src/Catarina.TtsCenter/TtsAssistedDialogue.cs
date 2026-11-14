namespace Catarina.TtsCenter;

/// <summary>
/// A live presenter asks a question, then (and ONLY after a physical click)
/// a pre-rendered guest TTS voice is requested on the AR. The presenter
/// receives the floor again after the guest audio has really ended.
/// </summary>
public sealed record TtsDialogueTemplate(
    string Id,
    string ProgramId,
    string Title,
    string PresenterName,
    string GuestPresetId,
    string OpeningPrompt,
    string ClosingPrompt,
    string ExampleExchange,
    bool RequiresVerifiedContext = true);

public sealed record TtsDialogueRequest(
    string DialogueId,
    string EditionId,
    DateTimeOffset RequestedAt,
    IReadOnlyDictionary<string,string>? VerifiedFacts = null,
    string? PresenterOpening = null,
    string? GuestFinalSpeech = null,
    string? PresenterReturn = null);

public sealed record TtsDialogueScript(
    string DialogueId,
    string EditionId,
    string ProgramName,
    string Title,
    string Presenter,
    string Guest,
    string PresenterOpeningPrompt,
    string PresenterOpening,
    string GuestText,
    string PresenterReturnPrompt,
    string PresenterReturn,
    TtsProductionWorkOrder GuestWork)
{
    public string GuestTtsKey => GuestWork.IdempotencyKey;
    public bool NeedsGuestWriting => GuestWork.NeedsScriptGeneration;
}

public static class TtsDialoguePlanner
{
    public static TtsDialogueScript Prepare(TtsProductionCatalogue catalogue,
        TtsDialogueRequest request)
    {
        ArgumentNullException.ThrowIfNull(catalogue);
        ArgumentNullException.ThrowIfNull(request);
        var issues = catalogue.Validate();
        if(issues.Count != 0)
            throw new TtsProductionBlockedException(
                "Cadastro de diálogos inválido: " + string.Join("; ", issues));
        var dialogue=catalogue.Dialogues.SingleOrDefault(x =>
            string.Equals(x.Id,request.DialogueId,StringComparison.OrdinalIgnoreCase))
            ?? throw new TtsProductionBlockedException("Diálogo não cadastrado.");
        if(string.IsNullOrWhiteSpace(request.EditionId))
            throw new TtsProductionBlockedException("Falta identificação da edição.");

        if(dialogue.RequiresVerifiedContext && (request.VerifiedFacts?.Count ?? 0)==0)
            throw new TtsProductionBlockedException(
                "Não é permitido preparar diálogo sobre fatos atuais sem contexto confirmado.");
        if(request.VerifiedFacts is not null &&
           (request.VerifiedFacts.Count>100 || request.VerifiedFacts.Any(x =>
               string.IsNullOrWhiteSpace(x.Key) || x.Value is null || x.Value.Length>10000)))
            throw new TtsProductionBlockedException("Contexto da reportagem inválido.");

        static string SafeLiveText(string? input,string name)
        {
            if(input is null) return "";
            var text=input.Trim();
            if(text.Length>20000 || text.Contains("{{",StringComparison.Ordinal) ||
               text.Contains("}}",StringComparison.Ordinal))
                throw new TtsProductionBlockedException(name+" contém variáveis ou texto grande demais.");
            return text;
        }
        var opening=SafeLiveText(request.PresenterOpening,"Chamada ao vivo");
        var closing=SafeLiveText(request.PresenterReturn,"Retorno ao vivo");
        var guestSpeech=SafeLiveText(request.GuestFinalSpeech,"Resposta TTS");
        if(string.IsNullOrWhiteSpace(guestSpeech)) guestSpeech = "";

        var hostPlan=TtsProductionPlanner.Plan(catalogue,
            new TtsProductionRequest(dialogue.GuestPresetId,request.EditionId,
                TtsTrigger.Manual,request.RequestedAt,request.VerifiedFacts,
                string.IsNullOrWhiteSpace(guestSpeech) ? null : guestSpeech));
        var program=catalogue.Programs.Single(x=>string.Equals(x.Id,dialogue.ProgramId,
            StringComparison.OrdinalIgnoreCase));
        return new(dialogue.Id,request.EditionId,program.Name,
            dialogue.Title,dialogue.PresenterName,hostPlan.Artist,
            dialogue.OpeningPrompt,opening,
            hostPlan.ReadyToSpeakText ?? "",
            dialogue.ClosingPrompt,closing,hostPlan);
    }
}

public enum TtsDialogueManualState
{
    WaitingForAudio, ReadyForManualPlay, PlayRequested,
    GuestOnAir, AwaitingPresenterReturn, Finished, Interrupted
}

/// <summary>
/// No polling or scheduled auto-play. Only the operator's PLAY callback may
/// request audio routing. Start/end confirmations come from the host; a
/// missing confirmation cannot automatically progress the dialogue.
/// </summary>
public sealed class TtsDialogueManualSession
{
    private readonly TtsDialogueScript _script;
    private TtsReadyAudio? _ready;
    public TtsDialogueManualState State { get; private set; } =
        TtsDialogueManualState.WaitingForAudio;
    public string GuestWorkKey => _script.GuestTtsKey;
    public TtsReadyAudio? ReadyAudio => _ready;

    public TtsDialogueManualSession(TtsDialogueScript script)
    {
        _script=script ?? throw new ArgumentNullException(nameof(script));
    }

    public void SetRenderedGuestAudio(TtsReadyAudio ready)
    {
        ArgumentNullException.ThrowIfNull(ready);
        if(State is TtsDialogueManualState.GuestOnAir or
            TtsDialogueManualState.PlayRequested or TtsDialogueManualState.Finished)
            throw new InvalidOperationException("Não substitua o áudio durante a conversa.");
        if(!string.Equals(ready.IdempotencyKey,_script.GuestTtsKey,
               StringComparison.Ordinal) ||
            !string.Equals(ready.Command,_script.GuestWork.Command,
                StringComparison.OrdinalIgnoreCase) ||
            !File.Exists(ready.Path) || new FileInfo(ready.Path).Length<128 ||
            ready.Duration<=TimeSpan.Zero)
            throw new TtsProductionBlockedException(
                "A resposta gravada não corresponde a esta edição do diálogo.");
        _ready=ready;
        State=TtsDialogueManualState.ReadyForManualPlay;
    }

    // Only wire this method to a REAL operator button click.
    public TtsReadyAudio RequestPlayByOperator()
    {
        if(State!=TtsDialogueManualState.ReadyForManualPlay || _ready is null)
            throw new TtsProductionBlockedException(
                "Resposta indisponível ou já disparada. Aguarde o preparo do áudio.");
        if(!File.Exists(_ready.Path))
        {
            _ready=null;
            State=TtsDialogueManualState.WaitingForAudio;
            throw new TtsProductionBlockedException(
                "O arquivo da resposta desapareceu; não é permitido fazer PLAY.");
        }
        State=TtsDialogueManualState.PlayRequested;
        return _ready;
    }

    public void PlaybackStartedByAr()
    {
        if(State!=TtsDialogueManualState.PlayRequested)
            throw new InvalidOperationException("O AR não recebeu solicitação manual de PLAY.");
        State=TtsDialogueManualState.GuestOnAir;
    }

    public void PlaybackEndedByAr(bool completed)
    {
        if(State is not (TtsDialogueManualState.GuestOnAir or
            TtsDialogueManualState.PlayRequested))
            throw new InvalidOperationException("Não há resposta TTS em execução.");
        State=completed ? TtsDialogueManualState.AwaitingPresenterReturn :
            TtsDialogueManualState.Interrupted;
    }

    public void RequestFailed()
    {
        if(State!=TtsDialogueManualState.PlayRequested)
            throw new InvalidOperationException("Não há disparo aguardando confirmação.");
        State=TtsDialogueManualState.ReadyForManualPlay;
    }

    public void MarkReturnReadByOperator()
    {
        if(State!=TtsDialogueManualState.AwaitingPresenterReturn)
            throw new InvalidOperationException(
                "Aguarde a conclusão confirmada da resposta antes de marcar o retorno.");
        State=TtsDialogueManualState.Finished;
    }
}
