namespace Catarina.Native.Services;

// The media file was opened, but the output device or its WASAPI stream
// could not be started. This is different from a missing or corrupt MP3:
// skipping every item would destroy the prepared daily programming.
public sealed class AudioOutputUnavailableException : Exception
{
    public AudioOutputUnavailableException(string message, Exception inner)
        : base(message, inner) { }
}

public static class AudioOutputFailurePolicy
{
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
}
