using System;
using System.IO;
using System.Linq;

namespace Catarina.TtsCenter;

/// <summary>
/// One catalogue is the source of truth. For an explicit, enabled FIXED
/// playlist recipe, export the same exact code to the native legacy TTS
/// feeder. Dynamic content is NEVER published as a static command.
/// </summary>
public static class TtsNativeRecipePublisher
{
    public static NativeTtsCommandDraft ForEnabledFixedRecipe(
        TtsProductionCatalogue catalogue,string recipeId)
    {
        ArgumentNullException.ThrowIfNull(catalogue);
        if(catalogue.Validate().Count!=0)
            throw new InvalidDataException(
                "Corrija o catálogo antes de sincronizar comandos com a grade.");
        var recipe=catalogue.Recipes.SingleOrDefault(r=>
            r.Id.Equals(recipeId,StringComparison.OrdinalIgnoreCase)) ??
            throw new InvalidDataException("Comando não cadastrado.");
        if(!recipe.Enabled || recipe.Trigger!=TtsRecipeTrigger.PlaylistCode ||
           recipe.Content!=TtsRecipeContent.FixedScript ||
           recipe.Output==TtsRecipeOutput.ScriptOnly)
            throw new InvalidOperationException(
                "Somente texto fixo, habilitado e configurado para a grade pode ser publicado.");
        var speech=recipe.FixedText?.Trim()??"";
        if(speech.Length==0 || speech.Length>20000 ||
           speech.Contains("{{",StringComparison.Ordinal) ||
           speech.Contains("}}",StringComparison.Ordinal))
            throw new InvalidDataException(
                "Texto fixo ainda tem campos dinâmicos ou não está preenchido.");
        var preset=catalogue.Presets.Single(p=>
            p.Id.Equals(recipe.PresetId,StringComparison.OrdinalIgnoreCase));
        var voice=catalogue.Voices.Single(v=>
            v.Id.Equals(preset.VoiceId,StringComparison.OrdinalIgnoreCase));
        if(!voice.Enabled ||
           !string.Equals(voice.Provider,"Google",StringComparison.OrdinalIgnoreCase) ||
           string.IsNullOrWhiteSpace(voice.Model) ||
           string.IsNullOrWhiteSpace(voice.ProviderVoiceId))
            throw new InvalidOperationException(
                "Neste teste, escolha uma voz Google ativa com modelo configurado.");
        var instructions=string.Join("\n",
            new[]{voice.VoicePersona,preset.TtsDeliveryInstructions}
                .Where(x=>!string.IsNullOrWhiteSpace(x)));
        return new NativeTtsCommandDraft(
            recipe.Code,recipe.Title,voice.Provider,voice.Model,
            voice.ProviderVoiceId,instructions,speech);
    }
}
