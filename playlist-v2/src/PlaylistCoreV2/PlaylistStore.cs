using System.Security.Cryptography;
using System.Text;
using System.Text.Json;

namespace Catarina.PlaylistCoreV2;

/// <summary>
/// Disk is authoritative, never the WPF DataGrid. The same file can be used by
/// Studio, Catarina Grade and Catarina Mapa in separate Windows processes.
/// Every mutation re-reads under a cross-process lock and atomically persists.
/// </summary>
public sealed class PlaylistStore
{
    private readonly string _file;
    private readonly string _mutexName;

    public PlaylistStore(string file)
    {
        _file = Path.GetFullPath(file);
        var digest = SHA256.HashData(Encoding.UTF8.GetBytes(_file.ToUpperInvariant()));
        _mutexName = "Local\\CatarinaPlaylistV2_" + Convert.ToHexString(digest)[..32];
    }

    public PlaylistState Read() => Exclusive(ReadFromDisk);

    public EditResult Apply(EditCommand command) => Exclusive(() =>
    {
        var state = ReadFromDisk();
        var block = state.Blocks.SingleOrDefault(b => b.Id == command.Block);
        if (block is null)
            return new EditResult(EditOutcome.BlockMissing, PlaylistJson.Clone(state),
                "The requested block does not exist");

        var entries = block.Items;
        var targetIndex = command.ItemId is Guid target ? entries.FindIndex(x => x.Id == target) : -1;
        var changed = false;
        string reason;
        PlaylistBlock? destination = null;

        switch (command.Kind)
        {
            case EditKind.InsertAfter:
            {
                var item = command.NewItem;
                if (item is null || item.Id == Guid.Empty || string.IsNullOrWhiteSpace(item.Code))
                    return Reject(state, "Invalid item to insert");
                if (state.Blocks.Any(b => b.Items.Any(i => i.Id == item.Id)))
                    return Reject(state, "Item already exists; IDs are never recycled");
                var after = FindInsertPosition(entries, command.AfterId);
                if (after < 0) return Reject(state, "Insertion anchor no longer exists");
                entries.Insert(after, item);
                changed = true;
                reason = "Inserted by persistent item ID";
                break;
            }
            case EditKind.Remove:
            {
                if (command.ItemId is null) return Reject(state, "Missing deletion target ID");
                // Deleting the exact UUID remains safe when other items shift.
                if (targetIndex < 0)
                    return new EditResult(EditOutcome.NoChange, PlaylistJson.Clone(state),
                        "This item is already absent; no other position was touched");
                entries.RemoveAt(targetIndex);
                changed = true;
                reason = "Removed exact item ID";
                break;
            }
            case EditKind.MoveAfter:
            case EditKind.MoveToBlock:
            {
                if (command.ExpectedBlockVersion != block.Version)
                    return Reject(state, "Source block changed; reload before moving");
                if (targetIndex < 0) return Reject(state, "Moving item no longer exists");
                if (command.AfterId == command.ItemId)
                    return new EditResult(EditOutcome.NoChange, PlaylistJson.Clone(state), "Same item anchor");
                destination = command.Kind == EditKind.MoveToBlock
                    ? state.Blocks.SingleOrDefault(b => b.Id == command.DestinationBlock)
                    : block;
                if (destination is null) return Reject(state, "Destination block no longer exists");
                if (destination != block && command.ExpectedDestinationVersion != destination.Version)
                    return Reject(state, "Destination block changed; reload before moving");
                if (destination != block && destination.Items.Any(i => i.Id == command.ItemId))
                    return Reject(state, "Duplicate identity in destination");
                var item = entries[targetIndex];
                var newPosition = FindInsertPosition(destination.Items, command.AfterId);
                if (newPosition < 0) return Reject(state, "Move anchor no longer exists");
                entries.RemoveAt(targetIndex);
                if (destination == block && newPosition > targetIndex) newPosition--;
                if (destination == block && newPosition == targetIndex)
                    return new EditResult(EditOutcome.NoChange, PlaylistJson.Clone(state), "Already in position");
                destination.Items.Insert(newPosition, item);
                changed = true;
                reason = destination == block ? "Reordered by stable ID" : "Moved between blocks by stable ID";
                break;
            }
            case EditKind.ClearBlock:
            {
                if (command.ExpectedBlockVersion != block.Version)
                    return Reject(state, "Block changed; explicit clear requires fresh version");
                if (entries.Count == 0)
                    return new EditResult(EditOutcome.NoChange, PlaylistJson.Clone(state), "Block already empty");
                entries.Clear(); // persists OperatorEdited = true, prevents resurrecting TXT content
                changed = true;
                reason = "Deliberately cleared block";
                break;
            }
            default: return Reject(state, "Unsupported edit command");
        }

        if (!changed)
            return new EditResult(EditOutcome.NoChange, PlaylistJson.Clone(state), "No change");
        block.Version++;
        block.OperatorEdited = true;
        if (destination is not null && destination != block)
        {
            destination.Version++;
            destination.OperatorEdited = true;
        }
        state.Revision++;
        state.Receipts.Add(new CommitReceipt(state.Revision, DateTimeOffset.UtcNow, command.Actor,
            reason, command.Block, command.ItemId ?? command.NewItem?.Id));
        PlaylistRules.Validate(state);
        WriteAtomically(state);
        return new EditResult(EditOutcome.Applied, PlaylistJson.Clone(state), reason);
    });

    /// <summary>
    /// Replace one source file snapshot. Importer cannot overwrite a block that
    /// contains operator edits: instead it stores a visible unresolved conflict.
    /// The live engine queue is not part of this state and is never mutated here.
    /// </summary>
    public PlaylistState ImportSourceFile(ScheduleSource source, string sourceFile,
        IReadOnlyList<TxtBlock> blocks) => ImportSourceScoped(source, sourceFile, blocks, null);

    // Legacy weekly TXT files can contain multiple dates. Reading one day must
    // not remove blocks from another day supplied by the SAME source file.
    public PlaylistState ImportSourceDay(ScheduleSource source, string sourceFile, DateOnly date,
        IReadOnlyList<TxtBlock> blocks) => ImportSourceScoped(source, sourceFile, blocks, date);

    private PlaylistState ImportSourceScoped(ScheduleSource source, string sourceFile,
        IReadOnlyList<TxtBlock> blocks, DateOnly? scopeDate) => Exclusive(() =>
    {
        var state = ReadFromDisk();
        var fileKey = sourceFile.Trim().Replace('\\', '/').ToUpperInvariant();
        if (string.IsNullOrWhiteSpace(fileKey)) throw new ArgumentException("Missing source file");
        var keys = new HashSet<BlockId>();
        foreach (var incoming in blocks)
        {
            if (incoming.Id.Source != source || incoming.Id.FileKey != fileKey ||
                (scopeDate.HasValue && incoming.Id.Date != scopeDate.Value))
                throw new ArgumentException("Imported block has a mismatched source identity");
            if (!keys.Add(incoming.Id)) throw new ArgumentException("Duplicate block in TXT source");
        }
        var changed = false;
        foreach (var incoming in blocks)
        {
            var current = state.Blocks.SingleOrDefault(b => b.Id == incoming.Id);
            var hash = PlaylistRules.Fingerprint(incoming.HardStart, incoming.Items);
            if (current is null)
            {
                state.Blocks.Add(new PlaylistBlock
                {
                    Id = incoming.Id, Version = 1, HardStart = incoming.HardStart,
                    SourceFingerprint = hash, Items = incoming.Items.Select(ToPersistentItem).ToList()
                });
                changed = true;
            }
            else if (current.OperatorEdited)
            {
                // NEVER turn edited/empty blocks back into raw TXT content.
                if (hash != current.SourceFingerprint)
                {
                    if (current.PendingSourceFingerprint != hash)
                    {
                        current.PendingSourceFingerprint = hash;
                        current.PendingSourceItems = incoming.Items.ToList();
                        changed = true;
                    }
                }
                else if (current.PendingSourceFingerprint is not null)
                {
                    current.PendingSourceFingerprint = null;
                    current.PendingSourceItems = null;
                    changed = true;
                }
            }
            else if (hash != current.SourceFingerprint)
            {
                // External TXT reordering may keep IDs; no rows are keyed by position.
                current.Items = PreserveUnchangedIdentities(current.Items, incoming.Items);
                current.HardStart = incoming.HardStart;
                current.SourceFingerprint = hash;
                current.Version++;
                changed = true;
            }
        }
        // A file editor can remove whole blocks. Never delete an operator-edited
        // block silently; mark an unresolved incoming source deletion instead.
        foreach (var current in state.Blocks.Where(b => b.Id.Source == source &&
                     b.Id.FileKey == fileKey && (!scopeDate.HasValue || b.Id.Date == scopeDate.Value) &&
                     !keys.Contains(b.Id)).ToArray())
        {
            if (current.OperatorEdited)
            {
                if (current.PendingSourceFingerprint != "REMOVED_BY_EXTERNAL_SOURCE")
                {
                    current.PendingSourceFingerprint = "REMOVED_BY_EXTERNAL_SOURCE";
                    current.PendingSourceItems = new List<SourceItem>();
                    changed = true;
                }
            }
            else
            {
                state.Blocks.Remove(current);
                changed = true;
            }
        }
        if (!changed) return PlaylistJson.Clone(state);
        state.Revision++;
        var sample = blocks.FirstOrDefault()?.Id ?? BlockId.Create(default, default, source, fileKey);
        state.Receipts.Add(new CommitReceipt(state.Revision, DateTimeOffset.UtcNow,
            EditorOrigin.ImportadorTxt, "Imported source; edited conflicts retained", sample, null));
        PlaylistRules.Validate(state);
        WriteAtomically(state);
        return PlaylistJson.Clone(state);
    });

    /// <summary>
    /// Import/refresh a verified subset without deleting blocks omitted from
    /// a partial scan. Required when the running Studio reads one day/window,
    /// while Grade and Mapa own the same weekly source file.
    /// </summary>
    public PlaylistState ReconcileVerifiedBlocks(IReadOnlyList<TxtBlock> incoming) => Exclusive(() =>
    {
        ArgumentNullException.ThrowIfNull(incoming);
        var state = ReadFromDisk();
        var changed = false;
        var identities = new HashSet<BlockId>();
        foreach (var row in incoming)
        {
            if (!identities.Add(row.Id))
                throw new InvalidDataException("Duplicate source block in a verified batch");
            var fingerprint = PlaylistRules.Fingerprint(row.HardStart, row.Items);
            var b = state.Blocks.SingleOrDefault(x => x.Id == row.Id);
            if (b is null)
            {
                state.Blocks.Add(new PlaylistBlock
                {
                    Id = row.Id, Version = 1, HardStart = row.HardStart,
                    SourceFingerprint = fingerprint,
                    Items = row.Items.Select(ToPersistentItem).ToList()
                });
                changed = true;
                continue;
            }
            if (b.OperatorEdited)
            {
                if (fingerprint != b.SourceFingerprint)
                {
                    if (b.PendingSourceFingerprint != fingerprint)
                    {
                        b.PendingSourceFingerprint = fingerprint;
                        b.PendingSourceItems = row.Items.ToList();
                        changed = true;
                    }
                }
                else if (b.PendingSourceFingerprint is not null)
                {
                    b.PendingSourceFingerprint = null;
                    b.PendingSourceItems = null;
                    changed = true;
                }
                continue;
            }
            if (fingerprint != b.SourceFingerprint)
            {
                b.Items = PreserveUnchangedIdentities(b.Items, row.Items);
                b.HardStart = row.HardStart;
                b.SourceFingerprint = fingerprint;
                b.Version++;
                changed = true;
            }
        }
        if (!changed) return PlaylistJson.Clone(state);
        state.Revision++;
        state.Receipts.Add(new CommitReceipt(state.Revision, DateTimeOffset.UtcNow,
            EditorOrigin.ImportadorTxt, "Verified incremental import; omitted blocks kept",
            incoming.FirstOrDefault()?.Id ?? BlockId.Create(default, default, ScheduleSource.GRADE,"EMPTY"), null));
        PlaylistRules.Validate(state);
        WriteAtomically(state);
        return PlaylistJson.Clone(state);
    });

    /// <summary>
    /// Old UI submits whole block text; the V2 mutation is one atomic compare-
    /// and-swap transaction, preserving each unambiguous existing item's UUID.
    /// Never modify another block when one position has shifted.
    /// </summary>
    public EditResult ReplaceBlockCodes(BlockId id, long expectedVersion,
        IReadOnlyList<SourceItem> desired, EditorOrigin actor = EditorOrigin.Studio,
        bool legacyMigration = false) => Exclusive(() =>
    {
        ArgumentNullException.ThrowIfNull(desired);
        var state = ReadFromDisk();
        var b = state.Blocks.SingleOrDefault(x => x.Id == id);
        if (b is null) return new(EditOutcome.BlockMissing, PlaylistJson.Clone(state), "Block missing");
        if (expectedVersion != b.Version)
            return Reject(state, "Block changed in another process; original edit was not applied");
        if (b.PendingSourceFingerprint is not null)
            return Reject(state, "External Grade/Mapa TXT conflict; resolve before editing");
        if (desired.Count > 250 || desired.Any(x => string.IsNullOrWhiteSpace(x.Code)))
            return Reject(state, "Invalid replacement content");
        var sameItems = b.Items.Count == desired.Count && b.Items.Zip(desired)
            .All(x => x.First.Code == x.Second.Code &&
                x.First.Kind == x.Second.Kind &&
                string.Equals(x.First.PinnedPath,x.Second.PinnedPath,StringComparison.OrdinalIgnoreCase));
        if (sameItems && (!legacyMigration || b.LegacyMigrationProcessed))
            return new(EditOutcome.NoChange,PlaylistJson.Clone(state),"Already current");
        if (!sameItems) b.Items = PreserveUnchangedIdentities(b.Items, desired);
        b.OperatorEdited = true; // empty is a durable tombstone
        if (legacyMigration) b.LegacyMigrationProcessed = true;
        b.Version++;
        state.Revision++;
        state.Receipts.Add(new CommitReceipt(state.Revision, DateTimeOffset.UtcNow, actor,
            "Atomically replaced exact block UUID sequence",id,null));
        PlaylistRules.Validate(state);
        WriteAtomically(state);
        return new(EditOutcome.Applied,PlaylistJson.Clone(state),"Committed V2 block");
    });

    public EditResult ResetBlockToVerifiedSource(TxtBlock verified, long expectedVersion,
        EditorOrigin actor = EditorOrigin.Studio) => Exclusive(() =>
    {
        var state = ReadFromDisk();
        var b = state.Blocks.SingleOrDefault(x => x.Id == verified.Id);
        if (b is null) return new(EditOutcome.BlockMissing, PlaylistJson.Clone(state), "Block missing");
        if (b.Version != expectedVersion)
            return Reject(state, "Block changed before reset");
        var newFingerprint = PlaylistRules.Fingerprint(verified.HardStart,verified.Items);
        b.Items = PreserveUnchangedIdentities(b.Items,verified.Items);
        b.HardStart = verified.HardStart;
        b.SourceFingerprint = newFingerprint;
        b.PendingSourceFingerprint = null;
        b.PendingSourceItems = null;
        b.OperatorEdited = false;
        b.Version++;
        state.Revision++;
        state.Receipts.Add(new CommitReceipt(state.Revision, DateTimeOffset.UtcNow, actor,
            "Explicitly restored verified TXT source",verified.Id,null));
        PlaylistRules.Validate(state);
        WriteAtomically(state);
        return new(EditOutcome.Applied,PlaylistJson.Clone(state),"Reset to verified source");
    });

    private static PlaylistItem ToPersistentItem(SourceItem item) =>
        new(Guid.NewGuid(), item.Kind, item.Code, item.PinnedPath);

    private static List<PlaylistItem> PreserveUnchangedIdentities(List<PlaylistItem> existing,
        IReadOnlyList<SourceItem> incoming)
    {
        var match = existing.GroupBy(e => (e.Kind, e.Code.ToUpperInvariant(),
                e.PinnedPath?.ToUpperInvariant() ?? ""))
            .ToDictionary(g => g.Key, g => new Queue<PlaylistItem>(g));
        var fresh = new List<PlaylistItem>();
        foreach (var src in incoming)
        {
            var key = (src.Kind, src.Code.ToUpperInvariant(), src.PinnedPath?.ToUpperInvariant() ?? "");
            fresh.Add(match.TryGetValue(key, out var q) && q.Count != 0
                ? q.Dequeue() : ToPersistentItem(src));
        }
        return fresh;
    }

    private static int FindInsertPosition(List<PlaylistItem> entries, Guid? anchor)
    {
        if (anchor is null) return 0;
        var i = entries.FindIndex(e => e.Id == anchor.Value);
        return i == -1 ? -1 : i + 1;
    }

    private static EditResult Reject(PlaylistState state, string reason) =>
        new(EditOutcome.Conflict, PlaylistJson.Clone(state), reason);

    private T Exclusive<T>(Func<T> action)
    {
        using var mutex = new Mutex(false, _mutexName);
        bool acquired = false;
        try
        {
            try { acquired = mutex.WaitOne(TimeSpan.FromSeconds(15)); }
            catch (AbandonedMutexException) { acquired = true; }
            if (!acquired) throw new IOException("Playlist store lock timeout; no partial edit applied");
            return action();
        }
        finally { if (acquired) mutex.ReleaseMutex(); }
    }

    private PlaylistState ReadFromDisk()
    {
        if (!File.Exists(_file)) return new PlaylistState();
        try
        {
            using var stream = new FileStream(_file, FileMode.Open, FileAccess.Read, FileShare.Read);
            var state = JsonSerializer.Deserialize<PlaylistState>(stream, PlaylistJson.Options)
                ?? throw new InvalidDataException("Empty playlist document");
            PlaylistRules.Validate(state);
            return state;
        }
        catch (Exception ex) when (ex is JsonException or InvalidDataException or IOException)
        {
            // Never silently restore yesterday's .bak: doing so could resurrect
            // a deleted advertisement. Fail closed and preserve both files.
            throw new InvalidDataException("Playlist state is unavailable; operator intervention required. " +
                "A backup exists, but will not be applied silently.", ex);
        }
    }

    private void WriteAtomically(PlaylistState state)
    {
        var dir = Path.GetDirectoryName(_file)!;
        Directory.CreateDirectory(dir);
        var temporary = _file + ".writing." + Guid.NewGuid().ToString("N");
        try
        {
            var bytes = JsonSerializer.SerializeToUtf8Bytes(state, PlaylistJson.Options);
            using (var stream = new FileStream(temporary, FileMode.CreateNew, FileAccess.Write,
                       FileShare.None, 4096, FileOptions.WriteThrough))
            {
                stream.Write(bytes);
                stream.Flush(flushToDisk: true);
            }
            if (File.Exists(_file)) File.Replace(temporary, _file, _file + ".bak", true);
            else File.Move(temporary, _file);
        }
        finally { if (File.Exists(temporary)) File.Delete(temporary); }
    }
}