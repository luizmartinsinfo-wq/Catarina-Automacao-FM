using Catarina.Native.Services;

namespace Catarina.PlaylistCoreV2.Shadow;

/// <summary>
/// One-way, READ-ONLY comparison with the existing TXT reader and running-queue
/// DTO. This assembly does not reference the player, WPF, any audio devices or
/// any editor. No method here publishes or mutates a PlaylistStore.
/// </summary>
public sealed record LegacyQueueObservation(string LegacyId, string BlockKey,
    string Code, string? PinnedPath, bool IsPauseCommand);

public enum QueueAssociationStatus
{
    Matched,
    Ambiguous,
    Unmapped,
    ItemMissing,
    BlockMissing,
    Invalid
}
public sealed record QueueAssociation(string LegacyId, bool IsCurrent,
    QueueAssociationStatus Status, BlockId? Block, Guid? StableItemId, string Reason);

public sealed record RawSourceBlock(BlockId Block, string Codes, bool HardStart);

public enum SourceComparisonStatus
{
    Identical,
    NotImported,
    OperatorEdited,
    ExternalChangePending,
    MissingInTxt
}
public sealed record SourceComparison(BlockId Block, SourceComparisonStatus Status,
    string Reason);

public sealed record StudioShadowReport(
    DateOnly Day,
    long Revision,
    IReadOnlyList<RawSourceBlock> SourceBlocks,
    IReadOnlyList<SourceComparison> SourceComparison,
    IReadOnlyList<QueueAssociation> QueueAssociations,
    IReadOnlyList<PlaylistBlock> VisibleBlocks)
{
    // Information only: a report MUST NOT be interpreted as authorization to
    // replace the engine's current item or pending buffer.
    public bool HasQueueAmbiguity => QueueAssociations.Any(a => a.Status != QueueAssociationStatus.Matched);
    public bool HasExternalChanges => SourceComparison.Any(c => c.Status is
        SourceComparisonStatus.ExternalChangePending or SourceComparisonStatus.MissingInTxt);
}

public static class StationShadowBridge
{
    // A full midnight-to-midnight read is required. Calling the production
    // reader with "now" would omit early blocks and falsely interpret them as
    // externally deleted.
    public static StudioShadowReport Observe(PlaylistStore store,
        string gradeFolder, string mapaFolder, DateOnly date,
        LegacyQueueObservation? onAir = null,
        IReadOnlyList<LegacyQueueObservation>? pendingQueue = null)
    {
        ArgumentNullException.ThrowIfNull(store);
        if (string.IsNullOrWhiteSpace(gradeFolder) || string.IsNullOrWhiteSpace(mapaFolder))
            throw new IOException("GRADE/MAPA folder not configured: shadow reconciliation aborted");
        var midnight = date.ToDateTime(TimeOnly.MinValue);
        var read = ReadOnlyTxtPlanReader.ReadStationSources(gradeFolder, mapaFolder, midnight);
        if (read.Errors.Count != 0)
            throw new IOException("TXT read incomplete; shadow reconciliation aborted: " +
                string.Join(" | ", read.Errors));
        var raw = read.Blocks.Select(row =>
            new RawSourceBlock(
                BlockId.Create(DateOnly.FromDateTime(row.ScheduledAt),
                    TimeOnly.FromDateTime(row.ScheduledAt),
                    row.Source.Equals("MAPA", StringComparison.OrdinalIgnoreCase)
                        ? ScheduleSource.MAPA : ScheduleSource.GRADE,
                    row.SourceFile), row.Codes, row.HardStart)).ToArray();
        if (raw.Select(x => x.Block).Distinct().Count() != raw.Length)
            throw new InvalidDataException("TXT contains conflicting identities; nothing was changed");

        var state = store.Read(); // Never call ImportSourceDay here.
        var stored = state.Blocks.Where(b => b.Id.Date == date).ToDictionary(b => b.Id);
        var matched = new HashSet<BlockId>();
        var differences = new List<SourceComparison>();
        foreach (var row in raw)
        {
            if (!stored.TryGetValue(row.Block, out var block))
            {
                differences.Add(new(row.Block, SourceComparisonStatus.NotImported,
                    "Source block not yet imported into V2; no automatic import"));
                continue;
            }
            matched.Add(row.Block);
            var tokens = LegacyTokenSplitter.Split(row.Codes);
            var sourceItems = tokens.Select(code => new SourceItem(
                code.Equals("@PAUSA", StringComparison.OrdinalIgnoreCase)
                    ? PlaylistKind.Pause : PlaylistKind.Audio, code)).ToArray();
            var sourceHash = PlaylistRules.Fingerprint(row.HardStart, sourceItems);
            var isDifferent = sourceHash != block.SourceFingerprint;
            differences.Add(new(row.Block,
                isDifferent ? SourceComparisonStatus.ExternalChangePending :
                block.OperatorEdited ? SourceComparisonStatus.OperatorEdited :
                SourceComparisonStatus.Identical,
                isDifferent ? "Source has changed; do not overwrite operator edits" :
                block.OperatorEdited ? "Persistent operator version retained" : "Source and V2 agree"));
        }
        foreach (var b in stored.Values.Where(b => !matched.Contains(b.Id)))
            differences.Add(new(b.Id, SourceComparisonStatus.MissingInTxt,
                "Block absent from current verified TXT source; no automatic deletion"));

        var associations = new List<QueueAssociation>();
        if (onAir is not null) associations.Add(Associate(state, onAir, true));
        foreach (var q in pendingQueue ?? []) associations.Add(Associate(state, q, false));
        // A separate snapshot of V2 objects; nothing in the original engine
        // is touched, locked or replaced by this read-only projection.
        return new(date, state.Revision, raw, differences, associations,
            PlaylistRules.Playable(state).Where(b => b.Id.Date == date).ToArray());
    }

    public static QueueAssociation Associate(PlaylistState state,
        LegacyQueueObservation queued, bool isCurrent)
    {
        if (string.IsNullOrWhiteSpace(queued.LegacyId))
            return new(queued.LegacyId, isCurrent, QueueAssociationStatus.Invalid, null, null,
                "Queue record has no identity");
        var parts = queued.BlockKey?.Split('|') ?? [];
        if (parts.Length != 3 ||
            !Enum.TryParse<ScheduleSource>(parts[0], ignoreCase: true, out var source) ||
            !DateTime.TryParseExact(parts[1], "yyyy-MM-ddTHH:mm",
                System.Globalization.CultureInfo.InvariantCulture,
                System.Globalization.DateTimeStyles.None, out var at) ||
            string.IsNullOrWhiteSpace(parts[2]))
            return new(queued.LegacyId, isCurrent, QueueAssociationStatus.Unmapped, null, null,
                "Manual queue entry or invalid legacy block key; do not guess a block");
        var id = BlockId.Create(DateOnly.FromDateTime(at), TimeOnly.FromDateTime(at), source, parts[2]);
        var block = state.Blocks.SingleOrDefault(b => b.Id == id);
        if (block is null)
            return new(queued.LegacyId, isCurrent, QueueAssociationStatus.BlockMissing, id, null,
                "Block no longer exists in V2; do not remove queued audio");

        // Never treat IsPauseCommand alone as a pause: legacy LEITURA also
        // sets that flag. The explicit code differentiates these cases.
        var wanted = queued.Code.Equals("@PAUSA", StringComparison.OrdinalIgnoreCase)
            ? PlaylistKind.Pause : PlaylistKind.Audio;
        var matching = block.Items.Where(item => item.Kind == wanted &&
            string.Equals(item.Code, queued.Code, StringComparison.OrdinalIgnoreCase) &&
            (string.IsNullOrWhiteSpace(queued.PinnedPath) ||
                string.Equals(item.PinnedPath, queued.PinnedPath,
                    StringComparison.OrdinalIgnoreCase))).ToArray();
        if (matching.Length == 0)
            return new(queued.LegacyId, isCurrent, QueueAssociationStatus.ItemMissing, id, null,
                "Queue audio is absent from the new plan; engine queue remains authoritative");
        if (matching.Length != 1)
            return new(queued.LegacyId, isCurrent, QueueAssociationStatus.Ambiguous, id, null,
                "Repeated code/path: cannot infer which stable audio ID is queued");
        return new(queued.LegacyId, isCurrent, QueueAssociationStatus.Matched, id,
            matching[0].Id, "Unambiguous read-only observation");
    }
}

public static class LegacyTokenSplitter
{
    // Same separators as the production PlanDraftEditor.Tokens (not merely
    // whitespace as in the initial V2 compatibility helper).
    public static string[] Split(string codes) =>
        System.Text.RegularExpressions.Regex.Split(codes.Trim(), @"[\s,;|]+")
            .Where(s => !string.IsNullOrWhiteSpace(s)).ToArray();
}