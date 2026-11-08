using Catarina.Native.Models;

namespace Catarina.Native.Services;

public sealed record ManualBatchItem(PlannedTxtBlock Block, string Key,
    IReadOnlyList<QueueEntry> Items);

public sealed record ManualBatchPlan(IReadOnlyList<ManualBatchItem> Ready,
    IReadOnlyList<string> Skipped, int OriginalQueueCount)
{
    public int AudioCount => Ready.Sum(x => x.Items.Count);
}

// Conservative explicit operator action. All blocks remain outside the AR
// engine until the user confirms the full plan; preparation itself is read-only.
public static class ManualBatchPreparationPlanner
{
    public static string Key(PlannedTxtBlock block) =>
        $"{block.Source}|{block.ScheduledAt:yyyy-MM-ddTHH:mm}|{block.SourceFile}";

    public static ManualBatchPlan Create(IEnumerable<PlannedTxtBlock> blocks,
        DateTime now, IReadOnlyCollection<string> alreadyPrepared,
        IReadOnlyList<QueueEntry> currentQueue,
        Func<PlannedTxtBlock, BlockPreparation> prepare,
        int maxBlocks = 2, int maxQueue = 12)
    {
        ArgumentNullException.ThrowIfNull(prepare);
        if (maxBlocks < 1)
            throw new ArgumentOutOfRangeException(nameof(maxBlocks));
        if (maxQueue < 1)
            throw new ArgumentOutOfRangeException(nameof(maxQueue));
        var ready = new List<ManualBatchItem>();
        var skipped = new List<string>();
        var known = new HashSet<string>(alreadyPrepared, StringComparer.OrdinalIgnoreCase);
        foreach (var queued in currentQueue)
            if (!string.IsNullOrWhiteSpace(queued.BlockKey)) known.Add(queued.BlockKey);
        var count = currentQueue.Count;
        var ordered = ChronologicalSchedulePolicy.InOrder(blocks);
        foreach (var block in ordered)
        {
            if (ready.Count >= maxBlocks || count >= maxQueue) break;
            if (block.ScheduledAt < now ||
                block.ScheduledAt > now.AddHours(4)) continue;
            var key = Key(block);
            if (known.Contains(key)) continue;
            if (block.HardStart)
            {
                skipped.Add($"{block.Source} {block.Start}: horário rígido; reservado ao agendador.");
                continue;
            }
            var expected = BlockPreparationCapacity.ExpectedItems(block.Codes);
            if (expected == 0 || expected > maxQueue - count)
            {
                skipped.Add($"{block.Source} {block.Start}: sem espaço para {expected} áudio(s) na fila.");
                continue;
            }
            BlockPreparation prepared;
            try { prepared = prepare(block); }
            catch (Exception ex)
            {
                skipped.Add($"{block.Source} {block.Start}: {ex.Message}");
                continue;
            }
            if (!prepared.IsReady || prepared.Items.Count != expected ||
                prepared.Items.Any(item => !key.Equals(item.BlockKey, StringComparison.OrdinalIgnoreCase)))
            {
                skipped.Add($"{block.Source} {block.Start}: " +
                    (prepared.Error.Length > 0 ? prepared.Error : "bloco incompleto ou inconsistente."));
                continue;
            }
            var validUntil = ChronologicalSchedulePolicy.Expiration(block, ordered);
            var fingerprint = FutureTxtRefreshPolicy.Fingerprint(block);
            foreach (var audio in prepared.Items)
            {
                audio.ValidUntil = validUntil;
                audio.PlanFingerprint = fingerprint;
            }
            ready.Add(new ManualBatchItem(block, key, prepared.Items));
            count += prepared.Items.Count;
            known.Add(key);
        }
        return new ManualBatchPlan(ready, skipped, currentQueue.Count);
    }
}
