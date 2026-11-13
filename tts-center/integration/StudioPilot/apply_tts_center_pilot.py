#!/usr/bin/env python3
"""Stage TTS pilot on a TEMPORARY APPROVED V41 build tree only.

NEVER edits the repo's original V41 files or the installed application.
ONLY changes the TTS summary in MainWindow.Features.cs and the temporary
Catarina.Native.csproj; adds new partial WPF classes and the isolated
TTS Center source projects. MainWindow.xaml, Engine, Playlist and ETA
are HASH CHECKED and cannot be changed by this integration.
"""
from pathlib import Path
import hashlib
import shutil
import sys

if len(sys.argv) != 3:
    raise SystemExit("usage: apply_tts_center_pilot.py STAGED_V41_ROOT REPOSITORY_ROOT")
stage = Path(sys.argv[1]).resolve(strict=True)
repo = Path(sys.argv[2]).resolve(strict=True)
studio = stage / "main"
if not (studio / "Catarina.Native.csproj").is_file():
    raise RuntimeError("Studio V41 source not found under staged main")
source = repo / "tts-center" / "src"
bridge = repo / "tts-center" / "integration" / "StudioPilot"
if not source.is_dir():
    raise RuntimeError("TTS center source not found")

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

must_never_change = [
    "main/MainWindow.xaml",
    "main/MainWindow.xaml.cs",
    "main/Services/StudioPlaybackEngine.cs",
    "main/Services/TtsCommandStore.cs",
    "main/Services/TtsGateway.cs",
    "main/MainWindow.PlaylistV2Eta.cs",
    "main/Services/OperatorPlanJournalV2.cs",
]
baseline={name:digest(stage/name) for name in must_never_change if (stage/name).is_file()}
assert "main/MainWindow.xaml" in baseline, "XAML aprovado indisponível"

features=studio / "MainWindow.Features.cs"
before=features.read_text(encoding="utf-8-sig")
anchor = (
    "            IntelligentTtsSummaryPanel.Children.Add(button);\n"
    "        }\n"
    "    }\n\n"
    "    private void IntelligentTtsProfileButton_Click"
)
new=(
    "            IntelligentTtsSummaryPanel.Children.Add(button);\n"
    "        }\n"
    "        AppendTtsCenterPilotButtons();\n"
    "    }\n\n"
    "    private void IntelligentTtsProfileButton_Click"
)
if before.count(anchor) != 1:
    raise RuntimeError("TTS summary insertion anchor was changed. FAIL CLOSED.")
features.write_text(before.replace(anchor,new),encoding="utf-8")

project=studio / "Catarina.Native.csproj"
contents=project.read_text(encoding="utf-8-sig")
if contents.count("</Project>") != 1:
    raise RuntimeError("Studio project structure changed")
ref=(
    "  <ItemGroup>\n"
    '    <ProjectReference Include="../tts-center/src/Catarina.TtsCenter.Wpf/Catarina.TtsCenter.Wpf.csproj" />\n'
    "  </ItemGroup>\n"
)
if "Catarina.TtsCenter.Wpf.csproj" in contents:
    raise RuntimeError("Pilot already integrated; do not apply twice")
project.write_text(contents.replace("</Project>",ref+"</Project>"),encoding="utf-8")

dest=stage/"tts-center"/"src"
if dest.exists():
    raise RuntimeError("TTS center destination already exists")
shutil.copytree(source,dest,ignore=shutil.ignore_patterns("bin","obj"))
for name in ("MainWindow.TtsCenterPilot.cs","MainWindow.TtsGradeDropPilot.cs","MainWindow.TtsFixedPreGenerationPilot.cs","TtsStudioWindow.TtsCenterPilot.cs"):
    src=bridge/name
    dst=studio/name
    if dst.exists():
        raise RuntimeError("Conflicting file: "+str(dst))
    shutil.copy2(src,dst)

for name,sha in baseline.items():
    if digest(stage/name)!=sha:
        raise RuntimeError("Frozen V41 source was modified: "+name)
print("TTS_CENTER_STUDIO_PILOT_APPLIED_OK")
print("V41_MAIN_LAYOUT_QUEUE_PLAYLIST_ENGINE_TTS_GATEWAY_FROZEN_OK")
print("TTS_CENTER_ADDED_PROJECT_REFERENCE_WITHOUT_EXE")
