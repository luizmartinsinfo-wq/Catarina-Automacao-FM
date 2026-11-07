using System.IO;
using System.Collections.Concurrent;
using System.Net.Http;
using System.Net.Http.Json;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;

namespace Catarina.Native.Services;

public sealed record TtsVoice(string Name, string Id)
{
    public override string ToString() => Name;
}

public static class TtsGateway
{
    private static readonly ConcurrentDictionary<string, SemaphoreSlim> GenerationLocks = new();
    public static readonly string[] GoogleVoices =
    ["Zephyr", "Puck", "Charon", "Kore", "Fenrir", "Leda", "Orus", "Aoede",
     "Callirrhoe", "Autonoe", "Enceladus", "Iapetus", "Umbriel", "Algieba",
     "Despina", "Erinome", "Algenib", "Rasalgethi", "Laomedeia", "Achernar",
     "Alnilam", "Schedar", "Gacrux", "Pulcherrima", "Achird",
     "Zubenelgenubi", "Vindemiatrix", "Sadachbia", "Sadaltager", "Sulafat"];

    public static string CacheDirectory => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "CatarinaNative", "TtsCache");

    public static async Task<IReadOnlyList<TtsVoice>> ElevenVoicesAsync(string apiKey,
        CancellationToken token = default)
    {
        using var http = NewClient();
        var result = new Dictionary<string, TtsVoice>(StringComparer.Ordinal);
        string? pageToken = null;
        for (var page = 0; page < 20; page++)
        {
            var url = "https://api.elevenlabs.io/v2/voices?page_size=100" +
                (pageToken is null ? "" : "&next_page_token=" + Uri.EscapeDataString(pageToken));
            using var request = new HttpRequestMessage(HttpMethod.Get, url);
            request.Headers.Add("xi-api-key", apiKey);
            using var response = await http.SendAsync(request, token);
            await EnsureResponseAsync(response, token);
            using var json = JsonDocument.Parse(await response.Content.ReadAsStringAsync(token));
            foreach (var voice in json.RootElement.GetProperty("voices").EnumerateArray())
            {
                var id = voice.GetProperty("voice_id").GetString() ?? "";
                if (id.Length > 0) result[id] = new TtsVoice(
                    voice.GetProperty("name").GetString() ?? "Voz", id);
            }
            var hasMore = json.RootElement.TryGetProperty("has_more", out var more) && more.ValueKind == JsonValueKind.True;
            pageToken = json.RootElement.TryGetProperty("next_page_token", out var next) &&
                next.ValueKind == JsonValueKind.String ? next.GetString() : null;
            if (!hasMore || string.IsNullOrWhiteSpace(pageToken)) break;
        }
        return result.Values.OrderBy(x => x.Name).ToArray();
    }

    public static async Task<(string Path, bool FromCache)> GenerateAsync(
        string provider, string key, string model, string voice,
        string instruction, string spokenText, CancellationToken token = default)
    {
        if (string.IsNullOrWhiteSpace(spokenText)) throw new InvalidOperationException("Informe o texto da locução.");
        if (string.IsNullOrWhiteSpace(voice)) throw new InvalidOperationException("Escolha uma voz.");
        var eleven = provider == "ElevenLabs";
        var extension = eleven ? ".mp3" : ".wav";
        var fingerprint = Convert.ToHexString(SHA256.HashData(
            Encoding.UTF8.GetBytes(string.Join("\u001f", provider, model, voice, instruction, spokenText))));
        var output = Path.Combine(CacheDirectory, fingerprint + extension);
        if (CacheIsValid(output, eleven))
            return (output, true);
        var gate = GenerationLocks.GetOrAdd(fingerprint, _ => new SemaphoreSlim(1, 1));
        await gate.WaitAsync(token);
        try
        {
            // A second caller must recheck after the first one has finished.
            // That prevents repeated API billing and competing .partial writes.
            if (CacheIsValid(output, eleven)) return (output, true);
            for (var attempt = 0; ; attempt++)
            {
                try
                {
                    return await GenerateUncachedAsync(provider, key, model, voice,
                        instruction, spokenText, output, eleven, token);
                }
                catch (HttpRequestException ex) when (attempt == 0 &&
                    TtsRetryPolicy.IsTransient(ex.StatusCode))
                {
                    // One bounded retry for temporary API outages; never
                    // retry invalid credentials or an unsupported voice.
                    await Task.Delay(TtsRetryPolicy.Delay(ex.StatusCode), token);
                }
            }
        }
        finally { gate.Release(); }
    }

    public static bool CacheIsValid(string file, bool eleven)
    {
        try
        {
            if (!File.Exists(file) || new FileInfo(file).Length <= 100) return false;
            using var stream = File.Open(file, FileMode.Open, FileAccess.Read, FileShare.ReadWrite);
            Span<byte> header = stackalloc byte[12];
            if (stream.Read(header) != header.Length) return false;
            if (eleven)
                return (header[0] == 'I' && header[1] == 'D' && header[2] == '3') ||
                    (header[0] == 0xff && (header[1] & 0xe0) == 0xe0);
            return header[..4].SequenceEqual("RIFF"u8) &&
                header[8..12].SequenceEqual("WAVE"u8);
        }
        catch (IOException) { return false; }
        catch (UnauthorizedAccessException) { return false; }
    }

    private static async Task<(string Path, bool FromCache)> GenerateUncachedAsync(
        string provider, string key, string model, string voice, string instruction,
        string spokenText, string output, bool eleven, CancellationToken token)
    {
        if (string.IsNullOrWhiteSpace(key)) throw new InvalidOperationException("Informe a chave de API para gerar um áudio novo.");

        using var http = NewClient();
        byte[] bytes;
        if (eleven)
        {
            using var request = new HttpRequestMessage(HttpMethod.Post,
                $"https://api.elevenlabs.io/v1/text-to-speech/{Uri.EscapeDataString(voice)}?output_format=mp3_44100_128");
            request.Headers.Add("xi-api-key", key);
            // The ElevenLabs text field is the exact script. Keep direction as
            // user-editable guidance, not spoken words.
            request.Content = JsonContent.Create(new { text = spokenText, model_id = model });
            using var response = await http.SendAsync(request, token);
            await EnsureResponseAsync(response, token);
            bytes = await response.Content.ReadAsByteArrayAsync(token);
        }
        else
        {
            using var request = new HttpRequestMessage(HttpMethod.Post,
                "https://generativelanguage.googleapis.com/v1beta/interactions");
            request.Headers.Add("x-goog-api-key", key);
            request.Content = JsonContent.Create(new
            {
                model,
                input = new[] { new { type = "user_input", content = new[] {
                    new { type = "text", text = spokenText,
                        annotations = new[] { new { type = "speech_metadata", style = instruction } } }
                } } },
                response_format = new { type = "audio", mime_type = "audio/wav" },
                generation_config = new { speech_config = new[] { new { voice } } }
            });
            using var response = await http.SendAsync(request, token);
            await EnsureResponseAsync(response, token);
            using var json = JsonDocument.Parse(await response.Content.ReadAsStringAsync(token));
            string? audio = null;
            foreach (var step in json.RootElement.GetProperty("steps").EnumerateArray())
            {
                if (!step.TryGetProperty("content", out var parts) || parts.ValueKind != JsonValueKind.Array) continue;
                foreach (var part in parts.EnumerateArray())
                    if (part.TryGetProperty("type", out var kind) && kind.GetString() == "audio" &&
                        part.TryGetProperty("data", out var data)) audio = data.GetString();
            }
            if (string.IsNullOrWhiteSpace(audio)) throw new InvalidDataException("O Google não retornou dados de áudio.");
            bytes = Convert.FromBase64String(audio);
        }
        if (bytes.Length < 100) throw new InvalidDataException("Áudio vazio ou incompleto retornado pela API.");
        if (!eleven && (bytes.Length < 12 || Encoding.ASCII.GetString(bytes, 0, 4) != "RIFF"))
            throw new InvalidDataException("O Google não retornou WAV válido.");
        Directory.CreateDirectory(CacheDirectory);
        var temp = output + ".partial";
        try
        {
            await File.WriteAllBytesAsync(temp, bytes, token);
            File.Move(temp, output, true);
        }
        finally { if (File.Exists(temp)) File.Delete(temp); }
        return (output, false);
    }

    private static HttpClient NewClient() => new() { Timeout = TimeSpan.FromMinutes(3) };

    private static async Task EnsureResponseAsync(HttpResponseMessage response, CancellationToken token)
    {
        if (response.IsSuccessStatusCode) return;
        var body = await response.Content.ReadAsStringAsync(token);
        if (body.Length > 350) body = body[..350];
        throw new HttpRequestException($"API HTTP {(int)response.StatusCode}: {body}",
            inner: null, statusCode: response.StatusCode);
    }
}
