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
main=root/"main/MainWindow.xaml.cs"
if main.exists():
    src=main.read_text(encoding="utf-8-sig").splitlines()
    for i,line in enumerate(src):
        if "void OpenTtsStudioButton_Click(" in line:
            print("=== NATIVE_TTS_OPEN_HANDLER ===")
            for j in range(max(0,i-2),min(i+24,len(src))):
                print(f"{j+1:05}: {src[j][:240]}")
print("TTS_V41_READONLY_AUDIT_COMPLETE")
