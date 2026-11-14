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
    /// Lightweight, always-available editorial slots. They are added to the
    /// production screen only and never enabled as on-air recipes implicitly.
    /// The Acorda Catarina six blocks are kept in their broadcast sequence.
    /// </summary>
    public static IReadOnlyList<TtsSpeechPreset> ProductionSlots(
        TtsProgramProfile program)
    {
        ArgumentNullException.ThrowIfNull(program);
        var suffix=Convert.ToHexString(SHA256.HashData(
            Encoding.UTF8.GetBytes(program.Id)))[..12];
        static (string Name,SpeechKind Kind,string Prompt) Slot(
            string name,SpeechKind kind,string prompt) =>
            (name,kind,prompt);
        var slots=string.Equals(program.Id,"acorda_catarina",
            StringComparison.OrdinalIgnoreCase)
            ? new[]
            {
                Slot("01 · Abertura do Acorda Catarina",SpeechKind.Opening,
                    "Abertura calorosa e ágil para o Acorda Catarina; apresente a "+
                    "primeira sequência musical e faça transição para Despertai, "+
                    "do Padre Ezequiel Dal Pozo, sem inventar horário, notícias ou músicas."),
                Slot("02 · Chamada do Piter Xóier",SpeechKind.Other,
                    "Encerre naturalmente o bloco musical e convide o Piter Xóier "+
                    "para a participação. Se citar apoio, use somente marca "+
                    "fornecida pelo operador. Termine exatamente com 'Bom dia, Piter!'."),
                Slot("03 · Virada musical e apoios",SpeechKind.Other,
                    "Converse com os ouvintes e conduza uma virada musical "+
                    "natural do Acorda Catarina. Não invente nomes de músicas, "+
                    "patrocinadores, preços nem anúncios."),
                Slot("04 · Abraços às comunidades",SpeechKind.Greetings,
                    "Bloco exclusivo de abraços e interação com comunidades "+
                    "da região. Cite somente os nomes fornecidos nas orientações; "+
                    "se não houver nomes, faça um convite para a participação."),
                Slot("05 · Chamada do Boletim Rural",SpeechKind.Other,
                    "Retome a programação de forma animada e anuncie o "+
                    "Boletim Rural. Não presuma propaganda eleitoral, conteúdo "+
                    "do boletim, horário ou convidado não confirmado."),
                Slot("06 · Encerramento do Acorda Catarina",SpeechKind.Closing,
                    "Encerramento diferente e natural do Acorda Catarina, "+
                    "com despedida positiva e chamada opcional do Bom Dia 87. "+
                    "Não invente sequência musical, horário ou destaques.")
            }
            : new[]
            {
                Slot("01 · Abertura",SpeechKind.Opening,
                    "Abra o programa com energia e proximidade com o ouvinte."),
                Slot("02 · Passagem / chamada",SpeechKind.Other,
                    "Faça uma passagem criativa para o próximo momento da "+
                    "programação sem inventar a música ou as informações."),
                Slot("03 · Retorno do intervalo",SpeechKind.BreakIn,
                    "Retome o programa de forma envolvente, evitando bordões."),
                Slot("04 · Encerramento",SpeechKind.Closing,
                    "Finalize o programa com mensagem nova e despedida natural.")
            };
        return slots.Select((slot,index)=>new TtsSpeechPreset(
            "studio_quick_"+suffix+"_"+(index+1).ToString("00"),
            program.Id,slot.Name,slot.Kind,program.DefaultVoiceId,
            slot.Prompt,
            "Tom natural de locutor profissional, no estilo do programa.",
            "A Catarina FM segue junto com você. A nossa programação "+
            "faz companhia para quem está em casa, trabalhando ou na "+
            "estrada, com o jeito próximo da rádio da nossa terra!",
            ScriptSource.GenerateFromVerifiedContext,
            AutomationMode.Both,
            RequiresVerifiedContext:false)).ToArray();
    }

    public static bool IsProductionHelper(TtsSpeechPreset preset) =>
        preset.Id.StartsWith("studio_livre_",StringComparison.Ordinal) ||
        preset.Id.StartsWith("studio_quick_",StringComparison.Ordinal);

    /// <summary>
    /// No-look human approval is only available after an explicit click
    /// on the designated free-speech action. Factual/dynamic commands must
    /// still be reviewed and resolved using verified information.
    /// </summary>
    public static bool MayUseOneClickVoice(TtsSpeechPreset preset,
        TtsEditorialEdition edition) =>
        IsProductionHelper(preset) &&
        preset.Kind is not (SpeechKind.Clock or SpeechKind.News or
            SpeechKind.Weather or SpeechKind.BeforeMusic or
            SpeechKind.AfterMusic or SpeechKind.MusicRecap) &&
        !edition.DependsOnLiveData &&
        edition.Delivery==TtsEditionDelivery.ReviewThenVoice;
}
