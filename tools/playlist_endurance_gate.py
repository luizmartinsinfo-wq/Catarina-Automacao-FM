"""Create source-integrated endurance tests for Catarina Rev8.5.6.
No executable release or main program source edits. Must run *after* all 8.5.1–8.5.6 patches.
"""
from pathlib import Path
import sys
root = Path(sys.argv[1]); main = root / 'main'
out = main / 'tests' / 'PlaylistEnduranceSmoke'
out.mkdir(parents=True, exist_ok=True)
(out / 'PlaylistEnduranceSmoke.csproj').write_text('''<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <OutputType>Exe</OutputType>
    <TargetFramework>net10.0</TargetFramework>
    <ImplicitUsings>enable</ImplicitUsings>
    <Nullable>enable</Nullable>
  </PropertyGroup>
  <ItemGroup>
    <Compile Include="../../Services/OperatorPlanJournal.cs" Link="OperatorPlanJournal.cs" />
    <Compile Include="../../Services/FutureEditRebase.cs" Link="FutureEditRebase.cs" />
    <Compile Include="../../Services/FutureBlockEditAdmission.cs" Link="FutureBlockEditAdmission.cs" />
    <Compile Include="../../Services/PauseQueuePlacementPolicy.cs" Link="PauseQueuePlacementPolicy.cs" />
    <Compile Include="../../Services/OperationalBrowseQueueFilter.cs" Link="OperationalBrowseQueueFilter.cs" />
    <Compile Include="../../Models/QueueEntry.cs" Link="QueueEntry.cs" />
  </ItemGroup>
</Project>
''',encoding='utf8')
(out / 'Stubs.cs').write_text('''namespace Catarina.Native.Services;
public sealed record PlannedTxtBlock(DateTime ScheduledAt, string Source, string SourceFile,
    string Codes, bool HardStart, bool OperatorConflict = false,
    string OriginalCodes = "", bool IsOperatorEdited = false,
    string[]? PinnedAudioPaths = null);
public static class ManualBatchPreparationPlanner
{
    public static string Key(PlannedTxtBlock p) =>
        $"{p.Source}|{p.ScheduledAt:yyyy-MM-ddTHH:mm}|{p.SourceFile}";
}
public static class PlanDraftEditor
{
    public static IReadOnlyList<string> Tokens(PlannedTxtBlock p) => p.Codes
        .Split((char[]?)null, StringSplitOptions.RemoveEmptyEntries);
}
public static class AcervoCodeStore
{
    public static Catarina.Native.Models.QueueEntry ApplyTo(Catarina.Native.Models.QueueEntry q) => q;
}
''',encoding='utf8')
(out / 'Program.cs').write_text('''using Catarina.Native.Services;
using Catarina.Native.Models;

static void Ensure(bool ok, string message)
{
    if (!ok) throw new InvalidOperationException("GATE FAILED: " + message);
}
static string[] Tokens(string s) => s.Split((char[]?)null, StringSplitOptions.RemoveEmptyEntries);
static void Compare(OperatorPlanJournal journal, PlannedTxtBlock original, IReadOnlyList<string> expect,
    string grade, string mapa, string test)
{
    var got = journal.Apply(original, grade, mapa);
    var tokens = Tokens(got.Codes);
    Ensure(tokens.SequenceEqual(expect, StringComparer.Ordinal),
        $"{test}: expected [{string.Join(",", expect)}], actual [{string.Join(",", tokens)}]");
    if (!Tokens(original.Codes).SequenceEqual(expect))
        Ensure(got.IsOperatorEdited, $"{test}: missing persisted operator edit");
}

var temp = Path.Combine(Path.GetTempPath(), "catarina-endurance-" + Guid.NewGuid().ToString("N"));
Directory.CreateDirectory(temp);
try
{
    var gradeFolder = Path.Combine(temp, "grade");
    var mapaFolder = Path.Combine(temp, "mapa");
    Directory.CreateDirectory(gradeFolder);
    Directory.CreateDirectory(mapaFolder);
    var file = Path.Combine(temp, "journal.json");
    var start = new DateTime(2026, 11, 12, 0, 0, 0);
    var baselines = new[]
    {
        new PlannedTxtBlock(start, "MAPA", "quinta.txt", "C101 C102 C103 C104", false),
        new PlannedTxtBlock(start, "GRADE", "quinta.txt", "M101 M102 M103 M104 M105", false),
        new PlannedTxtBlock(start.AddMinutes(15), "MAPA", "quinta.txt", "C201 C202 C203", true),
        new PlannedTxtBlock(start.AddMinutes(15), "GRADE", "quinta.txt", "M201 M202 M203 M204", false),
        new PlannedTxtBlock(start.AddMinutes(30), "MAPA", "quinta.txt", "C301 C302 C303", false),
        new PlannedTxtBlock(start.AddMinutes(30), "GRADE", "quinta.txt", "M301 M302 M303", false),
        new PlannedTxtBlock(start.AddMinutes(45), "MAPA", "quinta.txt", "C401 C402", false),
        new PlannedTxtBlock(start.AddMinutes(45), "GRADE", "quinta.txt", "M401 M402", false),
    };
    var expected = baselines.Select(b => Tokens(b.Codes).ToList()).ToArray();
    var removedEver = baselines.Select(_ => new HashSet<string>(StringComparer.Ordinal)).ToArray();
    var journal = new OperatorPlanJournal(file);
    var random = new Random(871955);
    var added = 0; var removed = 0; var moved = 0; var emptied = 0; var restarts = 0;
    var staleRejected = 0; var rebaseValidated = 0;
    for (var step = 0; step < 560; step++)
    {
        var idx = step % baselines.Length;
        var original = baselines[idx];
        var visible = journal.Apply(original, gradeFolder, mapaFolder);
        var before = Tokens(visible.Codes);
        Ensure(before.SequenceEqual(expected[idx]), $"step {step}: UI snapshot diverged from journal");
        var next = before.ToList();
        int op = step % 13;
        if (op == 0 && step > 0) // entire block deliberately empty
        {
            foreach (var code in next) removedEver[idx].Add(code);
            removed += next.Count;
            next.Clear();
            emptied++;
        }
        else if ((op == 2 || op == 4 || op == 7) && next.Count > 0) // delete exact occurrence
        {
            var at = random.Next(next.Count);
            removedEver[idx].Add(next[at]);
            next.RemoveAt(at);
            removed++;
        }
        else if ((op == 3 || op == 6 || op == 10) && next.Count > 1) // move existing item
        {
            var from = random.Next(next.Count);
            var to = random.Next(next.Count);
            var moving = next[from];
            next.RemoveAt(from);
            next.Insert(to, moving);
            moved++;
        }
        else // insert new unique audio, preserve existing tombstones
        {
            var newCode = $"N{step:00000}";
            next.Insert(random.Next(next.Count + 1), newCode);
            added++;
        }
        journal.Commit(visible, next, original, gradeFolder, mapaFolder,
            Enumerable.Repeat("", next.Count).ToArray());
        expected[idx] = next;
        Compare(journal, original, next, gradeFolder, mapaFolder, $"step {step}");
        Ensure(!next.Any(removedEver[idx].Contains),
            $"step {step}: deleted audio spontaneously returned");

        // Old card from previous edit must never overwrite the committed result.
        if (step % 11 == 0 && before.Length > 0 && !before.SequenceEqual(next))
        {
            var attempted = before.Concat(new[] { $"S{step:00000}" }).ToArray();
            var accepted = false;
            try {
                journal.Commit(visible, attempted, original, gradeFolder, mapaFolder,
                    Enumerable.Repeat("", attempted.Length).ToArray());
                accepted = true;
            }
            catch (InvalidOperationException) { staleRejected++; }
            Ensure(!accepted, $"step {step}: stale WPF card overwrote saved deletion");
            Compare(journal, original, next, gradeFolder, mapaFolder, $"after stale step {step}");
        }
        if (step % 17 == 0) // fresh insertion after deletion is rebaseable if anchor survives
        {
            var old = new[] {"A001", "A002", "A003"};
            var proposed = new[] {"A001", "A002", "A003", "Z999"};
            var latest = new[] {"A001", "A003"};
            Ensure(FutureEditRebase.TryApply(old,null,proposed,null,latest,null,out var merged),
                "stale insertion could not be safely rebased");
            Ensure(merged.Codes.SequenceEqual(new[]{"A001","A003","Z999"}),
                "rebase reintroduced deleted A002");
            rebaseValidated++;
        }
        if (step % 23 == 0)
        {
            journal = new OperatorPlanJournal(file);
            restarts++;
            for (var block = 0; block < baselines.Length; block++)
                Compare(journal, baselines[block], expected[block],gradeFolder,mapaFolder,
                    $"restart {restarts}, block {block}");
        }
    }

    // A deliberate blank MAPA block is persisted as an empty edit, not a PAUSA.
    var blank = baselines[0];
    var freshBlank = journal.Apply(blank, gradeFolder, mapaFolder);
    journal.Commit(freshBlank, Array.Empty<string>(), blank, gradeFolder, mapaFolder,
        Array.Empty<string>());
    journal = new OperatorPlanJournal(file);
    Ensure(journal.Apply(blank,gradeFolder,mapaFolder).IsOperatorEdited &&
           Tokens(journal.Apply(blank,gradeFolder,mapaFolder).Codes).Length==0,
        "intentional blank block was lost after restart");

    var playKey = ManualBatchPreparationPlanner.Key(baselines[1]);
    var laterKey = ManualBatchPreparationPlanner.Key(baselines[6]);
    var queue = new List<QueueEntry>
    {
        new(){Code="M102",BlockKey=playKey,Id="playing"},
        QueueEntry.PauseMarker(),
        new(){Code="C401",BlockKey=laterKey,Id="future"},
        QueueEntry.ReadingMarker("boletim.txt"),
    };
    Ensure(!FutureBlockEditAdmission.CanEdit(playKey,false,playKey,
        queue.Select(q => q.BlockKey)), "on air block became editable");
    Ensure(!FutureBlockEditAdmission.CanEdit(laterKey,false,playKey,
        queue.Select(q => q.BlockKey)), "queued block became editable as future");
    Ensure(FutureBlockEditAdmission.CanEdit(laterKey,false,playKey,
        Array.Empty<string>()), "obsolete prepared key blocked future editing");
    Ensure(!PauseQueuePlacementPolicy.CanDrop(false,false,null,false),
        "empty-space drag created an orphan pause");
    Ensure(PauseQueuePlacementPolicy.AlreadyPendingNext(queue,"playing",null),
        "duplicate pending pause was accepted");
    Ensure(queue.Count(q => PauseQueuePlacementPolicy.IsManualPause(q)) == 1 &&
           !PauseQueuePlacementPolicy.IsManualPause(queue[^1]),
        "reading marker confused with pause marker");
    var filter = OperationalBrowseQueueFilter.Match(queue,
        new HashSet<string>(StringComparer.OrdinalIgnoreCase) {laterKey});
    Ensure(filter.Count == 1 && filter[0].Id == "future", "calendar loses genuine queue state");

    Console.WriteLine($"PLAYLIST_ENDURANCE_GATE_OK: operations=560, insert={added}, delete={removed}, " +
        $"move={moved}, emptied={emptied}, cold_restarts={restarts}, " +
        $"stale_rejected={staleRejected}, rebase_checks={rebaseValidated}, " +
        "AR_immutable=YES, PAUSA_queue_distinct=YES, MAPA_GRADE_separate=YES");
}
finally { Directory.Delete(temp,true); }
''',encoding='utf8')
print('PLAYLIST_ENDURANCE_TEST_INSTALLED',out)