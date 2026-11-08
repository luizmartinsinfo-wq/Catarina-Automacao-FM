using Catarina.Native.Models;

namespace Catarina.Native.Services;

// When MAPA and GRADE have the same timestamp, GRADE may be prepared after
// MAPA has already started. That is continuation of the same running slot,
// not a late replay. A restart deliberately starts with no active slots.
public static class ScheduledSlotAdmissionPolicy
{
    public static bool CanPrepare(PlannedTxtBlock block, DateTime now,
        IReadOnlyCollection<DateTime> slotsStartedThisSession,
        DateTime validUntil)
    {
        if (block.ScheduledAt >= now) return true;
        return slotsStartedThisSession.Contains(block.ScheduledAt) && now < validUntil;
    }
}
