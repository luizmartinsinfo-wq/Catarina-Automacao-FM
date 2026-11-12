"""Catarina V40 Rev8.5.6 -- repair future-block vs queue destinations and PAUSA lifecycle.
Apply strictly AFTER the full 8.5.5 series. SOURCE + TESTS ONLY, no EXE release.
"""
from pathlib import Path
import sys
root=Path(sys.argv[1]); main=root/'main'

def apply(rel, old, new, desc):
    path=main/rel
    s=path.read_text(encoding='utf-8-sig')
    count=s.count(old)
    if count!=1: raise RuntimeError(f'{desc} [{rel}]: expected one anchor; got {count}')
    path.write_text(s.replace(old,new,1),encoding='utf-8')
    print('APPLIED',desc)

# 1. A _preparedKeys token is not proof an audio is currently queued. An empty,
#    skipped or formerly queued future block remains a valid journal edit.
apply('MainWindow.xaml.cs', '''            if (_preparedKeys.Contains(key) || _hardStartInProgress.Contains(key) ||
                _engine.QueueSnapshot().Any(item => string.Equals(item.BlockKey, key,
                    StringComparison.OrdinalIgnoreCase)))
                throw new InvalidOperationException("Este bloco já foi preparado ou entrou na fila. " +
                    "Faça a alteração diretamente na fila de reprodução.");''',
'''            // Only REAL playback state locks an edit: a scheduled future key
            // can remain in _preparedKeys after the last queued item is removed,
            // a failed preparation, or a previous session. Such a stale token
            // must not permanently make a future block read-only.
            var liveQueue = _engine.QueueSnapshot();
            var liveAir = _engine.CurrentEntrySnapshot();
            if (!FutureBlockEditAdmission.CanEdit(
                    key, _hardStartInProgress.Contains(key),
                    liveAir?.BlockKey, liveQueue.Select(item => item.BlockKey)))
                throw new InvalidOperationException("O bloco está realmente no AR ou na fila " +
                    "atual. Edite os cartões NA FILA, sem alterar a execução preparada.");''',
 'prepared key is not live queue')

# Reopening future editing after committed journal edit is intentional. Discard
# per-row suppressions for THIS block; journal edit now owns its contents.
apply('MainWindow.xaml.cs',
'''            System.Threading.Interlocked.Increment(ref _operatorPlanRevision);
            _lastClockRefresh = DateTime.MinValue;
            _mainTimelineSignature = "";
            _operationalScheduleSignature = "";
            _ = RefreshMainTimelineAsync(); // background verification only''',
'''            // A new confirmed journal snapshot supersedes an old feeder
            // reservation that is no longer backed by an AR/queue item.
            // Do this ONLY after the atomic commit, never while the feeder
            // might still own a live block.
            var postQueue = _engine.QueueSnapshot();
            var postAir = _engine.CurrentEntrySnapshot();
            if (FutureBlockEditAdmission.CanEdit(key, _hardStartInProgress.Contains(key),
                    postAir?.BlockKey, postQueue.Select(item => item.BlockKey)))
            {
                var wasPrepared = _preparedKeys.Remove(key);
                _operatorSuppressedPlanKeys.RemoveWhere(rowKey => rowKey.StartsWith(
                    key + "|", StringComparison.OrdinalIgnoreCase));
                if (wasPrepared)
                    StudioEventLog.Write("BLOCO_FUTURO_PREPARADO_LIBERADO", key);
            }
            System.Threading.Interlocked.Increment(ref _operatorPlanRevision);
            _lastClockRefresh = DateTime.MinValue;
            _mainTimelineSignature = "";
            _operationalScheduleSignature = "";
            _ = RefreshMainTimelineAsync(); // background verification only''',
'commit releases stale prepared marker')

# Future insert uses operator journal, not _engine.Insert(). Every file/code
# pair stays together and the result persists through a full restart.
anchor='''    private void AddLibraryAudio(QueueEntry audio, string? afterId = null)
    {'''
new='''    private static bool FutureInsertBeforeRow(DragEventArgs e, DataGridRow? row) =>
        row is not null && e.GetPosition(row).Y < row.ActualHeight * 0.5;

    // Future GRADE/MAPA editing and the AR queue have different authorities.
    // Inserting onto a future TXT card must update the operator journal, NOT
    // accidentally append an unrelated manual entry after the current queue.
    private bool InsertAudioIntoFutureBlock(OperationalScheduleRow? target,
        QueueEntry incoming, bool before)
    {
        if (target is not { CanEditFuture: true, PlannedItem: { } planned })
        {
            SetStatus("Escolha um cartão editável do bloco futuro para inserir.", true);
            return false;
        }
        if (string.IsNullOrWhiteSpace(incoming.Path) || !File.Exists(incoming.Path))
        {
            SetStatus("Áudio não inserido: arquivo MP3/WAV indisponível.", true);
            return false;
        }
        var code = !string.IsNullOrWhiteSpace(incoming.Code) ? incoming.Code.Trim() :
            AcervoCodeStore.ResolveForPath(incoming.Path);
        if (string.IsNullOrWhiteSpace(code))
        {
            SetStatus("Cadastre um código para o áudio no Acervo antes de incluí-lo " +
                "no TXT futuro. Nenhum arquivo foi enviado à fila do AR.", true);
            return false;
        }
        var key = ManualBatchPreparationPlanner.Key(planned.Block);
        var available = _mainAllRows.Any(item => string.Equals(
                ManualBatchPreparationPlanner.Key(item.Block), key,
                    StringComparison.OrdinalIgnoreCase))
            ? _mainAllRows : _operationalBrowsePlanRows;
        var current = FutureAudioPinPolicy.Current(planned.Block, available);
        var index = FutureBlockEditAdmission.InsertionIndex(
            planned.Position, current.Codes.Length, before);
        var codes = current.Codes.ToList();
        var paths = current.AudioPaths.ToList();
        codes.Insert(index, code);
        paths.Insert(index, Path.GetFullPath(incoming.Path));
        return TryCommitFutureCodes(planned.Block, codes,
            "Áudio incluído no bloco FUTURO (não na fila atual)", paths);
    }

'''+anchor
apply('MainWindow.xaml.cs',anchor,new,'future insertion uses journal')

# Buttons adding audio from library also target a selected future block.
apply('MainWindow.xaml.cs',
'''    private void AddLibraryAudio(QueueEntry audio, string? afterId = null)
    {
        // The Studio's card selection is the operator's insertion point.
        // The hidden technical QueueGrid must not override that decision.
        if (afterId is null && !TryGetStudioInsertionPoint(out afterId)) return;''',
'''    private void AddLibraryAudio(QueueEntry audio, string? afterId = null,
        bool queueOnly = false)
    {
        // Library buttons respect a selected FUTURE card. QueueGrid uses
        // queueOnly=true and never redirects to an unrelated future date.
        if (!queueOnly && afterId is null &&
            SelectedOperationalRow() is { CanEditFuture: true } future)
        {
            InsertAudioIntoFutureBlock(future, audio, before: false);
            return;
        }
        if (afterId is null && !queueOnly && !TryGetStudioInsertionPoint(out afterId)) return;''',
 'library insertion respects future selection')

# A planned card can never resolve to a real queue insertion anchor.
apply('MainWindow.xaml.cs',
'''    private string? ResolveInsertionAfterId(OperationalScheduleRow? target)
    {
        if (target?.QueuedItem is { } queued) return queued.Id;''',
'''    private string? ResolveInsertionAfterId(OperationalScheduleRow? target)
    {
        if (target is { CanEditFuture: true }) return null;
        if (target?.QueuedItem is { } queued) return queued.Id;''',
'future positions must not become queue IDs')

# A pause dropped onto a future card previously became a phantom end-of-queue
# marker. Prevent it *before* drag completion so no confusing insertion line.
apply('MainWindow.xaml.cs',
'''            else if (e.Data.GetDataPresent(typeof(PauseMarkerDrag))) e.Effects = DragDropEffects.Copy;''',
'''            else if (e.Data.GetDataPresent(typeof(PauseMarkerDrag)))
                e.Effects = PauseQueuePlacementPolicy.IsValidDropTarget(
                    target?.QueuedItem is not null, target?.State,
                    target?.QueuedItem?.IsPauseCommand == true)
                    ? DragDropEffects.Copy : DragDropEffects.None;''',
 'pause drag over only accepts live queue')
apply('MainWindow.xaml.cs',
'''        else if (e.Data.GetDataPresent(typeof(PauseMarkerDrag)))
            InsertPauseAfter(target?.QueuedItem?.Id);''',
'''        else if (e.Data.GetDataPresent(typeof(PauseMarkerDrag)))
        {
            if (!PauseQueuePlacementPolicy.IsValidDropTarget(
                    target?.QueuedItem is not null, target?.State,
                    target?.QueuedItem?.IsPauseCommand == true))
                SetStatus("PAUSA não inserida: o cartão futuro ainda não faz parte da fila. " +
                    "Não é permitido transformar o bloco futuro em pausa da fila atual.", true);
            else InsertPauseAfter(target!.QueuedItem!.Id);
        }''',
 'pause drop cannot append to wrong queue')

# The ReadingItem is a special active-queue marker. Never silently attach it
# after some unrelated audio when dropped on future TXT.
apply('MainWindow.xaml.cs',
'''        else if (e.Data.GetData(typeof(ReadingItem)) is ReadingItem reading)
        {
            var marker = BuildReadingMarker(reading);
            _engine.Insert(marker, ResolveInsertionAfterId(target));
            SetStatus("Leitura adicionada à grade: " + reading.Name + " · abrirá automaticamente no ponto programado.");
        }''',
'''        else if (e.Data.GetData(typeof(ReadingItem)) is ReadingItem reading)
        {
            if (target is { CanEditFuture: true })
                SetStatus("Leitura não inserida: o bloco futuro precisa de um comando " +
                    "de leitura cadastrado. Nenhuma leitura foi jogada ao fim da fila.", true);
            else if (target is { QueuedItem: { } } queuedTarget)
            {
                var marker = BuildReadingMarker(reading);
                _engine.Insert(marker, queuedTarget.QueuedItem.Id);
                SetStatus("Leitura incluída na fila após o item escolhido: " + reading.Name);
            }
            else SetStatus("Escolha um áudio real da fila para inserir a leitura.", true);
        }''',
 'reading marker cannot materialize in wrong block')

# For folder draws, insert selected MP3 into the TARGET plan or real queue.
apply('MainWindow.xaml.cs',
'''                        AddLibraryAudio(randomAudio, ResolveInsertionAfterId(target));
                        SetStatus("🎲 " + Path.GetFileName(quickFolder) + ": " +
                            randomAudio.Title + " · sorteado e fixado na grade.");''',
'''                        if (target is { CanEditFuture: true })
                            InsertAudioIntoFutureBlock(target, randomAudio,
                                before: FutureInsertBeforeRow(e, row));
                        else if (target is { QueuedItem: { } queuedAudio })
                            AddLibraryAudio(randomAudio, queuedAudio.Id,
                                queueOnly: true);
                        else SetStatus("Escolha um cartão real da fila ou do bloco futuro " +
                            "para sortear a pasta. Nenhum áudio foi anexado ao fim.", true);''',
'folder draw has explicit destination')

apply('MainWindow.xaml.cs',
'''            if (CanDropAcrossOperationalCategories(null, target, audio)) AddLibraryAudio(audio, ResolveInsertionAfterId(target));
            else SetStatus("Inserção bloqueada pelas permissões de categoria em Ajustes > Programação.", true);''',
'''            if (!CanDropAcrossOperationalCategories(null, target, audio))
                SetStatus("Inserção bloqueada pelas permissões de categoria em Ajustes > Programação.", true);
            else if (target is { CanEditFuture: true })
                InsertAudioIntoFutureBlock(target, audio, before: FutureInsertBeforeRow(e, row));
            else if (target is { QueuedItem: { } queuedAudio })
                AddLibraryAudio(audio, queuedAudio.Id, queueOnly: true);
            else SetStatus("Solte o arquivo sobre um cartão real: nada foi inserido no fim.", true);''',
'dropped library audio has explicit destination')
apply('MainWindow.xaml.cs',
'''            if (CanDropAcrossOperationalCategories(null, target, droppedAudio)) AddLibraryAudio(droppedAudio, ResolveInsertionAfterId(target));
            else SetStatus("Inserção bloqueada pelas permissões de categoria em Ajustes > Programação.", true);''',
'''            if (!CanDropAcrossOperationalCategories(null, target, droppedAudio))
                SetStatus("Inserção bloqueada pelas permissões de categoria em Ajustes > Programação.", true);
            else if (target is { CanEditFuture: true })
                InsertAudioIntoFutureBlock(target, droppedAudio, before: FutureInsertBeforeRow(e, row));
            else if (target is { QueuedItem: { } queuedAudio })
                AddLibraryAudio(droppedAudio, queuedAudio.Id, queueOnly: true);
            else SetStatus("Solte sobre um cartão real; áudio não inserido no fim.", true);''',
'dropped MP3 has explicit destination')

# Legacy technical queue grid remains queue ONLY, even if a future card is
# selected on the main Studio tab.
apply('MainWindow.xaml.cs',
'''        AddLibraryAudio(audio, (row?.Item as QueueEntry)?.Id);
        e.Handled = true;''',
'''        AddLibraryAudio(audio, (row?.Item as QueueEntry)?.Id, queueOnly: true);
        e.Handled = true;''',
 'legacy queue drop stays in queue')

# A DRAG drop outside all queue rows must NEVER create a pause at the end.
apply('MainWindow.xaml.cs',
'''        if (e.Data.GetDataPresent(typeof(PauseMarkerDrag)))
        {
            InsertPauseAfter((row?.Item as QueueEntry)?.Id);
            e.Handled = true;
            return;
        }''',
'''        if (e.Data.GetDataPresent(typeof(PauseMarkerDrag)))
        {
            if (row?.Item is QueueEntry queued)
                InsertPauseAfter(queued.Id);
            else SetStatus("PAUSA não criada: solte sobre um item da fila.", true);
            e.Handled = true;
            return;
        }''',
 'technical queue pause drops require target')

# Prevent repeated clicks/drops from creating two adjacent pause markers,
# while preserving intentionally separate future pauses.
apply('MainWindow.xaml.cs',
'''    private void InsertPauseAfter(string? afterId)
    {
        _engine.Insert(QueueEntry.PauseMarker(), afterId);''',
'''    private void InsertPauseAfter(string? afterId)
    {
        if (PauseQueuePlacementPolicy.AlreadyPendingNext(
                _engine.QueueSnapshot(), afterId, _engine.CurrentEntrySnapshot()?.Id))
        {
            SetStatus("Já existe PAUSA exatamente neste ponto. " +
                "Nenhum marcador duplicado foi incluído.", true);
            return;
        }
        _engine.Insert(QueueEntry.PauseMarker(), afterId);''',
 'pause insertion deduplicates adjacent marker')

# Make the X available for scheduled pause even if the operator disabled
# MUSIC deletion permissions; PAUSA is a control and not a music file.
apply('MainWindow.Settings.cs',
'''    private bool CanDeleteOperationalRow(OperationalScheduleRow row)
    {
        if (OperationalIsVinheta(row) && !_allowDeleteVinhetas)''',
'''    private bool CanDeleteOperationalRow(OperationalScheduleRow row)
    {
        if (row.QueuedItem is { IsPauseCommand: true } marker &&
            string.Equals(marker.Code, "@PAUSA", StringComparison.OrdinalIgnoreCase))
            return true; // A PAUSA manual não é uma música nem um comercial.
        if (OperationalIsVinheta(row) && !_allowDeleteVinhetas)''',
 'manual pause removal not gated by music permission')

# Explicit selective cleanup with confirmation, never touching reading
# markers (@LEITURA) or an already consumed active pause marker.
apply('Services/StudioPlaybackEngine.cs',
'''    public int RemoveBlock(string blockKey)
    {''',
'''    public int RemovePendingPauseMarkers()
    {
        int removed;
        lock (_sync)
        {
            ThrowIfDisposed();
            removed = _queue.RemoveAll(item => PauseQueuePlacementPolicy.IsManualPause(item));
        }
        if (removed > 0) QueueChanged?.Invoke();
        return removed;
    }

    public int RemoveBlock(string blockKey)
    {''',
 'engine removes only pending manual PAUSA')

apply('MainWindow.Settings.cs',
'''        panel.Children.Add(rebuildPlaylistCache);
        return WrapSettings(panel);''',
'''        panel.Children.Add(rebuildPlaylistCache);
        var purgePendingPauses = new Button
        {
            Content = "Ⅱ REMOVER PAUSAS PENDENTES DA FILA",
            MinWidth = 275, HorizontalContentAlignment = HorizontalAlignment.Left,
            ToolTip = "Remove somente comandos @PAUSA pendentes, nunca a PAUSA ativa, leituras ou áudios. Solicita confirmação."
        };
        purgePendingPauses.Click += (_, _) =>
        {
            var pending = _engine.QueueSnapshot().Count(PauseQueuePlacementPolicy.IsManualPause);
            if (pending == 0)
            {
                SetStatus("Não existem PAUSAS manuais pendentes na fila.");
                return;
            }
            if (MessageBox.Show(this,
                    $"Remover {pending} PAUSA(s) MANUAIS pendentes da fila?\\n\\n" +
                    "Esta ação não remove leituras nem interrompe o áudio no AR. " +
                    "PAUSA que já entrou em execução exige PLAY para continuar.",
                    "Confirmar remoção de PAUSAS", MessageBoxButton.YesNo,
                    MessageBoxImage.Warning, MessageBoxResult.No) != MessageBoxResult.Yes)
                return;
            var removed = _engine.RemovePendingPauseMarkers();
            SaveSession(silent: true);
            _operationalScheduleSignature = "";
            RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
            StudioEventLog.Write("PAUSAS_PENDENTES_LIMPAS", $"removed={removed}");
            SetStatus($"{removed} PAUSA(s) pendente(s) removida(s) e alteração salva; AR preservado.");
        };
        panel.Children.Add(purgePendingPauses);
        return WrapSettings(panel);''',
 'selective pending pause maintenance button')

# The right-click/X handler from Rev8.5.2 must explain active PAUSA clearly.
apply('MainWindow.xaml.cs',
'''        SetStatus("Exclusão não realizada: este áudio não está mais em uma parte " +
            "editável da playlist. Atualize e selecione novamente.", true);''',
'''        if (selected.State == "PAUSA ATIVA")
        {
            SetStatus("PAUSA ATIVA: este marcador já saiu da fila. " +
                "Pressione PLAY para continuar; a limpeza remove apenas PAUSAS pendentes.", true);
            return;
        }
        SetStatus("Exclusão não realizada: este áudio não está mais em uma parte " +
            "editável da playlist. Atualize e selecione novamente.", true);''',
 'active pause is not a deletable pending marker')

# Pure helpers and tests are compiled in CI without touching audio devices.
(main/'Services'/'FutureBlockEditAdmission.cs').write_text('''namespace Catarina.Native.Services;

// A persisted preparation token alone does not prove a scheduled block is
// currently queued. Only the actual AR/current block or a queue entry can
// make an otherwise-future TXT block unavailable for journal editing.
public static class FutureBlockEditAdmission
{
    public static bool CanEdit(string blockKey, bool hardInProgress,
        string? onAirBlockKey, IEnumerable<string?> queuedBlockKeys)
    {
        if (string.IsNullOrWhiteSpace(blockKey) || hardInProgress) return false;
        if (string.Equals(onAirBlockKey, blockKey,
                StringComparison.OrdinalIgnoreCase)) return false;
        return !queuedBlockKeys.Any(key => string.Equals(key, blockKey,
            StringComparison.OrdinalIgnoreCase));
    }

    public static int InsertionIndex(int plannedPosition, int count, bool before)
    {
        if (count < 0) throw new ArgumentOutOfRangeException(nameof(count));
        // Position zero is a "Bloco sem códigos" placeholder, not an audio.
        if (plannedPosition <= 0) return 0;
        return Math.Clamp(plannedPosition - 1 + (before ? 0 : 1), 0, count);
    }
}
''',encoding='utf-8')
(main/'Services'/'PauseQueuePlacementPolicy.cs').write_text('''using Catarina.Native.Models;
namespace Catarina.Native.Services;

public static class PauseQueuePlacementPolicy
{
    public static bool IsManualPause(QueueEntry entry) =>
        entry.IsPauseCommand && string.Equals(entry.Code, "@PAUSA",
            StringComparison.OrdinalIgnoreCase);

    public static bool IsValidDropTarget(bool hasQueuedItem, string? state,
        bool targetIsPause) => hasQueuedItem && !targetIsPause &&
        state is "NA FILA" or "DESATIVADO" or "NO AR";

    // Does the marker immediately FOLLOW the intended anchor? A repeated
    // click/drag must not accidentally create consecutive PAUSAs.
    public static bool AlreadyPendingNext(IReadOnlyList<QueueEntry> queued,
        string? afterId, string? onAirId)
    {
        if (string.IsNullOrWhiteSpace(afterId))
            return queued.Count > 0 && IsManualPause(queued[^1]);
        if (string.Equals(afterId, onAirId, StringComparison.OrdinalIgnoreCase))
            return queued.Count > 0 && IsManualPause(queued[0]);
        var index = -1;
        for (var i = 0; i < queued.Count; i++)
            if (string.Equals(queued[i].Id, afterId, StringComparison.OrdinalIgnoreCase))
                { index = i; break; }
        return index >= 0 && index + 1 < queued.Count &&
            IsManualPause(queued[index + 1]);
    }
}
''',encoding='utf-8')

test=main/'tests'/'FutureQueuePauseIntegritySmoke';test.mkdir(parents=True,exist_ok=True)
(test/'FutureQueuePauseIntegritySmoke.csproj').write_text('''<Project Sdk="Microsoft.NET.Sdk">
<PropertyGroup><OutputType>Exe</OutputType><TargetFramework>net10.0</TargetFramework>
<ImplicitUsings>enable</ImplicitUsings><Nullable>enable</Nullable></PropertyGroup>
<ItemGroup>
<Compile Include="../../Services/FutureBlockEditAdmission.cs" Link="FutureBlockEditAdmission.cs" />
<Compile Include="../../Services/PauseQueuePlacementPolicy.cs" Link="PauseQueuePlacementPolicy.cs" />
<Compile Include="../../Models/QueueEntry.cs" Link="QueueEntry.cs" />
</ItemGroup></Project>
''',encoding='utf-8')
# QueueEntry.FromFile references AcervoCodeStore; fake needed for independent pure smoke.
(test/'AcervoStub.cs').write_text('''namespace Catarina.Native.Services;
public static class AcervoCodeStore { public static Catarina.Native.Models.QueueEntry ApplyTo(
    Catarina.Native.Models.QueueEntry entry) => entry; }
''',encoding='utf-8')
(test/'Program.cs').write_text('''using Catarina.Native.Models;
using Catarina.Native.Services;
static void Check(bool ok, string reason) { if (!ok) throw new Exception(reason); }
const string a="GRADE|2026-11-12T01:00|grade.txt";
const string b="MAPA|2026-11-12T01:15|mapa.txt";
var keys=new[]{"GRADE|2026-11-12T00:30|grade.txt"};
Check(FutureBlockEditAdmission.CanEdit(a,false,null,keys), "stale prepared marker cannot lock a real future block");
Check(!FutureBlockEditAdmission.CanEdit(a,false,a,keys), "on-air block is locked");
Check(!FutureBlockEditAdmission.CanEdit(a,false,null,new[]{a}), "queued block is locked");
Check(!FutureBlockEditAdmission.CanEdit(a,true,null,Array.Empty<string>()), "hard in progress is locked");
Check(FutureBlockEditAdmission.CanEdit(b,false,null,new[]{a}), "MAPA and GRADE are independent");
Check(FutureBlockEditAdmission.InsertionIndex(0,0,false)==0, "empty future block insert 0");
Check(FutureBlockEditAdmission.InsertionIndex(1,3,true)==0, "insert before first");
Check(FutureBlockEditAdmission.InsertionIndex(2,3,false)==2, "insert after second");
Check(FutureBlockEditAdmission.InsertionIndex(3,3,false)==3, "insert after last");
var music=new QueueEntry { Id="m1",Code="M001",Path="abc.mp3"};
var music2=new QueueEntry { Id="m2",Code="M002",Path="xyz.mp3"};
var pause=QueueEntry.PauseMarker();
var reading=QueueEntry.ReadingMarker("bulletin.txt");
Check(PauseQueuePlacementPolicy.IsManualPause(pause), "manual PAUSA identified");
Check(!PauseQueuePlacementPolicy.IsManualPause(reading), "reading is never purged as a PAUSA");
Check(PauseQueuePlacementPolicy.IsValidDropTarget(true,"NA FILA",false), "queued pause drop valid");
Check(PauseQueuePlacementPolicy.IsValidDropTarget(true,"NO AR",false), "on air pause insertion valid");
Check(!PauseQueuePlacementPolicy.IsValidDropTarget(false,"PROGRAMADO",false), "future planned drop MUST reject");
Check(!PauseQueuePlacementPolicy.IsValidDropTarget(true,"PAUSA ATIVA",true), "active pause drop rejected");
var sequence=new [] {music,pause,music2,reading};
Check(PauseQueuePlacementPolicy.AlreadyPendingNext(sequence,"m1",null), "double pause after m1 rejected");
Check(!PauseQueuePlacementPolicy.AlreadyPendingNext(sequence,"m2",null), "pause after m2 not duplicated");
Check(PauseQueuePlacementPolicy.AlreadyPendingNext(new[]{pause,music2},"air","air"), "on air duplicate rejected");
Check(sequence.Count(PauseQueuePlacementPolicy.IsManualPause)==1, "selective cleanup would leave @LEITURA");
Console.WriteLine("FUTURE_QUEUE_PAUSE_INTEGRITY_SMOKE_OK: stale reservation, insertion, pause drop, duplicate, reading protected");
''',encoding='utf-8')
print('REV856_SOURCE_PATCH_OK',main)