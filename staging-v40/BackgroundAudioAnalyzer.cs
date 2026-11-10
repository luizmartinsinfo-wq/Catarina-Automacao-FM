using System.Collections.Concurrent;
using System.IO;

namespace Catarina.Native.Services;

public sealed record AudioAnalyzerStatus(
    string State, string Message, string? Path,
    int Pending, int Completed, int Skipped, int Failed);

public static class BackgroundAudioAnalyzer
{
    private sealed record Job(string Path, bool Force, bool FolderScan);

    private static readonly ConcurrentQueue<Job> Jobs = new();
    private static readonly AutoResetEvent Signal = new(false);
    private static readonly object Sync = new();
    private static readonly HashSet<string> Queued = new(StringComparer.OrdinalIgnoreCase);
    private static readonly List<FileSystemWatcher> Watchers = [];
    private static readonly Dictionary<string, DateTime> LastEvents =
        new(StringComparer.OrdinalIgnoreCase);

    private static readonly Thread Worker = new(WorkLoop)
    {
        IsBackground = true,
        Name = "Catarina Audio Analyzer",
        Priority = ThreadPriority.BelowNormal
    };

    private static volatile bool _stopping;
    private static int _pending;
    private static int _completed;
    private static int _skipped;
    private static int _failed;
    private static string _lastMessage = "Analyzer aguardando.";

    public static event Action<AudioAnalyzerStatus>? StatusChanged;

    static BackgroundAudioAnalyzer() => Worker.Start();

    public static AudioAnalyzerStatus Snapshot => new(
        "STATUS", _lastMessage, null,
        Math.Max(0, Volatile.Read(ref _pending)),
        Volatile.Read(ref _completed),
        Volatile.Read(ref _skipped),
        Volatile.Read(ref _failed));

    public static void ConfigureFolders(IEnumerable<string> folders)
    {
        var normalized = NormalizeRoots(folders);
        lock (Sync)
        {
            foreach (var watcher in Watchers)
            {
                try { watcher.Dispose(); } catch { }
            }
            Watchers.Clear();

            foreach (var folder in normalized)
            {
                try
                {
                    var watcher = new FileSystemWatcher(folder)
                    {
                        IncludeSubdirectories = true,
                        NotifyFilter = NotifyFilters.FileName |
                                       NotifyFilters.LastWrite |
                                       NotifyFilters.Size,
                        EnableRaisingEvents = true
                    };
                    watcher.Created += (_, e) => QueueWatcherFile(e.FullPath);
                    watcher.Changed += (_, e) => QueueWatcherFile(e.FullPath);
                    watcher.Renamed += (_, e) => QueueWatcherFile(e.FullPath);
                    Watchers.Add(watcher);
                }
                catch { }
            }
        }

        Publish("WATCH", normalized.Count == 0
            ? "Analyzer sem pastas monitoradas."
            : $"Analyzer monitorando {normalized.Count} raiz(es) do Acervo.", null);
    }

    public static void QueueFullScan(IEnumerable<string> folders, bool force = false)
    {
        var roots = NormalizeRoots(folders);
        foreach (var folder in roots)
            Enqueue(new Job(folder, force, FolderScan: true));
        Publish("SCAN", roots.Count == 0
            ? "Nenhuma pasta válida para analisar."
            : $"Varredura do Acervo enviada: {roots.Count} raiz(es).", null);
    }

    public static void QueueFile(string path, bool force = false)
    {
        if (!IsSupported(path)) return;
        Enqueue(new Job(path, force, FolderScan: false));
    }

    public static void Stop()
    {
        _stopping = true;
        lock (Sync)
        {
            foreach (var watcher in Watchers)
            {
                try { watcher.Dispose(); } catch { }
            }
            Watchers.Clear();
        }
        Signal.Set();
    }

    private static void QueueWatcherFile(string path)
    {
        if (!IsSupported(path)) return;
        var now = DateTime.UtcNow;
        lock (Sync)
        {
            if (LastEvents.TryGetValue(path, out var previous) &&
                now - previous < TimeSpan.FromSeconds(3))
                return;
            LastEvents[path] = now;
        }
        QueueFile(path);
    }

    private static void Enqueue(Job job)
    {
        var key = (job.FolderScan ? "D|" : "F|") + Normalize(job.Path);
        lock (Sync)
        {
            if (!Queued.Add(key)) return;
        }
        Jobs.Enqueue(job);
        Interlocked.Increment(ref _pending);
        Signal.Set();
    }

    private static void WorkLoop()
    {
        while (!_stopping)
        {
            if (!Jobs.TryDequeue(out var job))
            {
                Signal.WaitOne(1000);
                continue;
            }

            var key = (job.FolderScan ? "D|" : "F|") + Normalize(job.Path);
            try
            {
                if (job.FolderScan) ScanFolder(job.Path, job.Force);
                else AnalyzeOne(job.Path, job.Force);
            }
            catch (Exception ex)
            {
                Interlocked.Increment(ref _failed);
                Publish("ERROR", "Falha no Analyzer: " + ex.Message, job.Path);
            }
            finally
            {
                lock (Sync) Queued.Remove(key);
                Interlocked.Decrement(ref _pending);
            }
        }
    }

    private static void ScanFolder(string folder, bool force)
    {
        if (!Directory.Exists(folder)) return;
        IEnumerable<string> files;
        try
        {
            files = Directory.EnumerateFiles(folder, "*.*", SearchOption.AllDirectories)
                .Where(IsSupported)
                .ToArray();
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            Publish("ERROR", "Não foi possível varrer: " + folder, folder);
            return;
        }

        foreach (var file in files)
        {
            if (_stopping) break;
            QueueFile(file, force);
        }
    }

    private static void AnalyzeOne(string path, bool force)
    {
        if (!File.Exists(path)) return;
        if (!WaitUntilStable(path))
        {
            Interlocked.Increment(ref _skipped);
            Publish("SKIP", "Arquivo ainda está sendo copiado; será analisado depois.", path);
            return;
        }

        if (!force && IntelligentAudioAnalysisStore.IsFresh(path))
        {
            Interlocked.Increment(ref _skipped);
            return;
        }

        Publish("ANALYZING", "Analisando " + Path.GetFileName(path), path);
        var analysis = IntelligentAudioAnalyzer.Analyze(path);
        IntelligentAudioAnalysisStore.Save(path, analysis);

        var existing = AudioCueProfileStore.Get(path);
        var protectedManual = AudioAnalysisProfilePolicy.IsManualProtected(existing);
        if (!protectedManual)
        {
            var purpose = AcervoCodeStore.ResolvePurpose(path);
            if (string.IsNullOrWhiteSpace(purpose))
                purpose = AcervoCodeStore.GuessPurpose(Path.GetDirectoryName(path) ?? "");
            var profile = AudioAnalysisProfilePolicy.BuildAutoProfile(
                analysis, purpose, existing);
            AudioCueProfileStore.Save(path, profile);
        }

        Interlocked.Increment(ref _completed);
        Publish("DONE",
            protectedManual
                ? $"Análise concluída; marcadores MANUAIS preservados · {Path.GetFileName(path)}"
                : $"Perfil AUTO criado · {Path.GetFileName(path)}",
            path);
    }

    private static bool WaitUntilStable(string path)
    {
        try
        {
            long lastLength = -1;
            DateTime lastWrite = DateTime.MinValue;
            var stable = 0;
            for (var attempt = 0; attempt < 8 && !_stopping; attempt++)
            {
                var file = new FileInfo(path);
                if (!file.Exists) return false;
                if (file.Length > 0 &&
                    file.Length == lastLength &&
                    file.LastWriteTimeUtc == lastWrite)
                {
                    if (++stable >= 2) return true;
                }
                else stable = 0;

                lastLength = file.Length;
                lastWrite = file.LastWriteTimeUtc;
                Thread.Sleep(500);
            }
            return stable >= 1;
        }
        catch { return false; }
    }

    private static List<string> NormalizeRoots(IEnumerable<string> folders)
    {
        var roots = folders
            .Where(Directory.Exists)
            .Select(Normalize)
            .Distinct(StringComparer.OrdinalIgnoreCase)
            .OrderBy(path => path.Length)
            .ToList();

        var reduced = new List<string>();
        foreach (var candidate in roots)
        {
            if (reduced.Any(root => IsInside(candidate, root))) continue;
            reduced.Add(candidate);
        }
        return reduced;
    }

    private static bool IsInside(string path, string root)
    {
        var prefix = root.TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar)
            + Path.DirectorySeparatorChar;
        return path.Equals(root, StringComparison.OrdinalIgnoreCase) ||
               path.StartsWith(prefix, StringComparison.OrdinalIgnoreCase);
    }

    private static bool IsSupported(string path)
    {
        var ext = Path.GetExtension(path);
        return ext.Equals(".mp3", StringComparison.OrdinalIgnoreCase) ||
               ext.Equals(".wav", StringComparison.OrdinalIgnoreCase);
    }

    private static string Normalize(string path)
    {
        try { return Path.GetFullPath(path); }
        catch { return path; }
    }

    private static void Publish(string state, string message, string? path)
    {
        _lastMessage = message;
        try
        {
            StatusChanged?.Invoke(new AudioAnalyzerStatus(
                state, message, path,
                Math.Max(0, Volatile.Read(ref _pending)),
                Volatile.Read(ref _completed),
                Volatile.Read(ref _skipped),
                Volatile.Read(ref _failed)));
        }
        catch { }
    }
}
