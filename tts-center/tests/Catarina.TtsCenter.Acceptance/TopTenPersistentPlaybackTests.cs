using Catarina.TtsCenter;

internal static class TopTenPersistentPlaybackAcceptance
{
    internal static void Run()
    {
        static void Check(bool ok,string name)
        {
            if (!ok) throw new InvalidOperationException("TTS_JOURNAL_TEST_FAILED: " + name);
            Console.WriteLine("OK " + name);
        }
        static bool Throws<T>(Action action) where T:Exception
        {
            try {action(); return false;}catch(T){return true;}
        }
        var root=Path.Combine(Path.GetTempPath(),"tts-top10-journal-"+Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try
        {
            var t0=new DateTimeOffset(2026,11,12,18,0,0,TimeSpan.FromHours(-3));
            var tracks=Enumerable.Range(0,10).Select(i =>
                new RankedTrack(10-i,Guid.NewGuid(),"Artista "+(10-i),"Música "+(10-i))).ToArray();
            var run=new TopTenRun("top10-2026-11-12-18h",t0,tracks);
            var journal=new TopTenPlaybackJournal(run.RunId,root);
            Check(Throws<FileNotFoundException>(()=>journal.Read()),
                "histórico ausente não é interpretado como programa com zero músicas");
            var initial=journal.Start(run);
            Check(initial.Completed.Count==0 && File.Exists(journal.FilePath),
                "edição de dez músicas iniciada sem alterar grade");
            var first=new AirPlayback(run.RunId,tracks[0].PlaylistItemId,
                tracks[0].Artist,tracks[0].Title,
                t0.AddMinutes(1),t0.AddMinutes(5),true,true);
            Check(Throws<InvalidOperationException>(()=>journal.AppendConfirmedByAr(
                first with { PlaylistItemId=tracks[1].PlaylistItemId })),
                "não grava segunda posição enquanto primeira não tocou");
            Check(Throws<InvalidDataException>(()=>journal.AppendConfirmedByAr(
                first with { ConfirmedByAr=false })),
                "evento não confirmado pelo AR não avança histórico");
            Check(journal.AppendConfirmedByAr(first).Completed.Count==1,
                "primeira música registrada após evento real confirmado");
            Check(journal.AppendConfirmedByAr(first).Completed.Count==1,
                "repetição do mesmo callback não cria música duplicada");
            Check(Throws<InvalidOperationException>(()=>journal.AppendConfirmedByAr(
                first with { Title="Título trocado" })),
                "música já concluída não pode ter metadados alterados");
            var afterRestart=new TopTenPlaybackJournal(run.RunId,root);
            Check(afterRestart.Read().Completed.Count==1 &&
                  afterRestart.Read().Completed[0].Title==tracks[0].Title,
                "reabertura do programa recupera primeira colocação tocada");
            Check(afterRestart.Start(run).Completed.Count==1,
                "reiniciar mesma edição não apaga as execuções");
            var other=run with { Rundown=tracks.Select((x,i)=>i==0?
                x with { Title="Alterada" }:x).ToArray() };
            Check(Throws<InvalidOperationException>(()=>afterRestart.Start(other)),
                "roteiro modificado após gravação de AR exige revisão");

            var second=new AirPlayback(run.RunId,tracks[1].PlaylistItemId,
                tracks[1].Artist,tracks[1].Title,
                t0.AddMinutes(4).AddSeconds(58),t0.AddMinutes(9),true,true);
            var updated=afterRestart.AppendConfirmedByAr(second);
            Check(updated.Completed.Count==2 && File.Exists(journal.FilePath+".bak"),
                "crossfade de 2s aceita posições tocadas sem bagunçar sequência");
            Check(Throws<InvalidOperationException>(()=>afterRestart.AppendConfirmedByAr(
                second with { PlaylistItemId=tracks[2].PlaylistItemId,
                              StartedAt=t0.AddMinutes(6),
                              EndedAt=t0.AddMinutes(8) })),
                "evento com final anterior e posição errada não entra");

            for(int i=2;i<10;i++)
            {
                afterRestart.AppendConfirmedByAr(new AirPlayback(
                    run.RunId,tracks[i].PlaylistItemId,tracks[i].Artist,tracks[i].Title,
                    t0.AddMinutes(4*i+1),t0.AddMinutes(4*i+4),true,true));
            }
            Check(afterRestart.Read().Completed.Count==10,
                "dez posições completas continuam em ordem e persistem em disco");
            Check(Throws<InvalidOperationException>(()=>afterRestart.AppendConfirmedByAr(
                new AirPlayback(run.RunId,Guid.NewGuid(),"Extra","Extra",
                    t0.AddHours(1),t0.AddHours(1).AddMinutes(3),true,true))),
                "11ª música não é registrada dentro da edição");
            var corrupted=afterRestart.FilePath;
            File.WriteAllText(corrupted,"{JSON_INCOMPLETO");
            Check(Throws<InvalidDataException>(()=>afterRestart.Read()),
                "histórico corrompido não é limpo silenciosamente");
        }
        finally {Directory.Delete(root,recursive:true);}
        Console.WriteLine("TTS_TOP10_PERSISTENT_AR_HISTORY_ACCEPTANCE_OK");
    }
}
