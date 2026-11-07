using Catarina.Native.Models;

namespace Catarina.Native.Services;

// Recover only positions with objectively unavailable audio. Unknown dynamic
// commands, failed TTS/hour-clock, format conflicts and ambiguous rotations
// continue to block the entire commercial/music sequence.
public static class MissingAudioBlockPolicy
{
    public static bool IsMissingAudio(string reason) =>
        reason.Contains("código não encontrado", StringComparison.OrdinalIgnoreCase) ||
        reason.Contains("não é um MP3/WAV disponível no cadastro", StringComparison.OrdinalIgnoreCase) ||
        reason.Contains("nenhuma música/vinheta MP3/WAV disponível", StringComparison.OrdinalIgnoreCase) ||
        reason.Contains("grupo sem comerciais MP3/WAV ativos e disponíveis", StringComparison.OrdinalIgnoreCase);

    public static bool HasOnlyMissingAudio(BlockPreparation prepared) =>
        prepared.PreviewErrors.Count > 0 &&
        prepared.PreviewErrors.Values.All(IsMissingAudio);

    public static BlockPreparation Recover(BlockPreparation prepared)
    {
        if (prepared.IsReady || !HasOnlyMissingAudio(prepared)) return prepared;
        // PreviewItems contain only validated entries in the original TXT order.
        // We never invent a replacement for a missing file or reorder VHTs.
        var playable = prepared.PreviewItems.Where(entry => entry is not null)
            .Cast<QueueEntry>().ToArray();
        if (playable.Length == 0) return prepared;
        return new BlockPreparation(playable, "")
        {
            PreviewItems = prepared.PreviewItems,
            PreviewErrors = prepared.PreviewErrors
        };
    }
}
