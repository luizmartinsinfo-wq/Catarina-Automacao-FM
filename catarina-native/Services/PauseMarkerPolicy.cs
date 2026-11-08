using Catarina.Native.Models;

namespace Catarina.Native.Services;

// Pure scheduling policy. A pause is consumed only on track completion; it
// must never become an audio file, an early crossfade or an auto-resume.
public static class PauseMarkerPolicy
{
    public static QueueEntry? FirstEnabled(IEnumerable<QueueEntry> queued) =>
        queued.FirstOrDefault(item => item.Enabled);

    public static bool MayPreload(QueueEntry? current, QueueEntry? next) =>
        current is { Loop: false } && next is { IsPauseCommand: false, Enabled: true };

    public static bool CanAutoResume(bool paused) => !paused;
}
