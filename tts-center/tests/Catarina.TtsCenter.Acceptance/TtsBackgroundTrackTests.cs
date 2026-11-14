using Catarina.TtsCenter;

internal static class TtsBackgroundTrackAcceptance
{
    internal static void Run()
    {
        static void Check(bool condition,string name)
        {
            if (!condition) throw new InvalidOperationException("TTS_BED_TEST_FAILED: "+name);
            Console.WriteLine("OK "+name);
        }
        var root=Path.Combine(Path.GetTempPath(),"catarina-tts-beds-"+Guid.NewGuid().ToString("N"));
        var general=Path.Combine(root,"GERAL");
        var programFolder=Path.Combine(root,"TOP10");
        Directory.CreateDirectory(general);
        Directory.CreateDirectory(programFolder);
        try
        {
            var g1=Path.Combine(general,"geral-01.mp3");
            var g2=Path.Combine(general,"geral-02.wav");
            var p1=Path.Combine(programFolder,"top10-01.mp3");
            var p2=Path.Combine(programFolder,"top10-02.wav");
            foreach (var f in new[] {g1,g2,p1,p2})
                File.WriteAllBytes(f,new byte[512]);
            File.WriteAllBytes(Path.Combine(programFolder,"corrompido.mp3"),new byte[8]);
            File.WriteAllBytes(Path.Combine(programFolder,"cover.jpg"),new byte[512]);

            var c=TtsProductionCatalogue.CreateTopTenStarter();
            c.GeneralBackground=new(general,17);
            var original=c.Programs.Single(p=>p.Id=="top10");
            void SetBed(TtsProgramBackgroundSettings bed)
            {
                var index=c.Programs.FindIndex(p=>p.Id=="top10");
                c.Programs[index]=c.Programs[index] with {Background=bed};
            }
            var programBed=new TtsProgramBackgroundSettings(
                TtsBackgroundSource.ProgramThenGeneral,programFolder,
                TtsBackgroundSelection.Rotate,Loop:true,VolumePercent:21);
            SetBed(programBed);
            Check(c.Validate().Count==0,"pasta geral e pasta do Top 10 são válidas");
            var chosen=TtsBackgroundTrackPlanner.Select(c,"top10");
            Check(chosen.Ready && chosen.Plan!.TrackPath==p1 &&
                  chosen.Plan.SourceLabel=="PASTA DO PROGRAMA" &&
                  chosen.Plan.Loop && chosen.Plan.VolumePercent==21 &&
                  chosen.Plan.StartWithSpeech && chosen.Plan.StopWithSpeech,
                "Top 10 usa pasta exclusiva com loop/volume e início/fim junto da fala");
            var rotated=TtsBackgroundTrackPlanner.Select(c,"top10",p1);
            Check(rotated.Plan!.TrackPath==p2,"rodízio alterna trilhas do programa");
            var rotation=new TtsBackgroundRotationStore(root);
            Check(rotation.SelectNext(c,"top10").Plan!.TrackPath==p1,
                "rodízio escolhe primeira trilha ao começar um programa");
            Check(new TtsBackgroundRotationStore(root).SelectNext(c,"top10").Plan!.TrackPath==p2,
                "rodízio continua na próxima trilha após reinício");
            Check(new TtsBackgroundRotationStore(root).LastSelected("top10")==p2,
                "histórico individual do programa permanece gravado");
            var roundTrip=TtsBackgroundTrackPlanner.Select(c,"top10",p2);
            Check(roundTrip.Plan!.TrackPath==p1,"rodízio volta ao primeiro arquivo");
            SetBed(programBed with {Selection=TtsBackgroundSelection.Fixed,
                FixedTrackFileName="top10-02.wav"});
            Check(TtsBackgroundTrackPlanner.Select(c,"top10").Plan!.TrackPath==p2,
                "programa escolhe trilha específica cadastrada");
            SetBed(programBed with {Selection=TtsBackgroundSelection.Fixed,
                FixedTrackFileName="inexistente.mp3"});
            Check(!TtsBackgroundTrackPlanner.Select(c,"top10").Ready,
                "trilha fixa ausente não é substituída por outra sem autorização");
            SetBed(programBed with {Selection=TtsBackgroundSelection.ShuffleNoRepeat});
            for (var i=0;i<30;i++)
                Check(TtsBackgroundTrackPlanner.Select(c,"top10",p1).Plan!.TrackPath==p2,
                    "sorteio impede repetição imediata quando há duas faixas");
            SetBed(programBed with {Source=TtsBackgroundSource.General});
            Check(TtsBackgroundTrackPlanner.Select(c,"top10").Plan!.TrackPath==g1,
                "programa pode selecionar somente a biblioteca geral");
            SetBed(programBed with {Source=TtsBackgroundSource.ProgramThenGeneral,
                ProgramFolder=Path.Combine(root,"sem-arquivos")});
            Check(TtsBackgroundTrackPlanner.Select(c,"top10").Plan!.SourceLabel=="PASTA GERAL",
                "fallback automático entra na pasta geral quando pasta do programa está vazia");
            SetBed(programBed with {Source=TtsBackgroundSource.Program,
                ProgramFolder=Path.Combine(root,"sem-arquivos")});
            Check(!TtsBackgroundTrackPlanner.Select(c,"top10").Ready,
                "modo exclusivo não usa outra pasta silenciosamente");
            SetBed(programBed with {Source=TtsBackgroundSource.Off});
            Check(!TtsBackgroundTrackPlanner.Select(c,"top10").Enabled,
                "programa pode desativar completamente a trilha");
            SetBed(programBed with {VolumePercent=101});
            Check(c.Validate().Any(x=>x.Contains("Volume")),
                "volume fora dos limites não entra no cadastro");
            SetBed(programBed with {Source=TtsBackgroundSource.Program,
                ProgramFolder=programFolder,Selection=TtsBackgroundSelection.Fixed,
                FixedTrackFileName="../fora.mp3"});
            Check(c.Validate().Count>0,"trilha fixa não pode escapar da pasta cadastrada");

            SetBed(programBed);
            var copy=TtsProductionCatalogue.ImportJson(TtsProductionCatalogue.ExportJson(c));
            Check(copy.GeneralBackground.GeneralFolder==general &&
                  copy.Programs.Single(p=>p.Id=="top10").Background!.ProgramFolder==programFolder &&
                  TtsBackgroundTrackPlanner.Select(copy,"top10",p1).Plan!.TrackPath==p2,
                "pastas e regras persistem ao exportar/reabrir cadastro");
            c.GeneralBackground=new(general,32);
            SetBed(programBed with {VolumePercent=-1});
            Check(TtsBackgroundTrackPlanner.Select(c,"top10").Plan!.VolumePercent==32,
                "programa pode herdar volume padrão da pasta geral");
            var brokenStore=new TtsBackgroundRotationStore(root);
            File.WriteAllText(brokenStore.FilePath,"{corrompido");
            var blocked=false;
            try { _=brokenStore.SelectNext(c,"top10"); }
            catch(InvalidDataException) { blocked=true; }
            Check(blocked,"rodízio corrompido não é zerado silenciosamente");
        }
        finally { Directory.Delete(root,true); }
        Console.WriteLine("TTS_BACKGROUND_TRACK_ACCEPTANCE_OK");
    }
}
