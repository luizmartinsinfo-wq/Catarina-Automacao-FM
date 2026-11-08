using System.Runtime.InteropServices;

namespace Catarina.Native.Services;

// The media file was opened, but the output device or its WASAPI stream
// could not be started. This is different from a missing or corrupt MP3:
// skipping every item would destroy the prepared daily programming.
public sealed class AudioOutputUnavailableException : Exception
{
    public AudioOutputUnavailableException(string message, Exception inner)
        : base(message, inner) { }
}

public enum InterruptedAudioRecovery
{
    NotOutputFailure,
    RetainedForManualReplay,
    DiscardedHardBlock
}

public static class AudioOutputFailurePolicy
{
    // A COM failure raised by WASAPI during an active stream is an output
    // failure, not evidence that the MP3/WAV is corrupt. Leave decoding and
    // missing-file exceptions unchanged so those files are not retried forever.
    public static Exception? ClassifyPlaybackStop(Exception? failure) =>
        failure is COMException
            ? new AudioOutputUnavailableException(
                "A saída WASAPI foi interrompida durante a reprodução.", failure)
            : failure;

    public static bool PreserveQueue(Exception failure) =>
        failure is AudioOutputUnavailableException;

    // Caller holds the engine's queue lock. Never remove or reorder the
    // following tracks when the audio device, rather than the file, failed.
    public static bool RestoreFront<T>(List<T> queue, T item, Exception failure)
    {
        if (!PreserveQueue(failure)) return false;
        queue.Insert(0, item);
        return true;
    }

    // During playback, a disconnected device must not lose the current song.
    // A hard-time spot is different: never leave expired commercials waiting
    // for a manual restart. Keep later scheduled blocks untouched.
    public static InterruptedAudioRecovery RecoverInterrupted<T>(List<T> queue,
        T current, Exception failure, Func<T, bool> belongsToHardBlock)
    {
        if (!PreserveQueue(failure)) return InterruptedAudioRecovery.NotOutputFailure;
        if (belongsToHardBlock(current))
        {
            queue.RemoveAll(item => belongsToHardBlock(item));
            return InterruptedAudioRecovery.DiscardedHardBlock;
        }
        queue.Insert(0, current);
        return InterruptedAudioRecovery.RetainedForManualReplay;
    }
}
