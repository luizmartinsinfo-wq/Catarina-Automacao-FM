using System;
using System.Linq;

namespace Catarina.TtsCenter;

/// <summary>
/// Exact, validated contract for a drop of a TTS command on the native grade.
/// A UI drag payload is untrusted: only the current catalogue authorizes it.
/// This layer NEVER mutates the playlist, creates TXT entries or plays audio.
/// </summary>
public sealed record TtsGradeCommandOffer(
    string Code,string RecipeId,string ProgramId,string PresetId,
    TtsRecipeOutput Output,bool NeedsLiveFacts);

public static class TtsGradeCommandGate
{
    public static bool TryAuthorize(
        TtsProductionCatalogue catalogue,string? offeredCode,
        out TtsGradeCommandOffer? offer,out string reason)
    {
        offer=null;
        if(catalogue is null){reason="Catálogo de comandos indisponível.";return false;}
        if(string.IsNullOrWhiteSpace(offeredCode) ||
           offeredCode.Length>45 ||
           !offeredCode.StartsWith("@TTS_",StringComparison.OrdinalIgnoreCase))
        {
            reason="Este arraste não contém um código TTS válido.";
            return false;
        }

        // Reject duplicate codes in the active catalogue rather than take
        // an arbitrary First() from a malformed or partially migrated file.
        var matches=catalogue.Recipes.Where(r=>
            string.Equals(r.Code,offeredCode,StringComparison.OrdinalIgnoreCase))
            .Take(2).ToArray();
        if(matches.Length!=1)
        {
            reason=matches.Length==0?"Comando não cadastrado.":"Código TTS duplicado no cadastro.";
            return false;
        }
        var recipe=matches[0];
        if(!recipe.Enabled)
        {
            reason="Comando desativado. Habilite-o na Central antes de usar na grade.";
            return false;
        }
        if(recipe.Trigger!=TtsRecipeTrigger.PlaylistCode)
        {
            reason="Este comando não está configurado para inserção por código na grade.";
            return false;
        }
        var preset=catalogue.Presets.SingleOrDefault(p=>
            string.Equals(p.Id,recipe.PresetId,StringComparison.OrdinalIgnoreCase));
        if(preset is null ||
           !string.Equals(preset.ProgramId,recipe.ProgramId,
               StringComparison.OrdinalIgnoreCase) ||
           !catalogue.Programs.Any(p=>string.Equals(p.Id,recipe.ProgramId,
               StringComparison.OrdinalIgnoreCase)) ||
           !catalogue.Voices.Any(v=>string.Equals(v.Id,preset.VoiceId,
               StringComparison.OrdinalIgnoreCase)))
        {
            reason="Programa, prompt ou locutor do comando não está cadastrado corretamente.";
            return false;
        }
        if(TtsRecipeRules.Validate(catalogue).Count!=0)
        {
            reason="O catálogo contém conflitos. Corrija-os antes de inserir comandos.";
            return false;
        }

        offer=new(recipe.Code,recipe.Id,recipe.ProgramId,recipe.PresetId,
            recipe.Output,recipe.IsLiveDynamic);
        reason="Comando válido para solicitar inserção à grade nativa.";
        return true;
    }
}
