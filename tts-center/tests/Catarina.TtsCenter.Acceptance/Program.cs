using Catarina.TtsCenter;

static void Check(bool ok, string message)
{
    if (!ok) throw new InvalidOperationException("TTS_TOP10_TEST_FAILED: " + message);
    Console.WriteLine("OK " + message);
}

var c = TtsProductionCatalogue.CreateTopTenStarter();
Check(c.Validate().Count == 0, "catálogo inicial completo");
Check(c.Voices.Any(v => v.StageName == "Júlia Matos" && v.ProviderVoiceId == "Kore"),
    "Júlia Matos tem voz Google editável");
Check(c.Voices.Any(v => v.StageName == "Carlos Souza" && v.ProviderVoiceId == "Iapetus"),
    "Carlos Souza cadastrado separadamente");
Check(c.Voices.Any(v => v.StageName == "Ramiro Maciel"),
    "Ramiro Maciel cadastrado separadamente");
Check(c.Presets.Count(p => p.ProgramId == "top10") == 6,
    "seis tipos de fala Top 10 editáveis");
Check(c.Presets.All(p => p.ExampleSpeech.Length > 30),
    "cada fala possui texto-exemplo");
Check(CommandCode.ForPreset("top10_posicao") == "@TTS_TOP10_POSICAO",
    "código de comando estável para uso nos TXT");
var restored = TtsProductionCatalogue.ImportJson(TtsProductionCatalogue.ExportJson(c));
Check(restored.Validate().Count == 0 && restored.Presets.Count == c.Presets.Count,
    "catálogo importável/exportável sem perder exemplos");

var start = new DateTimeOffset(2026, 11, 12, 18, 0, 0, TimeSpan.FromHours(-3));
var tracks = Enumerable.Range(0, 10)
    .Select(i => new RankedTrack(10 - i, Guid.NewGuid(), "Artista " + (10 - i),
        "Música " + (10 - i))).ToArray();
var run = new TopTenRun("top10-2026-11-12-18h", start, tracks);
var history = new List<AirPlayback>();
TopTenCueResult Cue(TopTenCue kind, Guid? nextId = null,
    RecapWindow recap = RecapWindow.AllPlayed, DateTimeOffset? since = null) =>
    TopTenCueComposer.Prepare(c, new TopTenCueRequest(run, kind, history.ToArray(),
        nextId, recap, since, start.AddMinutes(12)));

var opening = Cue(TopTenCue.Opening);
Check(opening.Ready && opening.VoiceName == "Júlia Matos" &&
      opening.Command == "@TTS_TOP10_ABERTURA", "abertura usa Júlia e comando certo");
Check(opening.Prompt.Contains("Exemplo de estilo") &&
      opening.Prompt.Contains("NÃO o repita literalmente"),
      "texto-exemplo orienta estilo sem ser reprodução automática");
Check(!Cue(TopTenCue.AnnounceNext).Ready, "sem fila real não inventa décima");
Check(!Cue(TopTenCue.AnnounceNext, tracks[1].PlaylistItemId).Ready,
    "fila diferente bloqueia posição 10");
var first = Cue(TopTenCue.AnnounceNext, tracks[0].PlaylistItemId);
Check(first.Ready && first.NextPosition == 10 &&
      first.Command == "@TTS_TOP10_POSICAO", "próxima real anuncia décima");
Check(!Cue(TopTenCue.MusicRecap).Ready,
    "não faz desanúncio antes de tocar uma música");
Check(!Cue(TopTenCue.Closing).Ready,
    "encerramento bloqueado antes das dez execuções");

history.Add(new AirPlayback(run.RunId, tracks[0].PlaylistItemId,
    tracks[0].Artist, tracks[0].Title, start.AddMinutes(1),
    start.AddMinutes(5), true, true));
var recap = Cue(TopTenCue.MusicRecap);
Check(recap.Ready && recap.ConfirmedPlayed!.Count == 1 &&
      recap.Prompt.Contains("Música 10") &&
      !recap.Prompt.Contains("Música 9"),
    "resumo cita apenas música já concluída e confirmada");
Check(!Cue(TopTenCue.AnnounceNext, tracks[0].PlaylistItemId).Ready,
    "não anuncia música antiga como próxima");
Check(Cue(TopTenCue.AnnounceNext, tracks[1].PlaylistItemId).NextPosition == 9,
    "após a décima, próxima correta é a nona");
Check(Cue(TopTenCue.BreakOut).Ready && Cue(TopTenCue.BreakIn).Ready,
    "chamada e retorno do intervalo disponíveis");

history.Add(new AirPlayback(run.RunId, tracks[1].PlaylistItemId,
    tracks[1].Artist, tracks[1].Title, start.AddMinutes(6),
    start.AddMinutes(10), true, true));
Check(Cue(TopTenCue.MusicRecap, recap: RecapWindow.SinceTimestamp,
          since: start.AddMinutes(7)).Prompt.Contains("Música 9"),
    "resumo pode limitar músicas desde determinado intervalo");
Check(!Cue(TopTenCue.MusicRecap, recap: RecapWindow.SinceTimestamp,
          since: start.AddMinutes(15)).Ready,
    "resumo de janela vazia não inventa execução");

var wrong = history[1] with { PlaylistItemId = tracks[3].PlaylistItemId };
history[1] = wrong;
Check(!Cue(TopTenCue.MusicRecap).Ready,
    "música fora de ordem bloqueia posições inventadas");
history[1] = wrong with { PlaylistItemId = tracks[1].PlaylistItemId };
var changedTitle = history[1] with { Title = "Outro título" };
history[1] = changedTitle;
Check(!Cue(TopTenCue.MusicRecap).Ready,
    "metadado divergente bloqueia artista/título incorretos");
history[1] = changedTitle with { Title = tracks[1].Title };

history.Add(history[0] with { RunId = "outro-programa", PlaylistItemId = Guid.NewGuid() });
Check(Cue(TopTenCue.MusicRecap).Ready,
    "histórico de outro programa é ignorado");
history.RemoveAt(history.Count - 1);
var unconfirmed = history[1] with { ConfirmedByAr = false };
history[1] = unconfirmed;
Check(!Cue(TopTenCue.MusicRecap).Ready,
    "não trata evento não confirmado como música que tocou");
history[1] = unconfirmed with { ConfirmedByAr = true };

for (int i = 2; i < 10; i++)
{
    history.Add(new AirPlayback(run.RunId, tracks[i].PlaylistItemId,
        tracks[i].Artist, tracks[i].Title, start.AddMinutes(11 + 5 * i),
        start.AddMinutes(15 + 5 * i), true, true));
}
var final = Cue(TopTenCue.Closing);
Check(final.Ready && final.Command == "@TTS_TOP10_ENCERRAMENTO" &&
      final.ConfirmedPlayed!.Count == 10 && final.Prompt.Contains("Música 1"),
    "encerramento confere as dez músicas e primeira colocada");
Check(!Cue(TopTenCue.AnnounceNext, Guid.NewGuid()).Ready,
    "não anuncia décima primeira posição");

var duplicated = tracks.ToArray();
duplicated[5] = duplicated[5] with { PlaylistItemId = tracks[0].PlaylistItemId };
var badRun = run with { Rundown = duplicated };
Check(!TopTenCueComposer.Prepare(c, new TopTenCueRequest(badRun,
    TopTenCue.Opening, [])).Ready, "identidade duplicada na pauta bloqueada");

Console.WriteLine("CATARINA_TTS_TOP10_ACCEPTANCE_OK");
TtsCatalogueAndProductionAcceptance.Run();
TopTenLiveBridgeAcceptance.Run();
TopTenPersistentPlaybackAcceptance.Run();
NativeTtsBridgeAcceptance.Run();
TtsAdminAccessAcceptance.Run();

await TtsPreGenerationAcceptance.RunAsync();
TtsGradeCardAcceptance.Run();

TtsBackgroundTrackAcceptance.Run();

TtsDialogueAcceptance.Run();

TtsProductionRecipeAcceptance.Run();
TtsPublishedDialogueAcceptance.Run();

TtsPlaylistPreparationAcceptance.Run();

await TtsPlaylistAutoPreparationAcceptance.RunAsync();

TtsEditorialEditionAcceptance.Run();
TtsGradeCommandGateAcceptance.Run();
TtsNativeDropAcceptance.Run();
TtsDynamicDispatchAcceptance.Run();
TtsRadioStudioReworkAcceptance.Run();
