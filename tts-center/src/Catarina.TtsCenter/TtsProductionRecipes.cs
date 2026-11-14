using System.Text.RegularExpressions;

namespace Catarina.TtsCenter;

/// <summary>
/// A reusable content recipe for the radio. It is configuration, NOT a
/// playlist entry and NEVER starts AR playback on its own.
/// </summary>
public enum TtsRecipeTrigger
{
    EveryDay,          // Generate before the configured programme time
    PlaylistCode,      // Generate when this exact code is detected in future TXT
    Manual             // Operator requests a one-off edition now
}

public enum TtsRecipeOutput
{
    VoiceOnly,         // OpenAI/source -> Google TTS
    ScriptOnly,        // Text for human presenter/teleprompter
    ScriptAndVoice     // Both, separately labelled
}

public enum TtsRecipeContent
{
    OpenAiCurrentResearch,
    OperatorText,      // Paste text; DO NOT send it to OpenAI automatically
    FixedScript,
    CurrentClock,      // Calculate time at trigger; NEVER prepare hours ahead
    NextConfirmedSong, // Depends on the real AR playlist, never guessed
    CurrentWeather,    // 'agora' conditions: timestamp freshness check
    PlayingSong        // Song actually confirmed on AR, not forecast
}

public sealed record TtsProductionRecipe(
    string Id,
    string ProgramId,
    string PresetId,
    string Code,
    string Title,
    TtsRecipeTrigger Trigger,
    TtsRecipeContent Content,
    TtsRecipeOutput Output,
    bool Enabled = false,
    int Hour = 0,
    int Minute = 0,
    int PreGenerationMinutes = 5,
    string? ResearchInstructions = null,
    string? FixedText = null)
{
    public bool NeedsCurrentArState => Content is
        TtsRecipeContent.NextConfirmedSong or TtsRecipeContent.PlayingSong;
    public bool NeedsExactClock => Content == TtsRecipeContent.CurrentClock;
    public bool IsLiveDynamic => NeedsExactClock || NeedsCurrentArState ||
        Content == TtsRecipeContent.CurrentWeather;
}

public sealed record TtsPlannedRecipeEdition(
    string RecipeId,
    string Code,
    string ProgramId,
    string EditionId,
    DateTimeOffset PlannedFor,
    DateTimeOffset PrepareNotBefore,
    bool ReadyForPreparation);

/// <summary>
/// Persistent recipe catalogue (models only). It does not schedule tasks,
/// call OpenAI, call Google, touch TXT, or dispatch audio into the AR.
/// </summary>
public static class TtsRecipeRules
{
    private static readonly Regex CodePattern = new(
        @"^@TTS_[A-Z0-9_]{2,39}$",
        RegexOptions.Compiled | RegexOptions.CultureInvariant);

    public static IReadOnlyList<string> Validate(
        TtsProductionCatalogue catalogue)
    {
        var errors=new List<string>();
        if(catalogue.Recipes is null)
        {
            errors.Add("Lista de rotinas TTS ausente.");
            return errors;
        }
        var codes=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var ids=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        // One native code must map to exactly one recipe; no invisible shadow.
        var reserved=catalogue.Presets.Select(p=>CommandCode.ForPreset(p.Id))
            .ToHashSet(StringComparer.OrdinalIgnoreCase);

        foreach(var recipe in catalogue.Recipes)
        {
            if(string.IsNullOrWhiteSpace(recipe.Id) ||
               recipe.Id.Length>64 || !ids.Add(recipe.Id))
                errors.Add("Rotina com identificador vazio, inválido ou duplicado.");
            if(string.IsNullOrWhiteSpace(recipe.Code) ||
               !CodePattern.IsMatch(recipe.Code) ||
               !codes.Add(recipe.Code))
                errors.Add("Código TTS inválido ou duplicado: "+recipe.Code);
            if(reserved.Contains(recipe.Code))
                errors.Add("Código "+recipe.Code+
                    " já está reservado por um prompt; escolha um código exclusivo.");
            var preset=catalogue.Presets.FirstOrDefault(p=>
                string.Equals(p.Id,recipe.PresetId,StringComparison.OrdinalIgnoreCase));
            if(preset is null ||
               !string.Equals(preset.ProgramId,recipe.ProgramId,
                   StringComparison.OrdinalIgnoreCase))
                errors.Add("Rotina "+recipe.Id+" sem prompt/programa válido.");
            if(string.IsNullOrWhiteSpace(recipe.Title) ||
               recipe.Title.Length>140)
                errors.Add("Título da rotina inválido: "+recipe.Id);
            if(!Enum.IsDefined(recipe.Trigger) ||
               !Enum.IsDefined(recipe.Content) ||
               !Enum.IsDefined(recipe.Output))
                errors.Add("Tipo desconhecido da rotina: "+recipe.Id);
            if(recipe.Hour is <0 or >23 || recipe.Minute is <0 or >59 ||
               recipe.PreGenerationMinutes is <0 or >2880)
                errors.Add("Horário/horizonte inválido: "+recipe.Id);
            if(recipe.Trigger==TtsRecipeTrigger.EveryDay && recipe.IsLiveDynamic)
                errors.Add("Hora certa, condições atuais e chamadas musicais precisam de"+
                    " verificação no disparo real, não áudio diário fixo.");
            if(recipe.Content==TtsRecipeContent.FixedScript &&
               string.IsNullOrWhiteSpace(recipe.FixedText))
                errors.Add("Texto fixo ausente: "+recipe.Id);
            if(recipe.Content==TtsRecipeContent.OperatorText &&
               recipe.Trigger==TtsRecipeTrigger.EveryDay)
                errors.Add("Texto colado manualmente não pode disparar em rotina diária.");
            if((recipe.Content is TtsRecipeContent.CurrentClock or
                TtsRecipeContent.CurrentWeather or TtsRecipeContent.PlayingSong) &&
                recipe.Trigger==TtsRecipeTrigger.Manual &&
                recipe.PreGenerationMinutes>5)
                errors.Add("Conteúdo atual não pode ser preparado com mais de 5 minutos de antecipação.");
            if(recipe.Output==TtsRecipeOutput.ScriptOnly &&
               recipe.Content==TtsRecipeContent.CurrentClock &&
               recipe.Trigger==TtsRecipeTrigger.PlaylistCode)
                errors.Add("Hora certa em código de áudio deve produzir voz na hora do disparo.");
            if(recipe.ResearchInstructions?.Length>12000 ||
               recipe.FixedText?.Length>20000)
                errors.Add("Instruções/texto muito longos: "+recipe.Id);
        }
        return errors;
    }

    /// <summary>
    /// Uses explicit local clock supplied by the radio (never system UTC).
    /// A new date gets a new edition key, so yesterday's horoscope never
    /// qualifies as READY today.
    /// </summary>
    public static TtsPlannedRecipeEdition? PlanDailyEdition(
        TtsProductionRecipe recipe,
        DateTimeOffset stationLocalNow)
    {
        if(!recipe.Enabled || recipe.Trigger!=TtsRecipeTrigger.EveryDay)
            return null;
        if(recipe.IsLiveDynamic)
            throw new InvalidOperationException(
                "Não pré-gerar hora certa ou chamada de música dependente do AR.");
        var day=DateOnly.FromDateTime(stationLocalNow.DateTime);
        var slot=new DateTimeOffset(day.Year,day.Month,day.Day,
            recipe.Hour,recipe.Minute,0,stationLocalNow.Offset);
        // Only today's schedule. Yesterday's audio must never be recycled.
        var notBefore=slot.AddMinutes(-recipe.PreGenerationMinutes);
        return new(recipe.Id,recipe.Code,recipe.ProgramId,
            day.ToString("yyyy-MM-dd")+"|"+recipe.Code+"|"+
            recipe.Hour.ToString("00")+":"+recipe.Minute.ToString("00"),
            slot,notBefore,stationLocalNow>=notBefore &&
                stationLocalNow<=slot);
    }

    public static TtsProductionRecipe GetByCode(
        TtsProductionCatalogue catalogue,string code)
    {
        if(string.IsNullOrWhiteSpace(code))
            throw new ArgumentException("Informe o código TTS.");
        return catalogue.Recipes.SingleOrDefault(r=>r.Code.Equals(
            code,StringComparison.OrdinalIgnoreCase)) ??
            throw new KeyNotFoundException(
                "Código TTS não cadastrado: "+code);
    }
}

/// <summary>
/// Starter examples only; all disabled by default. They DO NOT touch the
/// running schedule until the operator explicitly enables them.
/// </summary>
public static class TtsRecipeExamples
{
    public static IReadOnlyList<TtsProductionRecipe> AcordaCatarina()
    {
        // 05:00–08:00 is assigned to Carlos at the programme level.
        // No voice is rendered ahead of the actual minute, and the TXT
        // editor/AR is not modified by registering this example.
        return [
            new("acorda_hora","acorda_catarina","ac_hora_certa",
                "@TTS_AC_HORA","Hora certa · Carlos Souza · Acorda Catarina",
                TtsRecipeTrigger.PlaylistCode,TtsRecipeContent.CurrentClock,
                TtsRecipeOutput.VoiceOnly,false,0,0,0,
                "Usar a hora real no instante da chamada. Nunca usar a hora do bloco.")
        ];
    }

    public static IReadOnlyList<TtsProductionRecipe> BomDia87()
    {
        static TtsProductionRecipe Horoscope(
            string part,string signs,int hour,int minute) =>
            new("horos_"+part.ToLowerInvariant(),"bomdia87",
                "bd87_horos_"+part.ToLowerInvariant(),
                "@TTS_HOROS_"+part,"Horóscopo "+part+" · "+signs,
                TtsRecipeTrigger.EveryDay,TtsRecipeContent.OpenAiCurrentResearch,
                TtsRecipeOutput.VoiceOnly,false,hour,minute,55,
                "Horóscopo de entretenimento para os signos "+signs+
                ". SOMENTE esses signos, com fala separada e sem repetir "+
                "os outros blocos; abertura e encerramento naturais pela Júlia.");
        return [
            Horoscope("A","Áries, Touro, Gêmeos, Câncer",8,10),
            Horoscope("B","Leão, Virgem, Libra, Escorpião",8,30),
            Horoscope("C","Sagitário, Capricórnio, Aquário, Peixes",8,50),
            new("previsao_geral","bomdia87","bd87_previsao_carlos",
                "@TTS_PREVISAO","Previsão São João do Sul e região",
                TtsRecipeTrigger.EveryDay,
                TtsRecipeContent.OpenAiCurrentResearch,
                TtsRecipeOutput.ScriptAndVoice,false,7,50,50,
                "Consultar fontes meteorológicas atualizadas do Extremo Sul SC."),
            new("noticias_sul","bomdia87","bd87_reportagem_convidado",
                "@TTS_NOTICIAS_SUL","Notícias do Sul Catarinense",
                TtsRecipeTrigger.Manual,TtsRecipeContent.OpenAiCurrentResearch,
                TtsRecipeOutput.VoiceOnly,false,0,0,0,
                "Apurar notícias recentes e relevantes do Sul de SC, sem repetir fatos."),
            new("hora_certa","bomdia87","bd87_hora_certa",
                "@TTS_HORA_CERTA","Hora certa",
                TtsRecipeTrigger.PlaylistCode,TtsRecipeContent.CurrentClock,
                TtsRecipeOutput.VoiceOnly,false,0,0,0),
            new("proxima_musica","bomdia87","bd87_proxima_musica",
                "@TTS_REFRAO","Chamada da próxima música / refrão",
                TtsRecipeTrigger.PlaylistCode,TtsRecipeContent.NextConfirmedSong,
                TtsRecipeOutput.VoiceOnly,false,0,0,0)
        ];
    }
}
