using Catarina.TtsCenter;

internal static class NativeTtsBridgeAcceptance
{
    internal static void Run()
    {
        static void Check(bool condition,string message)
        {
            if(!condition)throw new InvalidOperationException("NATIVE_TTS_BRIDGE_TEST_FAILED: "+message);
            Console.WriteLine("OK "+message);
        }
        static bool Blocks(Action action)
        {
            try{action();return false;}
            catch(TtsProductionBlockedException){return true;}
        }
        var catalogue=TtsProductionCatalogue.CreateTopTenStarter();
        Check(Blocks(()=>NativeTtsCommandDraftFactory.ForFixedRecurringCommand(
            catalogue,"top10_posicao")),
            "não publica anúncio dinâmico de posição como texto repetitivo");
        Check(Blocks(()=>NativeTtsCommandDraftFactory.ForFixedRecurringCommand(
            catalogue,"top10_desanuncio")),
            "desanúncio precisa do histórico real e não vira anúncio fixo");
        catalogue.Presets.Add(new TtsSpeechPreset(
            "aviso_padrao","top10","Vinheta institucional teste",
            SpeechKind.Drop,"julia-matos",
            "Gerar uma vinheta institucional", "Voz alegre",
            "Exemplo apenas para orientação",
            ScriptSource.FixedText,AutomationMode.Both,false,
            FixedSpeech:"Você está ouvindo a Catarina FM."));
        var draft=NativeTtsCommandDraftFactory.ForFixedRecurringCommand(
            catalogue,"aviso_padrao");
        Check(draft.Code=="@TTS_AVISO_PADRAO" && draft.Voice=="Kore" &&
              draft.Provider=="Google" && draft.Text=="Você está ouvindo a Catarina FM." &&
              draft.Instruction.Contains("Voz alegre"),
            "comando fixo usa voz, instrução e texto aprovados");
        Check(!draft.Text.Contains("Exemplo apenas"),
            "texto de exemplo não é usado como texto falado");
        var idx=catalogue.Presets.FindIndex(x=>x.Id=="aviso_padrao");
        catalogue.Presets[idx]=catalogue.Presets[idx] with {
            FixedSpeech="O horário é {{HORA}}."
        };
        Check(Blocks(()=>NativeTtsCommandDraftFactory.ForFixedRecurringCommand(
            catalogue,"aviso_padrao")),
            "texto dinâmico não pode entrar como permanente sem hora verdadeira");
        catalogue.Presets[idx]=catalogue.Presets[idx] with {
            FixedSpeech="Você está ouvindo a Catarina FM.",
            RequiresVerifiedContext=true
        };
        Check(Blocks(()=>NativeTtsCommandDraftFactory.ForFixedRecurringCommand(
            catalogue,"aviso_padrao")),
            "contexto verificado obrigatório bloqueia exportação estática");
        catalogue.Presets[idx]=catalogue.Presets[idx] with {
            RequiresVerifiedContext=false, AutomationMode=AutomationMode.Manual
        };
        Check(Blocks(()=>NativeTtsCommandDraftFactory.ForFixedRecurringCommand(
            catalogue,"aviso_padrao")),
            "prompt somente manual não é publicado como recorrente");
        Console.WriteLine("NATIVE_TTS_FIXED_COMMAND_BRIDGE_ACCEPTANCE_OK");
    }
}
