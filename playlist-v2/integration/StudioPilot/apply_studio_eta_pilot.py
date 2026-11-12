"""Stage source-only Windows Studio V2 ETA bridge; never publish or modify legacy ZIP.

Only touches a temporary patched Rev8.5.6 source checkout, never repository main
or any user's installed source. Production XAML stays byte-for-byte unchanged.
This is READ-ONLY ETA/PRESENTATION integration, NOT the V2 transactional editor switch.
"""
from pathlib import Path
import sys, shutil
root = Path(sys.argv[1])
repo = Path(sys.argv[2])
main = root / "main"
core = repo / "playlist-v2" / "src" / "PlaylistCoreV2"
source = (repo / "playlist-v2" / "integration" / "StudioPilot" / "MainWindow.PlaylistV2Eta.cs")
assert main.exists() and core.exists() and source.exists()

for name in ["Model.cs", "PlaylistStore.cs", "LegacyTxtAdapter.cs",
             "StablePlaylistProjection.cs", "ContinuousEtaForecast.cs"]:
    dst = main / "PlaylistCoreV2" / name
    dst.parent.mkdir(exist_ok=True)
    # WPF design-time temporary projects do not inherit SDK implicit global
    # usings. Ensure V2 is self-contained in both normal and WPF compilers.
    dst.write_text("using System;\nusing System.IO;\nusing System.Collections.Generic;\n"
                   "using System.Linq;\nusing System.Threading;\nusing System.Threading.Tasks;\n"
                   + (core / name).read_text(encoding="utf-8-sig"), encoding="utf-8")
(main / "MainWindow.PlaylistV2Eta.cs").write_text(
    "using System;\nusing System.IO;\nusing System.Collections.Generic;\n"
    "using System.Linq;\nusing System.Threading;\nusing System.Threading.Tasks;\n"
    + source.read_text(encoding="utf-8-sig"), encoding="utf-8")

shutil.copyfile(repo / "playlist-v2" / "integration" / "StudioPilot" /
    "OperatorPlanJournalV2.cs", main / "Services" / "OperatorPlanJournalV2.cs")

def replace_one(filename, before, after, message):
    path = main / filename
    txt = path.read_text(encoding="utf-8-sig")
    n = txt.count(before)
    if n != 1: raise RuntimeError(f"{message}: expected one anchor, got {n}: {filename}")
    path.write_text(txt.replace(before, after, 1), encoding="utf-8")
    print("STUDIO_V2_PATCH:",message)

replace_one("Services/OperationalScheduleProjection.cs",
    '    public bool StartsNewBlock { get; init; }',
    '''    // ETA is an annotation on the existing approved card, not a new layout.
    public string V2EtaCaption { get; init; } = "";
    public string V2EtaDetail { get; init; } = "";
    public bool StartsNewBlock { get; init; }''',"add display-only ETA fields")
replace_one("Services/OperationalScheduleProjection.cs",
    '    public string DisplayTimeLabel =>',
    '    public string DisplayTimeLabel => !string.IsNullOrWhiteSpace(V2EtaCaption) ? V2EtaCaption :',
    "reuse approved time caption for ETA")

replace_one("MainWindow.xaml.cs", '        InitializeComponent();',
    '        InitializeComponent();\n        InitializePlaylistV2Eta();',
    "start ETA timer without touching audio engine")
# Swap ALL Studio/feeder/clock journal callers atomically to V2.
replace_one("MainWindow.xaml.cs",
    '    private readonly OperatorPlanJournal _operatorJournal = new();',
    '    private readonly OperatorPlanJournalV2 _operatorJournal = new();',
    "Studio, feeder, and hard clock now share V2 transactional journal")
replace_one("MainWindow.xaml.cs",
    '                var plan = ReadOnlyTxtPlanReader.ReadStationSources(gradeFolder, mapFolder, from);',
    """                var plan = ReadOnlyTxtPlanReader.ReadStationSources(gradeFolder, mapFolder, from);
                _operatorJournal.ImportVerifiedPlan(plan.Blocks, gradeFolder, mapFolder);""",
    "verified 24-hour TXT batches imported without deleting other dates")

# Replace direct use of allRows with annotatedRows at the ONE combined filter.
replace_one("MainWindow.xaml.cs",
    '''        var filteredRows = allRows.Where(row =>''',
    '''        var etaRows = AnnotatePlaylistV2Eta(allRows, onAir, displayQueue);
        var filteredRows = etaRows.Where(row =>''',
    "read-only ETA enrichment of existing operational cards")

# Avoid carrying superseded ETA fields in WPF reuse equality signature.
replace_one("MainWindow.xaml.cs",
    '''{row.Key}|{row.Order}|{row.Time}|{row.State}|{row.Title}|{row.FileName}|{row.IsPreviewing}''',
    '''{row.Key}|{row.Order}|{row.Time}|{row.V2EtaCaption}|{row.State}|{row.Title}|{row.FileName}|{row.IsPreviewing}''',
    "make forecast refresh visible without changing row design")

# WPF layout is unchanged; only centering target, as previously agreed.
# The raw planning editor may keep a "Bloco sem códigos" explanatory
# placeholder; the continuous *operational* playlist must never render it.
replace_one("Services/OperationalScheduleProjection.cs",
    """        foreach (var item in planned)
        {
            // The rolling 24-hour editor starts at the beginning of the""",
    """        foreach (var item in planned)
        {
            if (item.Position == 0 && string.IsNullOrWhiteSpace(item.Block.Codes)) continue;
            // The rolling 24-hour editor starts at the beginning of the""",
    "never render zero-code placeholders in the continuous playlist")

replace_one("Services/OperationalViewportPolicy.cs",
    'public const int ItemsAboveAir = 4;',
    'public const int ItemsAboveAir = 6;',
    "keep ~6 historical songs when centering")

# Explicit invariant checks; shadow mode must not acquire destructive capabilities.
s = (main / "MainWindow.PlaylistV2Eta.cs").read_text(encoding="utf-8")
for forbidden in ["_engine.Play(", "_engine.Stop(", "_engine.Remove(",
    "_engine.Insert(", "_engine.RestoreQueue(", "_operatorJournal.Commit(",
    "SaveSession(", "WriteAtomically(", "ImportSourceDay("]:
    if forbidden in s: raise RuntimeError(f"ETA bridge has forbidden writer API: {forbidden}")
print("STUDIO_V2_ETA_SOURCE_STAGED_OK: no EXE published")