using Catarina.Native.Services;
using Catarina.Native.Models;
using System.Net;
using System.Text.Json;
using System.Collections.ObjectModel;

static void Check(bool condition, string message)
{
    if (!condition) throw new Exception("Falha: " + message);
}

var zero = new DateTime(2026, 11, 7, 23, 58, 0);
var layoutV31 = StudioPanelLayoutPolicy.Preset("buttons");
Check(layoutV31.Buttons == 25 && layoutV31.Mixer == 11 && layoutV31.Commands == 10 &&
    StudioPanelLayoutPolicy.IsValid(layoutV31),
    "cinco paineis independentes possuem preset para ampliar botoes");
var commandsV31 = StudioPanelLayoutPolicy.Preset("commands");
Check(commandsV31.Commands == 24 && StudioPanelLayoutPolicy.IsValid(commandsV31),
    "COMANDOS possui painel redimensionavel independente");
var layoutV30 = StudioPanelLayoutPolicy.MigrateFourPanels(40, 32, 13, 15);
Check(layoutV30.Grade == 40 && layoutV30.Acervo == 32 &&
    layoutV30.Buttons >= 8 && layoutV30.Commands >= 9 &&
    StudioPanelLayoutPolicy.IsValid(layoutV30),
    "migrar disposicao da V30 mantendo dimensoes da GRADE e do ACERVO");
var layoutV29 = StudioPanelLayoutPolicy.MigrateThreePanels(42, 40, 18);
Check(layoutV29.Grade == 42 && layoutV29.Acervo == 40 &&
    layoutV29.Mixer >= 10 && layoutV29.Buttons >= 8 && layoutV29.Commands >= 8 &&
    StudioPanelLayoutPolicy.IsValid(layoutV29),
    "migrar layout V29 sem perder largura da GRADE e do ACERVO");
Check(!StudioPanelLayoutPolicy.IsValid(new StudioPanelShares(40, 30, 0, 30, 10)),
    "layout invalido nao pode quebrar a geometria do Estudio");
var selectionAudio = new QueueEntry { Id = "selecao-estavel", Code = "M101", Title = "Faixa escolhida" };
var selectionBefore = OperationalScheduleProjection.Create(null, [selectionAudio], []);
var selectionAfter = OperationalScheduleProjection.Create(null, [selectionAudio], []);
Check(!ReferenceEquals(selectionBefore[0], selectionAfter[0]) &&
    ReferenceEquals(OperationalSelectionPolicy.FindByKey(selectionAfter, selectionBefore[0].Key),
        selectionAfter[0]),
    "selecao permanece na mesma faixa mesmo apos recriar todas as linhas");
var selectionBecameOnAir = OperationalScheduleProjection.Create(selectionAudio, [], []);
Check(OperationalSelectionPolicy.FindByKey(selectionBecameOnAir, selectionBefore[0].Key)?.State == "NO AR",
    "selecao acompanha transicao FILA para AR sem desaparecer");
Check(OperationalSelectionPolicy.FindByKey(selectionAfter, "FILA|nao-existe") is null,
    "nao selecionar acidentalmente um item diferente quando o escolhido saiu da grade");
var chorusDefault = ChorusPreviewPolicy.Calculate(TimeSpan.FromSeconds(100));
Check(chorusDefault.Start == TimeSpan.FromSeconds(44) &&
    chorusDefault.Duration == TimeSpan.FromSeconds(20),
    "Play Refrao usa o mesmo ponto aproximado de 55% da R4P47");
var chorusShort = ChorusPreviewPolicy.Calculate(TimeSpan.FromSeconds(9));
Check(chorusShort.Start == TimeSpan.Zero && chorusShort.Duration == TimeSpan.FromSeconds(9),
    "Play Refrao reduz a duracao sem passar do final do audio curto");
var chorusMarked = ChorusPreviewPolicy.Calculate(TimeSpan.FromSeconds(100), TimeSpan.FromSeconds(12));
Check(Math.Abs(chorusMarked.Start.TotalSeconds - 48.4) < 0.001 &&
    chorusMarked.Duration == TimeSpan.FromSeconds(12),
    "Play Refrao respeita duracao configurada para o trecho");
try
{
    ChorusPreviewPolicy.Calculate(TimeSpan.FromSeconds(2));
    throw new Exception("Falha: faixa curta deveria rejeitar o refrão");
}
catch (ArgumentException) { }
var timeline = new TimelineEstimator();
var before = timeline.Add(zero, false, TimeSpan.FromMinutes(3))!;
Check(before.End == new DateTime(2026, 11, 8, 0, 1, 0), "virada da meia-noite");
var hard = timeline.Add(new DateTime(2026, 11, 8, 0, 0, 0), true,
    TimeSpan.FromMinutes(2))!;
Check(hard.HardCut == TimeSpan.FromMinutes(1), "corte rigido");
Check(hard.End == new DateTime(2026, 11, 8, 0, 2, 0), "fim de bloco rigido");
var early = timeline.Add(new DateTime(2026, 11, 8, 0, 5, 0), false,
    TimeSpan.FromMinutes(1))!;
Check(early.EarlyBy == TimeSpan.FromMinutes(3), "bloco normal nao espera horario nominal");
var delayed = timeline.Add(new DateTime(2026, 11, 8, 0, 5, 30), false,
    TimeSpan.FromMinutes(1))!;
Check(delayed.Start == new DateTime(2026, 11, 8, 0, 3, 0), "bloco normal em sequencia");
var gap = timeline.Add(new DateTime(2026, 11, 8, 0, 10, 0), true,
    TimeSpan.FromMinutes(1))!;
Check(gap.GapBefore == TimeSpan.FromMinutes(6), "lacuna antes de horario rigido");
Check(timeline.Add(new DateTime(2026, 11, 8, 0, 7, 0), false, null) is null,
    "duracao desconhecida");
var uncertain = timeline.Add(new DateTime(2026, 11, 8, 0, 20, 0), false,
    TimeSpan.FromMinutes(3))!;
Check(!uncertain.Reliable, "incerteza após arquivo ausente");
var recovery = timeline.Add(new DateTime(2026, 11, 8, 1, 0, 0), true,
    TimeSpan.FromMinutes(5))!;
Check(recovery.HardCut == TimeSpan.Zero && recovery.End.Hour == 1 && recovery.End.Minute == 5,
    "nova ancora apos duracao desconhecida");
var cutKey = "MAPA|2026-11-08T00:00|domingo.txt";
var stale = new QueueEntry { Title = "Bloco anterior", BlockKey = "GRADE|2026-11-07T23:55|sabado.txt" };
var same = new QueueEntry { Title = "Outro no mesmo horario", BlockKey = cutKey };
var future = new QueueEntry { Title = "Bloco seguinte", BlockKey = "GRADE|2026-11-08T00:15|domingo.txt" };
var manual = new QueueEntry { Title = "Entrada manual" };
var pauseMarker = QueueEntry.PauseMarker();
Check(pauseMarker.IsPauseCommand && pauseMarker.Code == "@PAUSA" &&
    string.IsNullOrWhiteSpace(pauseMarker.Path) && pauseMarker.Enabled,
    "PAUSA e comando persistente da grade, nao arquivo de audio");
var musicBeforePause = new QueueEntry { Code = "M001", Title = "Musica anterior" };
var musicAfterPause = new QueueEntry { Code = "M002", Title = "Musica seguinte" };
Check(!PauseMarkerPolicy.MayPreload(musicBeforePause, pauseMarker) &&
    PauseMarkerPolicy.MayPreload(musicBeforePause, musicAfterPause) &&
    !PauseMarkerPolicy.CanAutoResume(true) && PauseMarkerPolicy.CanAutoResume(false),
    "PAUSA bloqueia crossfade antecipado e retomada automatica");
var markerForecast = QueueTimeForecast.Estimate(
    [musicBeforePause, pauseMarker, musicAfterPause],
    new DateTime(2026, 11, 8, 10, 0, 0), null,
    _ => TimeSpan.FromSeconds(90));
Check(markerForecast[1].EstimatedAt == "10:01:30" &&
    markerForecast[1].Duration == "PAUSA" &&
    markerForecast[2].EstimatedAt == "APÓS PLAY",
    "previsao informa pausa e nao inventa horario para faixas apos PLAY");
Check(StartupQueueRecovery.Filter([pauseMarker],
        new DateTime(2026, 11, 8, 11, 0, 0)).Items.Count == 1,
    "PAUSA persiste apos reinicializacao do computador");
var pauseProjection = OperationalScheduleProjection.Create(null,
    [pauseMarker, musicAfterPause], []);
Check(pauseProjection[0].DisplayState.Contains("AGUARDA PLAY") &&
    pauseProjection[0].BlockType == "PAUSA" &&
    !pauseProjection[0].CanPreview && pauseProjection[0].CanEditQueue,
    "cartao de PAUSA aparece na grade com indicador claro e sem falsa previa");
var blockQueued = new List<QueueEntry>
{
    new() { Code = "C001", BlockKey = cutKey },
    new() { Code = "C002", BlockKey = cutKey },
    new() { Code = "M100", BlockKey = future.BlockKey }
};
var savedPositions = blockQueued.Select(item => item.Code).ToArray();
Check(QueuedBlockControls.SetEnabled(blockQueued, cutKey, false) == 2 &&
    !blockQueued[0].Enabled && !blockQueued[1].Enabled && blockQueued[2].Enabled &&
    QueuedBlockControls.ShouldEnable(blockQueued, cutKey) &&
    savedPositions.SequenceEqual(blockQueued.Select(item => item.Code)),
    "desativar bloco comercial nao move itens nem afeta musica seguinte");
Check(QueuedBlockControls.SetEnabled(blockQueued, cutKey, true) == 2 &&
    blockQueued.All(item => item.Enabled),
    "reativar bloco comercial restaura as posicoes originais");
var kept = HardClockQueuePolicy.KeepAfterCut([stale, same, future, manual], cutKey);
Check(kept.Count == 1 && ReferenceEquals(kept[0], future),
    "corte rigido elimina blocos vencidos e preserva futuros");
var restartAt = new DateTime(2026, 11, 8, 0, 10, 0);
var recent = new QueueEntry { Title = "Recente", BlockKey = "MAPA|2026-11-07T23:50|sabado.txt" };
var expired = new QueueEntry { Title = "Vencido", BlockKey = "GRADE|2026-11-07T22:00|sabado.txt" };
var unknown = new QueueEntry { Title = "Chave incorreta", BlockKey = "invalido" };
var restartRecovery = StartupQueueRecovery.Filter([expired, recent, unknown, manual, future], restartAt);
Check(restartRecovery.Discarded == 3 && restartRecovery.Items.Count == 2 &&
    ReferenceEquals(restartRecovery.Items[0], manual) &&
    ReferenceEquals(restartRecovery.Items[1], future),
    "reinicio nunca preserva blocos automaticos cujo horario ja passou");
Check(StartupQueueRecovery.Filter([recent], new DateTime(2026, 11, 8, 0, 20, 0)).Discarded == 1,
    "nem mesmo dentro de trinta minutos bloco vencido e recuperado");
var savedHardSpot = new QueueEntry { Code = "C001", BlockKey = cutKey, IsHardSchedule = true };
var savedSoftSpot = new QueueEntry { Code = "C002", BlockKey = cutKey };
var hardWithinWindow = StartupQueueRecovery.Filter([savedHardSpot, savedSoftSpot],
    new DateTime(2026, 11, 8, 0, 0, 8));
Check(hardWithinWindow.Discarded == 1 && hardWithinWindow.Items.Count == 1 &&
    ReferenceEquals(hardWithinWindow.Items[0], savedHardSpot),
    "reinicio no ultimo segundo rigido descarta o bloco musical comum atrasado");
var hardAfterWindow = StartupQueueRecovery.Filter([savedHardSpot, savedSoftSpot],
    new DateTime(2026, 11, 8, 0, 0, 9));
Check(hardAfterWindow.Discarded == 2 && hardAfterWindow.Items.Count == 0,
    "reinicio atrasado descarta todos os blocos, sem deslocar MAPA e GRADE");
var slotTime = new DateTime(2026, 11, 8, 12, 0, 0);
var slotBlocks = ChronologicalSchedulePolicy.InOrder([
    new PlannedTxtBlock(slotTime.AddMinutes(15), "12:15", "M101", "", "domingo.txt", false),
    new PlannedTxtBlock(slotTime, "12:00", "M100", "", "domingo.txt", false),
    new PlannedTxtBlock(slotTime, "12:00", "C010", "", "domingo.txt", false) { Source = "MAPA" },
    new PlannedTxtBlock(slotTime.AddMinutes(15), "12:15", "C011", "", "domingo.txt", false) { Source = "MAPA" }
]);
Check(slotBlocks.Select(b => b.Source + b.Start).SequenceEqual([
        "MAPA12:00", "GRADE12:00", "MAPA12:15", "GRADE12:15"]),
    "ordenar estritamente MAPA antes de GRADE em cada horario");
Check(ChronologicalSchedulePolicy.Expiration(slotBlocks[0], slotBlocks) == slotTime.AddMinutes(15) &&
    ChronologicalSchedulePolicy.Expiration(slotBlocks[1], slotBlocks) == slotTime.AddMinutes(15),
    "ambos os blocos 12:00 vencem ao chegar 12:15");
Check(!ScheduledSlotAdmissionPolicy.CanPrepare(slotBlocks[1], slotTime.AddMinutes(2),
        [], slotTime.AddMinutes(15)) &&
    ScheduledSlotAdmissionPolicy.CanPrepare(slotBlocks[1], slotTime.AddMinutes(2),
        [slotTime], slotTime.AddMinutes(15)) &&
    !ScheduledSlotAdmissionPolicy.CanPrepare(slotBlocks[1], slotTime.AddMinutes(15),
        [slotTime], slotTime.AddMinutes(15)) &&
    ScheduledSlotAdmissionPolicy.CanPrepare(slotBlocks[2], slotTime.AddMinutes(14),
        [], slotTime.AddMinutes(30)),
    "GRADE do mesmo horario segue MAPA iniciado, mas reinicio nao ressuscita bloco atrasado");
Check(AutomaticStartPolicy.EnableTxtOnPlay(false, true, false, []) &&
    AutomaticStartPolicy.EnableTxtOnPlay(false, true, false, [
        new QueueEntry { BlockKey = "MAPA|2026-11-08T12:20|domingo.txt" }]) &&
    !AutomaticStartPolicy.EnableTxtOnPlay(false, true, false, [
        new QueueEntry { Path = "locucao-manual.mp3" }]) &&
    !AutomaticStartPolicy.EnableTxtOnPlay(false, false, false, []) &&
    !AutomaticStartPolicy.EnableTxtOnPlay(false, true, true, []),
    "PLAY liga automaticamente a grade TXT configurada, sem sequestrar fila manual ou modo protegido");
var futureTxt = slotBlocks[2];
var futureKey = ManualBatchPreparationPlanner.Key(futureTxt);
var queuedFuture = new QueueEntry { BlockKey = futureKey,
    PlanFingerprint = FutureTxtRefreshPolicy.Fingerprint(futureTxt) };
Check(FutureTxtRefreshPolicy.ObsoleteFutureBlocks([queuedFuture], slotBlocks, [],
        slotTime.AddMinutes(1)).Count == 0 &&
    FutureTxtRefreshPolicy.ObsoleteFutureBlocks([queuedFuture],
        slotBlocks.Select(block => ReferenceEquals(block, futureTxt)
            ? block with { Codes = "C777" } : block).ToArray(), [],
        slotTime.AddMinutes(1)).SequenceEqual([futureKey]),
    "alteracao em TXT MAPA futuro detectada sem mexer em blocos ja iniciados");
Check(FutureTxtRefreshPolicy.ObsoleteFutureBlocks([queuedFuture], [], [],
        slotTime.AddMinutes(1)).SequenceEqual([futureKey]) &&
    FutureTxtRefreshPolicy.ObsoleteFutureBlocks([queuedFuture], [],
        ["MAPA: pasta temporariamente indisponivel"],
        slotTime.AddMinutes(1)).Count == 0 &&
    FutureTxtRefreshPolicy.ObsoleteFutureBlocks([queuedFuture], [], [],
        slotTime.AddMinutes(16)).Count == 0,
    "excluir bloco TXT futuro retira da fila, mas leitura com erro e bloco iniciado ficam protegidos");
var testSlot = new QueueEntry { BlockKey = "MAPA|2026-11-08T12:00|domingo.txt",
    ValidUntil = slotTime.AddMinutes(15) };
Check(ChronologicalSchedulePolicy.Check(testSlot, slotTime.AddSeconds(-1)) == ScheduledEntryState.Early &&
    ChronologicalSchedulePolicy.Check(testSlot, slotTime.AddMinutes(14)) == ScheduledEntryState.Ready &&
    ChronologicalSchedulePolicy.Check(testSlot, slotTime.AddMinutes(15)) == ScheduledEntryState.Expired,
    "esperar horario e descartar material 12:00 antes de executar 12:15");
Check(ChronologicalSchedulePolicy.InsertBeforeLaterBlock([
        new QueueEntry { BlockKey = "GRADE|2026-11-08T12:00|domingo.txt" },
        new QueueEntry { BlockKey = "MAPA|2026-11-08T12:15|domingo.txt" }],
        "MAPA|2026-11-08T12:00|domingo.txt") == 0,
    "MAPA 12:00 adicionado tardiamente entra antes da GRADE 12:00");
var unorderedRecovery = ChronologicalSchedulePolicy.NormalizeRestoredQueue([
    new QueueEntry { Code = "M115", BlockKey = "GRADE|2026-11-08T12:15|domingo.txt" },
    manual,
    new QueueEntry { Code = "M100", BlockKey = "GRADE|2026-11-08T12:00|domingo.txt" },
    new QueueEntry { Code = "C100", BlockKey = "MAPA|2026-11-08T12:00|domingo.txt" }
]);
Check(unorderedRecovery.Select(q => q.Code).SequenceEqual(["C100", manual.Code, "M100", "M115"]) &&
    ChronologicalSchedulePolicy.IsChronological(unorderedRecovery),
    "restaurar ordem MAPA antes de GRADE preservando a posicao dos arquivos manuais");
Check(!ChronologicalSchedulePolicy.IsChronological([
        new QueueEntry { BlockKey = "GRADE|2026-11-08T12:15|domingo.txt" },
        new QueueEntry { BlockKey = "MAPA|2026-11-08T12:00|domingo.txt" }]),
    "arrastar audio nao pode inverter a cronologia de blocos automaticos");
Check(StartupQueueRecovery.Filter([savedHardSpot],
        new DateTime(2026, 11, 7, 23, 59, 59)).Discarded == 1 &&
    StartupQueueRecovery.Filter([new QueueEntry { IsHardSchedule = true, BlockKey = "invalido" }],
        new DateTime(2026, 11, 8, 0, 0, 0)).Discarded == 1,
    "comercial rigido antecipado ou sem horario valido nunca inicia apos recuperar a fila");
var nextAfterDeviceError = new QueueEntry { Code = "M002", Title = "Segunda musica" };
var currentAttempt = new QueueEntry { Code = "M001", Title = "Musica que tentou iniciar" };
var retainedAfterFailure = new List<QueueEntry> { nextAfterDeviceError };
var deviceUnavailable = new AudioOutputUnavailableException("Saida indisponivel",
    new InvalidOperationException("Placa desconectada"));
Check(AudioOutputFailurePolicy.RestoreFront(retainedAfterFailure, currentAttempt,
        deviceUnavailable) &&
    retainedAfterFailure.Count == 2 &&
    ReferenceEquals(retainedAfterFailure[0], currentAttempt) &&
    ReferenceEquals(retainedAfterFailure[1], nextAfterDeviceError),
    "falha ao iniciar WASAPI preserva musica atual antes do restante da fila");
Check(!AudioOutputFailurePolicy.RestoreFront(retainedAfterFailure,
        new QueueEntry { Code = "M999" }, new FileNotFoundException("MP3 ausente")) &&
    retainedAfterFailure.Count == 2 &&
    !AudioOutputFailurePolicy.PreserveQueue(new InvalidDataException("MP3 corrompido")),
    "arquivo ausente ou corrompido continua sendo ignorado sem reter fila indevidamente");
var deviceDisconnected = new System.Runtime.InteropServices.COMException("Saida desconectada");
var playbackFailure = AudioOutputFailurePolicy.ClassifyPlaybackStop(deviceDisconnected);
var decodeFailure = new InvalidDataException("Arquivo de audio corrompido");
Check(playbackFailure is AudioOutputUnavailableException &&
    ReferenceEquals(playbackFailure?.InnerException, deviceDisconnected) &&
    ReferenceEquals(AudioOutputFailurePolicy.ClassifyPlaybackStop(decodeFailure), decodeFailure) &&
    AudioOutputFailurePolicy.ClassifyPlaybackStop(null) is null,
    "WASAPI interrompido preserva fila sem tratar falha de decodificacao como placa desconectada");
var retainedAfterPlaybackFault = new List<QueueEntry> { nextAfterDeviceError };
Check(AudioOutputFailurePolicy.RestoreFront(retainedAfterPlaybackFault, currentAttempt,
        playbackFailure!) && retainedAfterPlaybackFault.Count == 2 &&
    ReferenceEquals(retainedAfterPlaybackFault[0], currentAttempt) &&
    !AudioOutputFailurePolicy.RestoreFront(retainedAfterPlaybackFault,
        new QueueEntry { Code = "CORROMPIDO" }, decodeFailure) &&
    retainedAfterPlaybackFault.Count == 2,
    "falha da saida durante o AR reencaminha somente a faixa interrompida e mantem a ordem");
var interruptedHard = new QueueEntry { Code = "C001", BlockKey = cutKey };
var followingHard = new QueueEntry { Code = "C002", BlockKey = cutKey };
var afterHard = new QueueEntry { Code = "M010", BlockKey = future.BlockKey };
var duringHardFailure = new List<QueueEntry> { followingHard, afterHard };
Check(AudioOutputFailurePolicy.RecoverInterrupted(duringHardFailure, interruptedHard,
        playbackFailure!, entry => entry.BlockKey == cutKey) ==
        InterruptedAudioRecovery.DiscardedHardBlock &&
    duringHardFailure.Count == 1 && ReferenceEquals(duringHardFailure[0], afterHard),
    "falha de placa em comercial rigido nao deixa spots vencidos para reinicio tardio");
var duringSoftFailure = new List<QueueEntry> { afterHard };
Check(AudioOutputFailurePolicy.RecoverInterrupted(duringSoftFailure, currentAttempt,
        playbackFailure!, entry => entry.BlockKey == cutKey) ==
        InterruptedAudioRecovery.RetainedForManualReplay &&
    duringSoftFailure.Count == 2 && ReferenceEquals(duringSoftFailure[0], currentAttempt) &&
    AudioOutputFailurePolicy.RecoverInterrupted(duringSoftFailure,
        new QueueEntry { Code = "MP3_DANIFICADO" }, decodeFailure,
        entry => entry.BlockKey == cutKey) == InterruptedAudioRecovery.NotOutputFailure &&
    duringSoftFailure.Count == 2,
    "falha de saida em musica preserva a faixa; MP3 danificado nao entra em repeticao infinita");
Check(AudioCompletionPolicy.CanAdvance(true, false, true, 4, 4) &&
    !AudioCompletionPolicy.CanAdvance(true, false, true, 3, 4) &&
    !AudioCompletionPolicy.CanAdvance(true, false, false, 4, 4) &&
    !AudioCompletionPolicy.CanAdvance(false, false, true, 4, 4) &&
    !AudioCompletionPolicy.CanAdvance(true, true, true, 4, 4),
    "callback atrasado de faixa anterior nao avanca audio novo no mesmo deck WASAPI");
Check(TransitionFadePolicy.Duration(2, 4) == 2, "crossfade normal de dois segundos");
Check(TransitionFadePolicy.Duration(2, 1) == 0.5, "vinheta curta utiliza fade reduzido");
Check(TransitionFadePolicy.Duration(2, 0.1) == 0.05, "vinheta muito curta audivel");
Check(TransitionFadePolicy.Duration(0, 3) == 0, "fade desativado");
var vinheta = new QueueEntry { Title = "Identidade da emissora", Kind = "vinheta",
    Path = @"C:\Catarina\Vinhetas\CATARINA_FM.mp3" };
var vignetteByFolder = new QueueEntry { Title = "Estação", Kind = "Música",
    Path = @"C:\Catarina\Vinhetas Cantadas\ABERTURA.mp3" };
var standardMusic = new QueueEntry { Title = "Canção", Kind = "Música",
    Path = @"C:\Catarina\Musicas\ARTISTA - MUSICA.mp3" };
Check(VinhetaTransitionPolicy.IsVinheta(vinheta) &&
    VinhetaTransitionPolicy.IsVinheta(vignetteByFolder) &&
    VinhetaTransitionPolicy.IsVinheta(new QueueEntry {
        Kind = "jingle", Path = @"C:\CATARINA_AUTOMACAO_NATIVO\VINHETAS_CANTADAS\ABERTURA.mp3" }) &&
    !VinhetaTransitionPolicy.IsVinheta(standardMusic), "vinheta identificada por cadastro e pasta");
Check(VinhetaTransitionPolicy.Style(standardMusic, vinheta) == TransitionStyle.VinhetaEntering &&
    VinhetaTransitionPolicy.Style(vinheta, standardMusic) == TransitionStyle.VinhetaLeaving,
    "transicoes com vinhetas classificadas nos dois sentidos");
var entering = VinhetaTransitionPolicy.Gains(TransitionStyle.VinhetaEntering, 0.5f);
var leaving = VinhetaTransitionPolicy.Gains(TransitionStyle.VinhetaLeaving, 0.5f);
var normal = VinhetaTransitionPolicy.Gains(TransitionStyle.Crossfade, 0.5f);
Check(entering.Incoming == 1 && entering.Outgoing == 0.5f &&
    leaving.Outgoing == 1 && leaving.Incoming == 0.5f,
    "vinheta mantem volume integral na entrada e na saida");
Check(normal.Incoming == 0.5f && normal.Outgoing == 0.5f,
    "crossfade musical permanece igual");
Check(VinhetaTransitionPolicy.TriggerSeconds(TransitionStyle.VinhetaEntering, 2) == 0.4 &&
    VinhetaTransitionPolicy.TriggerSeconds(TransitionStyle.Crossfade, 2) == 2,
    "transicao seca curta nao altera dois segundos musicais");
Check(TtsRetryPolicy.IsTransient(HttpStatusCode.TooManyRequests) &&
    TtsRetryPolicy.IsTransient(HttpStatusCode.ServiceUnavailable), "TTS falha temporaria aceita 1 retry");
Check(!TtsRetryPolicy.IsTransient(HttpStatusCode.Unauthorized) &&
    !TtsRetryPolicy.IsTransient(HttpStatusCode.BadRequest), "TTS chave ou pedido invalido nao repete");
Check(TtsRetryPolicy.Delay(HttpStatusCode.TooManyRequests) >
    TtsRetryPolicy.Delay(HttpStatusCode.BadGateway), "TTS limite de API aguarda mais");
var prewarm = new TtsPrewarmTracker();
var warmAt = new DateTime(2026, 11, 8, 7, 57, 0);
Check(prewarm.CanStart("bloco-8h", warmAt), "primeira preparacao antecipada");
prewarm.Started("bloco-8h", warmAt);
Check(!prewarm.CanStart("bloco-8h", warmAt.AddSeconds(10)), "sem requisicao TTS a cada segundo");
prewarm.Completed("bloco-8h", false);
Check(prewarm.CanStart("bloco-8h", warmAt.AddSeconds(21)), "uma nova chance apos falha");
prewarm.Started("bloco-8h", warmAt.AddSeconds(21));
prewarm.Completed("bloco-8h", false);
Check(!prewarm.CanStart("bloco-8h", warmAt.AddMinutes(2)), "limite de duas falhas");
prewarm.Started("bloco-9h", warmAt);
prewarm.Completed("bloco-9h", true);
Check(!prewarm.CanStart("bloco-9h", warmAt.AddMinutes(1)), "nao preparar novamente voz pronta");
var cooldown = new TtsRetryCooldown();
Check(cooldown.CanTry("GRADE-08", warmAt), "primeira tentativa do alimentador");
Check(cooldown.Failed("GRADE-08", warmAt) == TimeSpan.FromSeconds(30), "primeiro intervalo TTS");
Check(!cooldown.CanTry("GRADE-08", warmAt.AddSeconds(12)), "nao repetir API em cada leitura TXT");
Check(cooldown.CanTry("GRADE-08", warmAt.AddSeconds(30)), "retry apos intervalo");
Check(cooldown.Failed("GRADE-08", warmAt.AddSeconds(30)) == TimeSpan.FromMinutes(1),
    "intervalo aumenta apos nova falha");
cooldown.Succeeded("GRADE-08");
Check(cooldown.CanTry("GRADE-08", warmAt), "sucesso zera bloqueio de novas preparacoes");
var order = new List<string> { "A", "B", "C", "D" };
Check(QueueReorder.MoveAfter(order, "A", "C", x => x) &&
    order.SequenceEqual(["B", "C", "A", "D"]), "arrastar audio apos outro da grade");
Check(QueueReorder.MoveAfter(order, "B", null, x => x) &&
    order.SequenceEqual(["C", "A", "D", "B"]), "arrastar audio ate final da fila");
Check(!QueueReorder.MoveAfter(order, "C", "AUSENTE", x => x) &&
    order.SequenceEqual(["C", "A", "D", "B"]), "destino inexistente nao altera fila");
var visualQueue = new ObservableCollection<QueueEntry> {
    new() { Id = "one", Title = "Primeira" },
    new() { Id = "two", Title = "Segunda" }
};
var originalSecond = visualQueue[1];
var changedVisualProperties = new List<string>();
originalSecond.PropertyChanged += (_, e) => changedVisualProperties.Add(e.PropertyName ?? "");
QueueViewSynchronizer.Apply(visualQueue, [
    new QueueEntry { Id = "two", Title = "Segunda atualizada", Enabled = false },
    new QueueEntry { Id = "three", Title = "Terceira" },
    new QueueEntry { Id = "one", Title = "Primeira" }
]);
Check(visualQueue.Count == 3 && ReferenceEquals(visualQueue[0], originalSecond) &&
    visualQueue[0].Title == "Segunda atualizada" && !visualQueue[0].Enabled &&
    visualQueue[1].Id == "three" && visualQueue[2].Id == "one",
    "atualizacao da fila preserva objetos da grade e evita salto de rolagem");
Check(changedVisualProperties.Contains(nameof(QueueEntry.EnabledLabel)) &&
    changedVisualProperties.Contains(nameof(QueueEntry.Title)),
    "status e titulo atualizam por notificacao sem recriar a tabela WPF");
QueueViewSynchronizer.Apply(visualQueue, [new QueueEntry { Id = "two" }]);
Check(visualQueue.Count == 1 && ReferenceEquals(visualQueue[0], originalSecond),
    "retirada de itens nao recria a linha que permanece selecionada");
var forecastNow = new DateTime(2026, 11, 8, 8, 0, 0);
var forecastQueue = new[] {
    new QueueEntry { Id = "desabilitado", Enabled = false },
    new QueueEntry { Id = "primeiro" },
    new QueueEntry { Id = "segundo" }
};
var timing = QueueTimeForecast.Estimate(forecastQueue, forecastNow, TimeSpan.FromSeconds(30),
    _ => TimeSpan.FromMinutes(3));
Check(timing[0].EstimatedAt == "IGNORADO" && timing[1].EstimatedAt == "08:00:30" &&
    timing[2].EstimatedAt == "08:03:30" && timing[1].Duration == "03:00",
    "previsao de horario ignora desativados e soma tempo restante da musica atual");
var scheduledForecast = QueueTimeForecast.Estimate([
        new QueueEntry { Id = "mapa1230", BlockKey = "MAPA|2026-11-08T12:30|domingo.txt",
            ValidUntil = new DateTime(2026, 11, 8, 12, 45, 0) },
        new QueueEntry { Id = "grade1230", BlockKey = "GRADE|2026-11-08T12:30|domingo.txt",
            ValidUntil = new DateTime(2026, 11, 8, 12, 45, 0) }
    ], new DateTime(2026, 11, 8, 12, 15, 0), null, _ => TimeSpan.FromMinutes(2));
Check(scheduledForecast[0].EstimatedAt == "12:30:00" &&
    scheduledForecast[1].EstimatedAt == "12:32:00",
    "estimativa respeita horario minimo e mostra MAPA antes da GRADE");
var expiredForecast = QueueTimeForecast.Estimate([
        new QueueEntry { Id = "old", BlockKey = "MAPA|2026-11-08T12:00|domingo.txt",
            ValidUntil = new DateTime(2026, 11, 8, 12, 15, 0) }
    ], new DateTime(2026, 11, 8, 12, 16, 0), null, _ => TimeSpan.FromMinutes(2));
Check(expiredForecast[0].EstimatedAt == "VENCIDO",
    "previsao nao apresenta horario falso para bloco TXT expirado");
Check(QueueTimeForecast.Estimate(forecastQueue, forecastNow, null,
    _ => TimeSpan.FromMinutes(1), true)[1].EstimatedAt == "A CONFIRMAR",
    "loop da musica atual impede previsao de horario enganosa");
var planDay = new DateTime(2026, 11, 8, 8, 0, 0);
var gradeBlock = new PlannedTxtBlock(planDay, "08:00", "M001 M002", "Bom Dia 87", "DOMINGO.txt", false);
var mapBlock = new PlannedTxtBlock(planDay.AddMinutes(15), "08:15", "C001 C002", "", "DOMINGO.txt", true)
    { Source = "MAPA" };
var draft = new PlanDraftEditor([gradeBlock, mapBlock]);
var edited = draft.ReplaceCodes(gradeBlock, ["M002", "M001", "M003"]);
Check(edited.Codes == "M002 M001 M003" && gradeBlock.Codes == "M001 M002",
    "rascunho altera ordem sem modificar a grade original");
Check(PlanDraftEditor.Tokens(edited).SequenceEqual(["M002", "M001", "M003"]),
    "extracao de codigos em ordem de execucao");
var safeDraft = new TimelineDraftWorkspace();
Check(safeDraft.Move(edited, 0, 2) &&
    safeDraft.Items(edited).Select(x => x.Code).SequenceEqual(["M001", "M003", "M002"]) &&
    edited.Codes == "M002 M001 M003" && safeDraft.IsChanged(edited),
    "arrastar no rascunho nao altera o TXT nem o objeto de execucao");
Check(safeDraft.Remove(edited, 1) &&
    safeDraft.Items(edited).Select(x => x.Code).SequenceEqual(["M001", "M002"]) &&
    safeDraft.Undo(edited) &&
    safeDraft.Items(edited).Select(x => x.Code).SequenceEqual(["M001", "M003", "M002"]),
    "excluir e desfazer codigo recupera posicao anterior");
Check(safeDraft.Move(mapBlock, 0, 1) && safeDraft.EditedBlockCount == 2 &&
    safeDraft.CopyBlockLine(mapBlock) == "!08:15 C002 C001" &&
    safeDraft.CopyBlockLine(edited) == "08:00 M001 M003 M002",
    "rascunhos separados para GRADE/MAPA preservam horario rigido e horario original");
Check(safeDraft.InsertCodes(edited, 0, "M010 M011") == 1 &&
    safeDraft.Items(edited).Select(x => x.Code).SequenceEqual(["M001", "M010", "M011", "M003", "M002"]) &&
    safeDraft.Undo(edited) &&
    safeDraft.Items(edited).Select(x => x.Code).SequenceEqual(["M001", "M003", "M002"]),
    "inserir varios codigos depois do selecionado e desfazer numa unica etapa");
var invalidDraftCode = false;
try { safeDraft.InsertCodes(edited, 0, "M002 # COMENTARIO"); }
catch (FormatException) { invalidDraftCode = true; }
Check(invalidDraftCode && safeDraft.Items(edited).Count == 3,
    "rascunho rejeita codigo invalido sem alterar a lista");
Check(safeDraft.IsStale(edited with { Codes = "M009" }),
    "rascunho detecta que o TXT foi alterado externamente");
var quickDraftTokens = new[] {
    new TimelineDraftToken(1, "M002"),
    new TimelineDraftToken(2, "M005"),
    new TimelineDraftToken(3, "M002"),
    new TimelineDraftToken(4, "C001")
};
Check(TimelineDraftSelection.Match(quickDraftTokens, "m002", 1) == 0 &&
    TimelineDraftSelection.Match(quickDraftTokens, "M002", 4) == 2 &&
    TimelineDraftSelection.Match(quickDraftTokens, "M999", 3) == 2 &&
    TimelineDraftSelection.Match([], "M002", 1) == -1,
    "edicao rapida encontra repeticoes no rascunho e lida com codigos removidos");
Check(TimelineDraftDragPolicy.CanMove("GRADE|2026-11-08|08:00",
        "grade|2026-11-08|08:00", 1, 4, 4) &&
    !TimelineDraftDragPolicy.CanMove("GRADE|2026-11-08|08:00",
        "MAPA|2026-11-08|08:00", 1, 4, 4) &&
    !TimelineDraftDragPolicy.CanMove("GRADE|2026-11-08|08:00",
        "GRADE|2026-11-08|08:00", 2, 2, 4) &&
    !TimelineDraftDragPolicy.CanMove("GRADE|2026-11-08|08:00",
        "GRADE|2026-11-08|08:00", 1, 5, 4) &&
    !TimelineDraftDragPolicy.CanMove("", "", 1, 2, 2),
    "arrastar no painel rapido nunca cruza GRADE/MAPA nem usa posicao invalida");
var review = TimelineDraftReview.Build(safeDraft.Snapshot(), [edited, mapBlock], planDay);
Check(review.Contains("SOMENTE REVISÃO") && review.Contains("Blocos alterados: 2") &&
    review.Contains("Original: M002 M001 M003") &&
    review.Contains("Rascunho: M001 M003 M002") &&
    review.Contains("SEM CONFLITO COM TXT"),
    "relatorio distingue sequencia original e editada sem criar grade executavel");
var conflictReview = TimelineDraftReview.Build(safeDraft.Snapshot(),
    [edited with { Codes = "M009" }, mapBlock], planDay);
Check(conflictReview.Contains("TXT ORIGINAL ALTERADO"),
    "relatorio destaca conflito externo antes de copiar ou exportar");
safeDraft.Reset(mapBlock);
Check(!safeDraft.IsChanged(mapBlock) && safeDraft.EditedBlockCount == 1 &&
    safeDraft.Items(mapBlock).Select(x => x.Code).SequenceEqual(["C001", "C002"]),
    "descartar um bloco nao remove as edicoes independentes de outro bloco");
var draftTestDir = Path.Combine(Path.GetTempPath(), "catarina-rascunho-" + Guid.NewGuid().ToString("N"));
Directory.CreateDirectory(draftTestDir);
try
{
    var protectedGradeDir = Path.Combine(draftTestDir, "GRADE");
    Directory.CreateDirectory(protectedGradeDir);
    Check(!TimelineDraftReview.IsSafeReviewPath(Path.Combine(protectedGradeDir, "rascunho.txt"),
        protectedGradeDir) &&
        TimelineDraftReview.IsSafeReviewPath(Path.Combine(draftTestDir, "revisao.txt"),
            protectedGradeDir) &&
        !TimelineDraftReview.IsSafeReviewPath(Path.Combine(draftTestDir, "teste.mp3"),
            protectedGradeDir),
        "exportacao de revisao nunca grava dentro da pasta GRADE/MAPA");
    var draftPath = Path.Combine(draftTestDir, "rascunhos_24h.json");
    TimelineDraftStore.Save(safeDraft.Snapshot(), draftPath);
    var loadedDrafts = TimelineDraftStore.Load(draftPath);
    var recoveredDraft = new TimelineDraftWorkspace();
    recoveredDraft.Restore(loadedDrafts);
    Check(recoveredDraft.EditedBlockCount == 1 &&
        recoveredDraft.Items(edited).Select(x => x.Code).SequenceEqual(["M001", "M003", "M002"]) &&
        recoveredDraft.IsStale(edited with { Codes = "M001 M002" }),
        "rascunho persiste entre sessoes e detecta TXT alterado depois de reiniciar");
    TimelineDraftStore.Save(recoveredDraft.Snapshot(), draftPath);
    File.WriteAllText(draftPath, "{ arquivo corrompido");
    Check(TimelineDraftStore.Load(draftPath).Count == 1 && TimelineDraftStore.UsedBackup,
        "rascunho danificado recupera copia de seguranca atomica");
}
finally { Directory.Delete(draftTestDir, recursive: true); }
var exportedGrade = PlanDraftEditor.ExportDay(draft.Blocks, planDay, "GRADE");
var exportedMap = PlanDraftEditor.ExportDay(draft.Blocks, planDay, "MAPA");
Check(exportedGrade.Contains("08:00 M002 M001 M003") && !exportedGrade.Contains("C001"),
    "arquivo de grade separado do mapa");
Check(exportedMap.Contains("!08:15 C001 C002") && !exportedMap.Contains("M001"),
    "horario rigido do mapa preservado na exportacao");
var projected = PlannedAudioProjection.Create(draft.Blocks);
Check(projected.Count == 5 && projected[0].Code == "M002" &&
    projected[1].Code == "M001" && projected[3].Origin == "MAPA" &&
    projected[3].BlockLabel == "RÍGIDO", "previsao de 24 horas mostra cada audio na ordem");
Check(projected.All(x => x.Status == "SEM CADASTRO"),
    "referencias continuam visiveis se cadastro nao estiver vinculado");
var repeatedBlock = new PlannedTxtBlock(planDay.AddMinutes(30), "08:30", "M002 C001 m002",
    "Bom Dia 87", "DOMINGO.txt", false);
var repetitions = PlannedAudioProjection.Create([gradeBlock, mapBlock, repeatedBlock]);
var repeatedM002 = TimelineOccurrenceIndex.Find(repetitions, "m002");
Check(repeatedM002.Count == 3 && repeatedM002[0].ScheduledAt == planDay &&
    repeatedM002[1].ScheduledAt == planDay.AddMinutes(30) &&
    repeatedM002[1].Position == 1 && repeatedM002[2].Position == 3,
    "ocorrencias repetidas ordenadas por horario e posicao sem diferenciar maiusculas");
Check(ReferenceEquals(TimelineOccurrenceIndex.Navigate(repetitions, "M002", repeatedM002[0], 1),
        repeatedM002[1]) &&
    ReferenceEquals(TimelineOccurrenceIndex.Navigate(repetitions, "M002", repeatedM002[0], -1),
        repeatedM002[2]) &&
    ReferenceEquals(TimelineOccurrenceIndex.Navigate(repetitions, "M002", repeatedM002[2], 1),
        repeatedM002[0]),
    "navegacao de repeticoes em ambas as direcoes com retorno ao inicio");
Check(TimelineOccurrenceIndex.Find(repetitions, "—").Count == 0 &&
    TimelineOccurrenceIndex.Find(repetitions, "M999").Count == 0 &&
    TimelineOccurrenceIndex.Navigate(repetitions, "M999", null, 1) is null,
    "codigo vazio ou inexistente nao gera falso positivo");
var repetitionReport = TimelineOccurrenceIndex.Report(repetitions, "M002");
Check(repetitionReport.Contains("3 ocorrência(s)") &&
    repetitionReport.Contains("08/11 08:30 | GRADE | #3") &&
    repetitionReport.Contains("08/11 08:00 | GRADE | #2"),
    "relatorio de ocorrencias inclui horarios, origem e posicao");
var liveRows = projected.Take(3).Select(x => x with { Status = "SELECIONADO" }).ToArray();
liveRows[1] = liveRows[1] with { Status = "PENDENTE" };
var liveBlockKey = ManualBatchPreparationPlanner.Key(edited);
var liveEntry = new QueueEntry { Id = "live", BlockKey = liveBlockKey, Code = "M002" };
var queuedEntry = new QueueEntry { Id = "queued", BlockKey = liveBlockKey, Code = "M003" };
TimelineExecutionProjection.Apply(liveRows, liveEntry, [queuedEntry]);
Check(liveRows[0].ExecutionState == "TOCANDO AGORA" &&
    liveRows[1].ExecutionState == "ARQUIVO AUSENTE" &&
    liveRows[2].ExecutionState == "NA FILA",
    "linha do tempo mostra AR, pendencia e fila sem modificar os audios");
var operationalRows = OperationalScheduleProjection.Create(liveEntry, [queuedEntry], liveRows);
Check(operationalRows.Count == 3 &&
    operationalRows[0].State == "NO AR" &&
    operationalRows[1].State == "NA FILA" &&
    operationalRows[2].State == "ARQUIVO AUSENTE" &&
    operationalRows[0].QueuedItem?.Id == "live" &&
    operationalRows[1].QueuedItem?.Id == "queued" &&
    operationalRows[2].QueuedItem is null,
    "grade unica mostra primeiro AR, depois fila real e em seguida TXT ainda pendente");
Check(operationalRows[0].DisplayState == "● TOCANDO AGORA" &&
    operationalRows[0].DisplayTime == "AGORA" &&
    !operationalRows[0].CanEditQueue &&
    operationalRows[1].CanEditQueue &&
    operationalRows[1].DisplayState == "⏭ PRÓXIMO NA FILA" &&
    !operationalRows[2].CanEditQueue &&
    operationalRows[2].DisplayState.Contains("NÃO ENCONTRADO"),
    "cartoes da grade preservam estado do AR e bloqueiam edicao de previsao TXT");
Check(operationalRows[0].StartsNewBlock &&
    operationalRows[0].BlockHeader.Length > 0 &&
    operationalRows.All(row => row.BlockType is "MUSICAL" or "COMERCIAL" or "AVULSO"),
    "faixas de bloco da V26 são apenas visuais e mantêm a mesma grade unica");
Check(operationalRows[1].IsNextAudio &&
    operationalRows[1].DisplayState.Contains("PRÓXIMO NA FILA") &&
    !operationalRows[0].IsNextAudio && !operationalRows[2].IsNextAudio,
    "destaque V27 indica o proximo audio da fila real, sem marcar TXT futuro");
Check(operationalRows[1].SelectionCaption.Contains("PONTO DE INSERÇÃO") &&
    operationalRows[2].SelectionCaption.Contains("BLOCO FUTURO"),
    "selecao distingue a fila carregada do bloco TXT futuro editavel");
var disabledBeforeNext = OperationalScheduleProjection.Create(null,
    [new QueueEntry { Id = "disabled", Enabled = false },
     new QueueEntry { Id = "enabled", Enabled = true }], []);
Check(disabledBeforeNext.Count == 2 && !disabledBeforeNext[0].IsNextAudio &&
    disabledBeforeNext[1].IsNextAudio &&
    disabledBeforeNext[0].DisplayState == "○ DESATIVADO",
    "primeiro audio desativado nao recebe destaque indevido de proximo");
var afterMidnightCard = new OperationalScheduleRow("after", "07", "08/11 00:05",
    "GRADE", "NORMAL", "M007", "Música após meia-noite", "PROGRAMADO", "", null, null);
Check(afterMidnightCard.DisplayTime == "00:05" &&
    afterMidnightCard.DisplayTimeDetail == "08/11" && !afterMidnightCard.CanEditQueue,
    "cartao preserva data e hora do dia seguinte sem criar fila separada");
var startedKey = TimelineExecutionProjection.RowKey(liveRows[0]);
TimelineExecutionProjection.Apply(liveRows, null, [queuedEntry],
    new HashSet<string>(StringComparer.OrdinalIgnoreCase) { startedKey });
Check(liveRows[0].ExecutionState == "JÁ TOCADO" &&
    liveRows[2].ExecutionState == "NA FILA", "faixa que entrou no AR e distinguida da fila");
var manualOnAir = new QueueEntry { Id = "manual-live", Title = "Vinheta avulsa" };
var afterManual = OperationalScheduleProjection.Create(manualOnAir, [queuedEntry], liveRows,
    new HashSet<string>(StringComparer.OrdinalIgnoreCase) { startedKey });
Check(afterManual.Count == 3 && afterManual[0].Source == "MANUAL" &&
    afterManual[0].State == "NO AR" && afterManual[1].State == "NA FILA" &&
    afterManual.All(row => row.PlannedItem != liveRows[0]),
    "grade unica inclui audio manual no AR sem duplicar audio que ja tocou");
var duplicatedBlock = edited with { Codes = "M002 M002" };
var duplicatedRows = PlannedAudioProjection.Create([duplicatedBlock])
    .Select(x => x with { Status = "SELECIONADO" }).ToArray();
var duplicateKey = ManualBatchPreparationPlanner.Key(duplicatedBlock);
var duplicateEntry1 = new QueueEntry { Id = "first", BlockKey = duplicateKey, Code = "M002" };
var duplicateEntry2 = new QueueEntry { Id = "second", BlockKey = duplicateKey, Code = "M002" };
TimelineExecutionProjection.Apply(duplicatedRows, duplicateEntry1, [duplicateEntry2]);
Check(duplicatedRows[0].ExecutionState == "TOCANDO AGORA" &&
    duplicatedRows[1].ExecutionState == "NA FILA",
    "codigos repetidos dentro do bloco nao recebem a mesma marcacao no AR");
TimelineExecutionProjection.Apply(duplicatedRows, new QueueEntry { Code = "M002" }, []);
Check(duplicatedRows.All(x => x.ExecutionState == "PROGRAMADO"),
    "audio manual sem chave do bloco nao vira falso indicador no AR");
var vhtEnter = new QueueEntry { Code = "VHT_ENTRADA", Title = "Abertura do comercial" };
var commercial = new QueueEntry { Code = "C014", Title = "Comercial disponível" };
var vhtExit = new QueueEntry { Code = "VHT_SAIDA", Title = "Saída do comercial" };
var missingCommercial = new BlockPreparation([], "C047: código não encontrado")
{
    PreviewItems = [vhtEnter, null, commercial, vhtExit],
    PreviewErrors = new Dictionary<int, string> { [1] = "C047: código não encontrado." }
};
var partialPlayable = MissingAudioBlockPolicy.Recover(missingCommercial);
Check(partialPlayable.IsReady && partialPlayable.Items.Count == 3 &&
    ReferenceEquals(partialPlayable.Items[0], vhtEnter) &&
    ReferenceEquals(partialPlayable.Items[1], commercial) &&
    ReferenceEquals(partialPlayable.Items[2], vhtExit) &&
    partialPlayable.PreviewErrors.Count == 1,
    "bloco comercial pula MP3 ausente sem trocar VHT ou ordem dos demais comerciais");
var missingAll = new BlockPreparation([], "C047: código não encontrado")
{
    PreviewItems = [null],
    PreviewErrors = new Dictionary<int, string> { [0] = "C047: código não encontrado." }
};
Check(!MissingAudioBlockPolicy.Recover(missingAll).IsReady,
    "bloco totalmente sem arquivos nao entra vazio na fila");
var failedTts = missingCommercial with
{
    PreviewErrors = new Dictionary<int, string>
    {
        [1] = "C047: código não encontrado.",
        [3] = "@TTS_A: áudio TTS ainda não foi preparado."
    }
};
Check(!MissingAudioBlockPolicy.Recover(failedTts).IsReady,
    "falha TTS nunca e escondida pelo salto de MP3 ausente");
var invalidGenre = missingCommercial with
{
    PreviewErrors = new Dictionary<int, string>
    {
        [1] = "C047: música não pode entrar no MAPA comercial."
    }
};
Check(!MissingAudioBlockPolicy.Recover(invalidGenre).IsReady,
    "regra de nao misturar musica e comercial continua obrigatoria");
var hourSlots = HourTimelineProjection.Create(
    new DateTime(2026, 11, 8, 7, 37, 0), draft.Blocks, projected);
Check(hourSlots.Count == 24 &&
    hourSlots[0].Start == new DateTime(2026, 11, 8, 7, 0, 0) &&
    hourSlots[23].End == new DateTime(2026, 11, 9, 7, 0, 0),
    "painel central sempre mostra exatamente 24 faixas horarias");
Check(hourSlots[1].GradeBlocks == 1 && hourSlots[1].MapBlocks == 1 &&
    hourSlots[1].AudioCount == 5 && hourSlots[1].PendingCount == 5 &&
    hourSlots[1].Status == "CONFERIR",
    "GRADE e MAPA da mesma hora sao consolidados sem perder pendencias");
Check(hourSlots[0].Status == "SEM PROGRAMAÇÃO" &&
    hourSlots[0].Items.Count == 0,
    "hora sem bloco aparece explicitamente, sem inventar audio");
var markedHours = HourTimelineProjection.Create(
    new DateTime(2026, 11, 8, 7, 37, 0), draft.Blocks,
    projected.Select(x => x with { Status = "SELECIONADO" }),
    [ManualBatchPreparationPlanner.Key(mapBlock)],
    [ManualBatchPreparationPlanner.Key(edited)]);
Check(markedHours[1].QueuedBlocks == 1 && markedHours[1].PreparedBlocks == 1 &&
    markedHours[1].Status == "NA FILA",
    "resumo horario diferencia bloco na fila de bloco preparado");
var midnightSlots = HourTimelineProjection.Create(
    new DateTime(2026, 11, 7, 23, 45, 0), [
        new PlannedTxtBlock(new DateTime(2026, 11, 7, 23, 55, 0),
            "23:55", "M001", "", "SABADO.txt", false),
        new PlannedTxtBlock(new DateTime(2026, 11, 8, 0, 5, 0),
            "00:05", "C001", "", "DOMINGO.txt", false) { Source = "MAPA" }
    ], []);
Check(midnightSlots[0].GradeBlocks == 1 &&
    midnightSlots[1].MapBlocks == 1 &&
    midnightSlots[1].Start.Date == new DateTime(2026, 11, 8) &&
    midnightSlots[23].Start.Date == new DateTime(2026, 11, 8),
    "24 blocos horarios atravessam meia-noite e preservam origem GRADE/MAPA");
var batchNow = new DateTime(2026, 11, 8, 8, 0, 0);
var batchHard = new PlannedTxtBlock(batchNow.AddMinutes(2), "08:02", "C001",
    "", "DOMINGO.txt", true) { Source = "MAPA" };
var batchMissing = new PlannedTxtBlock(batchNow.AddMinutes(5), "08:05", "MISSING",
    "", "DOMINGO.txt", false);
var batchDuplicate = new PlannedTxtBlock(batchNow.AddMinutes(7), "08:07", "M001",
    "", "DOMINGO.txt", false);
var batchReady1 = new PlannedTxtBlock(batchNow.AddMinutes(10), "08:10", "C002",
    "", "DOMINGO.txt", false) { Source = "MAPA" };
var batchReady2 = new PlannedTxtBlock(batchNow.AddMinutes(15), "08:15", "M002",
    "", "DOMINGO.txt", false);
var batchPlan = ManualBatchPreparationPlanner.Create(
    [batchHard, batchMissing, batchDuplicate, batchReady1, batchReady2],
    batchNow, [ManualBatchPreparationPlanner.Key(batchDuplicate)], [],
    block => block.Codes == "MISSING"
        ? new BlockPreparation([], "código pendente")
        : new BlockPreparation([new QueueEntry {
            Code = block.Codes, BlockKey = ManualBatchPreparationPlanner.Key(block)
        }], ""));
Check(batchPlan.Ready.Count == 2 && batchPlan.AudioCount == 2 &&
    ReferenceEquals(batchPlan.Ready[0].Block, batchReady1) &&
    ReferenceEquals(batchPlan.Ready[1].Block, batchReady2) &&
    batchPlan.Skipped.Count == 2,
    "lote manual pula horario rigido, pendencia e bloco ja preparado sem duplicar");
var oldManualSlot = new PlannedTxtBlock(batchNow.AddSeconds(-1), "07:59",
    "M001", "", "DOMINGO.txt", false);
var strictManualPlan = ManualBatchPreparationPlanner.Create(
    [batchReady2, oldManualSlot, batchReady1], batchNow, [], [],
    block => new BlockPreparation([new QueueEntry {
        Code = block.Codes, BlockKey = ManualBatchPreparationPlanner.Key(block)
    }], ""));
Check(strictManualPlan.Ready.Count == 2 &&
    strictManualPlan.Ready.All(item => item.Block.ScheduledAt >= batchNow) &&
    strictManualPlan.Ready[0].Items[0].ValidUntil == batchReady2.ScheduledAt &&
    strictManualPlan.Ready[1].Items[0].ValidUntil == batchReady2.ScheduledAt.AddHours(1),
    "lote manual rejeita qualquer bloco vencido e calcula encerramento na proxima faixa");
var batchCapacity = ManualBatchPreparationPlanner.Create(
    [batchReady1 with { Codes = "C002 C003" }, batchReady2],
    batchNow, [], Enumerable.Range(0, 11).Select(_ => new QueueEntry()).ToArray(),
    block => new BlockPreparation([new QueueEntry {
        BlockKey = ManualBatchPreparationPlanner.Key(block)
    }], ""));
Check(batchCapacity.Ready.Count == 1 &&
    ReferenceEquals(batchCapacity.Ready[0].Block, batchReady2) &&
    batchCapacity.AudioCount == 1 && batchCapacity.Skipped.Count == 1,
    "lote manual preserva limite de doze itens sem inserir bloco parcial");
var batchQueued = ManualBatchPreparationPlanner.Create(
    [batchReady1, batchReady2], batchNow, [],
    [new QueueEntry { BlockKey = ManualBatchPreparationPlanner.Key(batchReady1).ToLowerInvariant() }],
    block => new BlockPreparation([new QueueEntry {
        BlockKey = ManualBatchPreparationPlanner.Key(block)
    }], ""));
Check(batchQueued.Ready.Count == 1 &&
    ReferenceEquals(batchQueued.Ready[0].Block, batchReady2),
    "lote manual nao duplica bloco ja presente na fila, mesmo com caixa diferente");
Check(BlockPreparationCapacity.ExpectedItems("C000, C001 @TTS_CHAMADA") == 3 &&
    BlockPreparationCapacity.CanRequest(8, 1, "C000 C001 @TTS_CHAMADA") &&
    !BlockPreparationCapacity.CanRequest(10, 1, "C000 C001 @TTS_CHAMADA") &&
    !BlockPreparationCapacity.CanRequest(0, 2, "C000"),
    "alimentador confere capacidade antes de chamar a API TTS");
Check(AutomaticFeederCapacityPolicy.Check("C000, C001 @TTS_CHAMADA", 9) ==
        AutomaticFeederCapacityStatus.Ready &&
    AutomaticFeederCapacityPolicy.Check("C000, C001 @TTS_CHAMADA", 10) ==
        AutomaticFeederCapacityStatus.WaitForSpace &&
    AutomaticFeederCapacityPolicy.Check("C000 C001", 11) ==
        AutomaticFeederCapacityStatus.WaitForSpace &&
    AutomaticFeederCapacityPolicy.Check("  ", 0) ==
        AutomaticFeederCapacityStatus.Empty &&
    AutomaticFeederCapacityPolicy.Check(string.Join(" ", Enumerable.Repeat("C000", 13)), 0) ==
        AutomaticFeederCapacityStatus.PermanentlyOversized &&
    AutomaticFeederCapacityPolicy.Check("C000 C001", 11) ==
        AutomaticFeederCapacityStatus.WaitForSpace &&
    AutomaticFeederCapacityPolicy.Check("C000 C001", 8) ==
        AutomaticFeederCapacityStatus.Ready,
    "alimentador espera vagas sem gastar TTS nem passar bloco posterior na frente");
Check(AutomaticFeederCapacityPolicy.Check(1, 11) ==
        AutomaticFeederCapacityStatus.Ready &&
    AutomaticFeederCapacityPolicy.Check(2, 11) ==
        AutomaticFeederCapacityStatus.WaitForSpace &&
    AutomaticFeederCapacityPolicy.Check(13, 0) ==
        AutomaticFeederCapacityStatus.PermanentlyOversized &&
    AutomaticFeederCapacityPolicy.Check(0, 0) ==
        AutomaticFeederCapacityStatus.Empty,
    "reserva da fila aceita quantidade de audios reais apos preflight, nao placeholders ausentes");
Check(AutomaticFeederCapacityPolicy.ShouldRefill(0) &&
    AutomaticFeederCapacityPolicy.ShouldRefill(3) &&
    !AutomaticFeederCapacityPolicy.ShouldRefill(4) &&
    !AutomaticFeederCapacityPolicy.ShouldRefill(12),
    "proxima leitura da GRADE e MAPA inicia com tres ou menos audios pendentes");
var deadlineAt = new DateTime(2026, 11, 7, 14, 0, 0);
Check(HardDeadlinePolicy.Check(deadlineAt, deadlineAt.AddMilliseconds(-1)) ==
        HardDeadlineState.Early &&
    HardDeadlinePolicy.Check(deadlineAt, deadlineAt) == HardDeadlineState.OnTime &&
    HardDeadlinePolicy.Check(deadlineAt, deadlineAt.AddSeconds(8)) ==
        HardDeadlineState.OnTime &&
    HardDeadlinePolicy.Check(deadlineAt, deadlineAt.AddMilliseconds(8001)) ==
        HardDeadlineState.Missed &&
    HardDeadlinePolicy.Check(deadlineAt, deadlineAt.AddSeconds(1),
        TimeSpan.Zero) == HardDeadlineState.Missed,
    "relogio rigido nunca dispara antes da hora nem apos a janela de tolerancia");
var admissionKey = "MAPA|2026-11-07T14:00|SABADO.txt";
var earlierKey = "GRADE|2026-11-07T13:45|SABADO.txt";
var newCommercials = new[] {
    new QueueEntry { BlockKey = admissionKey },
    new QueueEntry { BlockKey = admissionKey }
};
var tenQueued = Enumerable.Range(0, 10)
    .Select(i => new QueueEntry { BlockKey = $"{earlierKey}|{i}" }).ToArray();
var elevenQueued = Enumerable.Range(0, 11)
    .Select(i => new QueueEntry { BlockKey = $"{earlierKey}|{i}" }).ToArray();
Check(AtomicQueueAdmissionPolicy.CanAppend(tenQueued, newCommercials, admissionKey) &&
    !AtomicQueueAdmissionPolicy.CanAppend(elevenQueued, newCommercials, admissionKey) &&
    !AtomicQueueAdmissionPolicy.CanAppend([], newCommercials, admissionKey,
        admissionKey.ToLowerInvariant()) &&
    !AtomicQueueAdmissionPolicy.CanAppend(
        [new QueueEntry { BlockKey = admissionKey.ToLowerInvariant() }],
        newCommercials, admissionKey) &&
    !AtomicQueueAdmissionPolicy.ValidBlock(
        [new QueueEntry { BlockKey = earlierKey }], admissionKey) &&
    !AtomicQueueAdmissionPolicy.ValidBlock(
        Enumerable.Repeat(new QueueEntry { BlockKey = admissionKey }, 13).ToArray(),
        admissionKey) &&
    AtomicQueueAdmissionPolicy.ValidBlock(newCommercials, admissionKey),
    "motor admite bloco inteiro de GRADE/MAPA de forma atomica e impede duplicidade e excesso");
var commercialGroup = new CommercialGroup("C123", "Loja exemplo", true,
    "2026-11-01", "2026-11-30", [
        new CommercialGroupItem("track1", "", true, "", ""),
        new CommercialGroupItem("track2", "", true, "2026-11-09", "")
    ]);
Check(CommercialGroupSelector.Eligible(commercialGroup, planDay).Count == 1 &&
    CommercialGroupSelector.Eligible(commercialGroup, planDay.AddDays(2)).Count == 2 &&
    CommercialGroupSelector.Eligible(commercialGroup, planDay.AddMonths(1)).Count == 0,
    "grupo comercial respeita validade de campanha e audio");
Check(CommercialGroupSelector.RotationIndex("C123", planDay, 2) !=
    CommercialGroupSelector.RotationIndex("C123", planDay.AddMinutes(1), 2),
    "rodizio comercial muda em horarios consecutivos");
var testRoot = Path.Combine(Path.GetTempPath(), "CatarinaNativeSmoke_" + Guid.NewGuid().ToString("N"));
try
{
    Directory.CreateDirectory(testRoot);
    var mapDir = Path.Combine(testRoot, "MAPA");
    var commercialsDir = Path.Combine(testRoot, "COMERCIAIS");
    var musicDir = Path.Combine(testRoot, "MUSICAS");
    var vinhetaDir = Path.Combine(testRoot, "VINHETAS_CANTADAS");
    Directory.CreateDirectory(mapDir);
    Directory.CreateDirectory(commercialsDir);
    Directory.CreateDirectory(musicDir);
    Directory.CreateDirectory(vinhetaDir);
    var gradeDir = Path.Combine(testRoot, "GRADE");
    Directory.CreateDirectory(gradeDir);
    var tuesday = new DateTime(2026, 11, 10, 7, 0, 0);
    File.WriteAllText(Path.Combine(gradeDir, "TERÇA-FEIRA.txt"),
        "[TERÇA-FEIRA]\n08:00 M001 M002\n");
    File.WriteAllText(Path.Combine(mapDir, "SEMANA.txt"), "08:15 C000\n");
    var detected = PlanFolderDiscovery.Find([testRoot]);
    Check(detected.Grade == gradeDir && detected.Mapa == mapDir,
        "inicio encontra automaticamente GRADE e MAPA ao lado da pasta de musicas");
    Check(ReadOnlyTxtPlanReader.Read24Hours(gradeDir, tuesday).Single().Start == "08:00",
        "GRADE reconhece nome e secao com acento e sufixo -FEIRA");
    Check(ReadOnlyTxtPlanReader.Read24Hours(mapDir, tuesday, "MAPA").Single().Start == "08:15",
        "MAPA reconhece modelo SEMANA.txt de segunda a sexta");
    var independentOk = ReadOnlyTxtPlanReader.ReadStationSources(gradeDir, mapDir, tuesday);
    Check(independentOk.Errors.Count == 0 && independentOk.Blocks.Count == 2 &&
        independentOk.Blocks[0].Source == "GRADE" &&
        independentOk.Blocks[1].Source == "MAPA",
        "leitura conjunta une GRADE e MAPA na ordem real sem falhas");
    var missingMap = Path.Combine(testRoot, "MAPA_DESCONECTADO");
    var missingMapPlan = ReadOnlyTxtPlanReader.ReadStationSources(gradeDir, missingMap, tuesday);
    var optionalMapPlan = ReadOnlyTxtPlanReader.ReadStationSources(gradeDir, "", tuesday);
    Check(missingMapPlan.Blocks.Count == 1 && missingMapPlan.Blocks[0].Source == "GRADE" &&
        missingMapPlan.Errors.Count == 1 && missingMapPlan.Errors[0].StartsWith("MAPA:") &&
        optionalMapPlan.Blocks.Count == 1 && optionalMapPlan.Errors.Count == 0,
        "pasta MAPA configurada e desconectada gera alerta; fonte nao cadastrada e opcional");
    var invalidGradeDir = Path.Combine(testRoot, "GRADE_ERRO");
    Directory.CreateDirectory(invalidGradeDir);
    File.WriteAllText(Path.Combine(invalidGradeDir, "TERÇA-FEIRA.txt"), "99:00 M001\n");
    var partialStation = ReadOnlyTxtPlanReader.ReadStationSources(invalidGradeDir, mapDir, tuesday);
    Check(partialStation.Blocks.Count == 1 && partialStation.Blocks[0].Source == "MAPA" &&
        partialStation.Errors.Count == 1 && partialStation.Errors[0].StartsWith("GRADE:"),
        "GRADE com TXT invalido nao apaga comerciais validos do MAPA e gera alerta de origem");
    var invalidMapDir = Path.Combine(testRoot, "MAPA_ERRO");
    Directory.CreateDirectory(invalidMapDir);
    File.WriteAllText(Path.Combine(invalidMapDir, "SEMANA.txt"),
        "08:15 C000\n08:15 C011\n");
    var inversePartial = ReadOnlyTxtPlanReader.ReadStationSources(gradeDir, invalidMapDir, tuesday);
    Check(inversePartial.Blocks.Count == 1 && inversePartial.Blocks[0].Source == "GRADE" &&
        inversePartial.Errors.Count >= 1 &&
        inversePartial.Errors.All(e => e.StartsWith("MAPA:")),
        "MAPA com horario repetido nao interrompe leitura da GRADE musical");
    // Full station window: the files may be named GRADE.txt / MAPA.txt
    // instead of one TXT per weekday, and both must survive midnight.
    var genericGradeDir = Path.Combine(testRoot, "GRADE_GERAL");
    var genericMapDir = Path.Combine(testRoot, "MAPA_GERAL");
    Directory.CreateDirectory(genericGradeDir);
    Directory.CreateDirectory(genericMapDir);
    File.WriteAllText(Path.Combine(genericGradeDir, "GRADE.txt"),
        "[SABADO]\n23:55 M001\n[DOMINGO]\n00:00 M002\n00:20 M003\n");
    File.WriteAllText(Path.Combine(genericMapDir, "MAPA.txt"),
        "[SABADO]\n23:57 C010\n[DOMINGO]\n!00:00 C000\n00:15 C011\n");
    var bridgeStart = new DateTime(2026, 11, 7, 23, 50, 0);
    var generalGrade = ReadOnlyTxtPlanReader.Read24Hours(genericGradeDir, bridgeStart, "GRADE");
    var generalMap = ReadOnlyTxtPlanReader.Read24Hours(genericMapDir, bridgeStart, "MAPA");
    var combinedStationPlan = generalGrade.Concat(generalMap)
        .OrderBy(block => block.ScheduledAt)
        .ThenBy(block => block.Source == "MAPA" ? 0 : 1).ToArray();
    Check(generalGrade.Count == 3 && generalMap.Count == 3 &&
        combinedStationPlan.Length == 6 &&
        combinedStationPlan[0].Codes == "M001" &&
        combinedStationPlan[1].Codes == "C010" &&
        combinedStationPlan[2].Codes == "C000" && combinedStationPlan[2].HardStart &&
        combinedStationPlan[3].Codes == "M002" &&
        combinedStationPlan[4].Codes == "C011" &&
        combinedStationPlan[5].Codes == "M003" &&
        combinedStationPlan[2].ScheduledAt.Date == bridgeStart.Date.AddDays(1),
        "GRADE.txt e MAPA.txt mantem musicas, comerciais e corte rigido ao virar meia-noite");
    var bridgeHours = HourTimelineProjection.Create(bridgeStart, combinedStationPlan,
        PlannedAudioProjection.Create(combinedStationPlan));
    Check(bridgeHours.Count == 24 &&
        bridgeHours[0].Start == new DateTime(2026, 11, 7, 23, 0, 0) &&
        bridgeHours[0].GradeBlocks == 1 && bridgeHours[0].MapBlocks == 1 &&
        bridgeHours[1].Start == new DateTime(2026, 11, 8, 0, 0, 0) &&
        bridgeHours[1].GradeBlocks == 2 && bridgeHours[1].MapBlocks == 2 &&
        bridgeHours[2].Status == "SEM PROGRAMAÇÃO",
        "painel de 24 horas preserva origem, ordem e horas vazias apos meia-noite");
    var partialMidnightDir = Path.Combine(testRoot, "GRADE_MEIA_NOITE_COM_ERRO");
    Directory.CreateDirectory(partialMidnightDir);
    File.WriteAllText(Path.Combine(partialMidnightDir, "GRADE.txt"),
        "[SABADO]\n23:55 M001\n[DOMINGO]\n99:99 M002\n");
    var partialMidnight = ReadOnlyTxtPlanReader.ReadStationSources(
        partialMidnightDir, genericMapDir, bridgeStart);
    Check(partialMidnight.Blocks.Count == 4 &&
        partialMidnight.Blocks.Any(b => b.Source == "GRADE" && b.Start == "23:55") &&
        partialMidnight.Blocks.Count(b => b.Source == "MAPA") == 3 &&
        partialMidnight.Errors.Count == 1 &&
        partialMidnight.Errors[0].StartsWith("GRADE: 08/11"),
        "erro no TXT de domingo nao apaga grade de sabado nem mapa valido apos meia-noite");
    File.WriteAllText(Path.Combine(genericGradeDir, "08-11-2026.txt"), "01:00 M004\n");
    var specialSunday = ReadOnlyTxtPlanReader.Read24Hours(genericGradeDir, bridgeStart);
    Check(specialSunday.Count == 2 && specialSunday[0].Codes == "M001" &&
        specialSunday[1].Codes == "M004" && specialSunday[1].Start == "01:00",
        "data especifica substitui apenas o domingo, mantendo o sabado de GRADE.txt");
    var genericWeekDir = Path.Combine(testRoot, "GRADE_SEMANA");
    Directory.CreateDirectory(genericWeekDir);
    File.WriteAllText(Path.Combine(genericWeekDir, "SEMANA.txt"),
        "[TERÇA-FEIRA]\n08:30 M022\n");
    Check(ReadOnlyTxtPlanReader.Read24Hours(genericWeekDir, tuesday).Single().Codes == "M022",
        "GRADE encontra SEMANA.txt para o dia util quando nao existe arquivo especifico");
    var gradeAnsiDir = Path.Combine(testRoot, "GRADE_ANSI");
    Directory.CreateDirectory(gradeAnsiDir);
    File.WriteAllBytes(Path.Combine(gradeAnsiDir, "TERÇA-FEIRA.txt"),
        System.Text.Encoding.Latin1.GetBytes("[TERÇA-FEIRA]\r\n08:35 VHT MUSIC # PROGRAMA: Acórda Catarina\r\n"));
    var ansiBlock = ReadOnlyTxtPlanReader.Read24Hours(gradeAnsiDir, tuesday).Single();
    Check(ansiBlock.Start == "08:35" && ansiBlock.Program == "Acórda Catarina" &&
        ansiBlock.Codes == "VHT MUSIC",
        "TXT antigo salvo como ANSI e acentos em nome, secao e programa nao bloqueia leitura");
    var gradeProgramDir = Path.Combine(testRoot, "GRADE_PROGRAMAS");
    Directory.CreateDirectory(gradeProgramDir);
    File.WriteAllText(Path.Combine(gradeProgramDir, "TERÇA-FEIRA.txt"),
        "# PROGRAMA: BOM DIA 87\n[TERÇA-FEIRA]\n" +
        "08:00 VHT MUSIC\n08:10 VHT MUSIC # PROGRAMA: CATARINA ESPORTES\n" +
        "08:20 VHT MUSIC\n# PROGRAMA: CHEGA MAIS\n09:00 VHT MUSIC\n");
    var programBlocks = ReadOnlyTxtPlanReader.Read24Hours(gradeProgramDir, tuesday);
    Check(programBlocks.Count == 4 && programBlocks[0].Program == "BOM DIA 87" &&
        programBlocks[1].Program == "CATARINA ESPORTES" &&
        programBlocks[2].Program == "BOM DIA 87" &&
        programBlocks[3].Program == "CHEGA MAIS",
        "cabecalho PROGRAMA persiste e comentario inline muda apenas um bloco");
    File.WriteAllText(Path.Combine(gradeDir, "10-11-2026.txt"), "09:00 M003\n");
    Check(ReadOnlyTxtPlanReader.Read24Hours(gradeDir, tuesday).Single().Start == "09:00",
        "arquivo de data exata tem prioridade sobre o nome do dia da semana");
    File.WriteAllText(Path.Combine(gradeDir, "10-11-2026.txt"), "09:00 M003\n09:00 M004\n");
    var duplicateRejected = false;
    try { ReadOnlyTxtPlanReader.Read24Hours(gradeDir, tuesday); }
    catch (FormatException ex) { duplicateRejected = ex.Message.Contains("repetido"); }
    Check(duplicateRejected, "grade rejeita dois blocos do mesmo dia no mesmo minuto");
    var fallbackAd = Path.Combine(commercialsDir, "C000_CEPRAG_PIX.mp3");
    var variantAdA = Path.Combine(commercialsDir, "C053-A_APOIO.mp3");
    var variantAdB = Path.Combine(commercialsDir, "C053-B_APOIO.mp3");
    var manuallyLinkedOpening = Path.Combine(vinhetaDir, "VINHETA_ABERTURA_CULTURAL.mp3");
    var ad1 = Path.Combine(commercialsDir, "spot_um.mp3");
    var ad2 = Path.Combine(commercialsDir, "spot_dois.mp3");
    foreach (var f in new[] { fallbackAd, variantAdA, variantAdB,
                 manuallyLinkedOpening, ad1, ad2 })
        File.WriteAllBytes(f, [1, 2, 3, 4]);
    foreach (var f in new[] { "MUSICA_A.mp3", "MUSICA_B.mp3", "MUSICA_C.mp3" })
        File.WriteAllBytes(Path.Combine(musicDir, f), [1, 2, 3, 4]);
    foreach (var f in new[] { "VINHETA_1.mp3", "VINHETA_2.mp3", "VINHETA_3.mp3" })
        File.WriteAllBytes(Path.Combine(vinhetaDir, f), [1, 2, 3, 4]);
    var codeFile = Path.Combine(testRoot, "cadastro.json");
    var jsonPath1 = JsonSerializer.Serialize(ad1);
    var jsonPath2 = JsonSerializer.Serialize(ad2);
    var jsonStalePath = JsonSerializer.Serialize(Path.Combine(testRoot, "ANTIGOS", "C053.mp3"));
    var jsonLinkedOpening = JsonSerializer.Serialize(manuallyLinkedOpening);
    var jsonVinhetaFolder = JsonSerializer.Serialize(vinhetaDir);
    File.WriteAllText(codeFile, $$"""
    {"tracks":[
       {"id":"track1","code":"C901","title":"Versão 1","kind":"commercial","path":{{jsonPath1}}},
       {"id":"track2","code":"C902","title":"Versão 2","kind":"commercial","path":{{jsonPath2}}},
       {"id":"antigo","code":"C053","title":"Cadastro desatualizado","kind":"music","path":{{jsonStalePath}}},
       {"id":"cultural","code":"APOIOCULT","title":"Abertura cultural vinculada pelo operador","kind":"jingle","path":{{jsonLinkedOpening}}}
    ],"audioFolders":[
       {"id":"pasta7","code":"P007","name":"Vinhetas cantadas","kind":"jingle",
        "path":{{jsonVinhetaFolder}},"recursive":false}
    ],"commercialGroups":[
       {"id":"grupo123","code":"C123","name":"Cliente exemplo","enabled":true,
        "from":"2026-11-01","until":"2026-11-30",
        "items":[{"id":"um","trackId":"track1","enabled":true},
                 {"id":"dois","trackId":"track2","enabled":true,"from":"2026-11-09"}]}
    ]}
    """);
    var catalog = LegacyCatalogReader.Load(codeFile, mapDir, musicDir);
    var catalogCache = new CatalogSnapshotCache();
    var cachedCatalog = catalogCache.Get(codeFile, mapDir, musicDir, tuesday);
    Check(ReferenceEquals(cachedCatalog, catalogCache.Get(codeFile, mapDir, musicDir,
        tuesday.AddSeconds(12))), "releitura TXT de 12s reaproveita catalogo pesado");
    Check(!ReferenceEquals(cachedCatalog, catalogCache.Get(codeFile, mapDir, musicDir,
        tuesday.AddSeconds(46))), "catalogo atualiza apos validade do cache");
    catalogCache.Invalidate();
    Check(!ReferenceEquals(cachedCatalog, catalogCache.Get(codeFile, mapDir, musicDir,
        tuesday.AddSeconds(12))), "operador pode forcar nova leitura do cadastro");
    var autoBlock = gradeBlock with { Codes = "VHT MUSIC VHT MUSIC VHT MUSIC" };
    var autoReady = catalog.PrepareTestBlock(autoBlock);
    Check(autoReady.IsReady && autoReady.Items.Count == 6 &&
        autoReady.Items.Where(x => x.Code == "VHT").All(x => x.Kind == "jingle") &&
        autoReady.Items.Where(x => x.Code == "MUSIC").All(x => x.Kind == "music") &&
        autoReady.Items.Where(x => x.Code == "VHT").Select(x => x.Path).Distinct().Count() == 3 &&
        autoReady.Items.Where(x => x.Code == "MUSIC").Select(x => x.Path).Distinct().Count() == 3,
        "atalhos VHT MUSIC geram vinhetas e musicas reais, sem repeticoes no bloco");
    Check(catalog.Resolve(autoBlock.Codes).Missing == 0 &&
        autoReady.Items.Select(x => x.Path).SequenceEqual(
            catalog.PrepareTestBlock(autoBlock).Items.Select(x => x.Path)),
        "preview deixa de acusar VHT MUSIC como ausentes e escolha nao muda ao reabrir");
    var autoPreview = PlannedAudioProjection.Create([autoBlock], catalog.Resolve,
        b => catalog.PrepareTestBlock(b, allowHardStart: true));
    Check(autoPreview.Count == 6 && autoPreview.All(x => x.Status == "SELECIONADO") &&
        autoPreview.All(x => !x.Description.Contains("seleção automática", StringComparison.OrdinalIgnoreCase)),
        "timeline de 24 horas mostra nomes reais dos audios VHT MUSIC selecionados");
    Check(autoPreview.All(x => x.CanPreview &&
        File.Exists(x.AudioPath) && x.AudioFileName == Path.GetFileName(x.AudioPath)),
        "pre-escuta da timeline usa caminho concreto ja resolvido no cadastro");
    var partialBlock = autoBlock with { Codes = "VHT CODIGO_INEXISTENTE MUSIC" };
    var partialPreparation = catalog.PrepareTestBlock(partialBlock);
    var partialPreview = PlannedAudioProjection.Create([partialBlock], catalog.Resolve,
        b => catalog.PrepareTestBlock(b, allowHardStart: true));
    Check(!partialPreparation.IsReady && partialPreparation.Items.Count == 0 &&
        partialPreparation.PreviewItems.Count == 3 &&
        partialPreparation.PreviewItems[0] is not null &&
        partialPreparation.PreviewItems[1] is null &&
        partialPreparation.PreviewItems[2] is not null &&
        partialPreparation.PreviewErrors[1].Contains("não encontrado") &&
        partialPreview.Select(x => x.Status).SequenceEqual(["RESOLVIDO", "PENDENTE", "RESOLVIDO"]) &&
        partialPreview[0].Description == partialPreparation.PreviewItems[0]!.Title &&
        partialPreview[2].Description == partialPreparation.PreviewItems[2]!.Title,
        "preview destaca codigo pendente sem esconder musicas resolvidas ou enfileirar bloco parcial");
    Check(partialPreview[0].CanPreview && !partialPreview[1].CanPreview &&
        partialPreview[1].AudioPath == "" && partialPreview[2].CanPreview,
        "pre-escuta bloqueia codigo pendente sem bloquear os audios saudaveis do mesmo bloco");
    var realRecovered = MissingAudioBlockPolicy.Recover(partialPreparation);
    Check(realRecovered.IsReady && realRecovered.Items.Count == 2 &&
        realRecovered.Items[0].Code == "VHT" && realRecovered.Items[1].Code == "MUSIC" &&
        realRecovered.PreviewErrors.Count == 1,
        "preparacao real pula apenas codigo ausente e preserva ordem das referencias validas");
    var mapWithMusic = autoBlock with { Source = "MAPA", Codes = "MUSIC" };
    Check(!catalog.PrepareTestBlock(mapWithMusic).IsReady,
        "MUSIC automatico nunca entra em um bloco MAPA comercial");
    Check(catalog.PrepareTestBlock(autoBlock with { Codes = "P007 P007" }).Items.Count == 2 &&
        catalog.PrepareTestBlock(autoBlock with { Codes = "P007 P007" }).Items
            .Select(x => x.Path).Distinct().Count() == 2,
        "codigos de pasta Pxxx escolhem vinhetas sem repetir no mesmo bloco");
    var fallbackBlock = new PlannedTxtBlock(planDay, "08:00", "C000", "", "DOMINGO.txt", false)
        { Source = "MAPA" };
    Check(catalog.PrepareTestBlock(fallbackBlock).Items.Single().Path == fallbackAd,
        "MAPA localiza C000 por arquivo comercial quando nao consta no cadastro");
    var variantBlock = fallbackBlock with { Codes = "C053-A C053-B" };
    var variantPrepared = catalog.PrepareTestBlock(variantBlock);
    var baseVariant = catalog.PrepareTestBlock(fallbackBlock with { Codes = "C053" });
    Check(variantPrepared.IsReady && variantPrepared.Items.Count == 2 &&
        variantPrepared.Items[0].Code == "C053-A" &&
        variantPrepared.Items[0].Path == variantAdA &&
        variantPrepared.Items[1].Code == "C053-B" &&
        variantPrepared.Items[1].Path == variantAdB &&
        catalog.Resolve("C053-A").Missing == 0 &&
        baseVariant.IsReady && baseVariant.Items.Count == 1 &&
        new[] { variantAdA, variantAdB }.Contains(baseVariant.Items[0].Path),
        "MAPA resolve C053-A e C053-B por arquivo sem perder o codigo-base C053");
    Check(LegacyCatalogReader.Load(codeFile, mapDir, musicDir)
            .PrepareTestBlock(fallbackBlock with { Codes = "C053" }).Items.Single().Path ==
            baseVariant.Items.Single().Path,
        "rodizio por codigo-base e estavel ao atualizar o cache do cadastro");
    Check(baseVariant.IsReady &&
        new[] { variantAdA, variantAdB }.Contains(baseVariant.Items.Single().Path),
        "MAPA usa comercial real C053 mesmo com cadastro antigo apontando para arquivo inexistente");
    var mapManual = fallbackBlock with { Codes = "APOIOCULT" };
    Check(catalog.PrepareTestBlock(mapManual).IsReady &&
        catalog.PrepareTestBlock(mapManual).Items.Single().Path == manuallyLinkedOpening &&
        catalog.Resolve("APOIOCULT").Missing == 0,
        "MAPA respeita o vinculo manual entre codigo e arquivo real no cadastro");
    var mapNotLinked = fallbackBlock with { Codes = "APOIOSAIDA SINALDAHORA HORACC SPOTS" };
    var notLinked = catalog.PrepareTestBlock(mapNotLinked);
    Check(!notLinked.IsReady && notLinked.PreviewErrors.Count == 4 &&
        catalog.Resolve(mapNotLinked.Codes).Missing == 4 &&
        notLinked.Items.Count == 0,
        "codigos ainda sem associacao manual permanecem pendentes e nao inventam audio");
    var sparseCommercials = fallbackBlock with
    {
        Codes = "C000 " + string.Join(" ", Enumerable.Repeat("C999", 12))
    };
    var sparsePreflight = catalog.PrepareTestBlock(sparseCommercials);
    var playableSlots = sparsePreflight.PreviewItems.Count(x => x is not null);
    Check(!sparsePreflight.IsReady &&
        MissingAudioBlockPolicy.HasOnlyMissingAudio(sparsePreflight) &&
        playableSlots == 1 &&
        AutomaticFeederCapacityPolicy.Check(sparseCommercials.Codes, 11) ==
            AutomaticFeederCapacityStatus.PermanentlyOversized &&
        AutomaticFeederCapacityPolicy.Check(playableSlots, 11) ==
            AutomaticFeederCapacityStatus.Ready,
        "MAPA com 12 codigos ausentes e um comercial real nao e descartado por limite ficticio de fila");
    var hardPartial = fallbackBlock with { HardStart = true,
        Codes = "C000 APOIOSAIDA C053-A" };
    var hardUnrecovered = catalog.PrepareTestBlock(hardPartial, allowHardStart: true);
    var hardRecovered = MissingAudioBlockPolicy.Recover(hardUnrecovered);
    Check(!hardUnrecovered.IsReady && hardRecovered.IsReady &&
        hardRecovered.Items.Count == 2 &&
        hardRecovered.Items[0].Path == fallbackAd &&
        hardRecovered.Items[1].Path == variantAdA &&
        hardRecovered.PreviewErrors.Count == 1 &&
        hardRecovered.PreviewErrors.ContainsKey(1),
        "horario rigido do MAPA preserva dois comerciais validos e ignora apenas codigo ausente");
    var hardAllMissing = catalog.PrepareTestBlock(hardPartial with
    {
        Codes = "APOIOSAIDA SINALDAHORA"
    }, allowHardStart: true);
    Check(!MissingAudioBlockPolicy.Recover(hardAllMissing).IsReady,
        "horario rigido nao dispara bloco sem qualquer arquivo real");
    var hardInvalidClock = catalog.PrepareTestBlock(hardPartial with
    {
        Codes = "C000 +HC"
    }, allowHardStart: true);
    Check(!MissingAudioBlockPolicy.Recover(hardInvalidClock).IsReady,
        "falha na hora certa nao e escondida por recuperacao de comerciais ausentes");
    // Real stations can move their acervo to a network disk while keeping
    // GRADE/MAPA elsewhere. Respect paths explicitly saved in roots[].
    var remoteRoot = Path.Combine(testRoot, "ACERVO_OPERADOR");
    var customMusic = Path.Combine(remoteRoot, "MUSICAL_PERSONALIZADO");
    var customJingles = Path.Combine(remoteRoot, "VINHETAS_PERSONALIZADAS");
    var customAds = Path.Combine(remoteRoot, "ANUNCIANTES_PERSONALIZADOS");
    foreach (var path in new[] { customMusic, customJingles, customAds })
        Directory.CreateDirectory(path);
    var customSong = Path.Combine(customMusic, "MUSICA_OPERADOR.mp3");
    var customVinheta = Path.Combine(customJingles, "VINHETA_OPERADOR.wav");
    var customCommercial = Path.Combine(customAds, "C004_ANUNCIANTE.mp3");
    foreach (var path in new[] { customSong, customVinheta, customCommercial })
        File.WriteAllBytes(path, [1, 2, 3, 4]);
    var badGradeAudio = Path.Combine(gradeDir, "NAO_E_MUSICA.mp3");
    File.WriteAllBytes(badGradeAudio, [1, 2, 3, 4]);
    var customCatalogFile = Path.Combine(testRoot, "cadastro_roots.json");
    File.WriteAllText(customCatalogFile, $$"""
    {"roots":[
      {"name":"Acervo musical","kind":"music","path":{{JsonSerializer.Serialize(customMusic)}}},
      {"name":"Vinhetas do estúdio","kind":"jingle","path":{{JsonSerializer.Serialize(customJingles)}}},
      {"name":"Comerciais dos clientes","kind":"commercial","path":{{JsonSerializer.Serialize(customAds)}}},
      {"name":"GRADE · TXT","kind":"music","path":{{JsonSerializer.Serialize(gradeDir)}}}
    ]}
    """);
    var customCatalog = LegacyCatalogReader.Load(customCatalogFile);
    var customSelection = customCatalog.PrepareTestBlock(autoBlock with { Codes = "VHT MUSIC" });
    Check(customSelection.IsReady && customSelection.Items[0].Path == customVinheta &&
        customSelection.Items[1].Path == customSong &&
        customSelection.Items.All(x => x.Path != badGradeAudio),
        "VHT MUSIC usam pastas personalizadas registradas no cadastro, sem ler GRADE como audio");
    Check(customCatalog.PrepareTestBlock(fallbackBlock with { Codes = "C004" })
            .Items.Single().Path == customCommercial,
        "MAPA encontra comerciais Cxxx em pasta personalizada do cadastro");
    // Radio library can be on a separate drive/UNC root from the TXT folder.
    // A user-selected music folder should reveal its sibling COMERCIAIS,
    // without guessing arbitrary paths or searching the whole disk.
    var splitRoot = Path.Combine(testRoot, "ACERVO_DISCO_SEPARADO");
    var splitMusic = Path.Combine(splitRoot, "MUSICAS");
    var splitCommercials = Path.Combine(splitRoot, "COMERCIAIS");
    var splitMapa = Path.Combine(testRoot, "PASTA_TXT_SEPARADA", "MAPA");
    foreach (var folder in new[] { splitMusic, splitCommercials, splitMapa })
        Directory.CreateDirectory(folder);
    var splitAd = Path.Combine(splitCommercials, "C090_COMERCIAL_LAN.mp3");
    File.WriteAllBytes(splitAd, [1, 2, 3, 4]);
    var separateLibraryCatalog = LegacyCatalogReader.Load(codeFile, splitMapa, splitMusic);
    var separateMapBlock = fallbackBlock with { Codes = "C090" };
    Check(separateLibraryCatalog.PrepareTestBlock(separateMapBlock).Items.Single().Path == splitAd &&
        LegacyCatalogReader.Load(codeFile, splitMapa, splitCommercials)
            .PrepareTestBlock(separateMapBlock).Items.Single().Path == splitAd,
        "MAPA separado da biblioteca localiza comercial na pasta irma ou escolhida diretamente");
    var oldRoot = Path.Combine(testRoot, "LAYOUT_ANTIGO");
    var oldMap = Path.Combine(oldRoot, "MAPA");
    var oldMusic = Path.Combine(oldRoot, "Audios", "Musicas");
    var oldJingles = Path.Combine(oldRoot, "Audios", "Vinhetas");
    var oldAds = Path.Combine(oldRoot, "Audios", "Comerciais");
    foreach (var folder in new[] { oldMap, oldMusic, oldJingles, oldAds })
        Directory.CreateDirectory(folder);
    var oldSong = Path.Combine(oldMusic, "FAIXA_ANTIGA.mp3");
    var oldJingle = Path.Combine(oldJingles, "VINHETA_ANTIGA.mp3");
    var oldAd = Path.Combine(oldAds, "C005_CAMPANHA_ANTIGA.mp3");
    foreach (var file in new[] { oldSong, oldJingle, oldAd })
        File.WriteAllBytes(file, [1, 2, 3, 4]);
    var oldCatalog = LegacyCatalogReader.Load(customCatalogFile, oldMap);
    Check(oldCatalog.PrepareTestBlock(autoBlock with { Codes = "VHT MUSIC" }).IsReady &&
        oldCatalog.PrepareTestBlock(fallbackBlock with { Codes = "C005" })
            .Items.Single().Path == oldAd,
        "acervo legado Audios/Musicas, Audios/Vinhetas e Audios/Comerciais reconhecido");
    Check(catalog.StaticCodesError(fallbackBlock with { Codes = "C000 @TTS_VINHETA" }) == "" &&
        catalog.StaticCodesError(fallbackBlock with { Codes = "C999 @TTS_VINHETA" })
            .Contains("C999"),
        "preflight identifica comercial ausente sem pedir TTS novo");
    var groupedBlock = fallbackBlock with { Codes = "C123" };
    Check(catalog.PrepareTestBlock(groupedBlock).Items.Single().Path == ad1,
        "grupo comercial seleciona apenas versão com validade ativa");
    var afterGroup = groupedBlock with { ScheduledAt = planDay.AddDays(2) };
    Check(catalog.PrepareTestBlock(afterGroup).IsReady &&
        catalog.PrepareTestBlock(afterGroup with { ScheduledAt = afterGroup.ScheduledAt.AddMinutes(1) })
            .Items.Single().Path != catalog.PrepareTestBlock(afterGroup).Items.Single().Path,
        "rodizio grupo muda entre insercoes e nao bloqueia codigo C123");
    Check(!catalog.PrepareTestBlock(groupedBlock with { ScheduledAt = planDay.AddMonths(1) }).IsReady,
        "grupo vencido nao entra na programacao");
    var statePath = Path.Combine(testRoot, "studio.json");
    var wave = Path.Combine(testRoot, "voz.wav");
    var mp3 = Path.Combine(testRoot, "voz.mp3");
    var audioBytes = new byte[128];
    "RIFF"u8.CopyTo(audioBytes);
    "WAVE"u8.CopyTo(audioBytes.AsSpan(8));
    File.WriteAllBytes(wave, audioBytes);
    Check(TtsGateway.CacheIsValid(wave, false), "cache WAV com cabecalho valido");
    Check(!TtsGateway.CacheIsValid(wave, true), "WAV nao pode ser reaproveitado como MP3");
    var indexRoot = Path.Combine(testRoot, "indexes");
    var indexKey = TtsPreparedAudioIndex.Fingerprint("GRADE|2026-11-08T08:00|domingo.txt|@TTS_TESTE",
        "Google|modelo|Kore|instrucao|texto");
    Check(indexKey == TtsPreparedAudioIndex.Fingerprint(
        "GRADE|2026-11-08T08:00|domingo.txt|@TTS_TESTE", "Google|modelo|Kore|instrucao|texto"),
        "indice estavel para o mesmo comando e bloco");
    Check(indexKey != TtsPreparedAudioIndex.Fingerprint(
        "GRADE|2026-11-08T08:00|domingo.txt|@TTS_TESTE", "Google|modelo|Kore|outra instrucao|texto"),
        "alteracao na instrucao invalida audio preparado");
    TtsPreparedAudioIndex.Remember(indexKey, wave, indexRoot);
    Check(TtsPreparedAudioIndex.Find(indexKey, false, indexRoot) == wave,
        "audio preparado pode ser recuperado apos reinicio");
    audioBytes[0] = (byte)'I'; audioBytes[1] = (byte)'D'; audioBytes[2] = (byte)'3';
    File.WriteAllBytes(mp3, audioBytes);
    Check(TtsGateway.CacheIsValid(mp3, true), "cache MP3 com cabecalho valido");
    File.WriteAllText(mp3, "incompleto");
    Check(!TtsGateway.CacheIsValid(mp3, true), "cache incompleto deve ser rejeitado");
    File.WriteAllText(wave, "incompleto");
    Check(TtsPreparedAudioIndex.Find(indexKey, false, indexRoot) is null,
        "indice nunca aponta para cache danificado");
    PrototypeStateStore.SaveTo(new PrototypeState { LibraryFolder = "primeira" }, statePath);
    var disabledStatePath = Path.Combine(testRoot, "disabled.json");
    PrototypeStateStore.SaveTo(new PrototypeState { LibraryFolder = "com-item-desativado",
        Queue = [new QueueEntry { Title = "Comercial em pausa", Enabled = false, BlockKey =
            "MAPA|2026-11-08T10:00|domingo.txt" }] }, disabledStatePath);
    Check(PrototypeStateStore.LoadFrom(disabledStatePath).Queue.Single().Enabled == false,
        "item desativado permanece na mesma fila apos salvar e reabrir");
    var hardStatePath = Path.Combine(testRoot, "hard-schedule.json");
    PrototypeStateStore.SaveTo(new PrototypeState {
        Queue = [new QueueEntry { Code = "C001", BlockKey = cutKey, IsHardSchedule = true }]
    }, hardStatePath);
    Check(PrototypeStateStore.LoadFrom(hardStatePath).Queue.Single().IsHardSchedule,
        "marcacao de comercial rigido sobrevive ao salvamento e reinicio");
    PrototypeStateStore.SaveTo(new PrototypeState { LibraryFolder = "segunda" }, statePath);
    Check(PrototypeStateStore.LoadFrom(statePath).LibraryFolder == "segunda", "estado principal salvo");
    File.WriteAllText(statePath, "{ json incompleto");
    Check(PrototypeStateStore.LoadFrom(statePath).LibraryFolder == "primeira" &&
        PrototypeStateStore.LastLoadUsedBackup, "recuperacao do backup apos arquivo corrompido");
    PrototypeStateStore.SaveTo(new PrototypeState { LibraryFolder = "terceira" }, statePath);
    File.WriteAllText(statePath, "{ invalido novamente");
    Check(PrototypeStateStore.LoadFrom(statePath).LibraryFolder == "primeira",
        "backup valido nao pode ser substituido por arquivo danificado");
    File.WriteAllText(statePath + ".bak", "{ backup invalido");
    var fallback = PrototypeStateStore.LoadFrom(statePath);
    Check(PrototypeStateStore.LastLoadUnrecoverable && !fallback.AutoContinueEnabled &&
        !fallback.HardScheduleEnabled && fallback.Queue.Count == 0,
        "falha dupla inicia com automacoes desligadas");
    var v28Grade = Path.Combine(testRoot, "grade-v28");
    var v28Map = Path.Combine(testRoot, "mapa-v28");
    Directory.CreateDirectory(v28Grade);
    Directory.CreateDirectory(v28Map);
    var v28SourceFile = Path.Combine(v28Grade, "SEGUNDA.txt");
    File.WriteAllText(v28SourceFile, "10:00 M001 M002 M003");
    var v28Original = new PlannedTxtBlock(DateTime.Now.AddHours(2), "10:00",
        "M001 M002 M003", "", "SEGUNDA.txt", false) { Source = "GRADE" };
    var v28JournalPath = Path.Combine(testRoot, "grade-operador-v28.json");
    var v28Journal = new OperatorPlanJournal(v28JournalPath);
    v28Journal.Commit(v28Original, ["M003", "M001", "M002"], v28Original,
        v28Grade, v28Map);
    Check(File.ReadAllText(v28SourceFile) == "10:00 M001 M002 M003" &&
        v28Journal.Count == 1, "edicao V28 nunca modifica TXT original");
    var v28Applied = new OperatorPlanJournal(v28JournalPath).Apply(v28Original,
        v28Grade, v28Map);
    Check(v28Applied.IsOperatorEdited && !v28Applied.OperatorConflict &&
        v28Applied.Codes == "M003 M001 M002" &&
        v28Applied.OriginalCodes == "M001 M002 M003",
        "edicao operacional V28 e recuperada apos reinicio");
    var v28SourceChanged = v28Original with { Codes = "M001 M002 M004" };
    var v28Conflict = v28Journal.Apply(v28SourceChanged, v28Grade, v28Map);
    Check(v28Conflict.OperatorConflict && !v28Conflict.IsOperatorEdited &&
        v28Conflict.Codes == "M001 M002 M004",
        "conflito de alteracao do Maker suspende substituicao do operador");
    var v28HardChanged = v28Journal.Apply(v28Original with { HardStart = true },
        v28Grade, v28Map);
    Check(v28HardChanged.OperatorConflict && !v28HardChanged.IsOperatorEdited,
        "alteracao de horario rigido no TXT nao pode herdar edicao antiga");
    var v28WrongFolder = v28Journal.Apply(v28Original,
        Path.Combine(testRoot, "outra-grade"), v28Map);
    Check(v28WrongFolder.OperatorConflict,
        "alteracao local nunca vaza para outra pasta GRADE");
    var v28RejectedConflict = false;
    try { v28Journal.Commit(v28Applied, ["M004"], v28SourceChanged,
        v28Grade, v28Map); }
    catch (InvalidOperationException) { v28RejectedConflict = true; }
    Check(v28RejectedConflict, "nao sobrescrever mudanca concorrente no TXT");
    v28Journal.Reset(v28Original);
    Check(v28Journal.Count == 0 && !new OperatorPlanJournal(v28JournalPath)
        .Apply(v28Original, v28Grade, v28Map).IsOperatorEdited,
        "restaurar TXT original elimina apenas a alteracao local");
    File.WriteAllText(v28JournalPath, "{ arquivo quebrado");
    var v28Corrupt = new OperatorPlanJournal(v28JournalPath);
    Check(v28Corrupt.IsReadOnly && v28Corrupt.Count == 0 &&
        File.ReadAllText(v28JournalPath) == "{ arquivo quebrado",
        "journal corrompido e preservado sem sobrescrita nem execucao de edicao antiga");
}
finally
{
    if (Directory.Exists(testRoot)) Directory.Delete(testRoot, recursive: true);
}
Console.WriteLine("SIMULACAO OK: meia-noite, corte, lacuna, atraso e recuperação.");
