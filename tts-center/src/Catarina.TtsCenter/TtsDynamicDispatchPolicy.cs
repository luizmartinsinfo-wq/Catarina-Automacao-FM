using System;

namespace Catarina.TtsCenter;

/// <summary>
/// Verified facts attached to ONE actual playlist item. Never use a program
/// nominal block clock or a future predicted song as evidence of playback.
/// </summary>
public sealed record TtsDynamicPlayoutFacts(
    Guid PlaylistItemId,
    string ProgramRunId,
    string Code,
    DateTimeOffset PreparedAt,
    DateTimeOffset? ObservedWeatherAt=null,
    Guid ConfirmedPlayingSongId=default,
    Guid ConfirmedNextSongId=default);

public sealed record TtsDynamicPlayoutSnapshot(
    TtsPlaylistOccurrenceForecast Occurrence,
    DateTimeOffset ActualLocalTime,
    Guid CurrentSongOnAr=default,
    Guid NextConfirmedQueueSong=default);

public sealed record TtsDynamicPlayoutDecision(bool Allowed,string Reason);

/// <summary>
/// Pure last-moment validation before a future TTS AR dispatcher plays media.
/// It does not generate a file, instruct the engine or authorize a queue
/// insertion. To be invoked a second time immediately at the real playout.
/// </summary>
public static class TtsDynamicDispatchPolicy
{
    public static TtsDynamicPlayoutDecision Validate(
        TtsProductionRecipe recipe,
        TtsDynamicPlayoutFacts facts,
        TtsDynamicPlayoutSnapshot now)
    {
        ArgumentNullException.ThrowIfNull(recipe);
        ArgumentNullException.ThrowIfNull(facts);
        ArgumentNullException.ThrowIfNull(now);
        var item=now.Occurrence;
        static TtsDynamicPlayoutDecision Deny(string msg)=>new(false,msg);
        if(item.Removed || item.PlaylistItemId==Guid.Empty ||
           item.PlaylistItemId!=facts.PlaylistItemId ||
           !string.Equals(item.ProgramRunId,facts.ProgramRunId,
               StringComparison.Ordinal) ||
           !string.Equals(item.Code,facts.Code,
               StringComparison.OrdinalIgnoreCase) ||
           !string.Equals(recipe.Code,facts.Code,
               StringComparison.OrdinalIgnoreCase))
            return Deny("Comando ou ocorrência diferente da programação real.");

        var age=now.ActualLocalTime-facts.PreparedAt;
        if(age<TimeSpan.Zero)
            return Deny("O horário da geração está à frente do relógio do estúdio.");

        if(recipe.Content==TtsRecipeContent.CurrentClock)
        {
            var speechMinute=facts.PreparedAt.ToOffset(now.ActualLocalTime.Offset);
            if(age>TimeSpan.FromSeconds(45) ||
               speechMinute.Year!=now.ActualLocalTime.Year ||
               speechMinute.Month!=now.ActualLocalTime.Month ||
               speechMinute.Day!=now.ActualLocalTime.Day ||
               speechMinute.Hour!=now.ActualLocalTime.Hour ||
               speechMinute.Minute!=now.ActualLocalTime.Minute)
                return Deny("A hora falada venceu: atualize o minuto real.");
            return new(true,"Hora e minuto ainda correspondem ao relógio local.");
        }

        if(recipe.Content==TtsRecipeContent.CurrentWeather)
        {
            if(age>TimeSpan.FromMinutes(3))
                return Deny("O áudio do tempo agora é antigo.");
            if(!TtsPlaylistPreparationPlanner.CurrentWeatherIsFresh(
                facts.ObservedWeatherAt,now.ActualLocalTime))
                return Deny("Medição de temperatura/sensação ausente ou vencida.");
            return new(true,"Condições meteorológicas ainda estão atualizadas.");
        }

        if(recipe.Content==TtsRecipeContent.PlayingSong)
        {
            if(age>TimeSpan.FromSeconds(90) ||
               !TtsPlaylistPreparationPlanner.PlayingSongIsStillCurrent(
                   facts.ConfirmedPlayingSongId,now.CurrentSongOnAr))
                return Deny("A música realmente tocando mudou.");
            return new(true,"A faixa anunciada ainda é a que está no AR.");
        }

        if(recipe.Content==TtsRecipeContent.NextConfirmedSong)
        {
            if(age>TimeSpan.FromSeconds(90) ||
               facts.ConfirmedNextSongId==Guid.Empty ||
               facts.ConfirmedNextSongId!=now.NextConfirmedQueueSong)
                return Deny("A próxima música deixou de estar confirmada.");
            return new(true,"A próxima música continua confirmada pela fila.");
        }

        // Other scripts may have date-specific context, but their cache and
        // exact occurrence admission are validated by their own pipeline.
        return new(true,"Ocorrência reconhecida; aplicar validação de mídia/roteiro.");
    }
}
