using System;
using System.IO;
using System.Linq;
using Catarina.TtsCenter;

internal static class TtsEditorialEditionAcceptance
{
    public static void Run()
    {
        static void Check(bool ok,string description)
        {
            if(!ok)throw new InvalidOperationException(
                "TTS_EDITORIAL_EDITION_FAILED: "+description);
            Console.WriteLine("OK "+description);
        }

        var catalogue=TtsProductionCatalogue.CreateTopTenStarter();
        var blocks=new[]
        {
            new TtsProgramBlockAssignment("horoscopo-bloco-01","@TTS_HOROS_A"),
            new TtsProgramBlockAssignment("horoscopo-bloco-02","@TTS_HOROS_A"),
            new TtsProgramBlockAssignment("previsao-bloco-03","@TTS_PREVISAO")
        };
        var batch=TtsProgrammeBatchPlanner.Build(
            catalogue,"bomdia87","2026-11-13-bomdia87",blocks,
            TtsEditionDelivery.ReviewThenVoice);
        Check(batch.Editions.Count==3 &&
              batch.Editions.Select(e=>e.EditionId).Distinct().Count()==3 &&
              batch.Editions[0].RecipeCode==batch.Editions[1].RecipeCode,
            "programa inteiro com duas falas do mesmo código gera duas edições independentes");
        var second=TtsProgrammeBatchPlanner.Build(
            catalogue,"bomdia87","2026-11-14-bomdia87",blocks,
            TtsEditionDelivery.ReviewThenVoice);
        Check(second.Editions[0].EditionId!=batch.Editions[0].EditionId,
            "edição de outro dia não reaproveita locução antiga");
        var once=TtsProgrammeBatchPlanner.Build(
            catalogue,"bomdia87","2026-11-13-bomdia87",blocks,
            TtsEditionDelivery.ReviewThenVoice);
        Check(once.Editions[0].EditionId==batch.Editions[0].EditionId,
            "reprocessar a mesma ocorrência preserva identidade e evita cobrança duplicada");

        var textBatch=TtsProgrammeBatchPlanner.Build(
            catalogue,"bomdia87","2026-11-13-bomdia87",blocks,
            TtsEditionDelivery.LivePresenterText);
        var textOnly=TtsEditorialWorkflow.SetGeneratedOrEditedText(
            textBatch.Editions[0],"Hoje é dia de boas notícias.");
        Check(textOnly.Phase==TtsEditionPhase.TextNeedsReview &&
              !textOnly.IsReadyToRead && textOnly.Audio is null,
            "roteiro não aparece liberado para leitura antes da revisão");
        textOnly=TtsEditorialWorkflow.ApproveText(textOnly);
        Check(textOnly.IsReadyToRead && !textOnly.IsReadyToPlay,
            "texto aprovado pode ser lido ao vivo sem gerar áudio");
        textOnly=TtsEditorialWorkflow.SetGeneratedOrEditedText(
            textOnly,"Hoje vamos falar de novidades.");
        Check(!textOnly.IsReadyToRead && textOnly.ApprovedScriptHash is null,
            "edição do texto exige aprovação novamente");

        var review=TtsEditorialWorkflow.SetGeneratedOrEditedText(
            batch.Editions[0],"Bom dia! Este é o primeiro bloco.");
        var denied=false;
        try { TtsEditorialWorkflow.StartVoice(review); }
        catch(InvalidOperationException) {denied=true;}
        Check(denied,"não chama Google TTS antes da aprovação humana");
        review=TtsEditorialWorkflow.ApproveText(review);
        review=TtsEditorialWorkflow.StartVoice(review);

        var directory=Path.Combine(Path.GetTempPath(),"tts-editorial-"+
            Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(directory);
        try
        {
            var path=Path.Combine(directory,"bloco.wav");
            File.WriteAllBytes(path,new byte[1024]);
            var audio=new TtsReadyAudio(
                review.EditionId,review.RecipeCode,
                "Bom Dia 87","Horóscopo A","Júlia Matos",path,
                TimeSpan.FromSeconds(14),DateTimeOffset.UtcNow);
            denied=false;
            try {TtsEditorialWorkflow.FinishVoice(review,audio,"HASH_ANTIGO");}
            catch(InvalidOperationException){denied=true;}
            Check(denied,"voz de um texto anterior não pode substituir a edição aprovada");
            review=TtsEditorialWorkflow.FinishVoice(
                review,audio,review.ApprovedScriptHash!);
            Check(review.IsReadyToPlay &&
                  review.Audio?.Duration==TimeSpan.FromSeconds(14),
                "somente áudio real e íntegro é marcado como pronto");
            var store=new TtsEditorialEditionStore(
                Path.Combine(directory,"editions"));
            store.Save(review with {OperatorNotes="Bloco aprovado para locução."});
            var reopened=store.Read(review.EditionId);
            Check(reopened?.IsReadyToPlay==true &&
                  reopened.AudioSha256==review.AudioSha256 &&
                  reopened.OperatorNotes=="Bloco aprovado para locução." &&
                  store.ReadProgramme(review.ProgramId,review.ProgramRunId).Count==1,
                "texto, aprovação, notas e áudio reaparecem ao reabrir o programa");
            File.WriteAllBytes(path,new byte[1025]);
            var stale=store.Read(review.EditionId);
            Check(stale is not null && !stale.IsReadyToPlay &&
                  stale.Audio is null &&
                  stale.Phase==TtsEditionPhase.TextApproved,
                "áudio modificado fora da Central perde o estado de pronto");

            var revised=TtsEditorialWorkflow.SetGeneratedOrEditedText(
                review,"Bom dia! Esta é a versão corrigida.");
            Check(!revised.IsReadyToPlay && revised.Audio is null,
                "corrigir o texto invalida o áudio antigo sem mexer na grade");
        }
        finally {Directory.Delete(directory,true);}

        var automatic=TtsProgrammeBatchPlanner.Build(
            catalogue,"bomdia87","2026-11-13-bomdia87",
            [new("anuncio-01","@TTS_HOROS_A")],
            TtsEditionDelivery.AutomaticVoice).Editions[0];
        automatic=TtsEditorialWorkflow.SetGeneratedOrEditedText(
            automatic,"Bom dia, ouvintes!");
        Check(automatic.Phase==TtsEditionPhase.TextNeedsReview,
            "automático sem validação de dados nunca libera voz");
        automatic=TtsEditorialWorkflow.SetGeneratedOrEditedText(
            automatic,"Bom dia, ouvintes!",contextValidated:true);
        Check(automatic.Phase==TtsEditionPhase.TextApproved,
            "automático validado pode seguir direto para geração de voz");
        automatic=TtsEditorialWorkflow.StartVoice(automatic);
        Check(automatic.Phase==TtsEditionPhase.GeneratingVoice,
            "comando na grade gera áudio sem abrir janela de revisão");

        var live=TtsProgrammeBatchPlanner.Build(
            catalogue,"bomdia87","2026-11-13-bomdia87",
            [new("hora-certa-01","@TTS_HORA_CERTA")],
            TtsEditionDelivery.AutomaticVoice).Editions[0];
        Check(live.Phase==TtsEditionPhase.WaitingForLiveFacts,
            "hora certa não é renderizada antecipadamente");
        denied=false;
        try {TtsEditorialWorkflow.AcceptLiveContext(live,false);}
        catch(InvalidOperationException){denied=true;}
        Check(denied,"dados não confirmados bloqueiam fala dinâmica");
        live=TtsEditorialWorkflow.AcceptLiveContext(live,true);
        denied=false;
        try {TtsEditorialWorkflow.SetGeneratedOrEditedText(
            live,"São {{HORA}}.",contextValidated:true);}
        catch(InvalidDataException){denied=true;}
        Check(denied,"variável de relógio não resolvida impede áudio");
        Check(TtsScriptVariables.NeedsLiveResolution(
            "Bom dia {{PERIODO}}, são {{HORA}} e toca {{MUSICA_ATUAL}}.") &&
              !TtsScriptVariables.NeedsLiveResolution(
                  "A {{RADIO}} apresenta o programa {{PROGRAMA}}."),
            "tokens de música, tempo e relógio possuem regras de atualidade");
        var rendered=TtsScriptVariables.ResolveStatic(
            "Hoje, {{DATA}}, a {{RADIO}} apresenta {{PROGRAMA}}.",
            "Acorda Catarina",
            new DateTimeOffset(2026,11,13,5,0,0,TimeSpan.FromHours(-3)));
        Check(rendered.Contains("13/11/2026") &&
              rendered.Contains("Catarina FM") &&
              rendered.Contains("Acorda Catarina"),
            "dados estáveis de programa e data resolvidos sem chamar a IA");
        denied=false;
        try {TtsScriptVariables.ResolveStatic("Agora são {{HORA}}.",
            "Acorda Catarina",DateTimeOffset.Now);}
        catch(InvalidOperationException){denied=true;}
        Check(denied,"hora real nunca é preenchida pela data prevista do bloco");

        denied=false;
        try {TtsProgrammeBatchPlanner.Build(catalogue,"bomdia87",
            "2026-11-13", [new("bloco-estranho","@TTS_AC_HORA")],
            TtsEditionDelivery.AutomaticVoice);}
        catch(InvalidDataException){denied=true;}
        Check(denied,"comando cadastrado para outro programa é bloqueado");

        Console.WriteLine("TTS_EDITORIAL_EDITION_ACCEPTANCE_OK");
    }
}
