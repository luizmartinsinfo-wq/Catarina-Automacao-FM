using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;

namespace Catarina.TtsCenter;

/// <summary>
/// An OPERATOR may choose an output for each edition without changing the
/// saved recipe: read in studio, review then Google TTS, or automatic TTS.
/// This model neither calls an API nor starts any AR playback.
/// </summary>
public enum TtsEditionDelivery
{
    LivePresenterText,
    ReviewThenVoice,
    AutomaticVoice
}

public enum TtsEditionPhase
{
    WaitingForLiveFacts,
    WaitingForText,
    TextNeedsReview,
    TextApproved,
    ReadyForPresenter,
    GeneratingVoice,
    AudioReady,
    Failed
}

public sealed record TtsEditionSource(string Title,string Url);

public sealed record TtsProgramBlockAssignment(string BlockId,string Code);

public sealed record TtsEditorialEdition(
    string EditionId,
    string ProgramRunId,
    string ProgramId,
    string BlockId,
    string RecipeCode,
    TtsEditionDelivery Delivery,
    bool DependsOnLiveData,
    TtsEditionPhase Phase,
    string? Script = null,
    string? ScriptHash = null,
    string? ApprovedScriptHash = null,
    TtsReadyAudio? Audio = null,
    string? Error = null,
    IReadOnlyList<TtsEditionSource>? Sources = null,
    string? OperatorNotes = null,
    string? AudioSha256 = null,
    string? VoiceStyleId = null,
    string? PublishedRecipeCode = null)
{
    public bool IsReadyToRead => Delivery==TtsEditionDelivery.LivePresenterText &&
        Phase==TtsEditionPhase.ReadyForPresenter &&
        ScriptHash==ApprovedScriptHash;

    public bool IsReadyToPlay => Delivery!=TtsEditionDelivery.LivePresenterText &&
        Phase==TtsEditionPhase.AudioReady &&
        ScriptHash==ApprovedScriptHash &&
        Audio is not null;

    public bool RequiresHumanApproval =>
        Delivery!=TtsEditionDelivery.AutomaticVoice;
}

public sealed record TtsProgrammeProductionBatch(
    string ProgramId,string ProgramRunId,
    IReadOnlyList<TtsEditorialEdition> Editions)
{
    public int PendingLiveCount => Editions.Count(x=>
        x.Phase==TtsEditionPhase.WaitingForLiveFacts);
}

/// <summary>
/// A catalogue of usable placeholders for the UI to show below script fields.
/// Resolution is done by the verified context adapter, not by this catalogue.
/// Live variables must NEVER be guessed from the TXT block label.
/// </summary>
public sealed record TtsScriptVariable(
    string Token,string Description,bool RequiresLiveSource);

public static class TtsScriptVariables
{
    public static IReadOnlyList<TtsScriptVariable> Available { get; } =
    [
        new("{{RADIO}}","Nome da emissora",false),
        new("{{PROGRAMA}}","Programa em execução",false),
        new("{{DATA}}","Data da edição",false),
        new("{{DIA_SEMANA}}","Dia da semana",false),
        new("{{PERIODO}}","Bom dia, boa tarde ou boa noite",true),
        new("{{HORA}}","Hora real no instante do disparo",true),
        new("{{MUSICA_ANTERIOR}}","Música realmente concluída no AR",true),
        new("{{MUSICA_ATUAL}}","Música confirmada em reprodução no AR",true),
        new("{{PROXIMA_MUSICA}}","Próxima música confirmada na fila",true),
        new("{{ARTISTA}}","Artista confirmado da música referenciada",true),
        new("{{TEMPERATURA}}","Temperatura observada com horário da medição",true),
        new("{{SENSACAO}}","Sensação térmica observada",true),
        new("{{TEMPO_AGORA}}","Condições do tempo atuais, com fonte",true)
    ];

    private static readonly string[] LiveTokens=Available
        .Where(x=>x.RequiresLiveSource)
        .Select(x=>x.Token).ToArray();

    public static bool NeedsLiveResolution(string? scriptOrTemplate) =>
        !string.IsNullOrWhiteSpace(scriptOrTemplate) &&
        LiveTokens.Any(token=>scriptOrTemplate.Contains(token,
            StringComparison.OrdinalIgnoreCase));

    public static string ResolveStatic(string template,
        string programName,DateTimeOffset localNow)
    {
        ArgumentNullException.ThrowIfNull(template);
        if(NeedsLiveResolution(template))
            throw new InvalidOperationException(
                "Modelo depende de informações do AR, relógio ou clima agora.");
        var culture=new System.Globalization.CultureInfo("pt-BR");
        var facts=new Dictionary<string,string>(StringComparer.OrdinalIgnoreCase)
        {
            ["{{RADIO}}"]="Catarina FM",
            ["{{PROGRAMA}}"]=programName,
            ["{{DATA}}"]=localNow.ToString("dd/MM/yyyy",culture),
            ["{{DIA_SEMANA}}"]=localNow.ToString("dddd",culture)
        };
        var result=template;
        foreach(var fact in facts)
            result=System.Text.RegularExpressions.Regex.Replace(result,
                System.Text.RegularExpressions.Regex.Escape(fact.Key),
                _=>fact.Value,
                System.Text.RegularExpressions.RegexOptions.IgnoreCase);
        if(result.Contains("{{",StringComparison.Ordinal) ||
           result.Contains("}}",StringComparison.Ordinal))
            throw new InvalidDataException(
                "Variável do modelo não reconhecida. Confira as dicas do editor.");
        return result;
    }
}

/// <summary>
/// Batch preparation is intentional, never an automatic playlist mutation.
/// The very same recipe may occur multiple times in a programme: each block
/// is assigned its own edition ID, so its text can change every time.
/// </summary>
public static class TtsProgrammeBatchPlanner
{
    public static TtsProgrammeProductionBatch Build(
        TtsProductionCatalogue catalogue,
        string programId,string programRunId,
        IReadOnlyList<TtsProgramBlockAssignment> blocks,
        TtsEditionDelivery delivery)
    {
        ArgumentNullException.ThrowIfNull(catalogue);
        ArgumentNullException.ThrowIfNull(blocks);
        if(string.IsNullOrWhiteSpace(programId) ||
           string.IsNullOrWhiteSpace(programRunId))
            throw new ArgumentException("Programa e edição devem estar identificados.");
        if(!Enum.IsDefined(delivery))
            throw new ArgumentException("Modo de entrega desconhecido.");
        if(!catalogue.Programs.Any(p=>string.Equals(
            p.Id,programId,StringComparison.OrdinalIgnoreCase)))
            throw new InvalidDataException("Programa não cadastrado.");
        if(blocks.Count>80)
            throw new InvalidDataException("Limite de 80 falas por lote de produção.");

        var ids=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var editions=new List<TtsEditorialEdition>();
        foreach(var block in blocks)
        {
            if(string.IsNullOrWhiteSpace(block.BlockId) ||
               block.BlockId.Length>100 || !ids.Add(block.BlockId))
                throw new InvalidDataException(
                    "Cada bloco deve possuir uma identidade estável e exclusiva.");
            var recipe=TtsRecipeRules.GetByCode(catalogue,block.Code);
            if(!string.Equals(recipe.ProgramId,programId,
                StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException(
                    "Um código foi cadastrado para outro programa: "+block.Code);
            var preset=catalogue.Presets.Single(p=>
                p.Id.Equals(recipe.PresetId,StringComparison.OrdinalIgnoreCase));
            var live=recipe.IsLiveDynamic ||
                TtsScriptVariables.NeedsLiveResolution(recipe.FixedText) ||
                TtsScriptVariables.NeedsLiveResolution(preset.VariableTemplate) ||
                TtsScriptVariables.NeedsLiveResolution(recipe.ResearchInstructions);
            // No timestamp in identity: changes of ETA cannot duplicate a
            // paid request; a different occurrence/block always is new.
            var signature=programRunId+"\n"+programId+"\n"+
                block.BlockId+"\n"+recipe.Code;
            var hash=Convert.ToHexString(SHA256.HashData(
                Encoding.UTF8.GetBytes(signature)));
            editions.Add(new(hash,programRunId,programId,block.BlockId,
                recipe.Code,delivery,live,
                live ? TtsEditionPhase.WaitingForLiveFacts :
                       TtsEditionPhase.WaitingForText));
        }
        return new(programId,programRunId,editions);
    }
}

/// <summary>
/// Pure editorial state machine, intentionally independent of the playlist.
/// Text-only still requires approval before showing on the on-air prompter.
/// Automatic mode requires validated context from the host before approving
/// silently; weather/news source checks are made by the corresponding adapter.
/// </summary>
public static class TtsEditorialWorkflow
{
    private static string Hash(string s) =>
        Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(s)));

    public static TtsEditorialEdition AcceptLiveContext(
        TtsEditorialEdition edition,bool contextVerified)
    {
        if(edition.Phase!=TtsEditionPhase.WaitingForLiveFacts ||
           !contextVerified)
            throw new InvalidOperationException(
                "Dados dinâmicos ainda não confirmados para esta execução.");
        return edition with {Phase=TtsEditionPhase.WaitingForText};
    }

    public static TtsEditorialEdition SetGeneratedOrEditedText(
        TtsEditorialEdition edition,string text,bool contextValidated=false)
    {
        if(edition.Phase==TtsEditionPhase.WaitingForLiveFacts)
            throw new InvalidOperationException(
                "Resolva hora, música ou temperatura atual antes de gerar texto.");
        if(string.IsNullOrWhiteSpace(text) || text.Length>20000 ||
           text.Contains("{{",StringComparison.Ordinal) ||
           text.Contains("}}",StringComparison.Ordinal))
            throw new InvalidDataException(
                "Texto vazio, excessivo ou com variáveis ainda não resolvidas.");
        var final=text.Trim();
        var digest=Hash(final);
        var auto=edition.Delivery==TtsEditionDelivery.AutomaticVoice &&
            contextValidated;
        // Any edit revokes old approval, ready audio and media metadata.
        return edition with
        {
            Script=final,
            ScriptHash=digest,
            ApprovedScriptHash=auto ? digest : null,
            Audio=null,
            AudioSha256=null,
            Sources=null,
            Error=null,
            Phase=auto ? TtsEditionPhase.TextApproved :
                          TtsEditionPhase.TextNeedsReview
        };
    }

    public static TtsEditorialEdition ApproveText(TtsEditorialEdition edition)
    {
        if(edition.Delivery==TtsEditionDelivery.AutomaticVoice)
            throw new InvalidOperationException(
                "Este modo é automático; a revisão humana deve ser solicitada na Central.");
        if(edition.Phase!=TtsEditionPhase.TextNeedsReview ||
           string.IsNullOrWhiteSpace(edition.ScriptHash))
            throw new InvalidOperationException("Não há texto válido aguardando aprovação.");
        return edition with
        {
            ApprovedScriptHash=edition.ScriptHash,
            Phase=edition.Delivery==TtsEditionDelivery.LivePresenterText
                ? TtsEditionPhase.ReadyForPresenter
                : TtsEditionPhase.TextApproved
        };
    }

    public static TtsEditorialEdition StartVoice(TtsEditorialEdition edition)
    {
        if(edition.Delivery==TtsEditionDelivery.LivePresenterText ||
           edition.Phase!=TtsEditionPhase.TextApproved ||
           string.IsNullOrWhiteSpace(edition.Script) ||
           edition.ScriptHash!=edition.ApprovedScriptHash)
            throw new InvalidOperationException(
                "O texto ainda não está aprovado para gerar a voz.");
        return edition with {Phase=TtsEditionPhase.GeneratingVoice};
    }

    public static TtsEditorialEdition FinishVoice(
        TtsEditorialEdition edition,TtsReadyAudio audio,
        string scriptHashUsedByVoice)
    {
        ArgumentNullException.ThrowIfNull(audio);
        if(edition.Phase!=TtsEditionPhase.GeneratingVoice ||
           edition.ScriptHash!=edition.ApprovedScriptHash ||
           !string.Equals(scriptHashUsedByVoice,edition.ApprovedScriptHash,
               StringComparison.Ordinal))
            throw new InvalidOperationException(
                "A resposta de voz pertence a uma versão anterior do texto.");
        if(!Path.IsPathFullyQualified(audio.Path) ||
           !File.Exists(audio.Path) ||
           new FileInfo(audio.Path).Length<128 ||
           audio.Duration<=TimeSpan.Zero)
            throw new InvalidDataException("Áudio não validado ou incompleto.");
        using var file=File.Open(audio.Path,FileMode.Open,FileAccess.Read,FileShare.Read);
        var hash=Convert.ToHexString(SHA256.HashData(file));
        return edition with
        {
            Audio=audio,AudioSha256=hash,
            Phase=TtsEditionPhase.AudioReady
        };
    }
}
