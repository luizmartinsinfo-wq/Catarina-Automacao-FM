using System.Security.Cryptography;
using System.Text;
using System.Text.Json;

namespace Catarina.TtsCenter;

public sealed record TopTenPersistedHistory(
    int Schema,
    TopTenRun Run,
    IReadOnlyList<AirPlayback> Completed,
    DateTimeOffset LastSavedAt);

/// <summary>
/// An isolated, append-only and atomic Top 10 *TTS* playback journal.
/// It must receive confirmed events from the REAL AR playback completion
/// callback. Writing here NEVER controls or changes the playlist engine.
/// The TTS can recover the edition's previous positions after Studio reboot.
/// </summary>
public sealed class TopTenPlaybackJournal
{
    private readonly string _file;
    private readonly JsonSerializerOptions _options = new() { WriteIndented = true };

    public TopTenPlaybackJournal(string runId, string? root = null)
    {
        if (string.IsNullOrWhiteSpace(runId))
            throw new ArgumentException("Edição do programa não identificada.", nameof(runId));
        root ??= Path.Combine(Environment.GetFolderPath(
            Environment.SpecialFolder.LocalApplicationData),
            "CatarinaNative", "TtsCenter", "TopTenHistory");
        var hash = Convert.ToHexString(SHA256.HashData(
            Encoding.UTF8.GetBytes(runId)));
        _file = Path.Combine(root, "run-" + hash[..32] + ".json");
        RunId = runId;
    }
    public string RunId { get; }
    public string FilePath => _file;

    public TopTenPersistedHistory Start(TopTenRun run)
    {
        if (run.RunId != RunId) throw new InvalidOperationException("Edição incorreta.");
        ValidateLineup(run);
        Directory.CreateDirectory(Path.GetDirectoryName(_file)!);
        using var guard = LockFile();
        if (File.Exists(_file))
        {
            var existing = ReadUnsafe();
            if (JsonSerializer.Serialize(existing.Run) != JsonSerializer.Serialize(run))
                throw new InvalidOperationException(
                    "Já existe uma edição com roteiro diferente: revisar antes de gerar locução.");
            return existing;
        }
        var fresh = new TopTenPersistedHistory(1, run, [],
            DateTimeOffset.UtcNow);
        WriteUnsafe(fresh);
        return fresh;
    }

    public TopTenPersistedHistory Read()
    {
        if (!File.Exists(_file))
            throw new FileNotFoundException("Histórico do Top 10 não iniciado.", _file);
        return ReadUnsafe();
    }

    public TopTenPersistedHistory AppendConfirmedByAr(AirPlayback ev)
    {
        if (ev.RunId != RunId || !ev.IsMusic || !ev.ConfirmedByAr ||
            ev.PlaylistItemId == Guid.Empty ||
            ev.EndedAt is null || ev.EndedAt <= ev.StartedAt)
            throw new InvalidDataException(
                "Apenas uma execução musical REAL concluída pelo AR pode ser registrada.");
        Directory.CreateDirectory(Path.GetDirectoryName(_file)!);
        using var guard = LockFile();
        var state = ReadUnsafe();
        if (ev.StartedAt < state.Run.StartedAt)
            throw new InvalidDataException("A execução antecede o programa.");
        var same = state.Completed.FirstOrDefault(x => x.PlaylistItemId == ev.PlaylistItemId);
        if (same is not null)
        {
            if (same != ev)
                throw new InvalidOperationException(
                    "Tentativa de alterar uma música já confirmada: exigir revisão do operador.");
            // Idempotent AR end callback after reconnect/retry.
            return state;
        }
        if (state.Completed.Count >= 10)
            throw new InvalidOperationException("Edição já concluiu as dez posições.");
        var lineup = state.Run.Rundown.OrderByDescending(t => t.Rank).ToArray();
        var expected = lineup[state.Completed.Count];
        if (ev.PlaylistItemId != expected.PlaylistItemId ||
            !string.Equals(ev.Artist, expected.Artist, StringComparison.OrdinalIgnoreCase) ||
            !string.Equals(ev.Title, expected.Title, StringComparison.OrdinalIgnoreCase))
            throw new InvalidOperationException(
                "Música tocada não corresponde à próxima posição do Top 10. Nada foi registrado.");
        if (state.Completed.Count > 0 &&
            ev.EndedAt <= state.Completed[^1].EndedAt)
            throw new InvalidOperationException(
                "Evento do AR terminou antes da música anterior; verificar sequência do ranking.");

        var updated = state with
        {
            Completed = state.Completed.Append(ev).ToArray(),
            LastSavedAt = DateTimeOffset.UtcNow
        };
        WriteUnsafe(updated);
        return updated;
    }

    private TopTenPersistedHistory ReadUnsafe()
    {
        var bytes = File.ReadAllBytes(_file);
        if (bytes.Length < 10)
            throw new InvalidDataException("Histórico TTS incompleto.");
        TopTenPersistedHistory? state;
        try { state = JsonSerializer.Deserialize<TopTenPersistedHistory>(bytes,_options); }
        catch (JsonException ex) { throw new InvalidDataException("Histórico TTS corrompido.", ex); }
        if (state is null || state.Schema != 1 || state.Run.RunId != RunId ||
            state.Completed is null)
            throw new InvalidDataException("Histórico TTS de formato ou edição incorreta.");
        ValidateLineup(state.Run);
        if (state.Completed.Count > 10)
            throw new InvalidDataException("Histórico TTS tem mais de dez posições.");
        var expected = state.Run.Rundown.OrderByDescending(x => x.Rank).ToArray();
        for (var i=0;i<state.Completed.Count;i++)
        {
            var ev = state.Completed[i];
            var song = expected[i];
            if (!ev.IsMusic || !ev.ConfirmedByAr || ev.RunId != RunId ||
                ev.EndedAt is null || ev.EndedAt <= ev.StartedAt ||
                ev.PlaylistItemId != song.PlaylistItemId ||
                !string.Equals(ev.Artist,song.Artist,StringComparison.OrdinalIgnoreCase) ||
                !string.Equals(ev.Title,song.Title,StringComparison.OrdinalIgnoreCase) ||
                ev.StartedAt < state.Run.StartedAt ||
                (i>0 && ev.EndedAt <= state.Completed[i-1].EndedAt))
                throw new InvalidDataException("Histórico musical divergente: nenhuma posição será anunciada.");
        }
        return state;
    }

    private static void ValidateLineup(TopTenRun run)
    {
        if (run.Rundown.Count != 10)
            throw new InvalidDataException("O roteiro Top 10 exige dez músicas.");
        var tracks = run.Rundown.OrderByDescending(t=>t.Rank).ToArray();
        if (tracks.Select(x=>x.PlaylistItemId).Distinct().Count()!=10 ||
            tracks.Where((t,i)=>t.Rank!=10-i || t.PlaylistItemId==Guid.Empty ||
                string.IsNullOrWhiteSpace(t.Artist) || string.IsNullOrWhiteSpace(t.Title)).Any())
            throw new InvalidDataException("Roteiro tem IDs, posições ou metadados inválidos.");
    }

    private FileStream LockFile()
    {
        var lockPath = _file + ".lock";
        var deadline = DateTime.UtcNow.AddSeconds(3);
        while (true)
        {
            try { return new FileStream(lockPath, FileMode.OpenOrCreate,
                FileAccess.ReadWrite, FileShare.None); }
            catch (IOException) when (DateTime.UtcNow < deadline) { Thread.Sleep(50); }
        }
    }

    private void WriteUnsafe(TopTenPersistedHistory value)
    {
        var temp = _file + "." + Guid.NewGuid().ToString("N") + ".tmp";
        try
        {
            using (var stream=new FileStream(temp,FileMode.CreateNew,FileAccess.Write,
                       FileShare.None,65536,FileOptions.WriteThrough))
            {
                JsonSerializer.Serialize(stream,value,_options);
                stream.Flush(flushToDisk: true);
            }
            if (File.Exists(_file)) File.Replace(temp,_file,_file+".bak",true);
            else File.Move(temp,_file);
        }
        finally { if (File.Exists(temp)) File.Delete(temp); }
    }
}
