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

    public TtsEditorialEdition? Read(string editionId)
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
        if(edition.Phase==TtsEditionPhase.AudioReady)
        {
            // Filename and old READY state are not proof that the media exists.
            // The host still needs to validate decoded audio and routing.
            if(edition.Audio is null ||
               !Path.IsPathFullyQualified(edition.Audio.Path) ||
               !File.Exists(edition.Audio.Path) ||
               new FileInfo(edition.Audio.Path).Length<128 ||
               edition.Audio.Duration<=TimeSpan.Zero)
                return edition with
                {
                    Audio=null,Phase=TtsEditionPhase.TextApproved,
                    Error="Arquivo de voz indisponível. Gere novamente."
                };
        }
        return edition;
    }

    public void Save(TtsEditorialEdition edition)
    {
        ArgumentNullException.ThrowIfNull(edition);
        var path=FileFor(edition.EditionId);
        if(edition.Script is { Length:>20000 } ||
           edition.ScriptHash!=null && edition.Script==null)
            throw new InvalidDataException("Texto editorial inválido.");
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
