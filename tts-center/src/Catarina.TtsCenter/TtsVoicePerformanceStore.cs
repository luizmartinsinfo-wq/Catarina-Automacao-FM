using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.Json;

namespace Catarina.TtsCenter;

/// <summary>
/// Different performing instructions for one physical provider voice. A
/// style is reusable by programmes and does not duplicate API keys or change
/// the saved provider/model/voice.
/// </summary>
public sealed record TtsVoicePerformanceProfile(
    string Id,string VoiceId,string Name,string Direction,
    string? ProgramId=null,string? BackgroundTrackPath=null);

public sealed class TtsVoicePerformanceStore
{
    private readonly string _path;
    private static readonly JsonSerializerOptions Options=new()
    {
        WriteIndented=true
    };

    public TtsVoicePerformanceStore(string? path=null)
    {
        _path=path??Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
            "CatarinaNative","TtsCenter","VoiceStyles.json");
    }

    public IReadOnlyList<TtsVoicePerformanceProfile> Read()
    {
        if(!File.Exists(_path))return [];
        try
        {
            return JsonSerializer.Deserialize<List<TtsVoicePerformanceProfile>>(
                File.ReadAllBytes(_path),Options) ??
                throw new InvalidDataException("Arquivo de estilos de voz vazio.");
        }
        catch(JsonException ex)
        {
            throw new InvalidDataException(
                "O cadastro de estilos está corrompido. Não foi sobrescrito.",ex);
        }
    }

    public void Save(IReadOnlyList<TtsVoicePerformanceProfile> items)
    {
        ArgumentNullException.ThrowIfNull(items);
        if(items.Count>500 ||
           items.Any(p=>string.IsNullOrWhiteSpace(p.Id) ||
               p.Id.Length>100 || string.IsNullOrWhiteSpace(p.VoiceId) ||
               p.VoiceId.Length>120 || string.IsNullOrWhiteSpace(p.Name) ||
               p.Name.Length>140 || string.IsNullOrWhiteSpace(p.Direction) ||
               p.Direction.Length>5000 ||
               p.ProgramId is {Length:>120} ||
               p.BackgroundTrackPath is {Length:>500}) ||
           items.Select(p=>p.Id).Distinct(
               StringComparer.OrdinalIgnoreCase).Count()!=items.Count)
            throw new InvalidDataException(
                "Estilos de locutor inválidos ou com identificadores duplicados.");

        var dir=Path.GetDirectoryName(_path) ??
            throw new InvalidDataException("Caminho inválido para estilos TTS.");
        Directory.CreateDirectory(dir);
        var tmp=_path+"."+Guid.NewGuid().ToString("N")+".tmp";
        try
        {
            using(var file=new FileStream(tmp,FileMode.CreateNew,
                FileAccess.Write,FileShare.None,8192,FileOptions.WriteThrough))
            {
                JsonSerializer.Serialize(file,items,Options);
                file.Flush(flushToDisk:true);
            }
            if(File.Exists(_path))
                File.Replace(tmp,_path,_path+".bak",true);
            else
                File.Move(tmp,_path);
        }
        finally { if(File.Exists(tmp))File.Delete(tmp); }
    }

    public IReadOnlyList<TtsVoicePerformanceProfile> ForVoice(
        string voiceId,string programId)
        => Read().Where(x=>string.Equals(x.VoiceId,voiceId,
                StringComparison.OrdinalIgnoreCase) &&
            (string.IsNullOrWhiteSpace(x.ProgramId) ||
             string.Equals(x.ProgramId,programId,
                StringComparison.OrdinalIgnoreCase)))
            .OrderBy(x=>x.Name,StringComparer.CurrentCultureIgnoreCase).ToArray();
}
