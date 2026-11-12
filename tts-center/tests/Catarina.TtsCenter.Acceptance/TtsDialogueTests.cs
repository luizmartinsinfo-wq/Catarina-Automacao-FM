using Catarina.TtsCenter;

internal static class TtsDialogueAcceptance
{
    public static void Run()
    {
        static void Check(bool value,string message)
        {
            if(!value) throw new InvalidOperationException("DIALOGUE_TEST_FAILED: "+message);
            Console.WriteLine("OK "+message);
        }
        var c=TtsProductionCatalogue.CreateTopTenStarter();
        Check(c.Validate().Count==0,"exemplos de diálogo não corrompem catálogo");
        Check(c.Dialogues.Any(x=>x.ProgramId=="bomdia87" && x.GuestPresetId=="bd87_previsao_carlos"),
            "Bom Dia 87 tem diálogo de previsão com Carlos");
        Check(c.Dialogues.Any(x=>x.ProgramId=="bomdia87" && x.GuestPresetId=="bd87_horoscopo_julia"),
            "horóscopo tem Júlia como voz convidada");
        var now=new DateTimeOffset(2026,11,12,8,0,0,TimeSpan.FromHours(-3));
        var req=new TtsDialogueRequest("bd87_previsao","bd87-2026-11-12",now,
            new Dictionary<string,string> {["FONTE"]="Boletim meteorológico validado" },
            PresenterOpening:"Vamos chamar o Carlos Souza. Como fica o tempo, Carlos?",
            GuestFinalSpeech:"Bom dia, Luiz! O roteiro conferido da previsão está disponível. Volto com você.",
            PresenterReturn:"Obrigado, Carlos! Seguimos com a programação.");
        var plan=TtsDialoguePlanner.Prepare(c,req);
        Check(plan.Presenter=="Luiz Antônio" && plan.Guest=="Carlos Souza" &&
              plan.GuestText.Contains("Bom dia, Luiz") &&
              plan.GuestWork.ReadyToSpeakText==req.GuestFinalSpeech,
            "roteiro traz chamada do Luiz, resposta Carlos e devolução");
        var dir=Path.Combine(Path.GetTempPath(),"dialogue-"+Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(dir);
        try
        {
            var file=Path.Combine(dir,"carlos.wav");
            File.WriteAllBytes(file,new byte[1024]);
            var session=new TtsDialogueManualSession(plan);
            Check(session.State==TtsDialogueManualState.WaitingForAudio,
                "não toca nem gera sozinho ao abrir a tela");
            bool blocked=false;
            try{session.RequestPlayByOperator();}catch(TtsProductionBlockedException){blocked=true;}
            Check(blocked,"PLAY bloqueado antes da geração");
            var audio=TtsReadyAudio.FromVerifiedOutput(plan.GuestWork,file,
                TimeSpan.FromSeconds(12),now);
            var invalid=audio with {IdempotencyKey="outra-edicao"};
            blocked=false;
            try{session.SetRenderedGuestAudio(invalid);}catch(TtsProductionBlockedException){blocked=true;}
            Check(blocked,"arquivo de outra edição não libera resposta");
            session.SetRenderedGuestAudio(audio);
            Check(session.State==TtsDialogueManualState.ReadyForManualPlay,
                "resposta pronta aguarda clique humano");
            session.RequestPlayByOperator();
            Check(session.State==TtsDialogueManualState.PlayRequested,
                "botão PLAY solicita áudio exatamente uma vez");
            blocked=false;
            try{session.RequestPlayByOperator();}catch(TtsProductionBlockedException){blocked=true;}
            Check(blocked,"clique duplo não repete diálogo");
            session.RequestFailed();
            Check(session.State==TtsDialogueManualState.ReadyForManualPlay,
                "falha de saída libera nova tentativa manual");
            session.RequestPlayByOperator();
            session.PlaybackStartedByAr();
            Check(session.State==TtsDialogueManualState.GuestOnAir,
                "resposta em execução depende de confirmação do dispositivo");
            session.PlaybackEndedByAr(true);
            Check(session.State==TtsDialogueManualState.AwaitingPresenterReturn,
                "resposta concluída devolve a palavra ao locutor ao vivo");
            session.MarkReturnReadByOperator();
            Check(session.State==TtsDialogueManualState.Finished,
                "locutor marca retorno lido manualmente");
            blocked=false;
            try{session.RequestPlayByOperator();}catch(TtsProductionBlockedException){blocked=true;}
            Check(blocked,"resposta não reinicia automaticamente após a devolução");

            var edit=req with {GuestFinalSpeech="Bom dia, Luiz! Texto atualizado. Com você!"};
            var other=TtsDialoguePlanner.Prepare(c,edit);
            Check(other.GuestWork.IdempotencyKey!=plan.GuestWork.IdempotencyKey,
                "resposta editada nunca herda áudio em cache do texto anterior");
            blocked=false;
            try{TtsDialoguePlanner.Prepare(c,req with {VerifiedFacts:null});}
            catch(TtsProductionBlockedException){blocked=true;}
            Check(blocked,"notícia/previsão não é criada sem dados reais confirmados");
            var restored=TtsProductionCatalogue.ImportJson(TtsProductionCatalogue.ExportJson(c));
            Check(restored.Dialogues.Count==3 &&
                  restored.Validate().Count==0,
                "diálogos permanecem cadastrados depois de reiniciar");
        }
        finally{Directory.Delete(dir,true);}
        Console.WriteLine("TTS_DIALOGUE_MANUAL_ACCEPTANCE_OK");
    }
}
