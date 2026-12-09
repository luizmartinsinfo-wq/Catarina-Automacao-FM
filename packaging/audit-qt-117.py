#!/usr/bin/env python3
"""Developer-only audit for the 1.0.17 engine and MAPA TTS extraction; never run on the on-air PC.
Run from any directory: python packaging/audit-qt-117.py --output audit-qt-117.json
Rebuilds 1.0.16 in a temporary directory, then maps dependencies for manual review.
No application binaries, live settings, or installation files are modified.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import zipfile

REPO = Path(__file__).resolve().parents[1]
ARCHIVE = REPO / "CATARINA_AUTOMACAO_FM_1_0_6_CANDIDATO_FONTE_WINDOWS.zip"
EXPECTED_SHA256 = "526b461434cdbf75d32211990d9b6e6b7f790e84675f973aebe4f2d457f292e9"
PATCHES = ("107", "108", "109", "109-hours", "110", "111", "112", "113", "114", "115", "116-phantom", "116-ui")
PATTERNS = {
    "multimedia": r"\b(?:QMediaPlayer|QAudioOutput|QAudioSink|QAudioDecoder|QAudioBuffer|QMediaDevices)\b",
    "playback": r"\b(?:play|pause|stop|setSource|setPosition|setAudioOutput|setPlaybackRate)\s*\(",
    "timeline": r"\b(?:Timeline|timeline_|timeline|playNext|advance|currentItem|onAir)\b",
    "timer_and_callbacks": r"\b(?:QTimer|singleShot|connect|disconnect|deleteLater|QPointer|QThread|QtConcurrent)\b",
    "persistence": r"\b(?:QSettings|QSaveFile|QJsonDocument|QFile|checkpoint|heartbeat)\b",
    "map_tts": r"\b(?:MAPA|GRADE|TTS|Tts|tts\w*|HoraCerta|hora_certa|commercial\w*|resolve|PlannedBlock)\b",
    "widgets": r"\b(?:QWidget|QMainWindow|QDialog|QTableWidget|QMessageBox|QApplication)\b",
    "program_audio": r"\b(?:fixed|fixo|stream|trilha|bed|deck|cart|quickboard|crossfade|mix|proof|comprovacao)\w*\b",
}
FOCUS = (
    "src/ui/mainwindow.cpp", "src/ui/mainwindow.hpp",
    "src/ui/airmixsession.cpp", "src/ui/airmixsession.hpp",
    "src/ui/live_stream_session.hpp", "src/ui/quickboard.cpp",
    "src/ui/programbackground.cpp", "src/ui/dailyrepository.cpp",
    "src/ui/fixojournal.cpp", "src/ui/watchdog_main.cpp", "src/ui/main.cpp",
    "src/core/timeline.cpp", "src/core/timeline.hpp",
    "src/core/mix_engine.cpp", "src/core/fixed_schedule.cpp",
    "src/core/recovery_policy.cpp", "src/core/radio_programs.cpp",
    "src/core/legacy_txt_plan.cpp", "src/core/legacy_txt_plan.hpp",
    "src/core/audio_catalog.cpp", "src/ui/tts_shortcuts.cpp",
    "src/ui/tts_production/batch_tts.cpp", "src/ui/playlisttable.cpp",
)

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def audit(root):
    result = {}
    for rel in FOCUS:
        p = root / rel
        if not p.is_file():
            raise FileNotFoundError(rel)
        lines = p.read_text(encoding="utf-8").splitlines()
        groups = {}
        for name, pattern in PATTERNS.items():
            rx = re.compile(pattern, re.IGNORECASE)
            groups[name] = [
                {"line": i, "text": line.strip()[:300]}
                for i, line in enumerate(lines, 1) if rx.search(line)
            ]
        result[rel] = {
            "sha256": digest(p), "lines": len(lines), "matches": groups,
        }
    tests = sorted(p.relative_to(root).as_posix() for p in (root / "tests").rglob("*.cpp"))
    return {"base": "1.0.16", "archive_sha256": EXPECTED_SHA256,
            "patches": [{"name": p, "sha256": digest(REPO / "packaging" / f"patch-qt-{p}.py")}
                        for p in PATCHES],
            "focus": result, "tests": tests,
            "limitation": "Lexical inventory only, not a call graph or memory-safety proof."}

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    output = args.output.resolve()
    if digest(ARCHIVE) != EXPECTED_SHA256:
        raise RuntimeError("Base ZIP hash mismatch; audit cancelled.")
    with tempfile.TemporaryDirectory(prefix="catarina-qt117-audit-") as tmp:
        tmp = Path(tmp).resolve()
        with zipfile.ZipFile(ARCHIVE) as z:
            for item in z.infolist():
                target = (tmp / item.filename).resolve()
                if not target.is_relative_to(tmp):
                    raise RuntimeError(f"Unsafe ZIP member: {item.filename!r}; target={str(target)!r}; root={str(tmp)!r}")
            z.extractall(tmp)
        root = tmp / "CATARINA_AUTOMACAO_FM_1_0_6"
        if not (root / "CMakeLists.txt").is_file():
            raise RuntimeError("Unexpected archive layout.")
        for patch in PATCHES:
            script = REPO / "packaging" / f"patch-qt-{patch}.py"
            subprocess.run([sys.executable, str(script), str(root)], cwd=REPO, check=True)
        report = audit(root)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(f"Audit: {len(report['focus'])} files; {len(report['tests'])} existing test files. {output}")

if __name__ == "__main__":
    main()
