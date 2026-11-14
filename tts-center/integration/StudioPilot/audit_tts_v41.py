#!/usr/bin/env python3
"""Read-only inventory of preapproved V41 + TTS extension anchors.
Never modifies the studio, playlist or grade.
"""
from pathlib import Path
import sys

root=Path(sys.argv[1]).resolve()
checks={
 "main/Catarina.Native.csproj": [(1,130)],
 "main/MainWindow.xaml.cs": [(160,210),(1628,1655)],
 "main/MainWindow.Features.cs": [(352,399)],
 "main/MainWindow.xaml": [(584,610)],
 "main/TtsStudioWindow.xaml.cs": [(1,48),(135,202)],
 "main/TtsStudioWindow.xaml": [(1,110)],
 "main/Services/TtsCommandStore.cs": [(55,160)],
 "main/Services/TtsGateway.cs": [(1,130)],
 "main/TtsStudioWindow.xaml.cs": [(50,135)],
}
for file,ranges in checks.items():
    p=root/file
    if not p.is_file():
        print("MISSING",file)
        continue
    lines=p.read_text(encoding="utf-8-sig").splitlines()
    for a,b in ranges:
        print(f"=== V41_SOURCE {file} {a}-{b} ===")
        for i in range(a-1,min(b,len(lines))):
            print(f"{i+1:05}: {lines[i][:240]}")
print("=== GRADE_CARD_LAYOUT_LOOKUP ===")
for rel in ("main/MainWindow.xaml", "main/MainWindow.Features.cs",
            "main/MainWindow.PlaylistV2Eta.cs"):
    file=root/rel
    if not file.exists(): continue
    lines=file.read_text(encoding="utf-8-sig").splitlines()
    match_tokens=("ItemsControl", "DataTemplate", "QueueGrid", "MainPlaylist",
                  "Timeline", "card", "Card", "NowPlaying", "Tocando",
                  "TTS", "Locução", "Locucao", "QueueEntry", "OnAir")
    found=[]
    for i,line in enumerate(lines):
        if any(tok in line for tok in match_tokens): found.append(i)
    print("=== CARD_MATCHES",rel,len(found))
    groups=set()
    for index in found:
        if rel.endswith(".xaml") and any(tok in lines[index] for tok in ("ItemsControl","DataTemplate","QueueGrid","MainPlaylist","Timeline","Locução","TTS","Tocando")):
            for j in range(max(0,index-8),min(len(lines),index+18)): groups.add(j)
        elif rel.endswith(".cs") and any(tok in lines[index] for tok in ("Card","Timeline","Locução","TTS")):
            for j in range(max(0,index-2),min(len(lines),index+5)): groups.add(j)
    for j in sorted(groups)[:650]:
        print(f"CARD|{rel}:{j+1:05}: {lines[j][:260]}")
main=root/"main/MainWindow.xaml.cs"
if main.exists():
    src=main.read_text(encoding="utf-8-sig").splitlines()
    for i,line in enumerate(src):
        if "void OpenTtsStudioButton_Click(" in line:
            print("=== NATIVE_TTS_OPEN_HANDLER ===")
            for j in range(max(0,i-2),min(i+24,len(src))):
                print(f"{j+1:05}: {src[j][:240]}")
for rel, begin, end in [
    ("main/MainWindow.xaml", 1130, 1350),
    ("main/MainWindow.PlaylistV2Eta.cs", 1, 260),
    ("main/MainWindow.xaml.cs", 340, 390)
]:
    p = root/rel
    if not p.exists(): continue
    all_lines = p.read_text(encoding="utf-8-sig").splitlines()
    print("=== TTS_GRADE_CARD_FOCUSED",rel,begin,end)
    for i in range(begin-1,min(len(all_lines),end)):
        print(f"FOCUSED|{rel}:{i+1:05}: {all_lines[i][:290]}")
print("=== TTS_GRADE_NATIVE_ROW_MODELS ===")
for p in (root/"main").rglob("*.cs"):
    if any(x in ("obj","bin") for x in p.parts): continue
    lines=p.read_text(encoding="utf-8-sig").splitlines()
    for i,line in enumerate(lines):
        if any(tag in line for tag in ("class OperationalScheduleRow",
                                    "record OperationalScheduleRow",
                                    "class OperationalPlaylistRow",
                                    "record OperationalPlaylistRow",
                                    "class OperationalTimelineRow")):
            print("ROW_TYPE",p.relative_to(root),i+1)
            for j in range(max(0,i-3),min(len(lines),i+160)):
                print(f"ROW|{p.relative_to(root)}:{j+1:05}: {lines[j][:220]}")
print("TTS_V41_READONLY_AUDIT_COMPLETE")
