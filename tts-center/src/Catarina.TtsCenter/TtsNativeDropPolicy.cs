using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;

namespace Catarina.TtsCenter;

public enum TtsNativeDropResultKind
{
    Rejected,
    InsertFutureCode,
    InsertReadyAudio
}

public sealed record TtsNativeDropDecision(
    TtsNativeDropResultKind Kind,string Reason,
    string? Code = null,string? AudioPath = null)
{
    public bool Allowed => Kind != TtsNativeDropResultKind.Rejected;
}

/// <summary>
/// Safeguard between the verified TTS catalogue and V41's actual DataGrid.
/// The native feeder (TtsCommandStore.PrepareCodesAsync) currently
/// synthesizes registered fixed scripts, but does NOT ask OpenAI to write
/// new current content and does NOT safely dispatch "now" dynamic facts.
/// Therefore it is unsafe to insert those codes as if they would play.
/// </summary>
public static class TtsNativeDropPolicy
{
    public static TtsNativeDropDecision Decide(
        TtsProductionRecipe recipe,TtsGradeCommandOffer offer,
        bool targetCanEditFuture,bool targetCanEditQueue,
        bool nativeCommandExists,bool nativeCommandMatchesRecipe,
        string? validatedReadyAudioPath)
    {
        ArgumentNullException.ThrowIfNull(recipe);
        ArgumentNullException.ThrowIfNull(offer);

        static TtsNativeDropDecision Reject(string reason) =>
            new(TtsNativeDropResultKind.Rejected,reason);

        if(!string.Equals(recipe.Code,offer.Code,
            StringComparison.OrdinalIgnoreCase) ||
           !recipe.Enabled || recipe.Trigger!=TtsRecipeTrigger.PlaylistCode)
            return Reject("Comando não habilitado para esta grade.");

        if(recipe.Output==TtsRecipeOutput.ScriptOnly)
            return Reject("Somente texto: abra o roteiro para o locutor, sem inserir áudio.");

        if(!targetCanEditFuture && !targetCanEditQueue)
            return Reject("Solte o comando em uma posição futura ou em uma fila editável.");

        if(targetCanEditFuture)
        {
            // Native legacy worker does not implement OpenAI-generated text,
            // verified weather, music, or a last-second speaking clock.
            if(recipe.Content!=TtsRecipeContent.FixedScript ||
               recipe.IsLiveDynamic)
                return Reject("Este comando precisa do novo gerador automático "+
                    "integrado ao AR; não será inserido como áudio inexistente.");
            if(!nativeCommandExists || !nativeCommandMatchesRecipe)
                return Reject("Cadastre a voz e o texto fixo também no Estúdio TTS "+
                    "antes de inserir este comando futuro.");
            return new(TtsNativeDropResultKind.InsertFutureCode,
                "Código de texto fixo apto a ser incluído no bloco futuro.",
                offer.Code);
        }

        // In an already queued block a code without media would stall/skip.
        // Insert only a real, verified media file. The native host performs
        // a second media/path validation immediately before actual insertion.
        if(string.IsNullOrWhiteSpace(validatedReadyAudioPath) ||
           !Path.IsPathFullyQualified(validatedReadyAudioPath) ||
           !File.Exists(validatedReadyAudioPath) ||
           new FileInfo(validatedReadyAudioPath).Length<128)
            return Reject("Fila já carregada: gere e valide o áudio primeiro. "+
                "Não incluir marcador TTS vazio na saída AR.");
        var ext=Path.GetExtension(validatedReadyAudioPath);
        if(!ext.Equals(".mp3",StringComparison.OrdinalIgnoreCase) &&
           !ext.Equals(".wav",StringComparison.OrdinalIgnoreCase))
            return Reject("Arquivo TTS sem formato MP3 ou WAV suportado.");
        return new(TtsNativeDropResultKind.InsertReadyAudio,
            "Áudio validado disponível para inserir na fila.",
            offer.Code,validatedReadyAudioPath);
    }

    /// <summary>
    /// Exact insertion preserves all physical file pins and distinct
    /// occurrences of the same code. Destination is a 0-based boundary.
    /// Caller still must verify current journal version and commit atomically.
    /// </summary>
    public static (string[] Codes,string[] Pins) FutureInsertion(
        IReadOnlyList<string> oldCodes,IReadOnlyList<string> oldPins,
        int boundary,string command)
    {
        ArgumentNullException.ThrowIfNull(oldCodes);
        ArgumentNullException.ThrowIfNull(oldPins);
        if(oldCodes.Count!=oldPins.Count)
            throw new InvalidDataException("Alinhamento entre códigos e áudios comprometido.");
        if(boundary<0 || boundary>oldCodes.Count)
            throw new ArgumentOutOfRangeException(nameof(boundary));
        if(string.IsNullOrWhiteSpace(command) ||
           !command.StartsWith("@TTS_",StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("Comando TTS inválido.");
        var codes=oldCodes.ToList();
        var pins=oldPins.ToList();
        codes.Insert(boundary,command);
        pins.Insert(boundary,""); // never borrow a neighbour's MP3
        return (codes.ToArray(),pins.ToArray());
    }
}
