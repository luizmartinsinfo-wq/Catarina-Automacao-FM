namespace Catarina.Native.Services;

// A WASAPI completion is delivered asynchronously. The old deck may already
// have been reused for a new track before that callback reaches the engine.
public static class AudioCompletionPolicy
{
    public static bool CanAdvance(bool playing, bool disposed, bool isCurrentDeck,
        long completedGeneration, long liveGeneration) =>
        playing && !disposed && isCurrentDeck &&
        completedGeneration == liveGeneration;
}
