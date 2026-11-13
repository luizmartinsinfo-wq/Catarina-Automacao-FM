using Catarina.TtsCenter;

internal static class TtsPublishedDialogueAcceptance
{
    public static void Run()
    {
        static void Check(bool ok,string label)
        {
            if(!ok)throw new InvalidOperationException("PUBLISHED_TEST_FAIL: "+label);
            Console.WriteLine("OK "+label);
        }
        var directory=Path.Combine(Path.GetTempPath(),
            "catarina-published-"+Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(directory);
        try
        {
            var c=TtsProductionCatalogue.CreateTopTenStarter();
            var now=DateTimeOffset.Now;
            var plan=TtsDialoguePlanner.Prepare(c,new TtsDialogueRequest(
                "bd87_previsao","weather-2026-11-13",now,
                new Dictionary<string,string>
                {["FONTE"]="Boletim meteorológico conferido"},
                PresenterOpening:"Vamos ao tempo. Bom dia, Carlos!",
                GuestFinalSpeech:"Bom dia, Luiz! Tudo preparado. Com você, Luiz!",
                PresenterReturn:"Obrigado, Carlos!"));
            var wav=Path.Combine(directory,"voice.wav");
            File.WriteAllBytes(wav,new byte[1024]);
            var media=TtsReadyAudio.FromVerifiedOutput(
                plan.GuestWork,wav,TimeSpan.FromSeconds(12),now);
            var store=new TtsPublishedDialogueStore(directory);
            Check(store.Load("bd87_previsao")==null,
                "sem publicação não há status pronto");
            var first=store.Publish(plan,media);
            store.AssertPlayable(first);
            var loaded=store.Load("bd87_previsao");
            Check(loaded is not null &&
                  loaded.Script.PresenterOpening.Contains("Carlos") &&
                  loaded.Script.PresenterReturn.Contains("Obrigado") &&
                  loaded.Script.GuestText.Contains("Bom dia, Luiz") &&
                  loaded.Audio.Duration==TimeSpan.FromSeconds(12),
                "painel abre somente roteiro e mídia publicados");
            var invalidMedia=media with {IdempotencyKey="outra-edicao"};
            var blocked=false;
            try {store.Publish(plan,invalidMedia);}
            catch(InvalidDataException){blocked=true;}
            Check(blocked,"não publica áudio com identificação de outra edição");
            var second=store.Publish(plan,media);
            blocked=false;
            try {store.AssertPlayable(first);}
            catch(InvalidDataException){blocked=true;}
            Check(blocked,"painel antigo não pode tocar após nova publicação");
            store.AssertPlayable(second);
            using(var stream=new FileStream(wav,FileMode.Append,FileAccess.Write,FileShare.None))
                stream.Write(new byte[100]); // edit after publication
            blocked=false;
            try {store.AssertPlayable(second);}
            catch(InvalidDataException){blocked=true;}
            Check(blocked,"arquivo alterado invalida áudio pronto mesmo após abrir o painel");
            File.Delete(wav);
            blocked=false;
            try {store.Load("bd87_previsao");}
            catch(InvalidDataException){blocked=true;}
            Check(blocked,"arquivo apagado remove status pronto sem afetar playlist");
        }
        finally {Directory.Delete(directory,true);}
        Console.WriteLine("TTS_PUBLISHED_DIALOGUE_ACCEPTANCE_OK");
    }
}
