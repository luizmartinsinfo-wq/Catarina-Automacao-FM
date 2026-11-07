namespace Catarina.Native.Services;

// Pure, deterministic schedule simulation. Durations are full audio lengths;
// this does not attempt to emulate crossfade or future live interventions.
public sealed record TimelineEstimate(DateTime Start, DateTime End,
    TimeSpan GapBefore, TimeSpan HardCut, TimeSpan EarlyBy,
    TimeSpan LateBy, bool Reliable);

public sealed class TimelineEstimator
{
    private DateTime? _cursor;
    private bool _reliable = true;

    public TimelineEstimate? Add(DateTime scheduledAt, bool hardStart, TimeSpan? duration)
    {
        if (duration is null || duration.Value <= TimeSpan.Zero)
        {
            _cursor = null;
            _reliable = false;
            return null;
        }

        var reference = _reliable ? _cursor : null;
        DateTime start;
        var gap = TimeSpan.Zero;
        var cut = TimeSpan.Zero;
        var early = TimeSpan.Zero;
        var late = TimeSpan.Zero;
        if (hardStart)
        {
            start = scheduledAt;
            if (reference is { } end)
            {
                if (end > scheduledAt) cut = end - scheduledAt;
                else gap = scheduledAt - end;
            }
            // A hard-start is a new reliable anchor even after unknown audio.
            _reliable = true;
        }
        else if (reference is { } previous)
        {
            // TXT soft times are nominal labels; the current playback engine
            // does not wait for them. It continues to the next queued audio.
            start = previous;
            if (previous < scheduledAt) early = scheduledAt - previous;
            else if (previous > scheduledAt) late = previous - scheduledAt;
        }
        else
        {
            start = scheduledAt;
        }
        var result = new TimelineEstimate(start, start + duration.Value, gap,
            cut, early, late, _reliable);
        _cursor = result.End;
        return result;
    }
}
