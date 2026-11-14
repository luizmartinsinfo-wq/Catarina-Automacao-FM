using Catarina.TtsCenter;

internal static class TtsPreGenerationAcceptance
{
    private sealed class FakeWriter : ITtsScriptPreparationService
    {
        public int Count { get; private set; }
        public Task<string> WriteAsync(TtsProductionWorkOrder work,
            CancellationToken cancellationToken)
        {
            Count++;
            return Task.FromResult("Locução preparada a partir de informações confirmadas.");
        }
    }

    private sealed class FakeVoice(string dir) : ITtsVoicePreparationService
    {
        public int Count { get; private set; }
        public bool Fail { get; set; }
        public Task<TtsRenderedAudio> RenderAsync(TtsProductionWorkOrder work,
            string finalSpeechText,CancellationToken token)
        {
            Count++;
            if(Fail) throw new IOException("Falha simulada do provedor TTS.");
            var path=Path.Combine(dir,work.IdempotencyKey+".wav");
            File.WriteAllBytes(path,Enumerable.Repeat((byte)42,1024).ToArray());
            return Task.FromResult(new TtsRenderedAudio(path,TimeSpan.FromSeconds(17.5)));
        }
    }

    public static async Task RunAsync()
    {
        static void Check(bool ok,string name)
        {
            if (!ok) throw new InvalidOperationException("TTS_PREGEN_TEST_FAILED: "+name);
            Console.WriteLine("OK "+name);
        }
        var dir=Path.Combine(Path.GetTempPath(),"catarina-pregen-"+Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(dir);
        try
        {
            var catalogue=TtsProductionCatalogue.CreateTopTenStarter();
            catalogue.Presets.Add(new TtsSpeechPreset("aviso_programado","top10",
                "Aviso recorrente",SpeechKind.Drop,"julia-matos",
                "Um aviso de abertura","Natural","Exemplo de texto",
                ScriptSource.FixedText,AutomationMode.Both,
                RequiresVerifiedContext:false,FixedSpeech:"A Catarina FM está no ar."));
            var writer=new FakeWriter();
            var voice=new FakeVoice(dir);
            var store=new TtsPreparationStateStore(dir);
            var production=new TtsPreGenerationService(store,writer,voice);
            var changes=new List<TtsPreparationState>();
            production.StatusChanged += x=>changes.Add(x.State);
            var now=new DateTimeOffset(2026,11,12,7,0,0,TimeSpan.FromHours(-3));
            var req=new TtsProductionRequest("aviso_programado","edicao-2026-11-12",
                TtsTrigger.Scheduled,now);
            var far=await production.PrepareAsync(catalogue,req,now.AddHours(4),
                now,TimeSpan.FromHours(2));
            Check(far.State==TtsPreparationState.Scheduled &&
                  voice.Count==0,"não gera locução quatro horas antes, fora do horizonte");
            var near=await production.PrepareAsync(catalogue,req,now.AddMinutes(75),
                now,TimeSpan.FromHours(2));
            Check(near.State==TtsPreparationState.Ready &&
                  near.DurationSeconds==17.5 &&
                  voice.Count==1 && writer.Count==0,
                "fala fixa pré-gerada antes do bloco, com duração real");
            Check(changes.Contains(TtsPreparationState.GeneratingVoice) &&
                  changes.Contains(TtsPreparationState.Ready),
                "monitor recebe estados de geração e pronta");
            var cached=await production.PrepareAsync(catalogue,req,now.AddMinutes(75),
                now,TimeSpan.FromHours(2));
            Check(cached.State==TtsPreparationState.Reused && voice.Count==1 &&
                  cached.ReadyFile==near.ReadyFile,
                "áudio já pronto é reutilizado sem nova chamada de API");
            var restarted=new TtsPreGenerationService(store,writer,voice);
            var recovered=await restarted.PrepareAsync(catalogue,req,now.AddMinutes(75),
                now,TimeSpan.FromHours(2));
            Check(recovered.State==TtsPreparationState.Reused && voice.Count==1,
                "reabrir o programa não duplica a geração de TTS");
            Check(store.ReadAll().Any(s=>s.Key==far.Key &&
                  s.State==TtsPreparationState.Reused),
                "histórico persistente recupera estado após reinício");
            File.Delete(near.ReadyFile!);
            var regenerated=await production.PrepareAsync(catalogue,req,now.AddMinutes(75),
                now,TimeSpan.FromHours(2));
            Check(regenerated.State==TtsPreparationState.Ready && voice.Count==2,
                "arquivo cache perdido provoca regeneração, nunca falsa disponibilidade");
            var nextDay=req with {ProgramRunId="edicao-2026-11-13"};
            var fresh=await production.PrepareAsync(catalogue,nextDay,
                now.AddMinutes(60),now,TimeSpan.FromHours(2));
            Check(fresh.State==TtsPreparationState.Ready && voice.Count==3 &&
                  fresh.Key != regenerated.Key,
                "nova edição gera áudio próprio em vez de repetir dia anterior");

            var missing=production.ReportMissingFacts("@TTS_TOP10_POSICAO",
                "Top 10","Anúncio de posição","Júlia Matos","top10-2026-11-12",
                now.AddMinutes(30),now);
            Check(missing.State==TtsPreparationState.WaitingForFacts &&
                  missing.Error!.Contains("confirmados"),
                "Top 10 em espera por dados reais aparece no painel");
            bool blocked=false;
            try {
                await production.PrepareAsync(catalogue,new TtsProductionRequest(
                    "top10_posicao","top10-2026-11-12",TtsTrigger.Scheduled,now),
                    now.AddMinutes(20),now,TimeSpan.FromHours(2));
            }
            catch(TtsProductionBlockedException) {blocked=true;}
            Check(blocked && writer.Count==0,
                "não inventa posição musical quando falta histórico do AR");
            var withFacts=new TtsProductionRequest("top10_posicao",
                "top10-2026-11-12",TtsTrigger.Scheduled,now,
                new Dictionary<string,string> {
                    ["RANK"]="10", ["ARTIST"]="Teste",["TITLE"]="Música 10"
                });
            var dyn=await production.PrepareAsync(catalogue,withFacts,
                now.AddMinutes(20),now,TimeSpan.FromHours(2));
            Check(dyn.State==TtsPreparationState.Ready &&
                  writer.Count==1 && voice.Count==4,
                "contexto declarado produz texto e depois áudio no worker isolado");

            var failingReq=req with {ProgramRunId="edicao-erro"};
            voice.Fail=true;
            var failed=await production.PrepareAsync(catalogue,failingReq,
                now.AddMinutes(45),now,TimeSpan.FromHours(2));
            Check(failed.State==TtsPreparationState.Failed &&
                  failed.Error!.Contains("simulada"),
                "falha da API registrada como erro e não trava o AR");
            voice.Fail=false;
            var recoveredRetry=await production.PrepareAsync(catalogue,failingReq,
                now.AddMinutes(45),now,TimeSpan.FromHours(2));
            Check(recoveredRetry.State==TtsPreparationState.Ready,
                "retry após falha prepara o áudio sem perder a edição");
            var parallelReq=req with {ProgramRunId="edicao-paralela"};
            var preCount=voice.Count;
            var two=await Task.WhenAll(
                production.PrepareAsync(catalogue,parallelReq,now.AddMinutes(45),now,TimeSpan.FromHours(2)),
                production.PrepareAsync(catalogue,parallelReq,now.AddMinutes(45),now,TimeSpan.FromHours(2)));
            Check(voice.Count==preCount+1 &&
                  two.Any(s=>s.State==TtsPreparationState.Reused),
                "duas solicitações simultâneas não cobram geração duplicada");
            File.WriteAllText(store.FilePath,"{invalidJSON");
            bool safe=false;
            try { _=store.ReadAll(); }catch(InvalidDataException){safe=true;}
            Check(safe,"estado corrompido não é apagado silenciosamente");
        }
        finally { Directory.Delete(dir,recursive:true); }
        Console.WriteLine("TTS_PRE_GENERATION_ACCEPTANCE_OK");
    }
}
