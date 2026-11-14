using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text.Json;

namespace Catarina.TtsCenter;

/// <summary>
/// Saves only approved editorial text and references to audio already
/// produced. It does not store API credentials or mutate playlist files.
/// One immutable edition identity per programme occurrence.
/// </summary>
public sealed class TtsEditorialEditionStore
{
    private readonly string _folder;
    private static readonly JsonSerializerOptions Json = new()
    {
        WriteIndented=true
    };

    public TtsEditorialEditionStore(string? folder=null)
    {
        _folder=folder??Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
            "CatarinaNative","TtsCenter","EditorialEditions");
    }

    private string FileFor(string editionId)
    {
        if(string.IsNullOrWhiteSpace(editionId) ||
           editionId.Length!=64 ||
           editionId.Any(c=>!Uri.IsHexDigit(c)))
            throw new InvalidDataException("Identificador de edição inválido.");
        return Path.Combine(_folder,editionId.ToUpperInvariant()+".json");
    }

    public TtsEditorialEdition? Read(string editionId,
        bool validateMedia=true)
    {
        var path=FileFor(editionId);
        if(!File.Exists(path))return null;
        TtsEditorialEdition edition;
        try
        {
            edition=JsonSerializer.Deserialize<TtsEditorialEdition>(
                File.ReadAllBytes(path),Json) ??
                throw new InvalidDataException("Registro da edição vazio.");
        }
        catch(JsonException ex)
        {
            throw new InvalidDataException(
                "Edição editorial corrompida. Preserve o arquivo para recuperação.",ex);
        }
        if(!string.Equals(edition.EditionId,editionId,StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("A identidade da edição não corresponde ao arquivo.");
        VerifyScriptIdentity(edition);
        if(validateMedia && edition.Phase==TtsEditionPhase.AudioReady)
        {
            // Filename and old READY state are not proof that the media exists.
            // The host still needs to validate decoded audio and routing.
            if(edition.Audio is null ||
               !Path.IsPathFullyQualified(edition.Audio.Path) ||
               !File.Exists(edition.Audio.Path) ||
               new FileInfo(edition.Audio.Path).Length<128 ||
               edition.Audio.Duration<=TimeSpan.Zero ||
               string.IsNullOrWhiteSpace(edition.AudioSha256) ||
               !MatchesHash(edition.Audio.Path,edition.AudioSha256))
                return edition with
                {
                    Audio=null,AudioSha256=null,
                    Phase=TtsEditionPhase.TextApproved,
                    Error="Arquivo de voz ausente ou alterado. Gere novamente."
                };
        }
        return edition;
    }

    private static void VerifyScriptIdentity(TtsEditorialEdition edition)
    {
        if(edition.Script is { } text)
        {
            var hash=Convert.ToHexString(SHA256.HashData(
                System.Text.Encoding.UTF8.GetBytes(text)));
            if(!string.Equals(edition.ScriptHash,hash,
                StringComparison.Ordinal))
                throw new InvalidDataException(
                    "O texto salvo não corresponde à identidade da edição. "+
                    "Preserve o arquivo para recuperação.");
        }
        else if(edition.ScriptHash is not null)
            throw new InvalidDataException(
                "Edição contém hash de texto sem um roteiro correspondente.");
        if(edition.ApprovedScriptHash is not null &&
           !string.Equals(edition.ApprovedScriptHash,edition.ScriptHash,
               StringComparison.Ordinal))
            throw new InvalidDataException(
                "A aprovação pertence a outro texto; não permitir leitura ou voz.");
    }

    private static bool MatchesHash(string path,string expected)
    {
        try
        {
            using var file=File.Open(path,FileMode.Open,FileAccess.Read,
                FileShare.Read);
            return string.Equals(Convert.ToHexString(SHA256.HashData(file)),
                expected,StringComparison.OrdinalIgnoreCase);
        }
        catch(IOException){return false;}
        catch(UnauthorizedAccessException){return false;}
    }

    public IReadOnlyList<TtsEditorialEdition> ReadProgramme(
        string programId,string runId)
    {
        if(string.IsNullOrWhiteSpace(programId) ||
           string.IsNullOrWhiteSpace(runId))
            throw new ArgumentException("Informe o programa e a edição.");
        if(!Directory.Exists(_folder))
            return [];
        var result=new List<TtsEditorialEdition>();
        foreach(var path in Directory.EnumerateFiles(_folder,"*.json"))
        {
            var id=Path.GetFileNameWithoutExtension(path);
            if(id.Length!=64 || id.Any(c=>!Uri.IsHexDigit(c)))
                continue;
            var edition=Read(id);
            if(edition is not null &&
               string.Equals(edition.ProgramId,programId,
                   StringComparison.OrdinalIgnoreCase) &&
               string.Equals(edition.ProgramRunId,runId,
                   StringComparison.Ordinal))
                result.Add(edition);
        }
        return result.OrderBy(x=>x.BlockId,StringComparer.Ordinal).ToArray();
    }

    /// <summary>
    /// Removes one occurrence from the active edition, preserving its audio
    /// on disk and archiving the original JSON so it can be recovered.
    /// Does not delete the reusable command, prompt, or any other occurrence.
    /// </summary>
    public void ArchiveEdition(string editionId)
    {
        var original=FileFor(editionId);
        if(!File.Exists(original))
            throw new FileNotFoundException("A fala não existe mais nesta edição.",original);
        var archived=Path.Combine(_folder,"ArchivedEditions");
        Directory.CreateDirectory(archived);
        var destination=Path.Combine(archived,
            editionId.ToUpperInvariant()+"."+
            DateTime.UtcNow.ToString("yyyyMMddHHmmssfffffff")+".deleted.json");
        // Atomic rename inside the same volume: a partially deleted JSON
        // cannot be loaded as an active speech.
        File.Move(original,destination);
    }

    public void Save(TtsEditorialEdition edition)
    {
        ArgumentNullException.ThrowIfNull(edition);
        var path=FileFor(edition.EditionId);
        if(edition.Script is { Length:>20000 } ||
           edition.ScriptHash!=null && edition.Script==null)
            throw new InvalidDataException("Texto editorial inválido.");
        VerifyScriptIdentity(edition);
        Directory.CreateDirectory(_folder);
        var tmp=path+"."+Guid.NewGuid().ToString("N")+".tmp";
        try
        {
            using(var f=new FileStream(tmp,FileMode.CreateNew,FileAccess.Write,
                FileShare.None,8192,FileOptions.WriteThrough))
            {
                JsonSerializer.Serialize(f,edition,Json);
                f.Flush(flushToDisk:true);
            }
            if(File.Exists(path))
                File.Replace(tmp,path,path+".bak",true);
            else
                File.Move(tmp,path);
        }
        finally{if(File.Exists(tmp))File.Delete(tmp);}
    }
}
