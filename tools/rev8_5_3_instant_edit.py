"""Rev8.5.3 exact-source patch, apply AFTER Rev8.5.1 and Rev8.5.2.
This produces source updates only. No EXE generation or audio-engine modifications.
"""
from pathlib import Path
import sys
src=Path(sys.argv[1]) if len(sys.argv)>1 else Path('.')
main=src/'main'
main_xaml=main/'MainWindow.xaml.cs'
s=main_xaml.read_text(encoding='utf-8-sig')

# Future timeline: synchronous in-memory synchronization for both active 6h
# and calendar/day navigation. The AR queue is never touched here.
needle='''    // A future TXT row is not a queued entry. Commit its operator sequence to a
    // separate atomic journal, then let the regular feeder/clock read it. AR,
    // queued blocks and the official Maker/Mapa files are never rewritten.
'''
assert s.count(needle)==1, 'Missing exact anchor for future edits'
code='''    // The WPF projection MUST reflect the just-committed journal BEFORE
    // another user gesture can arrive. Previously only background readers
    // updated this view, so repeated future edits raced stale snapshots.
    private void PublishCommittedFutureBlock(PlannedTxtBlock latestOriginal)
    {
        var applied = _operatorJournal.Apply(latestOriginal, _txtGradeFolder, _txtMapFolder);
        var key = ManualBatchPreparationPlanner.Key(latestOriginal);
        if (applied.OperatorConflict)
            throw new InvalidOperationException("O TXT oficial mudou durante a edição.");
        // Fast single-block projection: no directory scan, no audio lookup,
        // no waiting on a timer or thread pool. Keep the physical file pinned.
        IReadOnlyList<PlannedAudioRow> Rebuild(IReadOnlyList<PlannedAudioRow> source)
        {
            var previous = source.Where(row => string.Equals(
                ManualBatchPreparationPlanner.Key(row.Block), key,
                StringComparison.OrdinalIgnoreCase)).ToList();
            if (previous.Count == 0) return source;
            var fresh = PlannedAudioProjection.Create([applied]).Select(row =>
            {
                var index = row.Position - 1;
                var pin = index >= 0 && index < applied.PinnedAudioPaths.Count
                    ? applied.PinnedAudioPaths[index] : "";
                var samePosition = previous.FirstOrDefault(old =>
                    old.Position == row.Position && string.Equals(old.Code, row.Code,
                        StringComparison.OrdinalIgnoreCase));
                var match = samePosition ?? previous.FirstOrDefault(old =>
                    string.Equals(old.Code, row.Code, StringComparison.OrdinalIgnoreCase) &&
                    (pin.Length == 0 || string.Equals(pin, old.AudioPath,
                        StringComparison.OrdinalIgnoreCase)));
                var path = pin.Length > 0 ? pin : match?.AudioPath ?? "";
                return row with
                {
                    AudioPath = path,
                    Description = match?.Description ??
                        (path.Length > 0 ? Path.GetFileNameWithoutExtension(path) : row.Description),
                    Status = path.Length > 0 ? "SELECIONADO" : match?.Status ?? row.Status
                };
            }).ToArray();
            return source.Where(row => !string.Equals(
                    ManualBatchPreparationPlanner.Key(row.Block), key,
                    StringComparison.OrdinalIgnoreCase))
                .Concat(fresh)
                .OrderBy(row => row.ScheduledAt)
                .ThenBy(row => row.Origin == "MAPA" ? 0 : 1)
                .ThenBy(row => row.Position).ToArray();
        }

        if (_mainAllRows.Any(row => string.Equals(
            ManualBatchPreparationPlanner.Key(row.Block), key,
            StringComparison.OrdinalIgnoreCase)))
            _mainAllRows = Rebuild(_mainAllRows);
        if (_mainAllBlocks.Any(block => string.Equals(
            ManualBatchPreparationPlanner.Key(block), key,
            StringComparison.OrdinalIgnoreCase)))
            _mainAllBlocks = _mainAllBlocks.Select(block => string.Equals(
                ManualBatchPreparationPlanner.Key(block), key,
                StringComparison.OrdinalIgnoreCase) ? applied : block).ToArray();
        if (_operationalBrowseRows is not null && _operationalBrowsePlanRows.Any(row =>
            string.Equals(ManualBatchPreparationPlanner.Key(row.Block), key,
                StringComparison.OrdinalIgnoreCase)))
        {
            _operationalBrowsePlanRows = Rebuild(_operationalBrowsePlanRows);
            _operationalBrowseRows = OperationalScheduleProjection.Create(null, [],
                _operationalBrowsePlanRows, currentTime: null).ToArray();
        }
        _operationalScheduleSignature = "";
        RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
    }

'''
s=s.replace(needle,code+needle,1)
old='''            var pins = pinnedAudioPaths ??
                FutureAudioPinPolicy.Align(block, _mainAllRows, codes).AudioPaths;
            _operatorJournal.Commit(block, codes, latest, _txtGradeFolder, _txtMapFolder, pins);'''
assert s.count(old)==1, 'Commit block anchor mismatch'
new='''            var editingRows = _mainAllRows.Any(row => string.Equals(
                ManualBatchPreparationPlanner.Key(row.Block), key,
                StringComparison.OrdinalIgnoreCase))
                ? _mainAllRows : _operationalBrowsePlanRows;
            var pins = pinnedAudioPaths ??
                FutureAudioPinPolicy.Align(block, editingRows, codes).AudioPaths;
            // This live snapshot includes every previous successful edit,
            // even if a WPF card has not been recycled/refreshed yet.
            var effective = _operatorJournal.Apply(latest, _txtGradeFolder, _txtMapFolder);
            if (effective.OperatorConflict)
                throw new InvalidOperationException("Conflito no TXT oficial; revisão necessária.");
            IReadOnlyList<string> intendedCodes = codes;
            IReadOnlyList<string> intendedPaths = pins;
            var displayed = PlanDraftEditor.Tokens(block).ToArray();
            var committed = PlanDraftEditor.Tokens(effective).ToArray();
            var sameSnapshot = block.IsOperatorEdited == effective.IsOperatorEdited &&
                displayed.SequenceEqual(committed, StringComparer.Ordinal) &&
                (block.PinnedAudioPaths ?? []).SequenceEqual(
                    effective.PinnedAudioPaths ?? [], StringComparer.OrdinalIgnoreCase);
            if (!sameSnapshot)
            {
                if (!FutureEditRebase.TryApply(displayed, block.PinnedAudioPaths,
                    codes, pins, committed, effective.PinnedAudioPaths, out var rebased))
                {
                    PublishCommittedFutureBlock(latest);
                    throw new InvalidOperationException("O cartão estava desatualizado e já foi sincronizado. " +
                        "Repita a edição no cartão atualizado; nenhuma música foi alterada.");
                }
                intendedCodes = rebased.Codes;
                intendedPaths = rebased.Paths;
            }
            _operatorJournal.Commit(effective, intendedCodes, latest,
                _txtGradeFolder, _txtMapFolder, intendedPaths);
            // IMPORTANT: publish from persisted journal SYNCHRONOUSLY, before
            // returning from this mouse/key event. No pending refresh gate.
            System.Threading.Interlocked.Increment(ref _mainTimelineRevision);
            PublishCommittedFutureBlock(latest);'''
s=s.replace(old,new,1)
# Existing 8.5.2 scheduled a second browse refresh after every success.
# A delayed reader can overwrite the just-published local state or move viewport.
old='''            _ = RefreshMainTimelineAsync();
            if (_operationalBrowseRows is not null)
                _ = RefreshOperationalBrowseAfterEditAsync();'''
assert s.count(old)==1, 'Expected old delayed browse reload exactly once'
s=s.replace(old,'''            _ = RefreshMainTimelineAsync(); // background verification only''',1)
main_xaml.write_text(s,encoding='utf-8')
(main/'Services'/'FutureEditRebase.cs').write_bytes((Path(__file__).parent/'FutureEditRebase.cs').read_bytes())

# Smoke simulation written under tests to make GitHub Actions compile/run it.
tests=main/'tests'/'FutureEditRebaseSmoke'
tests.mkdir(parents=True,exist_ok=True)
(tests/'FutureEditRebaseSmoke.csproj').write_text('''<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <OutputType>Exe</OutputType><TargetFramework>net10.0</TargetFramework>
    <ImplicitUsings>enable</ImplicitUsings><Nullable>enable</Nullable>
  </PropertyGroup>
  <ItemGroup>
    <Compile Include="../../Services/FutureEditRebase.cs" Link="FutureEditRebase.cs" />
  </ItemGroup>
</Project>
''',encoding='utf8')
(tests/'Program.cs').write_bytes((Path(__file__).parent/'FutureEditRebaseSmokeProgram.cs').read_bytes())
print('FUTURE_EDIT_INSTANT_PATCH_OK',len(s))