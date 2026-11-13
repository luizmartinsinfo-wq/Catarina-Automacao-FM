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
    TtsProgramBackgroundSettings? Background = null,
    TtsProgramAirtime? Airtime = null);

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
    public List<TtsDialogueTemplate> Dialogues { get; set; } = [];
    public List<TtsProductionRecipe> Recipes { get; set; } = [];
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
        if (Dialogues is null || Dialogues.GroupBy(d => d.Id, StringComparer.OrdinalIgnoreCase).Any(g => g.Count() > 1))
            errors.Add("Lista de diálogos ausente ou IDs duplicados");

        foreach (var program in Programs)
        {
            if (program.Airtime is { Valid: false })
                errors.Add($"Programa {program.Name}: janela de horário inválida");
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
        foreach (var dialogue in Dialogues ?? [])
        {
            if (string.IsNullOrWhiteSpace(dialogue.Id) || string.IsNullOrWhiteSpace(dialogue.Title) ||
                string.IsNullOrWhiteSpace(dialogue.PresenterName) ||
                string.IsNullOrWhiteSpace(dialogue.OpeningPrompt) ||
                string.IsNullOrWhiteSpace(dialogue.ClosingPrompt) ||
                string.IsNullOrWhiteSpace(dialogue.ExampleExchange))
                errors.Add("Diálogo sem identificação, apresentador ou referência de roteiro");
            var preset = Presets.FirstOrDefault(p =>
                string.Equals(p.Id, dialogue.GuestPresetId, StringComparison.OrdinalIgnoreCase));
            if (!Programs.Any(p=>string.Equals(p.Id,dialogue.ProgramId,StringComparison.OrdinalIgnoreCase)) ||
                preset is null || !string.Equals(preset.ProgramId,dialogue.ProgramId,
                    StringComparison.OrdinalIgnoreCase))
                errors.Add($"Diálogo {dialogue.Id}: programa ou voz TTS convidados incompatíveis");
        }
        if (Presets.GroupBy(p => CommandCode.ForPreset(p.Id), StringComparer.OrdinalIgnoreCase)
            .Any(g => g.Count() > 1))
            errors.Add("Dois prompts diferentes geram o mesmo código @TTS_");
        errors.AddRange(TtsRecipeRules.Validate(this));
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
        c.Programs.Add(new("acorda_catarina", "Acorda Catarina", "carlos-souza",
            "Programa das 5h às 8h da Catarina FM, comandado pela voz de Carlos Souza. " +
            "As locuções e a hora certa devem usar a identidade e a escala do programa.",
            "Roteiro do programa matinal; hora certa obtida do relógio real, não do bloco TXT.",
            Airtime:new TtsProgramAirtime(true,5,0,8,0)));
        c.Presets.Add(new("ac_hora_certa", "acorda_catarina", "Hora certa do Acorda Catarina",
            SpeechKind.Clock,"carlos-souza",
            "Anuncie o horário REAL no instante de tocar, sem usar a hora programada no TXT.",
            "Voz animada e rápida do Carlos Souza. Duração curta.",
            "Agora na Catarina FM, são seis horas e quinze minutos.",
            ScriptSource.GenerateFromVerifiedContext,AutomationMode.Both,true));
        c.Recipes.AddRange(TtsRecipeExamples.AcordaCatarina());
        c.Programs.Add(new("bomdia87", "Bom Dia 87", "carlos-souza",
            "Programa matinal da Catarina FM com apresentação ao vivo de Luiz Antônio Martins, " +
            "textos curtos e diálogo manual com repórteres/locutores convidados."));
        c.Presets.AddRange([
            new("bd87_previsao_carlos", "bomdia87", "Previsão do tempo — Carlos",
                SpeechKind.Weather, "carlos-souza",
                "Responda ao Luiz sobre a previsão do tempo apenas com dados meteorológicos confirmados. " +
                "Termine devolvendo a palavra para Luiz.",
                "Tom de repórter, natural e direto.",
                "Bom dia, Luiz! A previsão confirmada de hoje é [DADOS]. Com você, Luiz!",
                ScriptSource.GenerateFromVerifiedContext, AutomationMode.Both, true),
            new("bd87_horoscopo_julia", "bomdia87", "Horóscopo — Júlia",
                SpeechKind.Horoscope, "julia-matos",
                "Apresente o roteiro editorial de horóscopo fornecido, em tom leve, e devolva a palavra ao Luiz.",
                "Tom leve, sorridente, natural e ágil.",
                "Bom dia, Luiz! Vamos acompanhar o horóscopo de hoje! ... Com você, Luiz!",
                ScriptSource.GenerateFromVerifiedContext, AutomationMode.Both, false),
            new("bd87_reportagem_convidado", "bomdia87", "Repórter convidado",
                SpeechKind.News, "carlos-souza",
                "Relate somente fatos confirmados e devidamente atribuídos; não invente estar no local. " +
                "Fale como boletim preparado e devolva a palavra ao Luiz.",
                "Bom dia, Luiz! Segundo as informações verificadas, [FATOS]. Volto com você!",
                "Relate de maneira objetiva, sem exageros ou detalhes inventados.",
                ScriptSource.GenerateFromVerifiedContext, AutomationMode.Both, true)
        ]);
        c.Dialogues.AddRange([
            new("bd87_previsao", "bomdia87", "Previsão do tempo",
                "Luiz Antônio", "bd87_previsao_carlos",
                "Chame o Carlos Souza pelo nome e pergunte sobre o tempo.",
                "Agradeça ao Carlos e siga com o Bom Dia 87.",
                "Luiz: Vamos chamar o Carlos Souza pra saber como fica o tempo. Carlos, bom dia!\n" +
                "Carlos: Bom dia, Luiz! [DADOS REAIS DA PREVISÃO]. Com você, Luiz!\n" +
                "Luiz: Obrigado, Carlos! Seguimos aqui na Catarina FM."),
            new("bd87_horoscopo", "bomdia87", "Horóscopo com Júlia Matos",
                "Luiz Antônio", "bd87_horoscopo_julia",
                "Convide a Júlia para apresentar o horóscopo.",
                "Agradeça e siga com a programação.",
                "Luiz: Hora do horóscopo! Bom dia, Júlia!\n" +
                "Júlia: Bom dia, Luiz! [ROTEIRO PREPARADO]. Com você, Luiz!\n" +
                "Luiz: Obrigado, Júlia!", RequiresVerifiedContext:false),
            new("bd87_reportagem", "bomdia87", "Boletim com repórter convidado",
                "Luiz Antônio", "bd87_reportagem_convidado",
                "Apresente a notícia verificada e chame o repórter pelo nome.",
                "Agradeça pelo boletim e continue.",
                "Luiz: Agora vamos às informações confirmadas com o nosso repórter. Bom dia!\n" +
                "Repórter: Bom dia, Luiz! [INFORMAÇÕES CONFIRMADAS]. Volto com você!\n" +
                "Luiz: Obrigado pelas informações.")
        ]);
        c.Presets.AddRange([
            new("bd87_horos_a","bomdia87","Horóscopo A · Áries a Câncer",
                SpeechKind.Horoscope,"julia-matos",
                "Fale somente de Áries, Touro, Gêmeos e Câncer. Conteúdo leve de entretenimento, evitando repetir outras partes.",
                "Voz natural e alegre da Júlia Matos, com ritmo de rádio.",
                "Bom dia, Luiz! Começamos com Áries, Touro, Gêmeos e Câncer. Com você, Luiz!"),
            new("bd87_horos_b","bomdia87","Horóscopo B · Leão a Escorpião",
                SpeechKind.Horoscope,"julia-matos",
                "Fale somente de Leão, Virgem, Libra e Escorpião. Conteúdo leve de entretenimento, evitando repetir outras partes.",
                "Voz natural e alegre da Júlia Matos, com ritmo de rádio.",
                "Vamos seguir com Leão, Virgem, Libra e Escorpião! Com você, Luiz!"),
            new("bd87_horos_c","bomdia87","Horóscopo C · Sagitário a Peixes",
                SpeechKind.Horoscope,"julia-matos",
                "Fale somente de Sagitário, Capricórnio, Aquário e Peixes. Conteúdo leve de entretenimento, evitando repetir outras partes.",
                "Voz natural e alegre da Júlia Matos, com ritmo de rádio.",
                "Agora é a vez de Sagitário, Capricórnio, Aquário e Peixes! Com você, Luiz!"),
            new("bd87_hora_certa","bomdia87","Hora certa",
                SpeechKind.Clock,"carlos-souza",
                "Diga o horário real fornecido pelo mecanismo AR no instante de geração; nunca o estime pelo TXT.",
                "Voz clara e curta.",
                "A hora certa na Catarina FM: [HORA ATUAL].",
                RequiresVerifiedContext:true),
            new("bd87_proxima_musica","bomdia87","Chamada da próxima música",
                SpeechKind.BeforeMusic,"carlos-souza",
                "Anuncie apenas a próxima música confirmada pela execução real da grade e um teaser de refrão se houver áudio disponível.",
                "Entusiasmado, curto e natural.",
                "Daqui a pouquinho você vai ouvir [MÚSICA] com [ARTISTA]! Confira um pedacinho!",
                RequiresVerifiedContext:true)
        ]);
        // Demonstration recipes start DISABLED. Do not start AR, schedule
        // jobs or insert codes without explicit operator enablement.
        c.Recipes.AddRange(TtsRecipeExamples.BomDia87());
        return c;
    }

    public static string ExportJson(TtsProductionCatalogue c) =>
        JsonSerializer.Serialize(c, new JsonSerializerOptions { WriteIndented = true });

    public static TtsProductionCatalogue ImportJson(string json) =>
        JsonSerializer.Deserialize<TtsProductionCatalogue>(json) ??
        throw new InvalidDataException("Catálogo TTS vazio");
}
