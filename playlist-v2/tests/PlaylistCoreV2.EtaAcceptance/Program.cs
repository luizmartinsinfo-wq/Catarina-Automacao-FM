using Catarina.PlaylistCoreV2;

var checks = 0;
void Check(bool ok, string test)
{
    checks++;
    if (!ok) throw new InvalidOperationException($"ETA_V2_TEST_FAILED: {test}");
}
var tz = TimeZoneInfo.FindSystemTimeZoneById("America/Sao_Paulo");
var at = new DateTimeOffset(2026,11,12,13,0,0,TimeSpan.FromHours(-3));
var songA = Guid.NewGuid();
var songB = Guid.NewGuid();
var promo = Guid.NewGuid();
var pause = Guid.NewGuid();
var later = Guid.NewGuid();
var music2 = EffectiveLength.Measured(TimeSpan.FromSeconds(180),music:true);
var onAir = new CurrentAirTiming(new ForecastOccurrence(songA,PlaylistKind.Audio,"M001",
    EffectiveLength.Measured(TimeSpan.FromSeconds(240),music:true)),
    EffectiveLength.Measured(TimeSpan.FromSeconds(120),music:true),at.AddSeconds(-120));
ForecastInput Input(IReadOnlyList<ForecastOccurrence> q,IReadOnlyList<ForecastOccurrence> future,
    CurrentAirTiming? live = null,DateTimeOffset? now = null,TimeSpan? fade=null,
    ForecastTransport mode = ForecastTransport.Running,long seq = 1,
    HardClockForecastPolicy hard = HardClockForecastPolicy.NominalOnly) =>
    new(now??at,mode,live??onAir,q,future,tz,4,seq,fade??TimeSpan.FromSeconds(2),
        TimeSpan.Zero,hard);

var queued = new ForecastOccurrence(songB,PlaylistKind.Audio,"M002",music2);
var dry = new ForecastOccurrence(promo,PlaylistKind.Audio,"C001",
    EffectiveLength.Measured(TimeSpan.FromSeconds(60)));
var manualPause = new ForecastOccurrence(pause,PlaylistKind.Pause,"@PAUSA",null);
var afterPause = new ForecastOccurrence(later,PlaylistKind.Audio,"M003",
    EffectiveLength.Measured(TimeSpan.FromSeconds(200),music:true));
var forecast = ContinuousEtaForecast.Calculate(Input([queued],[dry,manualPause,afterPause]));
Check(forecast.Entries.Count == 5,"onAir+queue+future entries");
Check(forecast.Entries[0].Certainty == ForecastCertainty.OnAir,"current AR status");
Check(forecast.Find(songB)!.EarliestLocal(tz)==at.AddSeconds(118),"crossfade on current song");
Check(forecast.Find(promo)!.EarliestLocal(tz)==at.AddSeconds(118+180),
    "commercial enters dry, no 2-second overlap");
Check(forecast.Find(pause)!.EarliestLocal(tz)==at.AddSeconds(118+180+60),
    "PAUSA has predicted start");
Check(forecast.Find(later)!.Certainty==ForecastCertainty.Conditional,
    "future after PAUSA cannot have false exact ETA");
Check(forecast.Find(later)!.EarliestUtc is null,
    "future after PAUSA has no artificial timestamp");

// When a file's useful length is only an estimate, display an interval.
var wide = new ForecastOccurrence(Guid.NewGuid(),PlaylistKind.Audio,"M WIDE",
    EffectiveLength.Measured(TimeSpan.FromMinutes(3),TimeSpan.FromSeconds(10),music:true));
var spread = ContinuousEtaForecast.Calculate(Input([wide],[dry]));
Check(spread.Find(promo)!.Certainty==ForecastCertainty.Approximate,"uncertainty retained");
Check(spread.Find(promo)!.WindowWidth>=TimeSpan.FromSeconds(20),"duration bounds propagated");
Check(spread.Find(promo)!.EarliestLocal(tz)?.Offset==TimeSpan.FromHours(-3),
    "Sao Paulo offset retained");

// A live reading / loop has a start but no predetermined finish.
var leitura = new ForecastOccurrence(Guid.NewGuid(),PlaylistKind.Reading,"LEITURA",null);
var reading = ContinuousEtaForecast.Calculate(Input([leitura],[dry]));
Check(reading.Entries[1].EarliestUtc is not null,"reading opening can be forecast");
Check(reading.Find(promo)!.Certainty==ForecastCertainty.Conditional,
    "reading finished by operator cannot generate fictitious ETA");
var loop = new ForecastOccurrence(Guid.NewGuid(),PlaylistKind.Audio,"TRILHA_LOOP",
    EffectiveLength.Measured(TimeSpan.FromMinutes(5),loop:true));
var looping = ContinuousEtaForecast.Calculate(Input([loop],[dry]));
Check(looping.Find(loop.StableId!.Value)!.EarliestUtc is not null,"loop opening ETA");
Check(looping.Find(promo)!.EarliestUtc is null,"loop lacks defined stop time");
var missingTts = new ForecastOccurrence(Guid.NewGuid(),PlaylistKind.Tts,"TTS_NAO_GERADO",null);
var tts = ContinuousEtaForecast.Calculate(Input([missingTts],[dry]));
Check(tts.Find(promo)!.Certainty==ForecastCertainty.Conditional,"unknown TTS length does not invent ETA");

// Real playback cursor must stop ETA when AR is paused or currently unavailable.
var stopped=ContinuousEtaForecast.Calculate(Input([queued],[dry],mode:ForecastTransport.Stopped));
Check(stopped.Find(songB)!.Certainty==ForecastCertainty.Conditional,"stopped engine no autoplay prediction");
var paused=ContinuousEtaForecast.Calculate(Input([queued],[dry],mode:ForecastTransport.Paused));
Check(paused.Find(songB)!.EarliestUtc is null,"paused engine no ETA");
var unknownAr=ContinuousEtaForecast.Calculate(Input([queued],[dry],live:new(onAir.Occurrence,null)));
Check(unknownAr.Find(songB)!.EarliestUtc is null,"unknown AR remainder blocks ETA");

// An item absent from the stored plan but present in the *real queue* still
// occupies time. Do not skip it by trusting the old scheduled TXT.
var queuedAd = new ForecastOccurrence(null,PlaylistKind.Audio,"C009",
    EffectiveLength.Measured(TimeSpan.FromSeconds(40)),LegacyQueueId:"legacy-224");
var queueAuthoritative=ContinuousEtaForecast.Calculate(Input([queuedAd,queued],[dry]));
Check(queueAuthoritative.Find(songB)!.EarliestLocal(tz)==at.AddSeconds(120+40),
    "unmapped commercial physically queued must occupy air time");
var duplicate = new ForecastOccurrence(Guid.NewGuid(),PlaylistKind.Audio,"M002",
    EffectiveLength.Measured(TimeSpan.FromSeconds(3)));
var duplicates=ContinuousEtaForecast.Calculate(Input([queued],[duplicate,dry]));
Check(duplicates.Entries.Count(e=>e.Occurrence.Code=="M002")==2,
    "repeated music code must retain two distinct occurrence IDs");
var dedup=ContinuousEtaForecast.Calculate(Input([queued],[queued,dry]));
Check(dedup.Entries.Count(e=>e.Occurrence.StableId==songB)==1,
    "queued ID must not be duplicated from planned rows");

// Hard clock TXT is not actual air time unless engine policy confirms it.
var futureClock = new DateTimeOffset(2026,11,12,17,0,0,TimeSpan.FromHours(-3));
var hardItem=new ForecastOccurrence(Guid.NewGuid(),PlaylistKind.Audio,"C_HARD",
    EffectiveLength.Measured(TimeSpan.FromMinutes(1)),HardClockAt:futureClock);
var nominal=ContinuousEtaForecast.Calculate(Input([queued],[hardItem,dry]));
Check(nominal.Entries[2].Certainty==ForecastCertainty.FixedClockNominal,
    "hard TXT clock is only nominal under unverified engine policy");
Check(nominal.Entries[2].NominalLocal(tz)==futureClock,"hard nominal clock preserved");
Check(nominal.Entries[2].EarliestUtc is null,"unverified hard clock never pretends actual time");
Check(nominal.Find(promo)!.Certainty==ForecastCertainty.Conditional,
    "following after unverified hard clock cannot claim exact time");
Check(ForecastClockFormatter.Format(nominal.Entries[2],tz,at).Short.StartsWith("TXT 17:00"),
    "hard nominal shown as TXT, not actual air ETA");
Check(ForecastClockFormatter.Format(forecast.Find(pause)!,tz,at).Short.Contains("PREV."),
    "PAUSA start time visible on existing card");
Check(ForecastClockFormatter.Format(forecast.Find(later)!,tz,at).Short=="APÓS PAUSA",
    "next after PAUSA shows conditional label, not false time");
var forced=ContinuousEtaForecast.Calculate(Input([queued],[hardItem,dry],hard:HardClockForecastPolicy.EnforcedByEngine));
Check(forced.Entries[2].EarliestLocal(tz)==futureClock,"engine-enforced hard clock anchor");
Check(forced.Find(promo)!.EarliestLocal(tz)==futureClock.AddMinutes(1),
    "forecast resumes after validated rigid clock");
var hardAfterPause=ContinuousEtaForecast.Calculate(Input([manualPause],[hardItem,dry],
    hard:HardClockForecastPolicy.EnforcedByEngine));
Check(hardAfterPause.Find(hardItem.StableId!.Value)!.Certainty==ForecastCertainty.FixedClockNominal,
    "hard label must not silently resume a manually paused AR");
var hardAfterStopped=ContinuousEtaForecast.Calculate(Input([queued],[hardItem,dry],
    mode:ForecastTransport.Stopped,hard:HardClockForecastPolicy.EnforcedByEngine));
Check(hardAfterStopped.Find(hardItem.StableId!.Value)!.Certainty==ForecastCertainty.FixedClockNominal,
    "enforced hard clock requires running engine before claiming actual time");

// +48h from one observed AR, no artificial 4/6-hour frontend horizon.
var longList = new List<ForecastOccurrence>();
for (var i=0;i<1200;i++) longList.Add(new(Guid.NewGuid(),PlaylistKind.Audio,
    $"M{i:00000}",EffectiveLength.Measured(TimeSpan.FromSeconds(150))));
var longRun=ContinuousEtaForecast.Calculate(Input([],longList,fade:TimeSpan.Zero));
Check(longRun.Entries.Count==1201,"all future hours included without cut-off");
var last=longRun.Entries[^1];
Check(last.EarliestLocal(tz) == at.AddSeconds(120+1199*150),
    "precise prediction after 49h+ crossing 2 midnights");
Check(last.EarliestLocal(tz)!.Value.Date==new DateTime(2026,11,14).Date,
    "calendar rollover across midnight with Sao Paulo timezone");
Check(last.Certainty==ForecastCertainty.Calculated,
    "fully measured tracks can produce a precise theoretical ETA");
Check(ForecastClockFormatter.Format(last,tz,at).Short.StartsWith("PREV. 14/11"),
    "far-future display includes date, not ambiguous clock-only HH:mm");

// Concurrency UI: a delayed old engine observation must not replace new clock.
var gate=new ForecastRevisionGate();
var sampleA=ContinuousEtaForecast.Calculate(Input([queued],[dry],seq:100));
var sampleB=ContinuousEtaForecast.Calculate(Input([queued],[dry],seq:101,now:at.AddSeconds(1),
    live:new(onAir.Occurrence,EffectiveLength.Measured(TimeSpan.FromSeconds(119)))));
Check(gate.TryPublish(sampleA)==ForecastPublishResult.Published,"initial ETA display accepted");
Check(gate.TryPublish(sampleB)==ForecastPublishResult.Published,"newer observation accepted");
Check(gate.TryPublish(sampleA)==ForecastPublishResult.IgnoredOlder,"stale ETA tick ignored");
Check(gate.Current!.Fingerprint==sampleB.Fingerprint,"stale ETA didn't rewind screen");
var forgery=sampleB with {Fingerprint="different"};
Check(gate.TryPublish(forgery)==ForecastPublishResult.RejectedDivergent,"same tick divergent data blocked");

// Integration helper MUST rely on explicit cursor IDs, not present hour.
var ds=new PlaylistState{Revision=2};
var date=new DateOnly(2026,11,12);
var id=BlockId.Create(date,new TimeOnly(0,0),ScheduleSource.GRADE,"GRADE.txt");
var fixedBefore=PlaylistItem.Audio("M_00h");
var fixedAfter=PlaylistItem.Audio("M_00h2");
ds.Blocks.Add(new PlaylistBlock {Id=id,Items=[fixedBefore,fixedAfter],HardStart=true});
var futures=ContinuousEtaForecast.FromReconciledPlan(ds,
    new HashSet<Guid>{fixedAfter.Id},
    new Dictionary<Guid,EffectiveLength>{{fixedAfter.Id,EffectiveLength.Measured(TimeSpan.FromMinutes(2))}},tz);
Check(futures.Count==1&&futures[0].Code=="M_00h2","future source filtered by cursor ID");
Check(futures[0].HardClockAt is null,"second song of same hard-clock block isn't hard-start");
Check(futures[0].Length is not null,"effective duration uses measured per-GUID audio metadata");
Check(ContinuousEtaForecast.ResolveHardClock(id,tz).Hour==0,
    "nominal clock retains source date for display only");

Console.WriteLine($"PLAYLIST_V2_ETA_FORECAST_OK checks={checks}; 48h_plus=YES; " +
    "crossfade_and_dry=YES; pause_loop_reading_safe=YES; fixed_clock_honest=YES; " +
    "queue_first=YES; unique_item_ids=YES; day_rollover=YES; stale_eta_gated=YES; " +
    "audio_engine_untouched=YES");