using System.Security.Cryptography;
using System.Text;

namespace Catarina.PlaylistCoreV2;

// Render data only: the running player and persisted store are never mutated.
// WPF must key card reuse, click targets and viewport anchors by StableItemId;
// legacy TXT|block|position keys are unsafe after insert/delete/move.
public sealed record StablePlaylistCard(Guid StableItemId, BlockId BlockId, long BlockVersion,
    string Code, PlaylistKind Kind, string? PinnedPath, int PositionInBlock);

public sealed record PlaylistPresentation(long Revision,
    IReadOnlyList<StablePlaylistCard> Cards, string Fingerprint)
{
    public StablePlaylistCard? Find(Guid id)
    {
        // Do not redirect a deleted selection to the next card at the same row.
        // Duplicate IDs indicate a broken persistence snapshot, not a UI hint.
        var matches = Cards.Where(c => c.StableItemId == id).Take(2).ToArray();
        if (matches.Length > 1) throw new InvalidDataException("Duplicate visible card ID");
        return matches.SingleOrDefault();
    }
}

public static class StablePlaylistProjection
{
    public static PlaylistPresentation Create(PlaylistState state)
    {
        PlaylistRules.Validate(state);
        var cards = PlaylistRules.InExecutionOrder(state)
            .SelectMany(block => block.Items.Select((item, index) => new StablePlaylistCard(
                item.Id, block.Id, block.Version, item.Code, item.Kind,
                item.PinnedPath, index)))
            .ToArray();
        // A deliberate zero-code block exists in storage but has NO fake
        // placeholder card in the operational playlist.
        var json = System.Text.Json.JsonSerializer.Serialize(cards, PlaylistJson.Options);
        var fingerprint = Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(json)));
        return new(state.Revision, cards, fingerprint);
    }
}

public enum PresentationPublishResult { Published, Unchanged, IgnoredOlder, RejectedDivergent }

/// <summary>
/// Applies monotonic playlist snapshots on the UI thread. An asynchronous
/// refresh started before an edit may finish AFTER the edit; its older
/// snapshot must never resurrect a deleted row or invalidate click targets.
/// </summary>
public sealed class PresentationRevisionGate
{
    public PlaylistPresentation? Current { get; private set; }

    public PresentationPublishResult TryPublish(PlaylistPresentation incoming)
    {
        ArgumentNullException.ThrowIfNull(incoming);
        if (Current is null || incoming.Revision > Current.Revision)
        {
            Current = incoming;
            return PresentationPublishResult.Published;
        }
        if (incoming.Revision < Current.Revision)
            return PresentationPublishResult.IgnoredOlder;
        if (incoming.Fingerprint == Current.Fingerprint)
            return PresentationPublishResult.Unchanged;
        // Same revision but different data means at least one source did not
        // obey the transactional contract. Keep the last confirmed view.
        return PresentationPublishResult.RejectedDivergent;
    }

    public StablePlaylistCard? ResolveSelected(Guid? selectedId) => selectedId is Guid id
        ? Current?.Find(id) : null;

    public int? ResolveAnchorIndex(Guid? anchorId)
    {
        if (Current is null || anchorId is null) return null;
        for (var i = 0; i < Current.Cards.Count; ++i)
            if (Current.Cards[i].StableItemId == anchorId.Value) return i;
        return null; // Do not scroll to a different song by a recycled row index.
    }
}