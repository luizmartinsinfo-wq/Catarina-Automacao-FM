using System.IO;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;

namespace Catarina.Native.Services;

// A voice prepared for a scheduled block is fixed for that block. Resolving
// {{hora}} again in another minute must not cause an unnecessary API call.
public static class TtsPreparedAudioIndex
{
    public static string DirectoryPath => Path.Combine(TtsGateway.CacheDirectory, "PreparedBlocks");

    public static string Fingerprint(string blockIdentity, string commandSignature)
    {
        if (string.IsNullOrWhiteSpace(blockIdentity))
            throw new ArgumentException("Identidade do bloco ausente.", nameof(blockIdentity));
        return Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(
            "catarina-tts-v1\u001f" + blockIdentity + "\u001f" + commandSignature)));
    }

    public static string? Find(string fingerprint, bool eleven, string? root = null)
    {
        try
        {
            var index = Path.Combine(root ?? DirectoryPath, fingerprint + ".json");
            if (!File.Exists(index)) return null;
            var audio = JsonSerializer.Deserialize<string>(File.ReadAllText(index));
            return !string.IsNullOrWhiteSpace(audio) && TtsGateway.CacheIsValid(audio, eleven)
                ? audio : null;
        }
        catch (IOException) { return null; }
        catch (UnauthorizedAccessException) { return null; }
        catch (JsonException) { return null; }
    }

    public static void Remember(string fingerprint, string audioPath, string? root = null)
    {
        var directory = root ?? DirectoryPath;
        Directory.CreateDirectory(directory);
        var index = Path.Combine(directory, fingerprint + ".json");
        var temporary = index + ".tmp";
        File.WriteAllText(temporary, JsonSerializer.Serialize(audioPath));
        File.Move(temporary, index, overwrite: true);
    }
}
