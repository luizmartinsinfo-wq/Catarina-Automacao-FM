using System.Security.Cryptography;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace Catarina.TtsCenter;

/// <summary>
/// Handoff of a single, approved dialogue from PRODUCTION to OPERATIONS.
/// No key, web credential, generation prompt editor or playback state is stored.
/// The immutable snapshot is verified again before operator PLAY.
/// </summary>
public sealed record TtsPublishedDialogue(
    int Version,
    string PublicationId,
    string DialogueId,
    string ProgramId,
    DateTimeOffset PublishedAt,
    DateTimeOffset ExpiresAt,
    TtsDialogueScript Script,
    TtsReadyAudio Audio,
    string AudioSha256)
{
    public bool IsExpired(DateTimeOffset now) => now >= ExpiresAt;
}

/// <summary>
/// Atomic, per-dialogue JSON snapshots, independent of V41 playlist/AR/TXT.
/// One latest publication per dialogue; updates never mutate an active
/// operator session. No auto-play or audio-device access.
/// </summary>
public sealed class TtsPublishedDialogueStore
{
    private static readonly JsonSerializerOptions JsonOptions =
        new() { WriteIndented=true };

    private static readonly Regex SafeId = new(
        "^[A-Za-z][A-Za-z0-9_-]{1,63}$", RegexOptions.CultureInvariant);
    private readonly string _directory;

    public TtsPublishedDialogueStore(string? directory=null)
    {
        _directory=directory ?? Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
            "CatarinaNative","TtsCenter","PublishedDialogues");
    }

    private string PathFor(string dialogueId)
    {
        if(string.IsNullOrWhiteSpace(dialogueId) || !SafeId.IsMatch(dialogueId))
            throw new InvalidDataException("Identificação de diálogo inválida.");
        return Path.Combine(_directory,dialogueId.ToLowerInvariant()+".json");
    }

    private static TimeSpan Lifetime(TtsDialogueScript script) =>
        script.GuestWork.SpeechType switch
        {
            "Weather" => TimeSpan.FromMinutes(90),
            "News" => TimeSpan.FromMinutes(90),
            "Horoscope" => TimeSpan.FromHours(20),
            _ => TimeSpan.FromHours(12)
        };

    public TtsPublishedDialogue Publish(
        TtsDialogueScript script,TtsReadyAudio audio)
    {
        ArgumentNullException.ThrowIfNull(script);
        ArgumentNullException.ThrowIfNull(audio);
        if(!string.Equals(script.GuestTtsKey,audio.IdempotencyKey,
               StringComparison.Ordinal) ||
           !string.Equals(script.GuestWork.Command,audio.Command,
               StringComparison.OrdinalIgnoreCase) ||
           !string.Equals(script.GuestWork.Program,audio.Program,
               StringComparison.OrdinalIgnoreCase) ||
           !string.Equals(script.GuestWork.Artist,audio.Artist,
               StringComparison.Ordinal) ||
           string.IsNullOrWhiteSpace(script.PresenterOpening) ||
           string.IsNullOrWhiteSpace(script.PresenterReturn) ||
           string.IsNullOrWhiteSpace(script.GuestText) ||
           script.GuestText != script.GuestWork.ReadyToSpeakText)
            throw new InvalidDataException(
                "Roteiro e áudio não correspondem ou falta fala do apresentador.");

        var path=PathFor(script.DialogueId);
        var now=DateTimeOffset.UtcNow;
        var publication=new TtsPublishedDialogue(
            1,Guid.NewGuid().ToString("N"),script.DialogueId,
            script.GuestWork.Program,now,now+Lifetime(script),script,audio,
            HashMedia(audio));

        Directory.CreateDirectory(_directory);
        var temp=path+"."+Guid.NewGuid().ToString("N")+".tmp";
        try
        {
            using(var output=new FileStream(temp,FileMode.CreateNew,FileAccess.Write,
                FileShare.None,8192,FileOptions.WriteThrough))
            {
                JsonSerializer.Serialize(output,publication,JsonOptions);
                output.Flush(flushToDisk:true);
            }
            // Keep previous working copy intact until new content is durable.
            if(File.Exists(path))
                File.Replace(temp,path,path+".bak",true);
            else
                File.Move(temp,path);
        }
        finally { if(File.Exists(temp)) File.Delete(temp); }
        return publication;
    }

    public TtsPublishedDialogue? Load(string dialogueId)
    {
        var path=PathFor(dialogueId);
        if(!File.Exists(path))return null;
        TtsPublishedDialogue publication;
        try
        {
            publication=JsonSerializer.Deserialize<TtsPublishedDialogue>(
                File.ReadAllBytes(path)) ??
                throw new InvalidDataException("Publicação vazia.");
        }
        catch(JsonException ex)
        {
            throw new InvalidDataException(
                "Publicação corrompida. Não disparar áudio.",ex);
        }
        Validate(publication,dialogueId);
        return publication;
    }

    /// <summary>
    /// Called both when showing an operator card and immediately before PLAY.
    /// Do not trust an earlier READY after sources or media changed.
    /// </summary>
    public void AssertPlayable(TtsPublishedDialogue publication)
    {
        ArgumentNullException.ThrowIfNull(publication);
        var latest=Load(publication.DialogueId) ??
            throw new InvalidDataException("Diálogo sem áudio publicado.");
        if(!string.Equals(latest.PublicationId,publication.PublicationId,
                StringComparison.Ordinal))
            throw new InvalidDataException(
                "Uma nova edição substituiu esta resposta. Atualize o painel.");
        Validate(latest,publication.DialogueId);
    }

    private static void Validate(TtsPublishedDialogue p,string expectedDialogue)
    {
        if(p.Version!=1 || p.PublicationId.Length<16 ||
           !string.Equals(p.DialogueId,expectedDialogue,
               StringComparison.OrdinalIgnoreCase) ||
           p.Script is null || p.Audio is null ||
           !string.Equals(p.Script.DialogueId,p.DialogueId,
               StringComparison.OrdinalIgnoreCase) ||
           !string.Equals(p.Script.GuestTtsKey,p.Audio.IdempotencyKey,
               StringComparison.Ordinal) ||
           !string.Equals(p.Script.GuestWork.Command,p.Audio.Command,
               StringComparison.OrdinalIgnoreCase) ||
           p.Script.GuestText!=p.Script.GuestWork.ReadyToSpeakText ||
           string.IsNullOrWhiteSpace(p.Script.GuestText) ||
           string.IsNullOrWhiteSpace(p.Script.PresenterOpening) ||
           string.IsNullOrWhiteSpace(p.Script.PresenterReturn) ||
           p.Audio.Duration<=TimeSpan.Zero ||
           p.ExpiresAt<=p.PublishedAt || p.IsExpired(DateTimeOffset.UtcNow))
            throw new InvalidDataException(
                "Resposta do diálogo expirada ou inconsistente. Gere novamente.");

        if(!string.Equals(HashMedia(p.Audio),p.AudioSha256,
            StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException(
                "O arquivo de voz mudou após a publicação. Gere novamente.");
    }

    private static string HashMedia(TtsReadyAudio audio)
    {
        if(!Path.IsPathFullyQualified(audio.Path) ||
           !File.Exists(audio.Path) ||
           new FileInfo(audio.Path).Length<128 ||
           audio.Duration<=TimeSpan.Zero ||
           audio.Duration>TimeSpan.FromHours(3))
            throw new InvalidDataException(
                "Áudio da resposta ausente ou incompleto.");
        using var stream=File.Open(audio.Path,FileMode.Open,FileAccess.Read,FileShare.Read);
        return Convert.ToHexString(SHA256.HashData(stream));
    }
}
