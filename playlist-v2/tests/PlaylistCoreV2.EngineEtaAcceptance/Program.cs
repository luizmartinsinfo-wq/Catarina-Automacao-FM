using Catarina.PlaylistCoreV2;
using Catarina.PlaylistCoreV2.Shadow;

var checks=0;
void Check(bool correct,string message)
{
    checks++;
    if (!correct) throw new InvalidOperationException("ENGINE_SHADOW_ETA_TEST_FAILED: " + message);
}
var zone=TimeZoneInfo.FindSystemTimeZoneById("America/Sao_Paulo");
var clock=new DateTimeOffset(2026,11,12,13,0,0,TimeSpan.FromHours(-3));
var blockId=BlockId.Create(new DateOnly(2026,11,12),new TimeOnly(12,45),
    ScheduleSource.GRADE,"GRADE.TXT");
const string blockKey="GRADE|2026-11-12T12:45|GRADE.TXT";
var first=PlaylistItem.Audio("M001");
var second=PlaylistItem.Audio("M002");
var third=PlaylistItem.Audio("M003");
var store=new PlaylistState{Revision=10,Blocks=[new PlaylistBlock{
    Id=blockId,Version=2,Items=[first,second,third]}]};
ObservedEngineItem Engine(string legacyId,string code,TimeSpan? duration,bool isPause=false,
    PlaylistKind kind=PlaylistKind.Audio,string key=blockKey)
    => new(new LegacyQueueObservation(legacyId,key,code,null,isPause),kind,
        duration is { } d ? EffectiveLength.Measured(d):null);
var onAir=Engine("ar-1","M001",TimeSpan.FromMinutes(4));
var pending=Engine("ar-2","M002",TimeSpan.FromSeconds(90));
var q=new ObservedEngineTiming(clock,ForecastTransport.Running,onAir,
    TimeSpan.FromSeconds(60),[pending],1);
var future=new HashSet<Guid>{third.Id};
var measured=new Dictionary<Guid,EffectiveLength>{{third.Id,
    EffectiveLength.Measured(TimeSpan.FromMinutes(3))}};
var input=LegacyEngineEtaAdapter.Build(store,q,future,measured,zone,
    TimeSpan.FromSeconds(2),TimeSpan.FromMilliseconds(300));
var projection=ContinuousEtaForecast.Calculate(input);
Check(projection.Entries.Count==3,"real on-air plus actual queue plus future planned");
Check(projection.Entries[0].Occurrence.StableId==first.Id,"AR item mapped by code/block UUID");
Check(projection.Entries[1].Occurrence.StableId==second.Id,"actual queued identity matched");
Check(projection.Entries[2].Occurrence.StableId==third.Id,"future comes after real queue");
Check(projection.Find(third.Id)!.EarliestLocal(zone) <= clock.AddSeconds(60+90) &&
    projection.Find(third.Id)!.LatestLocal(zone) >= clock.AddSeconds(60+90),
    "future ETA interval encloses expected 150-second AR+queue run, with measurement margin");
Check(projection.Find(third.Id)!.Certainty==ForecastCertainty.Approximate,
    "observed AR duration error propagates to hours ahead");

var unpublished=new ObservedEngineTiming(clock,ForecastTransport.Running,onAir,
    TimeSpan.FromSeconds(60),[Engine("manual","C MANUAL",TimeSpan.FromSeconds(40),key:""),pending],2);
var manual=ContinuousEtaForecast.Calculate(LegacyEngineEtaAdapter.Build(store,unpublished,future,
    measured,zone,TimeSpan.Zero,TimeSpan.Zero));
Check(manual.Entries.Count==4,"manual AR queue commercial isn't dropped");
Check(manual.Entries[1].Occurrence.StableId is null && manual.Entries[1].Occurrence.IsQueued,
    "manual queue keeps nonmapped identity explicit");
Check(manual.Find(third.Id)!.EarliestLocal(zone) > projection.Find(third.Id)!.EarliestLocal(zone),
    "manual insertion shifts future forecast later");

var paused=new ObservedEngineTiming(clock,ForecastTransport.Paused,onAir,
    null,[pending],3);
var hold=ContinuousEtaForecast.Calculate(LegacyEngineEtaAdapter.Build(store,paused,future,
    measured,zone,TimeSpan.Zero,TimeSpan.Zero));
Check(hold.Find(third.Id)!.Certainty==ForecastCertainty.Conditional,
    "actual engine PAUSE disables ETA");

var leitura=Engine("read","@LEITURA",null,isPause:true,
    kind:PlaylistKind.Reading,key:"");
var readingClock=ContinuousEtaForecast.Calculate(LegacyEngineEtaAdapter.Build(store,
    q with {ActualPendingQueue=[leitura,pending]},future,measured,zone,
    TimeSpan.Zero,TimeSpan.Zero));
Check(readingClock.Entries[1].Occurrence.Kind==PlaylistKind.Reading,
    "legacy IsPauseCommand must not misclassify LEITURA as PAUSA");
Check(readingClock.Find(third.Id)!.Certainty==ForecastCertainty.Conditional,
    "live reading stalls future time calculation");
var pause=Engine("pause","@PAUSA",null,isPause:true,kind:PlaylistKind.Pause,key:"");
var manualPause=ContinuousEtaForecast.Calculate(LegacyEngineEtaAdapter.Build(store,
    q with {ActualPendingQueue=[pause,pending]},future,measured,zone,
    TimeSpan.Zero,TimeSpan.Zero));
Check(manualPause.Entries[1].Occurrence.Kind==PlaylistKind.Pause,"PAUSA is explicit command");
Check(manualPause.Find(third.Id)!.EarliestUtc is null,
    "after PAUSA never invents a numerical clock");

// Two identical codes inside one block cannot be correlated by row index.
var duplicate=PlaylistItem.Audio("M002");
store.Blocks[0].Items.Add(duplicate);
var blocked=false;
try{_ = LegacyEngineEtaAdapter.Build(store,q,future,measured,zone,
    TimeSpan.Zero,TimeSpan.Zero);}catch(InvalidDataException){blocked=true;}
Check(blocked,"repeated code/path in queued block must fail closed rather than guess GUID");
Console.WriteLine($"PLAYLIST_V2_ENGINE_ETA_ADAPTER_OK checks={checks}; " +
    "actual_AR_remaining=YES; current_queue_priority=YES; " +
    "legacy_reading_not_pause=YES; manual_pause_barrier=YES; " +
    "duplicate_code_failclosed=YES; no_engine_commands=YES");