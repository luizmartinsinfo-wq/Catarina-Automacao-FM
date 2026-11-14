namespace Catarina.TtsCenter;

/// <summary>
/// Safe data-only adapter to the legacy TtsCommand record (without requiring
/// the TTS library to depend on the legacy studio assemblies).
/// Fixed speech can be registered for recurring TXT commands immediately.
/// Dynamic program/Top10/news/weather prompts cannot, since their context
/// MUST be prepared for each occurrence.
/// </summary>
public sealed record NativeTtsCommandDraft(
    string Code, string Name, string Provider, string Model,
    string Voice, string Instruction, string Text,
    string BackgroundTrackPath = "");

public static class NativeTtsCommandDraftFactory
{
    public static NativeTtsCommandDraft ForFixedRecurringCommand(
        TtsProductionCatalogue catalogue, string presetId)
    {
        ArgumentNullException.ThrowIfNull(catalogue);
        var errors=catalogue.Validate();
        if (errors.Count>0) throw new TtsProductionBlockedException(
            "O cadastro precisa de correções antes de publicar: "+string.Join("; ", errors));
        var p=catalogue.Presets.SingleOrDefault(p=>
            p.Id.Equals(presetId,StringComparison.OrdinalIgnoreCase))
            ?? throw new TtsProductionBlockedException("Fala TTS não encontrada: "+presetId);
        if (p.ScriptSource != ScriptSource.FixedText)
            throw new TtsProductionBlockedException(
                "Esta fala depende de dados que mudam. Não é seguro registrá-la como texto permanente: "+
                p.Name+". Gere a edição correta primeiro.");
        if (p.RequiresVerifiedContext)
            throw new TtsProductionBlockedException(
                "Fala depende de informações confirmadas; não pode ser fixada na grade recorrente.");
        if (p.AutomationMode==AutomationMode.Manual)
            throw new TtsProductionBlockedException(
                "Este comando foi marcado somente para produção manual.");
        var text=p.FixedSpeech?.Trim() ?? "";
        if (text.Length==0 || text.Length>20000 ||
            text.Contains("{{",StringComparison.Ordinal) ||
            text.Contains("}}",StringComparison.Ordinal))
            throw new TtsProductionBlockedException(
                "O texto fixo não pode conter variáveis nem estar vazio/grande demais.");
        var voice=catalogue.Voices.Single(v=>v.Enabled &&
            v.Id.Equals(p.VoiceId,StringComparison.OrdinalIgnoreCase));
        if (voice.Provider is not ("Google" or "OpenAI" or "ElevenLabs"))
            throw new TtsProductionBlockedException("Provedor de voz não reconhecido.");
        if (string.IsNullOrWhiteSpace(voice.Model) ||
            string.IsNullOrWhiteSpace(voice.ProviderVoiceId))
            throw new TtsProductionBlockedException("Voz sem modelo/provedor.");
        var instruction=string.Join("\n", new[] { voice.VoicePersona,
            p.TtsDeliveryInstructions }.Where(v=>!string.IsNullOrWhiteSpace(v)));
        return new(CommandCode.ForPreset(p.Id),
            p.Name, voice.Provider, voice.Model, voice.ProviderVoiceId,
            instruction, text);
    }
}
