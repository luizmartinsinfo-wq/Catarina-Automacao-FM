using System;
using System.Linq;
using System.Security.Cryptography;
using System.Text;

namespace Catarina.TtsCenter;

/// <summary>
/// Always-available, non-dynamic production entry. A regular studio speech
/// needs neither an editable catalogue recipe nor current AR facts. The
/// starter voice is the programme default, and the actual script/approval
/// remains bound to its individual programme edition.
/// </summary>
public static class TtsFreeSpeechPreset
{
    public static TtsSpeechPreset ForProgram(TtsProgramProfile program)
    {
        ArgumentNullException.ThrowIfNull(program);
        var suffix=Convert.ToHexString(SHA256.HashData(
            Encoding.UTF8.GetBytes(program.Id)))[..12];
        return new TtsSpeechPreset(
            "studio_livre_"+suffix,
            program.Id,
            "FALA LIVRE · Criar texto ou gerar voz",
            SpeechKind.Other,
            program.DefaultVoiceId,
            "Produza uma fala original para este programa, seguindo as "+
            "orientações que o operador escrever na Central. Se não houver "+
            "tema indicado, crie uma conversa leve de rádio com os ouvintes "+
            "sem inventar fatos, horário, música, tempo ou notícias. "+
            "Pode ser abertura, transição, saudação, virada ou encerramento "+
            "segundo a orientação do operador.",
            "Locução natural, envolvente e comunicativa. Use o perfil do "+
            "locutor e estilo escolhidos na produção.",
            "Um abraço para quem acompanha a Catarina FM no rádio e "+
            "pela internet! Tem muita gente com a gente no trabalho, "+
            "na estrada e em casa. A boa companhia continua por aqui!",
            ScriptSource.GenerateFromVerifiedContext,
            AutomationMode.Both,
            RequiresVerifiedContext:false);
    }

    /// <summary>
    /// No-look human approval is only available after an explicit click
    /// on the designated free-speech action. Factual/dynamic commands must
    /// still be reviewed and resolved using verified information.
    /// </summary>
    public static bool MayUseOneClickVoice(TtsSpeechPreset preset,
        TtsEditorialEdition edition) =>
        preset.Id.StartsWith("studio_livre_",StringComparison.Ordinal) &&
        preset.Kind==SpeechKind.Other &&
        !edition.DependsOnLiveData &&
        edition.Delivery==TtsEditionDelivery.ReviewThenVoice;
}
