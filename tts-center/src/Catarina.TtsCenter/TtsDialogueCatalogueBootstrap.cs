namespace Catarina.TtsCenter;

/// <summary>
/// The first test build must display presenter/guest examples even when the
/// broadcaster already saved its own catalogue before dialogues existed.
/// This is an IN-MEMORY overlay, never a hidden migration or overwrite.
/// </summary>
public static class TtsDialogueCatalogueBootstrap
{
    public static TtsProductionCatalogue WithOptionalDemoDialogues(
        TtsProductionCatalogue current)
    {
        ArgumentNullException.ThrowIfNull(current);
        // Do not operate on invalid data or silently reset the owner's presets.
        var existingErrors=current.Validate();
        if(existingErrors.Count != 0)
            throw new TtsProductionBlockedException(
                "Revise o cadastro TTS salvo antes do diálogo: "+
                string.Join("; ",existingErrors));
        var candidate=TtsProductionCatalogue.ImportJson(
            TtsProductionCatalogue.ExportJson(current));
        var demo=TtsProductionCatalogue.CreateTopTenStarter();

        // Only supply the identities and presets necessary for Bom Dia 87.
        // Existing exact IDs retain the operator's voice, text and settings.
        foreach(var id in new[]{"carlos-souza","julia-matos"})
        {
            var template=demo.Voices.Single(v=>v.Id==id);
            if(!candidate.Voices.Any(v=>v.Id.Equals(id,
                StringComparison.OrdinalIgnoreCase)))
                candidate.Voices.Add(template);
        }
        // Existing catalogues saved before the operations center may not
        // contain the programme window, presets or disabled code recipes.
        // Overlay ONLY missing identities; never overwrite an operator edit.
        foreach(var program in demo.Programs.Where(p=>
            p.Id is "bomdia87" or "acorda_catarina"))
        {
            if(!candidate.Programs.Any(p=>p.Id.Equals(program.Id,
                StringComparison.OrdinalIgnoreCase)))
                candidate.Programs.Add(program);
        }

        foreach(var template in demo.Presets.Where(p=>
            p.ProgramId is "bomdia87" or "acorda_catarina"))
        {
            var existing=candidate.Presets.FirstOrDefault(p=>p.Id.Equals(
                template.Id,StringComparison.OrdinalIgnoreCase));
            if(existing is not null)
            {
                if(!existing.ProgramId.Equals(template.ProgramId,
                    StringComparison.OrdinalIgnoreCase))
                    throw new TtsProductionBlockedException(
                        "O ID "+template.Id+" já pertence a outro programa; não alterar o cadastro.");
                continue;
            }
            candidate.Presets.Add(template);
        }
        foreach(var template in demo.Dialogues.Where(d=>d.ProgramId=="bomdia87"))
        {
            var existing=candidate.Dialogues.FirstOrDefault(d=>d.Id.Equals(
                template.Id,StringComparison.OrdinalIgnoreCase));
            if(existing is not null)
            {
                if(!existing.GuestPresetId.Equals(template.GuestPresetId,
                    StringComparison.OrdinalIgnoreCase) ||
                   !existing.ProgramId.Equals(template.ProgramId,
                    StringComparison.OrdinalIgnoreCase))
                    throw new TtsProductionBlockedException(
                        "O ID "+template.Id+" já pertence a outro diálogo; não alterar o cadastro.");
                continue;
            }
            candidate.Dialogues.Add(template);
        }
        foreach(var template in demo.Recipes)
        {
            var existing=candidate.Recipes.FirstOrDefault(r=>r.Id.Equals(
                template.Id,StringComparison.OrdinalIgnoreCase));
            if(existing is not null) continue; // never reset existing state
            if(candidate.Recipes.Any(r=>r.Code.Equals(template.Code,
                StringComparison.OrdinalIgnoreCase))) continue; // owner uses code
            candidate.Recipes.Add(template);
        }
        var errors=candidate.Validate();
        if(errors.Count!=0)
            throw new TtsProductionBlockedException(
                "Não foi possível abrir os exemplos sem conflito de configuração: "+
                string.Join("; ",errors));
        return candidate;
    }
}
