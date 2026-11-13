#!/usr/bin/env python3
"""Read-only safety audit of approved V41 native source vs isolated TTS pilot.

This is an *anchor/contract* audit, not a C# compiler or runtime proof.
Run before staging. Does not edit any files, grade, TXT, engine or layout.
"""
from pathlib import Path
from zipfile import ZipFile
import sys


def require(condition, reason):
    if not condition:
        raise RuntimeError("CATARINA_TTS_NATIVE_AUDIT_FAILED: " + reason)


def main(root: Path):
    archive = root / "Catarina_V40_Rev8_5_Fonte_Playlist_Plano_WPF.zip"
    require(archive.is_file(), "Fonte original aprovada indisponível")
    with ZipFile(archive) as z:
        require(z.testzip() is None, "Fonte ZIP original corrompida")
        expected = {
            "main/MainWindow.xaml.cs",
            "main/MainWindow.xaml",
            "main/Services/OperatorPlanJournal.cs",
            "main/Services/OperationalScheduleProjection.cs",
            "main/Services/FutureAudioPinPolicy.cs",
            "main/Services/TtsCommandStore.cs",
            "main/Services/StudioPlaybackEngine.cs",
        }
        require(expected.issubset(z.namelist()),
                "Fonte nativa diferente: componentes essenciais ausentes")
        native = z.read("main/MainWindow.xaml.cs").decode("utf-8-sig")
        pinned = z.read("main/Services/FutureAudioPinPolicy.cs").decode("utf-8-sig")
        tts = z.read("main/Services/TtsCommandStore.cs").decode("utf-8-sig")
    for token in [
        "OperationalScheduleGrid_DragOver(",
        "OperationalScheduleGrid_Drop(",
        "KeepOperationalPositionWhileEditing(",
        "DropBeforeRow(",
        "TryCommitFutureCodes(",
        "RowsInOperationalGrid(",
        "HighlightOperationalDropRow(",
    ]:
        require(token in native, "Gancho WPF original alterado: " + token)
    require("FuturePinnedSequence Current(" in pinned and
            "PinnedAudioPaths" in pinned,
            "Preservação de MP3 fixado não está disponível")
    require("PrepareCodesAsync(" in tts and
            "TtsPreparedAudioIndex.Find(" in tts,
            "Alimentador/cached TTS original alterado")

    stage = (root / "tts-center/integration/StudioPilot"
             / "apply_tts_center_pilot.py").read_text(encoding="utf-8-sig")
    bridge = (root / "tts-center/integration/StudioPilot"
              / "MainWindow.TtsGradeDropPilot.cs").read_text(encoding="utf-8-sig")
    pregen = (root / "tts-center/integration/StudioPilot"
              / "MainWindow.TtsFixedPreGenerationPilot.cs").read_text(
                  encoding="utf-8-sig")
    eta = (root / "playlist-v2/integration/StudioPilot"
           / "MainWindow.PlaylistV2Eta.cs").read_text(encoding="utf-8-sig")
    for name in [
        "MainWindow.TtsCenterPilot.cs",
        "MainWindow.TtsGradeDropPilot.cs",
        "MainWindow.TtsFixedPreGenerationPilot.cs",
    ]:
        require(name in stage, "A compilação não inclui " + name)
    for token in [
        "UIElement.PreviewDropEvent",
        "UIElement.PreviewDragOverEvent",
        "TtsGradeCommandGate.TryAuthorize(",
        "TtsNativeDropPolicy.Decide(",
        "TryCommitFutureCodes(",
        "FutureAudioPinPolicy.Current(",
        "TtsProviderCredentialVault.HasKey(",
        "KeepOperationalPositionWhileEditing(",
    ]:
        require(token in bridge, "Integração de drop incompleta: " + token)
    for forbidden in [
        "_engine.Play(", "_engine.Next(", "_engine.RestoreQueue(",
        "SaveSession(", "File.WriteAllText(", "File.Delete(",
    ]:
        require(forbidden not in bridge,
                "O drop tenta alterar reprodução/playlist por atalho: "+forbidden)
    for token in [
        "StartTtsFixedPreparationPilot(",
        "TtsPlaylistPreparationPlanner.Evaluate(",
        "TtsCommandStore.PrepareCodesAsync(",
        "TtsPreparationStateStore",
        "Task.Run(",
        "TtsProviderCredentialVault.ReadForRequest(",
    ]:
        require(token in pregen,
                "Pré-geração não isola trabalho ou não usa ETA: " + token)
    require("DateTimeOffset? ActualEta" in eta and
            "reliableEta" in eta and
            "_v2EtaPublished" in pregen,
            "A pré-geração usaria nominal TXT em vez de ETA real")
    require("MainWindow.xaml" in stage and "must_never_change" in stage,
            "A proteção da interface aprovada foi removida")
    print("CATARINA_TTS_NATIVE_ANCHORS_AND_FROZEN_LAYOUT_OK")
    print("NOTE: C# compilation, Windows WPF drag/drop and on-air playback")
    print("      still require real Windows acceptance tests.")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("usage: verify_tts_native_pilot.py REPOSITORY_ROOT")
    main(Path(sys.argv[1]).resolve(strict=True))
