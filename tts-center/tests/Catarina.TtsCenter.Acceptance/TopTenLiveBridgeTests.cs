using Catarina.TtsCenter;

internal static class TopTenLiveBridgeAcceptance
{
    private sealed class Feed(StationArReadOnlySnapshot snapshot) : IStationArReadOnlySource
    {
        public StationArReadOnlySnapshot Value { get; set; } = snapshot;
        public StationArReadOnlySnapshot Observe(string programRunId) => Value;
    }

    internal static void Run()
    {
        static void Check(bool ok,string name)
        {
            if (!ok) throw new InvalidOperationException("TTS_AR_BRIDGE_TEST_FAILED: " + name);
            Console.WriteLine("OK " + name);
        }
        var c = TtsProductionCatalogue.CreateTopTenStarter();
        var now = new DateTimeOffset(2026,11,12,18,0,0,TimeSpan.FromHours(-3));
        var tracks = Enumerable.Range(0,10).Select(i =>
            new RankedTrack(10-i, Guid.NewGuid(), "Artista " + (10-i), "Música "+(10-i)))
            .ToArray();
        var run = new TopTenRun("top10-2026-11-12",now,tracks);
        StationArReadOnlySnapshot snapshot = new(
            run.RunId, now, true, true, [],
            [
                new(null, "", "",true,"COMMERCIAL"),
                new(tracks[0].PlaylistItemId, tracks[0].Artist, tracks[0].Title,true,"MUSIC"),
                new(null, "", "",true,"TTS")
            ]);
        var reader = new Feed(snapshot);
        TopTenCueResult Cue(TopTenCue cue = TopTenCue.AnnounceNext) =>
            TopTenLiveCueBridge.Prepare(c,run,cue,reader,now);
        Check(Cue().Ready && Cue().NextPosition == 10,
            "fila real permite décima posição após comercial");
        Check(TopTenLiveCueBridge.IsStationMusicKind("Música") &&
              TopTenLiveCueBridge.IsStationMusicKind("Musica") &&
              !TopTenLiveCueBridge.IsStationMusicKind("Vinheta"),
            "categoria Música real do V41 reconhecida sem confundir vinheta");
        Check(TopTenLiveCueBridge.TryNativeOccurrenceId(tracks[0].PlaylistItemId.ToString("N"))
                  == tracks[0].PlaylistItemId &&
              TopTenLiveCueBridge.TryNativeOccurrenceId("Arquivo.mp3") is null,
            "identidade da entrada real da V41 é Guid, nunca caminho inventado");
        reader.Value = snapshot with { ActualQueue =
        [
            new(tracks[0].PlaylistItemId,tracks[0].Artist,tracks[0].Title,true,"Música")
        ] };
        Check(Cue().Ready && Cue().NextPosition == 10,
            "categoria portuguesa da fila do Catarina pode anunciar décima");
        reader.Value = snapshot with { IsArAuthoritative = false };
        Check(!Cue().Ready,"previsão da grade NÃO substitui execução real");
        reader.Value = snapshot with { HasFullHistorySinceRunStart = false };
        Check(!Cue().Ready,"reinício sem histórico integral bloqueia fala");
        reader.Value = snapshot with { CapturedAt = now.AddSeconds(-20) };
        Check(!Cue().Ready,"fotografia de AR desatualizada é rejeitada");
        reader.Value = snapshot with { RunId = "outro-dia" };
        Check(!Cue().Ready,"sessão musical de outro dia não pode ser usada");
        reader.Value = snapshot with { ActualQueue =
        [
            new(null,"Artista 10","Música 10",true,"MUSIC")
        ] };
        Check(!Cue().Ready, "sem ID de música estável não fala o ranking");
        reader.Value = snapshot with { ActualQueue =
        [
            new(tracks[2].PlaylistItemId,tracks[2].Artist,tracks[2].Title,true,"MUSIC"),
            new(tracks[0].PlaylistItemId,tracks[0].Artist,tracks[0].Title,true,"MUSIC")
        ] };
        Check(!Cue().Ready,"música extra antes da décima impede posição incorreta");

        var heard = new AirPlayback(run.RunId,tracks[0].PlaylistItemId,
            tracks[0].Artist,tracks[0].Title,now.AddSeconds(1),
            now.AddMinutes(4),true,true);
        reader.Value = snapshot with
        {
            PlaybackHistory = [heard],
            ActualQueue =
            [
                new(tracks[1].PlaylistItemId,tracks[1].Artist,tracks[1].Title,true,"MUSIC")
            ]
        };
        Check(Cue().Ready && Cue().NextPosition == 9,
            "histórico AR confirmado avança da décima para nona posição");
        Check(Cue(TopTenCue.MusicRecap).Ready,
            "desanúncio usa história real sem alterar grade");
        reader.Value = reader.Value with { CurrentOnAirMusicId = tracks[0].PlaylistItemId };
        Check(!Cue().Ready,
            "conflito entre tocando agora e histórico concluído é rejeitado");
        reader.Value = reader.Value with { CurrentOnAirMusicId = null };

        Console.WriteLine("TTS_REAL_AR_READONLY_BRIDGE_ACCEPTANCE_OK");
    }
}
