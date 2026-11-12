using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;

namespace Catarina.PlaylistCoreV2;

public enum ScheduleSource { MAPA = 0, GRADE = 1 }
public enum PlaylistKind { Audio, Pause, Reading, Tts, Marker }
public enum EditorOrigin { Studio, CatarinaGrade, CatarinaMapa, ImportadorTxt }
public enum EditKind { InsertAfter, Remove, MoveAfter, MoveToBlock, ClearBlock }
public enum EditOutcome { Applied, NoChange, Conflict, BlockMissing }

/// <summary>Identity is independent of card row/scroll position and of the audio's code.</summary>
public sealed record BlockId(DateOnly Date, TimeOnly Clock, ScheduleSource Source, string FileKey, int Ordinal = 0)
{
    public static BlockId Create(DateOnly day, TimeOnly clock, ScheduleSource source, string file, int ordinal = 0) =>
        new(day, clock, source, file.Trim().Replace('\\', '/').ToUpperInvariant(), ordinal);
}

/// <summary>Each instance retains its ID even when codes are repeated or items move.</summary>
public sealed record PlaylistItem(Guid Id, PlaylistKind Kind, string Code, string? PinnedPath = null)
{
    public static PlaylistItem Audio(string code, string? pinnedPath = null) =>
        new(Guid.NewGuid(), PlaylistKind.Audio, code, pinnedPath);
    public static PlaylistItem Pause() => new(Guid.NewGuid(), PlaylistKind.Pause, "@PAUSA");
}

public sealed record SourceItem(PlaylistKind Kind, string Code, string? PinnedPath = null);
public sealed record TxtBlock(BlockId Id, bool HardStart, IReadOnlyList<SourceItem> Items);

/// <summary>Persistent operator-owned block; empty Items is an intentional tombstone.</summary>
public sealed class PlaylistBlock
{
    public BlockId Id { get; set; } = BlockId.Create(default, default, ScheduleSource.MAPA, "UNKNOWN");
    public long Version { get; set; }
    public bool HardStart { get; set; }
    public bool OperatorEdited { get; set; }
    // Prevent old v28 journal edits being replayed after an explicit V2 reset.
    public bool LegacyMigrationProcessed { get; set; }
    public List<PlaylistItem> Items { get; set; } = new();
    public string SourceFingerprint { get; set; } = "";
    public string? PendingSourceFingerprint { get; set; }
    public List<SourceItem>? PendingSourceItems { get; set; }
}

public sealed record CommitReceipt(long Revision, DateTimeOffset AtUtc, EditorOrigin Actor,
    string Action, BlockId Block, Guid? ItemId);

public sealed class PlaylistState
{
    public int FormatVersion { get; set; } = 1;
    public long Revision { get; set; }
    public List<PlaylistBlock> Blocks { get; set; } = new();
    public List<CommitReceipt> Receipts { get; set; } = new();
}

public sealed record EditCommand(EditorOrigin Actor, EditKind Kind, BlockId Block,
    Guid? ItemId = null, Guid? AfterId = null, PlaylistItem? NewItem = null,
    long? ExpectedBlockVersion = null, BlockId? DestinationBlock = null,
    long? ExpectedDestinationVersion = null);

public sealed record EditResult(EditOutcome Outcome, PlaylistState Snapshot, string Reason);

public static class PlaylistRules
{
    public static IReadOnlyList<PlaylistBlock> InExecutionOrder(PlaylistState state) => state.Blocks
        .OrderBy(b => b.Id.Date).ThenBy(b => b.Id.Clock)
        .ThenBy(b => b.Id.Source).ThenBy(b => b.Id.FileKey, StringComparer.OrdinalIgnoreCase)
        .ThenBy(b => b.Id.Ordinal).ToArray();

    public static IReadOnlyList<PlaylistBlock> Playable(PlaylistState state) =>
        InExecutionOrder(state).Where(b => b.Items.Count > 0).ToArray();

    public static string Fingerprint(bool hardStart, IReadOnlyList<SourceItem> items)
    {
        using var hash = SHA256.Create();
        // Delimiters and kind are included; no arbitrary string concatenation collisions.
        var data = JsonSerializer.Serialize(new { hardStart, items }, PlaylistJson.Options);
        return Convert.ToHexString(hash.ComputeHash(Encoding.UTF8.GetBytes(data)));
    }

    public static void Validate(PlaylistState state)
    {
        if (state.FormatVersion != 1) throw new InvalidDataException("Unknown playlist format version");
        if (state.Revision < 0) throw new InvalidDataException("Invalid revision");
        var keys = new HashSet<BlockId>();
        var ids = new HashSet<Guid>();
        foreach (var block in state.Blocks)
        {
            if (!keys.Add(block.Id)) throw new InvalidDataException("Duplicate block identity");
            if (block.Version < 0) throw new InvalidDataException("Invalid block revision");
            if (block.Id.Ordinal < 0 || string.IsNullOrWhiteSpace(block.Id.FileKey))
                throw new InvalidDataException("Invalid block key");
            foreach (var item in block.Items)
            {
                if (item.Id == Guid.Empty || !ids.Add(item.Id)) throw new InvalidDataException("Duplicate item identity");
                if (string.IsNullOrWhiteSpace(item.Code)) throw new InvalidDataException("Empty item code");
            }
        }
    }
}

public static class PlaylistJson
{
    public static readonly JsonSerializerOptions Options = new()
    {
        WriteIndented = true,
        PropertyNameCaseInsensitive = true,
        Converters = { new JsonStringEnumConverter() }
    };
    public static PlaylistState Clone(PlaylistState state) =>
        JsonSerializer.Deserialize<PlaylistState>(JsonSerializer.Serialize(state, Options), Options)
        ?? throw new InvalidDataException("Playlist cloning failed");
}