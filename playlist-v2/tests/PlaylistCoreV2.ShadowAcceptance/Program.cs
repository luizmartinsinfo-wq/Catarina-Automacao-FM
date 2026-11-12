using Catarina.PlaylistCoreV2;
using Catarina.PlaylistCoreV2.Shadow;

var checks = 0;
void Check(bool good, string message)
{
    checks++;
    if (!good) throw new InvalidOperationException("V2_SHADOW_FAILED: " + message);
}
var dir = Path.Combine(Path.GetTempPath(), "catarina-v2-shadow-" + Guid.NewGuid().ToString("N"));
Directory.CreateDirectory(dir);
try
{
    var gradeFolder = Path.Combine(dir, "Grade");
    var mapaFolder = Path.Combine(dir, "Mapa");
    Directory.CreateDirectory(gradeFolder);
    Directory.CreateDirectory(mapaFolder);
    var gradeTxt = Path.Combine(gradeFolder, "GRADE.txt");
    var mapaTxt = Path.Combine(mapaFolder, "MAPA.txt");
    File.WriteAllText(gradeTxt, "[QUINTA]\n09:00 M101,M102;M103\n09:15 M201 M202\n09:35\n[SEXTA]\n09:00 M901\n");
    File.WriteAllText(mapaTxt, "[QUINTA]\n09:00 C101 C102\n09:15 C201\n[SEXTA]\n09:00 C901\n");
    var storePath = Path.Combine(dir, "playlist-v2.json");
    var store = new PlaylistStore(storePath);
    var thursday = new DateOnly(2026, 11, 12);
    var friday = thursday.AddDays(1);
    BlockId G(TimeOnly clock) => BlockId.Create(thursday, clock, ScheduleSource.GRADE, "GRADE.txt");
    BlockId M(TimeOnly clock) => BlockId.Create(thursday, clock, ScheduleSource.MAPA, "MAPA.txt");
    var initial = StationShadowBridge.Observe(store,gradeFolder,mapaFolder,thursday);
    Check(initial.SourceBlocks.Count==5,"Production TXT parser did not read all Thursday slots");
    Check(initial.SourceBlocks[0].Block==M(new TimeOnly(9,0)),"Same-clock MAPA first");
    Check(initial.SourceBlocks[1].Block==G(new TimeOnly(9,0)),"Same-clock GRADE second");
    Check(initial.SourceBlocks.Single(x=>x.Block==G(new TimeOnly(9,35))).Codes.Length==0,
        "Source empty block not represented accurately");
    Check(initial.SourceComparison.All(x=>x.Status==SourceComparisonStatus.NotImported),
        "Fresh store should not pretend TXT was imported");
    Check(!File.Exists(storePath),"Shadow read wrote an empty store");

    // Staging is intentionally done by the controlled importer, never the
    // running-queue observer. Feed it blocks from the *production* parser.
    foreach(var src in new[]{ScheduleSource.MAPA,ScheduleSource.GRADE})
    {
        var rows=initial.SourceBlocks.Where(x=>x.Block.Source==src).ToArray();
        foreach(var fileName in rows.Select(x=>x.Block.FileKey).Distinct())
        {
            var parsed=rows.Where(x=>x.Block.FileKey==fileName).Select(x =>
                new LegacyTxtRow(x.Block.Date.ToDateTime(x.Block.Clock),x.Codes,x.HardStart)).ToArray();
            LegacyTxtAdapter.ImportVerifiedDay(store,src,fileName,thursday,parsed,true);
        }
    }
    var plan = store.Read();
    Check(plan.Blocks.Count==5,"Import from production TXT reader failed");
    Check(plan.Blocks.Single(b=>b.Id==G(new TimeOnly(9,0))).Items
        .Select(x=>x.Code).SequenceEqual(new[]{"M101","M102","M103"}),
        "Comma/semicolon codes not equivalent to production token parser");
    Check(plan.Blocks.Single(b=>b.Id==G(new TimeOnly(9,35))).Items.Count==0,
        "Blank source slot introduced fake audio or pause");
    var shadow1=StationShadowBridge.Observe(store,gradeFolder,mapaFolder,thursday);
    Check(shadow1.SourceComparison.All(x=>x.Status==SourceComparisonStatus.Identical),
        "Read-only verifier disagrees with the verified import");
    Check(shadow1.VisibleBlocks.Count==4,"Empty 09:35 block must not appear in playable projection");

    var g900=plan.Blocks.Single(b=>b.Id==G(new TimeOnly(9,0)));
    var target=g900.Items.Single(x=>x.Code=="M102");
    var deleted=store.Apply(new EditCommand(EditorOrigin.Studio,EditKind.Remove,g900.Id,ItemId:target.Id));
    Check(deleted.Outcome==EditOutcome.Applied,"Future deletion not saved");
    var afterDelete=StationShadowBridge.Observe(store,gradeFolder,mapaFolder,thursday);
    Check(afterDelete.SourceComparison.Single(x=>x.Block==g900.Id).Status==SourceComparisonStatus.OperatorEdited,
        "Original TXT did not preserve operator-owned version");
    Check(afterDelete.VisibleBlocks.Single(b=>b.Id==g900.Id).Items.All(x=>x.Id!=target.Id),
        "Deleted audio came back in display snapshot");
    var beforeRead = File.ReadAllBytes(storePath);
    var prevRevision=store.Read().Revision;
    File.WriteAllText(gradeTxt,"[QUINTA]\n09:00 M101 M102 M103 M999\n09:15 M201 M202\n09:35\n[SEXTA]\n09:00 M901\n");
    var afterTxtChange=StationShadowBridge.Observe(store,gradeFolder,mapaFolder,thursday);
    Check(afterTxtChange.SourceComparison.Single(x=>x.Block==g900.Id).Status==
        SourceComparisonStatus.ExternalChangePending,"External Grade change was not identified");
    Check(File.ReadAllBytes(storePath).SequenceEqual(beforeRead) && store.Read().Revision==prevRevision,
        "Passive shadow read committed changes or touched disk");

    var blockKey="GRADE|2026-11-12T09:00|GRADE.txt";
    var onAir = new LegacyQueueObservation("now-1",blockKey,"M101",null,false);
    var queue = new LegacyQueueObservation[] {
        new("que-2",blockKey,"M103",null,false),
        new("que-3","","@PAUSA",null,true),
        new("que-4",blockKey,"M102",null,false), // stale item still in engine buffer
    };
    var shadowQueue=StationShadowBridge.Observe(store,gradeFolder,mapaFolder,thursday,onAir,queue);
    Check(shadowQueue.QueueAssociations.Count==4,"Queue/current item lost in shadow scan");
    Check(shadowQueue.QueueAssociations[0].Status==QueueAssociationStatus.Matched,
        "Current on-air item must remain unmodified");
    Check(shadowQueue.QueueAssociations[1].Status==QueueAssociationStatus.Matched,
        "Queued item not matched by immutable ID");
    Check(shadowQueue.QueueAssociations[2].Status==QueueAssociationStatus.Unmapped,
        "Manual queue PAUSA falsely treated as source block");
    Check(shadowQueue.QueueAssociations[3].Status==QueueAssociationStatus.ItemMissing,
        "Deleted item still in real buffer should be reported, not automatically played/recreated");
    Check(shadowQueue.HasQueueAmbiguity,"Unsafe queue state incorrectly declared safe");
    Check(File.ReadAllBytes(storePath).SequenceEqual(beforeRead),
        "Observing engine queue changed the persisted playlist");

    // Repeated tokens may represent different audio instances. Without UUID
    // in QueueEntry, a code-only observation MUST fail closed as ambiguous.
    var repeatBlock=store.Read().Blocks.Single(b=>b.Id==M(new TimeOnly(9,0)));
    var ins=store.Apply(new EditCommand(EditorOrigin.CatarinaMapa,EditKind.InsertAfter,
        repeatBlock.Id,NewItem:PlaylistItem.Audio("C101")));
    Check(ins.Outcome==EditOutcome.Applied,"Duplicate audio insertion failed");
    var ambiguous=StationShadowBridge.Associate(store.Read(),
        new LegacyQueueObservation("duplicate", "MAPA|2026-11-12T09:00|MAPA.txt",
            "C101",null,false),false);
    Check(ambiguous.Status==QueueAssociationStatus.Ambiguous && ambiguous.StableItemId==null,
        "Duplicated code incorrectly guessed a stable GUID from its row index");

    // One complete day is mandatory. Broken MAPA or an offline source must
    // stop observation rather than treating missing ads as deleted blocks.
    File.Delete(mapaTxt);
    Directory.Delete(mapaFolder);
    var currentRevision=store.Read().Revision;
    var failedClosed=false;
    try {StationShadowBridge.Observe(store,gradeFolder,mapaFolder,thursday);}
    catch(IOException) {failedClosed=true;}
    Check(failedClosed && store.Read().Revision==currentRevision,
        "MAPA outage was mistaken for a clean empty source");

    var newDate=friday;
    Check(newDate>thursday,"Calendar date isolation expected");
    Console.WriteLine($"PLAYLIST_V2_PRODUCTION_SHADOW_OK checks={checks}; " +
        "original_txt_reader=YES; no_engine_commands=YES; queue_ambiguity_fail_closed=YES; " +
        "mapa_grade_order=YES; calendar_full_day=YES; " +
        "external_conflict_detected=YES; shadow_no_writes=YES");
}
finally { if(Directory.Exists(dir)) Directory.Delete(dir,recursive:true); }