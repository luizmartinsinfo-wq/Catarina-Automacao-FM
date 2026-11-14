using System;
using System.Linq;

namespace Catarina.TtsCenter;

/// <summary>
/// Editorial guidance for on-air programme scripts. The minimum prevents
/// one-line OpenAI answers from being mistaken for a complete programme talk.
/// Current time, news and weather are exempt from fictional elaboration.
/// </summary>
public static class TtsRadioScriptQuality
{
    public static string Target(SpeechKind kind) => kind switch
    {
        SpeechKind.Opening => "Abertura expressiva, de 100 a 170 palavras; 2 ou 3 parágrafos; acolha quem ouve no rádio e internet.",
        SpeechKind.Closing => "Encerramento variado, de 90 a 150 palavras; 2 ou 3 parágrafos, sem repetir despedidas.",
        SpeechKind.BreakOut => "Virada para intervalo, de 65 a 110 palavras, com expectativa e uma despedida temporária natural.",
        SpeechKind.BreakIn => "Retorno do intervalo, de 65 a 110 palavras, caloroso, diferente das falas anteriores.",
        SpeechKind.BeforeMusic or SpeechKind.AfterMusic or SpeechKind.MusicRecap =>
            "Fala musical desenvolvida, de 60 a 105 palavras, somente com títulos e artistas realmente confirmados.",
        SpeechKind.Horoscope => "Texto de horóscopo fluido, de 130 a 220 palavras, sem apresentar previsões como fatos comprovados.",
        SpeechKind.Trivia => "Curiosidade leve de 75 a 130 palavras; somente fatos confiáveis, não inventar informações.",
        SpeechKind.News or SpeechKind.Weather =>
            "Boletim objetivo de 85 a 150 palavras, baseado apenas nas fontes verificadas e atuais.",
        SpeechKind.Clock => "Fala muito breve. A hora real é calculada pelo relógio do estúdio, nunca inventada.",
        _ => "Fala de rádio em 2 ou 3 parágrafos, de 70 a 130 palavras; desenvolva a conversa com os ouvintes."
    };

    public static int MinimumWords(SpeechKind kind) => kind switch
    {
        SpeechKind.Clock => 0,
        SpeechKind.News or SpeechKind.Weather => 0,
        SpeechKind.BreakOut or SpeechKind.BreakIn => 38,
        SpeechKind.BeforeMusic or SpeechKind.AfterMusic or SpeechKind.MusicRecap => 35,
        SpeechKind.Opening or SpeechKind.Closing => 60,
        SpeechKind.Horoscope => 70,
        _ => 45
    };

    public static bool IsDeveloped(SpeechKind kind,string? speech)
    {
        if(string.IsNullOrWhiteSpace(speech))return false;
        var count=speech.Split((char[]?)null,
            StringSplitOptions.RemoveEmptyEntries).Length;
        return count>=MinimumWords(kind);
    }
}
