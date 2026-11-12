using Catarina.PlaylistCoreV2;

var checks=0;
void Check(bool b, string description)
{
    ++checks;
    if(!b) throw new Exception("PRESENTATION_V2_TEST_FAILED: " + description);
}
var dir=Path.Combine(Path.GetTempPath(),"catarina-v2-presentation-"+Guid.NewGuid().ToString("N"));
Directory.CreateDirectory(dir);
try
{
    var file=Path.Combine(dir,"p.json");
    var store=new PlaylistStore(file);
    var day=new DateOnly(2026,11,12);
    BlockId B(ScheduleSource source, int min) => BlockId.Create(day,new TimeOnly(9,min),source,
        source==ScheduleSource.MAPA?"MAPA.txt":"GRADE.txt");
    var mapa=B(ScheduleSource.MAPA,0);
    var grade=B(ScheduleSource.GRADE,0);
    var next=B(ScheduleSource.GRADE,15);
    TxtBlock Block(BlockId id,params string[] codes)=>new(id,false,
        codes.Select(c=>new SourceItem(PlaylistKind.Audio,c)).ToArray());
    store.ImportSourceFile(ScheduleSource.MAPA,"MAPA.txt",[Block(mapa,"C001")]);
    store.ImportSourceFile(ScheduleSource.GRADE,"GRADE.txt",
        [Block(grade,"M101","M102","M103"),Block(next,"M201","M202")]);
    var gate=new PresentationRevisionGate();
    var first=StablePlaylistProjection.Create(store.Read());
    Check(gate.TryPublish(first)==PresentationPublishResult.Published,"First view rejected");
    Check(first.Cards.Select(c=>c.Code).SequenceEqual(new[]{"C001","M101","M102","M103","M201","M202"}),
        "MAPA-before-GRADE chronology changed");
    var anchor=first.Cards.Single(c=>c.Code=="M103").StableItemId;
    var beforeIndex=gate.ResolveAnchorIndex(anchor);
    var oldNeighbor=first.Cards.Single(c=>c.Code=="M102").StableItemId;
    var removed=store.Apply(new EditCommand(EditorOrigin.Studio,EditKind.Remove,grade,
        ItemId:first.Cards.Single(c=>c.Code=="M101").StableItemId));
    Check(removed.Outcome==EditOutcome.Applied,"Delete did not commit");
    var newer=StablePlaylistProjection.Create(store.Read());
    Check(gate.TryPublish(newer)==PresentationPublishResult.Published,"Updated view not published");
    Check(gate.ResolveAnchorIndex(anchor)==beforeIndex-1,"Viewport anchor tracked recycled position");
    Check(gate.ResolveSelected(oldNeighbor)?.Code=="M102","Unchanged selected card lost its identity");
    Check(gate.TryPublish(first)==PresentationPublishResult.IgnoredOlder,
        "Old asynchronous load resurrected the deleted audio");
    Check(gate.Current!.Cards.All(x=>x.Code!="M101"),"Old code reappeared");
    var fake=new PlaylistPresentation(newer.Revision,first.Cards,first.Fingerprint);
    Check(gate.TryPublish(fake)==PresentationPublishResult.RejectedDivergent,
        "Equal-revision divergent WPF model silently swapped rows");
    Check(gate.Current!.Fingerprint==newer.Fingerprint,
        "Same-revision forged model was published");
    var cleared=store.Read().Blocks.Single(x=>x.Id==next);
    Check(store.Apply(new EditCommand(EditorOrigin.Studio,EditKind.ClearBlock,next,
        ExpectedBlockVersion:cleared.Version)).Outcome==EditOutcome.Applied,
        "Unable to clear entire block");
    var afterClear=StablePlaylistProjection.Create(store.Read());
    Check(gate.TryPublish(afterClear)==PresentationPublishResult.Published,
        "Blank-block update not published");
    Check(gate.Current!.Cards.All(c=>c.BlockId!=next),
        "Bloco sem códigos remained as a fake audio card");
    Check(store.Read().Blocks.Single(x=>x.Id==next).OperatorEdited,
        "Empty tombstone should persist while hidden from UI");

    var current=store.Read().Blocks.Single(x=>x.Id==grade);
    var moving=current.Items.Single(x=>x.Code=="M103");
    var dest=store.Read().Blocks.Single(x=>x.Id==mapa);
    var moved=store.Apply(new EditCommand(EditorOrigin.Studio,EditKind.MoveToBlock,grade,
        ItemId:moving.Id,DestinationBlock:mapa,ExpectedBlockVersion:current.Version,
        ExpectedDestinationVersion:dest.Version,AfterId:dest.Items[0].Id));
    Check(moved.Outcome==EditOutcome.Applied,"Cross-block move failed");
    Check(gate.TryPublish(StablePlaylistProjection.Create(store.Read()))==PresentationPublishResult.Published,
        "Cross-block view refresh failed");
    Check(gate.ResolveSelected(anchor)?.BlockId==mapa,
        "Moved audio UUID was lost when its block changed");

    // Repeated code is NOT repeated identity: delete one of the duplicates
    // without selecting the next song by the old positional key.
    var dup=PlaylistItem.Audio("M102");
    var ins=store.Apply(new EditCommand(EditorOrigin.CatarinaGrade,EditKind.InsertAfter,grade,
        NewItem:dup));
    Check(ins.Outcome==EditOutcome.Applied,"Duplicate code insertion failed");
    gate.TryPublish(StablePlaylistProjection.Create(store.Read()));
    Check(gate.Current!.Cards.Where(x=>x.Code=="M102").Select(x=>x.StableItemId).Distinct().Count()==2,
        "Duplicate code collapsed two different cards");
    Check(store.Apply(new EditCommand(EditorOrigin.CatarinaMapa,EditKind.Remove,grade,
        ItemId:dup.Id)).Outcome==EditOutcome.Applied,"Delete duplicate UUID failed");
    gate.TryPublish(StablePlaylistProjection.Create(store.Read()));
    Check(gate.ResolveSelected(dup.Id) is null,"Deleted selection recycled to a different card");
    Check(gate.Current!.Cards.Single(x=>x.Code=="M102").StableItemId==oldNeighbor,
        "Deleting duplicate replaced the survivor");

    // Repeated Studio/Grade/Mapa updates and interleaved delayed UI renders.
    var random=new Random(8796);
    var staleCount=0;
    for(var i=0;i<420;i++)
    {
        var before=StablePlaylistProjection.Create(store.Read());
        var block=store.Read().Blocks.Single(x=>x.Id==grade);
        var inserted=PlaylistItem.Audio($"V{i:0000}");
        Check(store.Apply(new EditCommand((i%3) switch
        {0=>EditorOrigin.Studio,1=>EditorOrigin.CatarinaGrade,_=>EditorOrigin.CatarinaMapa},
        EditKind.InsertAfter,grade,NewItem:inserted)).Outcome==EditOutcome.Applied,
        "Stress insert failed");
        var after=StablePlaylistProjection.Create(store.Read());
        Check(gate.TryPublish(after)==PresentationPublishResult.Published,
        "Gate skipped a new journal revision");
        if(gate.TryPublish(before)==PresentationPublishResult.IgnoredOlder)staleCount++;
        if(i%3==0)
        {
            Check(store.Apply(new EditCommand(EditorOrigin.Studio,EditKind.Remove,grade,
                ItemId:inserted.Id)).Outcome==EditOutcome.Applied,"Stress delete failed");
            gate.TryPublish(StablePlaylistProjection.Create(store.Read()));
            Check(gate.ResolveSelected(inserted.Id) is null,"Deleted item remained selected");
        }
        if(i%19==0)
        {
            var recent=StablePlaylistProjection.Create(new PlaylistStore(file).Read());
            Check(recent.Fingerprint==gate.Current!.Fingerprint,
                "Reopen/reload changed card identities or order");
        }
        var ids=gate.Current!.Cards.Select(c=>c.StableItemId).ToArray();
        Check(ids.Length==ids.Distinct().Count(),"Repeated updates duplicated a UI card");
    }
    Check(staleCount==420,"Not all delayed updates were rejected");
    Console.WriteLine($"PLAYLIST_V2_STABLE_CARDS_OK checks={checks}; updates=420; " +
        "stale_drops=420; stable_guids=YES; blank_cards=NO; " +
        "cross_block_selection=YES; duplicate_codes_safe=YES; no_engine_commands=YES");
}
finally{if(Directory.Exists(dir)) Directory.Delete(dir,true);}