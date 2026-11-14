using Catarina.TtsCenter;

internal static class TtsGradeCardAcceptance
{
    public static void Run()
    {
        static void Check(bool ok,string label)
        {
            if (!ok) throw new InvalidOperationException("TTS_GRADE_CARD_TEST_FAILED: "+label);
            Console.WriteLine("OK "+label);
        }
        var now=DateTimeOffset.UtcNow;
        var workKey="TTS-EDICAO-20261112-A";
        var occ1=Guid.NewGuid().ToString("N");
        var occ2=Guid.NewGuid().ToString("N");
        var dir=Path.Combine(Path.GetTempPath(),"tts-card-"+Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(dir);
        try
        {
            TtsPreparationStatus Base(TtsPreparationState state,string key) =>
                new(key,"@TTS_TOP10_POSICAO","Top 10",
                    "Anúncio da próxima posição","Júlia Matos",
                    "top10-2026-11-12",now.AddMinutes(30),state,now);
            var generating=TtsGradeCardPresenter.ForScheduledOccurrence(
                occ1,workKey,"@TTS_TOP10_POSICAO","Top 10",
                "Anúncio da próxima posição","Júlia Matos",
                Base(TtsPreparationState.GeneratingVoice,workKey));
            Check(generating.IsTts &&
                  generating.State==TtsGradeIndicatorState.Generating &&
                  generating.StateText=="GERANDO VOZ" &&
                  generating.MeasuredDuration is null &&
                  generating.DisplaySubline.Contains("Júlia Matos"),
                "cartão TTS destaca gerando, locutor e não inventa duração");

            var wrong=TtsGradeCardPresenter.ForScheduledOccurrence(occ2,workKey,
                "@TTS_TOP10_POSICAO","Top 10","Posição","Júlia Matos",
                Base(TtsPreparationState.Ready,"TTS-OUTRA-EDICAO"));
            Check(wrong.State==TtsGradeIndicatorState.Unverified &&
                  !wrong.StateText.Contains("PRONTO"),
                "comando repetido com outra edição não aparece pronto indevidamente");

            var song=Path.Combine(dir,"tts-kore.wav");
            File.WriteAllBytes(song,new byte[1024]);
            var state=Base(TtsPreparationState.Ready,workKey) with {
                ReadyFile=song,DurationSeconds=21.5
            };
            var ready=TtsGradeCardPresenter.ForScheduledOccurrence(
                occ1,workKey,"@TTS_TOP10_POSICAO","Top 10",
                "Posição 10","Júlia Matos",state);
            Check(ready.State==TtsGradeIndicatorState.Ready &&
                  ready.MeasuredDuration==TimeSpan.FromSeconds(21.5) &&
                  ready.DisplayDuration.Contains("00:21"),
                "TTS pronto exibe duração medida e selo próprio");

            File.Delete(song);
            var missing=TtsGradeCardPresenter.ForScheduledOccurrence(
                occ1,workKey,"@TTS_TOP10_POSICAO","Top 10",
                "Posição 10","Júlia Matos",state);
            Check(missing.State==TtsGradeIndicatorState.Unverified &&
                  missing.MeasuredDuration is null,
                "arquivo perdido não deixa selo verde falso");
            var failed=TtsGradeCardPresenter.ForScheduledOccurrence(
                occ1,workKey,"@TTS_TOP10_POSICAO","Top 10",
                "Posição 10","Júlia Matos",
                Base(TtsPreparationState.Failed,workKey) with {
                    Error="Erro temporário de API"
                });
            Check(failed.State==TtsGradeIndicatorState.Failed &&
                  failed.StateText.Contains("FALHA") &&
                  failed.Error!.Contains("API"),
                "cartão exibe problema da API em área reservada");

            var pending=TtsGradeCardPresenter.ForScheduledOccurrence(
                occ1,workKey,"@TTS_TOP10_POSICAO","Top 10",
                "Posição 10","Júlia Matos",
                Base(TtsPreparationState.WaitingForFacts,workKey));
            Check(pending.State==TtsGradeIndicatorState.AwaitingFacts &&
                  pending.StateText.Contains("AGUARDANDO DADOS"),
                "sem fatos atuais mostra aguardando em vez de gerar dados fictícios");
        }
        finally {Directory.Delete(dir,true);}
        Console.WriteLine("TTS_GRADE_CARD_ACCEPTANCE_OK");
    }
}
