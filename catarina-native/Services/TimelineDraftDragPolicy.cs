namespace Catarina.Native.Services;

// Dragging may reorder only a position of the block currently open in the
// draft. A code with the same name in a different GRADE/MAPA block is not enough.
public static class TimelineDraftDragPolicy
{
    public static bool CanMove(string? draggedBlockKey, string? currentBlockKey,
        int fromPosition, int toPosition, int count)
    {
        return !string.IsNullOrWhiteSpace(draggedBlockKey) &&
            string.Equals(draggedBlockKey, currentBlockKey, StringComparison.OrdinalIgnoreCase) &&
            fromPosition >= 1 && fromPosition <= count &&
            toPosition >= 1 && toPosition <= count &&
            fromPosition != toPosition;
    }
}
