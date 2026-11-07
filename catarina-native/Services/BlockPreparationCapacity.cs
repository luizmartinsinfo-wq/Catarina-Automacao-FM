using System.Text.RegularExpressions;

namespace Catarina.Native.Services;

public static class BlockPreparationCapacity
{
    public static int ExpectedItems(string codes) => Regex.Split(codes.Trim(), @"[\s,;|]+")
        .Count(x => !string.IsNullOrWhiteSpace(x));

    public static bool CanRequest(int currentlyQueued, int blocksAdded,
        string codes, int maxQueue = 12, int maxBlocks = 2) =>
        blocksAdded < maxBlocks && currentlyQueued < maxQueue &&
        ExpectedItems(codes) > 0 && currentlyQueued + ExpectedItems(codes) <= maxQueue;
}
