using System.Text.Json;

namespace Catarina.TtsCenter;

/// <summary>
/// Independent admin models. A script-generation prompt is different from
/// a voice synthesis (TTS) instruction and from a sample speech.
/// </summary>
public enum SpeechKind
{
    Opening, BeforeMusic, AfterMusic, MusicRecap, BreakOut, BreakIn, Closing,
    Horoscope, Weather, News, Clock, Greetings, Trivia, Drop, Other
}

public enum AutomationMode { Manual, Scheduled, Both }

public enum ScriptSource
{
    FixedText, TemplateWithVariables, GenerateFromVerifiedContext
}

public sealed record TtsVoiceProfile(
    string Id,
    string StageName,
    string Provider,
    string ProviderVoiceId,
    string Model,
    string VoicePersona,
    string Locale = "pt-BR",
    bool Enabled = true);

public sealed record TtsProgramProfile(
    string Id,
    string Name,
    string DefaultVoiceId,
    string ProgramIdentityPrompt,
    string? Description = null,
    TtsProgramBackgroundSettings? Background = null);

public sealed record TtsSpeechPreset(
    string Id,
    string ProgramId,
    string Name,
    SpeechKind Kind,
    string VoiceId,
    string ScriptPrompt,
    string TtsDeliveryInstructions,
    string ExampleSpeech,
    ScriptSource ScriptSource = ScriptSource.GenerateFromVerifiedContext,
    AutomationMode AutomationMode = AutomationMode.Both,
    bool RequiresVerifiedContext = true,
    string? FixedSpeech = null,
    string? VariableTemplate = null);

/// <summary>
/// Program-specific logical address. An old @TTS_ code may still be used,
/// but the catalogue is not allowed to write to the playlist itself.
/// </summary>
public static class CommandCode
{
    public static string ForPreset(string id)
    {
        if (string.IsNullOrWhiteSpace(id)) throw new ArgumentException("Preset sem identificação", nameof(id));
        var result = new string(id.ToUpperInvariant()
            .Select(c => char.IsLetterOrDigit(c) && c < 128 ? c : '_').ToArray());
        var compact = string.Join("_", result.Split('_', StringSplitOptions.RemoveEmptyEntries));
        if (compact.Length == 0) throw new ArgumentException("Código sem letras/números", nameof(id));
        return "@TTS_" + compact[..Math.Min(35, compact.Length)];
    }
}

public sealed class TtsProductionCatalogue
{
    public List<TtsVoiceProfile> Voices { get; set; } = [];
    public List<TtsProgramProfile> Programs { get; set; } = [];
    public List<TtsSpeechPreset> Presets { get; set; } = [];
    public TtsGeneralBackgroundSettings GeneralBackground { get; set; } = new();

    public IReadOnlyList<string> Validate()
    {
        var errors = new List<string>();
        foreach (var voice in Voices)
        {
            if (string.IsNullOrWhiteSpace(voice.Id) || string.IsNullOrWhiteSpace(voice.StageName) ||
                string.IsNullOrWhiteSpace(voice.ProviderVoiceId) || string.IsNullOrWhiteSpace(voice.Provider))
                errors.Add("Locutor sem identificação, nome, provedor ou voz");
        }
        if (Voices.GroupBy(v => v.Id, StringComparer.OrdinalIgnoreCase).Any(g => g.Count() > 1))
            errors.Add("Locutores com identificações repetidas");
        if (Programs.GroupBy(p => p.Id, StringComparer.OrdinalIgnoreCase).Any(g => g.Count() > 1))
            errors.Add("Programas com identificações repetidas");
        if (Presets.GroupBy(p => p.Id, StringComparer.OrdinalIgnoreCase).Any(g => g.Count() > 1))
            errors.Add("Prompts com identificações repetidas");

        foreach (var program in Programs)
        {
            if (!Voices.Any(v => v.Enabled && string.Equals(v.Id, program.DefaultVoiceId,
                    StringComparison.OrdinalIgnoreCase)))
                errors.Add($"Programa {program.Id}: locutor principal inexistente/inativo");
            errors.AddRange(TtsBackgroundTrackPlanner.Validate(GeneralBackground,program.Background)
                .Select(message => $"Trilha do programa {program.Name}: {message}"));
        }
        foreach (var preset in Presets)
        {
            if (!Programs.Any(p => string.Equals(p.Id, preset.ProgramId, StringComparison.OrdinalIgnoreCase)))
                errors.Add($"Prompt {preset.Id}: programa inexistente");
            if (!Voices.Any(v => v.Enabled && string.Equals(v.Id, preset.VoiceId, StringComparison.OrdinalIgnoreCase)))
                errors.Add($"Prompt {preset.Id}: locutor inexistente/inativo");
            if (string.IsNullOrWhiteSpace(preset.ScriptPrompt) || string.IsNullOrWhiteSpace(preset.ExampleSpeech))
                errors.Add($"Prompt {preset.Id}: instrução editorial e exemplo são obrigatórios");
            if (preset.ScriptSource == ScriptSource.FixedText &&
                string.IsNullOrWhiteSpace(preset.FixedSpeech))
                errors.Add($"Prompt {preset.Id}: texto fixo obrigatório");
            if (preset.ScriptSource == ScriptSource.TemplateWithVariables &&
                string.IsNullOrWhiteSpace(preset.VariableTemplate))
                errors.Add($"Prompt {preset.Id}: modelo de texto com variáveis obrigatório");
        }
        if (Presets.GroupBy(p => CommandCode.ForPreset(p.Id), StringComparer.OrdinalIgnoreCase)
            .Any(g => g.Count() > 1))
            errors.Add("Dois prompts diferentes geram o mesmo código @TTS_");
        return errors;
    }

    public static TtsProductionCatalogue CreateTopTenStarter()
    {
        var c = new TtsProductionCatalogue();
        // ProviderVoiceId is editable: compare with actual Google voice list
        // before connecting an active billing account.
        c.Voices.AddRange([
            new("julia-matos", "Júlia Matos", "Google", "Kore", "gemini-3.8-flash-tts",
                "Locutora jovem e profissional, dinâmica, natural e clara; português brasileiro."),
            new("carlos-souza", "Carlos Souza", "Google", "Iapetus", "gemini-3.8-flash-tts",
                "Voz masculina de locução profissional, segura e natural."),
            new("ramiro-maciel", "Ramiro Maciel", "Google", "Charon", "gemini-3.8-flash-tts",
                "Locutor tradicionalista, sotaque e expressões gaúchas naturais, sem caricatura.")
        ]);
        c.Programs.Add(new("top10", "Top 10", "julia-matos",
            "Programa musical das dez mais da Catarina FM. Contagem regressiva da posição 10 até a 1; " +
            "falas curtas de rádio, informação musical somente da execução confirmada."));
        static TtsSpeechPreset Preset(string id, string name, SpeechKind kind,
            string instructions, string sample) =>
            new(id, "top10", name, kind, "julia-matos", instructions,
                "Voz animada, calorosa, ágil e profissional; sem leitura de marcadores internos.", sample);
        c.Presets.AddRange([
            Preset("top10_abertura", "Abertura", SpeechKind.Opening,
                "Apresente a edição do Top 10; introduza a contagem regressiva sem inventar músicas.",
                "Está começando o Top 10 da Catarina FM! Hoje tem as dez mais para acompanhar com a gente!"),
            Preset("top10_posicao", "Anúncio da próxima posição", SpeechKind.BeforeMusic,
                "Anuncie somente a posição e a música seguinte confirmadas pela fila real.",
                "Na décima posição de hoje, vamos conferir [ARTISTA] com [MÚSICA]!"),
            Preset("top10_desanuncio", "Desanúncio / resumo", SpeechKind.MusicRecap,
                "Comente brevemente a música concluída e, quando solicitado, recapitule só as que realmente tocaram.",
                "Essa foi [MÚSICA], de [ARTISTA], na [POSIÇÃO]. Até agora já passaram [RESUMO CONFIRMADO]."),
            Preset("top10_intervalo", "Chamada do intervalo", SpeechKind.BreakOut,
                "Encerre o bloco musical sem anunciar uma posição não confirmada.",
                "O Top 10 faz uma pausa rapidinha. Daqui a pouco tem mais música na Catarina FM!"),
            Preset("top10_volta", "Retorno do intervalo", SpeechKind.BreakIn,
                "Retome o Top 10; mencione a próxima posição apenas se conferida com a fila.",
                "Estamos de volta com o Top 10 da Catarina FM! Vamos seguir a nossa contagem!"),
            Preset("top10_encerramento", "Encerramento", SpeechKind.Closing,
                "Feche a edição apenas após confirmação das dez músicas tocadas, citando a primeira colocada.",
                "Chegamos ao topo do Top 10! Obrigada pela companhia, e a música número um de hoje foi [MÚSICA]!")
        ]);
        return c;
    }

    public static string ExportJson(TtsProductionCatalogue c) =>
        JsonSerializer.Serialize(c, new JsonSerializerOptions { WriteIndented = true });

    public static TtsProductionCatalogue ImportJson(string json) =>
        JsonSerializer.Deserialize<TtsProductionCatalogue>(json) ??
        throw new InvalidDataException("Catálogo TTS vazio");
}
