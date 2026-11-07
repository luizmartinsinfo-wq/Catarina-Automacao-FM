using System.IO;

namespace Catarina.Native.Services;

// Opening 10000 MP3s on every twelve-second TXT scan slows the station's
// network disk. Cache the read-only catalogue briefly; TXT schedules are
// still parsed fresh on every cycle.
public sealed class CatalogSnapshotCache
{
    private readonly object _gate = new();
    private LegacyCatalogReader? _snapshot;
    private string _key = "";
    private DateTime _loadedAt;

    public LegacyCatalogReader Get(string file, string mapFolder = "",
        string musicLibrary = "", DateTime? now = null, TimeSpan? lifespan = null)
    {
        var info = new FileInfo(file);
        if (!info.Exists) throw new FileNotFoundException("Cadastro não encontrado", file);
        var stamp = $"{info.FullName}|{info.Length}|{info.LastWriteTimeUtc.Ticks}|" +
            $"{mapFolder}|{musicLibrary}";
        var at = now ?? DateTime.UtcNow;
        var ttl = lifespan ?? TimeSpan.FromSeconds(45);
        lock (_gate)
        {
            if (_snapshot is not null && _key == stamp && at >= _loadedAt && at - _loadedAt < ttl)
                return _snapshot;
            var loaded = LegacyCatalogReader.Load(file, mapFolder, musicLibrary);
            _snapshot = loaded;
            _key = stamp;
            _loadedAt = at;
            return loaded;
        }
    }

    public void Invalidate()
    {
        lock (_gate)
        {
            _snapshot = null;
            _key = "";
        }
    }
}
