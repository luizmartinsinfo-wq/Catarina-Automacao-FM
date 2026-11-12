using System.Diagnostics;
using Catarina.PlaylistCoreV2;

static class Test
{
    private static int _checks;
    private static void Check(bool condition, string description)
    {
        Interlocked.Increment(ref _checks);
        if (!condition) throw new Exception("PLAYLIST_V2_TEST_FAILED: " + description);
    }
    private static SourceItem Audio(string code) => new(PlaylistKind.Audio, code);
    private static IReadOnlyList<SourceItem> AudioList(params string[] codes) =>
        codes.Select(Audio).ToArray();
    private static PlaylistBlock Block(PlaylistStore store, BlockId id) =>
        store.Read().Blocks.Single(b => b.Id == id);
    private static EditResult Apply(PlaylistStore store, EditCommand edit)
    {
        var result = store.Apply(edit);
        Check(result.Outcome == EditOutcome.Applied, $"{edit.Kind}: {result.Outcome} ({result.Reason})");
        return result;
    }

    private static async Task<int> Main(string[] args)
    {
        if (args.Length > 0 && args[0] == "--writer")
        {
            var file = args[1];
            var prefix = args[2];
            var id = BlockId.Create(new DateOnly(2026, 11, 12), new TimeOnly(11, 0),
                ScheduleSource.GRADE, "quinta-grade.txt");
            var store = new PlaylistStore(file);
            for (var i = 0; i < 35; i++)
            {
                var edit = store.Apply(new EditCommand(EditorOrigin.CatarinaGrade,
                    EditKind.InsertAfter, id, NewItem: PlaylistItem.Audio($"{prefix}-{i}")));
                if (edit.Outcome != EditOutcome.Applied) throw new Exception("Concurrent writer failed");
            }
            Console.WriteLine($"WRITER_OK: {prefix}");
            return 0;
        }
        var dir = Path.Combine(Path.GetTempPath(), "catarina-v2-acceptance-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(dir);
        try
        {
            var file = Path.Combine(dir, "playlist-v2.json");
            var studio = new PlaylistStore(file);
            var grade = new PlaylistStore(file);  // independent editor process/API
            var mapa = new PlaylistStore(file);
            var date = new DateOnly(2026, 11, 12);
            BlockId M(int hour, int minute) => BlockId.Create(date, new TimeOnly(hour, minute),
                ScheduleSource.MAPA, "quinta-mapa.txt");
            BlockId G(int hour, int minute) => BlockId.Create(date, new TimeOnly(hour, minute),
                ScheduleSource.GRADE, "quinta-grade.txt");

            var mapaInitial = new[]
            {
                new TxtBlock(M(9,0), false, AudioList("C101","C102")),
                new TxtBlock(M(9,15), false, AudioList("C201","C202")),
                new TxtBlock(M(10,0), true, AudioList("C301","C302")),
            };
            var gradeInitial = new[]
            {
                new TxtBlock(G(9,0), false, AudioList("M101","M102","M103","M104")),
                new TxtBlock(G(9,15), false, AudioList("M201","M202","M203")),
                new TxtBlock(G(10,0), false, AudioList("M301","M302")),
                new TxtBlock(G(11,0), false, AudioList("M401")),
            };
            mapa.ImportSourceFile(ScheduleSource.MAPA, "quinta-mapa.txt", mapaInitial);
            grade.ImportSourceFile(ScheduleSource.GRADE, "quinta-grade.txt", gradeInitial);
            var ordered = PlaylistRules.InExecutionOrder(studio.Read()).Select(b => b.Id).ToArray();
            Check(ordered.SequenceEqual(new[] {M(9,0),G(9,0),M(9,15),G(9,15),M(10,0),G(10,0),G(11,0)}),
                "Chronology must be MAPA before GRADE at equal times");
            Check(studio.Read().Blocks.Count == 7, "Importer lost blocks");

            // A deleted item must never be identified by its old positional index.
            var sample = Block(studio, G(9,0));
            var oldCardId = sample.Items[2].Id;
            Apply(grade, new EditCommand(EditorOrigin.CatarinaGrade, EditKind.InsertAfter,
                G(9,0), AfterId: sample.Items[0].Id, NewItem: PlaylistItem.Audio("NEW111")));
            Apply(studio, new EditCommand(EditorOrigin.Studio, EditKind.Remove,
                G(9,0), ItemId: oldCardId));
            var afterDelete = Block(studio,G(9,0));
            Check(!afterDelete.Items.Any(i => i.Id == oldCardId || i.Code == "M103"),
                "Deleting after insertion deleted the wrong row or resurrected M103");
            Check(afterDelete.Items.Any(i => i.Code == "NEW111"), "Concurrent insert lost");

            // Move existing GUID, no position-based target.
            var moving = afterDelete.Items.Single(x => x.Code == "M104");
            Apply(studio, new EditCommand(EditorOrigin.Studio, EditKind.MoveAfter,
                G(9,0), ItemId: moving.Id, AfterId: afterDelete.Items[0].Id,
                ExpectedBlockVersion: afterDelete.Version));
            Check(Block(studio,G(9,0)).Items[1].Id == moving.Id, "Move lost stable ID");

            // Deliberately cleared block is a persisted tombstone: UI doesn't
            // render it as playable, even after the raw TXT is reread.
            var emptyBefore = Block(studio, G(9,15));
            Apply(studio,new EditCommand(EditorOrigin.Studio, EditKind.ClearBlock,G(9,15),
                ExpectedBlockVersion: emptyBefore.Version));
            Check(Block(studio,G(9,15)).Items.Count == 0, "Clear did not save");
            grade.ImportSourceFile(ScheduleSource.GRADE, "quinta-grade.txt", gradeInitial);
            Check(Block(studio,G(9,15)).Items.Count == 0, "TXT reread resurrected cleared block");
            Check(!PlaylistRules.Playable(studio.Read()).Any(b=>b.Id==G(9,15)),
                "Blank block appeared among playable items");

            // Grade external change to same edited block must be a visible conflict,
            // never silently overwrite what the Studio removed.
            var gradeChanged = gradeInitial.Select(b => b.Id == G(9,0)
                ? b with {Items = AudioList("M101", "M102", "M103", "M104", "M999")}
                : b).ToArray();
            grade.ImportSourceFile(ScheduleSource.GRADE,"quinta-grade.txt",gradeChanged);
            var editedBlock = Block(studio,G(9,0));
            Check(editedBlock.PendingSourceFingerprint is not null, "Maker edit conflict not detected");
            Check(!editedBlock.Items.Any(i=>i.Code=="M103"||i.Code=="M999"),
                "External Grade overwrote Studio edit");
            Check(editedBlock.OperatorEdited, "Editor ownership disappeared");

            // External source edits to untouched block should update without
            // changing identities of matching audio codes.
            var untouched = Block(studio,G(10,0));
            var preId = untouched.Items[0].Id;
            var gradeChanged2 = gradeChanged.Select(b=>b.Id==G(10,0)
                ? b with {Items = AudioList("M302", "M301", "M777")}
                : b).ToArray();
            grade.ImportSourceFile(ScheduleSource.GRADE,"quinta-grade.txt",gradeChanged2);
            var updated = Block(studio,G(10,0));
            Check(updated.Items.Select(i=>i.Code).SequenceEqual(new[]{"M302","M301","M777"}),
                "Unedited external Grade changes not applied");
            Check(updated.Items[1].Id == preId, "Unchanged audio UUID lost after external sort");

            // Invalid stale reorder must not silently swap another item.
            var stale = new EditCommand(EditorOrigin.CatarinaGrade,EditKind.MoveAfter,G(10,0),
                ItemId:updated.Items[0].Id,AfterId:updated.Items[^1].Id,
                ExpectedBlockVersion:updated.Version);
            Apply(mapa,new EditCommand(EditorOrigin.CatarinaMapa,EditKind.InsertAfter,G(10,0),
                NewItem:PlaylistItem.Audio("EXTERNAL")));
            Check(studio.Apply(stale).Outcome==EditOutcome.Conflict,
                "Outdated block move silently changed the new order");

            // Pause is a real intentional item, not a proxy for an empty block.
            var pauseTarget = Block(studio,M(9,15));
            var pause = PlaylistItem.Pause();
            Apply(studio,new EditCommand(EditorOrigin.Studio,EditKind.InsertAfter,M(9,15),
                AfterId:pauseTarget.Items[0].Id,NewItem:pause));
            Check(Block(studio,M(9,15)).Items.Count(x=>x.Kind==PlaylistKind.Pause)==1,
                "Intentional PAUSA not saved");
            Apply(mapa,new EditCommand(EditorOrigin.CatarinaMapa,EditKind.Remove,M(9,15),ItemId:pause.Id));
            Check(Block(studio,M(9,15)).Items.All(x=>x.Id!=pause.Id),
                "PAUSA remained stuck after removal");
            mapa.ImportSourceFile(ScheduleSource.MAPA,"quinta-mapa.txt",mapaInitial);
            Check(Block(studio,M(9,15)).Items.All(x=>x.Kind!=PlaylistKind.Pause),
                "PAUSA reappeared after restart/TXT import");

            // Move one audio between MAPA and GRADE without changing any ID.
            var source=Block(studio,M(9,0));
            var dest=Block(studio,G(9,0));
            var movingAcross=source.Items[0];
            Apply(studio,new EditCommand(EditorOrigin.Studio,EditKind.MoveToBlock,
                M(9,0), ItemId:movingAcross.Id,ExpectedBlockVersion:source.Version,
                DestinationBlock:G(9,0),ExpectedDestinationVersion:dest.Version,
                AfterId:dest.Items[^1].Id));
            Check(Block(studio,G(9,0)).Items.Last().Id==movingAcross.Id &&
                  Block(studio,M(9,0)).Items.All(i=>i.Id!=movingAcross.Id),
                "Cross-block move duplicated or lost the audio");

            // Sequential operations from Studio, Grade and Mapa share one disk
            // truth even while cards and old snapshots continue to exist.
            var baseline = Block(studio,G(11,0));
            var lastId = baseline.Items[0].Id;
            var expectedCodes = new List<string>{"M401"};
            for (var i=0;i<240;i++)
            {
                var actor=(i % 3) switch {0=>EditorOrigin.Studio,1=>EditorOrigin.CatarinaGrade,
                    _=>EditorOrigin.CatarinaMapa};
                var writer = (i % 3) switch {0=>studio,1=>grade,_=>mapa};
                var code=$"S{i:0000}";
                Apply(writer,new EditCommand(actor,EditKind.InsertAfter,G(11,0),
                    AfterId:lastId,NewItem:PlaylistItem.Audio(code)));
                var now=Block(studio,G(11,0));
                lastId=now.Items.Single(x=>x.Code==code).Id;
                expectedCodes.Add(code);
                if (i%7==0)
                {
                    var deleted=now.Items.Single(x=>x.Code==code);
                    Apply(writer,new EditCommand(actor,EditKind.Remove,G(11,0),ItemId:deleted.Id));
                    expectedCodes.Remove(code);
                    lastId=Block(studio,G(11,0)).Items.Last().Id;
                }
                if (i%37==0)
                {
                    var reader=new PlaylistStore(file); // app restart
                    Check(Block(reader,G(11,0)).Items.Select(x=>x.Code).SequenceEqual(expectedCodes),
                        "Cold restart lost or resurrected entries");
                }
            }
            Check(Block(studio,G(11,0)).Items.Select(x=>x.Code).SequenceEqual(expectedCodes),
                "Prolonged sequential operations diverged");

            // Distinct processes writing the SAME block must never overwrite
            // each other. The mutex protects the entire read/modify/write.
            var childDll=typeof(Test).Assembly.Location;
            using var p1=Process.Start(new ProcessStartInfo("dotnet"){
                ArgumentList={childDll,"--writer",file,"GRADE"},UseShellExecute=false});
            using var p2=Process.Start(new ProcessStartInfo("dotnet"){
                ArgumentList={childDll,"--writer",file,"MAPA"},UseShellExecute=false});
            Check(p1 is not null && p2 is not null,"Could not start external editor workers");
            await Task.WhenAll(p1!.WaitForExitAsync(),p2!.WaitForExitAsync());
            Check(p1.ExitCode==0 && p2.ExitCode==0,"Concurrent separate editor processes failed");
            var later=Block(studio,G(11,0));
            Check(later.Items.Count(i=>i.Code.StartsWith("GRADE-")==true)==35 &&
                  later.Items.Count(i=>i.Code.StartsWith("MAPA-")==true)==35,
                "Parallel Grade/Mapa external writes were lost");
            Check(PlaylistRules.InExecutionOrder(studio.Read()).Count==7,
                "Source ordering destroyed after concurrent writes");

            // Legacy weekly TXT files may contain seven dates in one file.
            // Importing Thursday must never remove a previously imported Friday.
            var weekly = new PlaylistStore(Path.Combine(dir, "weekly-v2.json"));
            var thursday = new DateOnly(2026,11,12);
            var friday = thursday.AddDays(1);
            LegacyTxtAdapter.ImportVerifiedDay(weekly,ScheduleSource.GRADE,"GRADE.txt",thursday,
                [new LegacyTxtRow(new DateTime(2026,11,12,9,0,0),"M101 M102",false)],true);
            LegacyTxtAdapter.ImportVerifiedDay(weekly,ScheduleSource.GRADE,"GRADE.txt",friday,
                [new LegacyTxtRow(new DateTime(2026,11,13,9,0,0),"M201 M202",false)],true);
            var fridayId=BlockId.Create(friday,new TimeOnly(9,0),ScheduleSource.GRADE,"GRADE.txt");
            var fridayGuid=Block(weekly,fridayId).Items[0].Id;
            LegacyTxtAdapter.ImportVerifiedDay(weekly,ScheduleSource.GRADE,"GRADE.txt",thursday,
                [new LegacyTxtRow(new DateTime(2026,11,12,9,0,0),"M102 M103",false)],true);
            Check(Block(weekly,fridayId).Items[0].Id==fridayGuid,
                "Thursday import erased Friday from shared weekly TXT");
            var unavailable=false;
            try{LegacyTxtAdapter.ImportVerifiedDay(weekly,ScheduleSource.GRADE,"GRADE.txt",friday,
                Array.Empty<LegacyTxtRow>(),false);}catch(IOException){unavailable=true;}
            Check(unavailable && Block(weekly,fridayId).Items.Count==2,
                "Missing source folder silently emptied Friday");
            var fridayBefore=Block(weekly,fridayId);
            Apply(weekly,new EditCommand(EditorOrigin.Studio,EditKind.ClearBlock,fridayId,
                ExpectedBlockVersion:fridayBefore.Version));
            LegacyTxtAdapter.ImportVerifiedDay(weekly,ScheduleSource.GRADE,"GRADE.txt",friday,
                [new LegacyTxtRow(new DateTime(2026,11,13,9,0,0),"M201 M202",false)],true);
            Check(Block(weekly,fridayId).Items.Count==0,
                "Legacy weekly file re-import resurrected manually cleared block");

            // One authoritative V2 transaction for a whole future block.
            // This is the migration API used by Studio, not a positional UI key.
            var atomic = new PlaylistStore(Path.Combine(dir,"atomic-v2.json"));
            var atomicId=BlockId.Create(new DateOnly(2026,11,12),new TimeOnly(15,0),
                ScheduleSource.GRADE,"GRADE.txt");
            var otherId=BlockId.Create(new DateOnly(2026,11,13),new TimeOnly(15,0),
                ScheduleSource.GRADE,"GRADE.txt");
            var originalAtomic=new TxtBlock(atomicId,false,AudioList("A01","A02","A03"));
            var originalOther=new TxtBlock(otherId,false,AudioList("F01"));
            atomic.ReconcileVerifiedBlocks([originalAtomic,originalOther]);
            var aa=Block(atomic,atomicId);
            var oldAId=aa.Items.Single(x=>x.Code=="A01").Id;
            var newA=AudioList("A03","A01","A04");
            var done=atomic.ReplaceBlockCodes(atomicId,aa.Version,newA);
            Check(done.Outcome==EditOutcome.Applied,"V2 atomic replace failed");
            Check(Block(atomic,atomicId).Items.Single(x=>x.Code=="A01").Id==oldAId,
                "Atomic edit lost immutable survivor UUID");
            Check(atomic.ReplaceBlockCodes(atomicId,aa.Version,AudioList("INVALID")).Outcome==
                EditOutcome.Conflict,"Stale Studio replace silently overwrote Grade/Mapa");
            Check(Block(atomic,atomicId).Items.Select(x=>x.Code).SequenceEqual(new[]{"A03","A01","A04"}),
                "Stale edit changed block content");
            atomic.ReconcileVerifiedBlocks([originalAtomic]);
            Check(Block(atomic,otherId).Items.Count==1,
                "Partial same-source scan erased another date");
            Check(Block(atomic,atomicId).Items.All(x=>x.Code!="A02"),
                "Partial source re-read resurrected deleted audio");
            var changedAtomic=originalAtomic with {Items=AudioList("EXTERNAL","A02")};
            atomic.ReconcileVerifiedBlocks([changedAtomic]);
            Check(Block(atomic,atomicId).PendingSourceFingerprint is not null,
                "External Maker edit did not produce explicit V2 conflict");
            Check(atomic.ReplaceBlockCodes(atomicId,Block(atomic,atomicId).Version,
                AudioList("WRONG")).Outcome==EditOutcome.Conflict,
                "Conflict failed open during an external TXT edit");
            var reset=atomic.ResetBlockToVerifiedSource(changedAtomic,
                Block(atomic,atomicId).Version);
            Check(reset.Outcome==EditOutcome.Applied && !Block(atomic,atomicId).OperatorEdited &&
                Block(atomic,atomicId).Items[0].Code=="EXTERNAL",
                "Explicit verified TXT reset failed");
            var legacyId=BlockId.Create(new DateOnly(2026,11,12),new TimeOnly(16,0),
                ScheduleSource.GRADE,"GRADE.txt");
            var legacyRaw=new TxtBlock(legacyId,false,AudioList("V28A","V28B"));
            atomic.ReconcileVerifiedBlocks([legacyRaw]);
            var migrated=atomic.ReplaceBlockCodes(legacyId,Block(atomic,legacyId).Version,
                AudioList("V28B"),EditorOrigin.Studio,legacyMigration:true);
            Check(migrated.Outcome==EditOutcome.Applied && Block(atomic,legacyId).LegacyMigrationProcessed,
                "Legacy v28 migration marker was not committed atomically");
            atomic.ResetBlockToVerifiedSource(legacyRaw,Block(atomic,legacyId).Version);
            Check(Block(atomic,legacyId).LegacyMigrationProcessed &&
                !Block(atomic,legacyId).OperatorEdited,
                "Old v28 deletion would be replayed after an explicit V2 reset");
            var tombstone=atomic.ReplaceBlockCodes(atomicId,Block(atomic,atomicId).Version,[]);
            Check(tombstone.Outcome==EditOutcome.Applied,"Atomic full-block deletion failed");
            Check(new PlaylistStore(Path.Combine(dir,"atomic-v2.json")).Read().Blocks
                .Single(x=>x.Id==atomicId).Items.Count==0,
                "Atomic empty tombstone did not survive cold restart");

            // Corrupt current store MUST NOT silently restore old .bak and
            // reintroduce deleted advertisements. Fail closed.
            File.WriteAllText(file,"{not valid JSON");
            var failedClosed=false;
            try{_ = studio.Read();}catch(InvalidDataException){failedClosed=true;}
            Check(failedClosed,"Corruption fell back to stale backup silently");
            Console.WriteLine($"PLAYLIST_CORE_V2_ACCEPTANCE_OK checks={_checks}; " +
                "chronology=OK empty_tombstone=OK external_conflict=OK stable_ids=OK " +
                "pause_remove=OK cross_block=OK cold_restart=OK " +
                "concurrent_processes=OK weekly_txt_safe=OK corruption_fail_closed=OK");
            return 0;
        }
        finally{if(Directory.Exists(dir))Directory.Delete(dir,recursive:true);}
    }
}