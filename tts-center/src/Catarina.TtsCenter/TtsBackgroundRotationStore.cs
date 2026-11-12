using System.Security.Cryptography;
using System.Text;
using System.Text.Json;

namespace Catarina.TtsCenter;

/// <summary>
/// Persists one last-selected background track per program. Each change is
/// atomic and does not touch the station's AR, playlist or TXT schedule.
/// </summary>
public sealed class TtsBackgroundRotationStore
{
    private sealed record Document(int Version, Dictionary<string,string> LastPaths);
    private readonly string _path;

    public TtsBackgroundRotationStore(string? root = null)
    {
        root ??= Path.Combine(Environment.GetFolderPath(
            Environment.SpecialFolder.LocalApplicationData), "CatarinaNative",
            "TtsCenter", "BackgroundTracks");
        _path=Path.Combine(root,"rotation-v1.json");
    }

    public string FilePath => _path;

    public TtsBackgroundPickResult SelectNext(
        TtsProductionCatalogue catalogue,string programId)
    {
        ArgumentNullException.ThrowIfNull(catalogue);
        if(string.IsNullOrWhiteSpace(programId))
            return new(false,null,"Programa não identificado.");
        Directory.CreateDirectory(Path.GetDirectoryName(_path)!);
        using var guard=AcquireLock(_path+".lock");
        var existing=ReadUnsafe();
        existing.LastPaths.TryGetValue(programId,out var last);
        var choice=TtsBackgroundTrackPlanner.Select(catalogue,programId,last);
        if(choice.Plan is null) return choice;
        var next=new Dictionary<string,string>(existing.LastPaths,
            StringComparer.OrdinalIgnoreCase)
        {
            [programId]=choice.Plan.TrackPath
        };
        WriteUnsafe(new Document(1,next));
        return choice;
    }

    public string? LastSelected(string programId)
    {
        if(!File.Exists(_path)) return null;
        using var guard=AcquireLock(_path+".lock");
        return ReadUnsafe().LastPaths.GetValueOrDefault(programId);
    }

    private Document ReadUnsafe()
    {
        if(!File.Exists(_path))
            return new Document(1,new Dictionary<string,string>(
                StringComparer.OrdinalIgnoreCase));
        Document? data;
        try
        {
            data=JsonSerializer.Deserialize<Document>(
                File.ReadAllBytes(_path));
        }
        catch(JsonException ex)
        {
            throw new InvalidDataException(
                "Histórico do rodízio de trilhas inválido; nada foi apagado.",ex);
        }
        if(data is null || data.Version!=1 || data.LastPaths is null ||
            data.LastPaths.Keys.Any(string.IsNullOrWhiteSpace))
            throw new InvalidDataException(
                "Histórico do rodízio de trilhas inconsistente.");
        return new Document(1,new Dictionary<string,string>(
            data.LastPaths,StringComparer.OrdinalIgnoreCase));
    }

    private void WriteUnsafe(Document data)
    {
        var temp=_path+"."+Guid.NewGuid().ToString("N")+".tmp";
        try
        {
            using(var stream=new FileStream(temp,FileMode.CreateNew,
                FileAccess.Write,FileShare.None,4096,FileOptions.WriteThrough))
            {
                JsonSerializer.Serialize(stream,data);
                stream.Flush(flushToDisk:true);
            }
            if(File.Exists(_path))
                File.Replace(temp,_path,_path+".bak",true);
            else File.Move(temp,_path);
        }
        finally { if(File.Exists(temp))File.Delete(temp); }
    }

    private static FileStream AcquireLock(string path)
    {
        var until=DateTime.UtcNow.AddSeconds(3);
        while(true)
        {
            try
            {
                return new FileStream(path,FileMode.OpenOrCreate,
                    FileAccess.ReadWrite,FileShare.None);
            }
            catch(IOException) when(DateTime.UtcNow<until)
            {
                Thread.Sleep(50);
            }
        }
    }
}
