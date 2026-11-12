"""V40 Rev8.5.6 -- source-only repair of future TXT/queue states and PAUSA.
Apply strictly after Rev8.5.1-8.5.5 patched sources. Never publishes an EXE.
"""
from pathlib import Path
import sys
r=Path(sys.argv[1]); m=r/'main'
def repl(file, old, new, why):
 p=m/file;s=p.read_text(encoding='utf-8-sig')
 n=s.count(old)
 if n!=1:raise RuntimeError(f'{why}: {file}: expected one match, got {n}')
 p.write_text(s.replace(old,new,1),encoding='utf-8')
 print('FIXED:',why)

# _preparedKeys alone is not proof that a future block is in the live buffer.
# Only the actual current AR entry, the pending queue or hard-clock preflight
# can forbid a journal edit. Do not touch the engine from this check.
repl('MainWindow.xaml.cs',
'''            if (_preparedKeys.Contains(key) || _hardStartInProgress.Contains(key) ||
                _engine.QueueSnapshot().Any(item => string.Equals(item.BlockKey, key,
                    StringComparison.OrdinalIgnoreCase)))
                throw new InvalidOperationException("Este bloco já foi preparado ou entrou na fila. " +
                    "Faça a alteração diretamente na fila de reprodução.");''',
'''            // Um marcador antigo de bloco preparado não é uma fila viva.
            // Confirmar a existência real na fila/AR, sob a mesma operação UI.
            if (!FutureBlockEditAdmission.CanEdit(key,
                    _hardStartInProgress.Contains(key),
                    _engine.CurrentEntrySnapshot()?.BlockKey,
                    _engine.QueueSnapshot().Select(item => item.BlockKey)))
                throw new InvalidOperationException("Este bloco está realmente na fila " +
                    "ou no AR. Edite os cartões NA FILA, sem alterar a sequência preparada.");''',
'future edit no longer falsely blocked by historical prepared key')
repl('MainWindow.xaml.cs',
'''            System.Threading.Interlocked.Increment(ref _operatorPlanRevision);
            _lastClockRefresh = DateTime.MinValue;
            _mainTimelineSignature = "";
            _operationalScheduleSignature = "";
            _ = RefreshMainTimelineAsync(); // background verification only''',
'''            // Só após o COMMIT atômico é permitido liberar um marcador
            // antigo que não corresponde a nenhum item vivo da fila/AR.
            if (FutureBlockEditAdmission.CanEdit(key,
                    _hardStartInProgress.Contains(key),
                    _engine.CurrentEntrySnapshot()?.BlockKey,
                    _engine.QueueSnapshot().Select(item => item.BlockKey)))
            {
                if (_preparedKeys.Remove(key))
                    StudioEventLog.Write("BLOCO_PREPARADO_OBSOLETO_LIBERADO", key);
                // O diário agora é autoridade sobre esse bloco completo.
                _operatorSuppressedPlanKeys.RemoveWhere(x => x.StartsWith(
                    key + "|", StringComparison.OrdinalIgnoreCase));
            }
            System.Threading.Interlocked.Increment(ref _operatorPlanRevision);
            _lastClockRefresh = DateTime.MinValue;
            _mainTimelineSignature = "";
            _operationalScheduleSignature = "";
            RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
            _ = RefreshMainTimelineAsync(); // background verification only''',
'committed change releases obsolete reservation and refreshes UI')

# Original code already supports properly journaled PAUSA in future blocks.
# KEEP that feature, but do not insert into queue when pointer is on blank
# space, a recycled card or a PAUSA already present.
repl('MainWindow.xaml.cs',
'''            else if (e.Data.GetDataPresent(typeof(PauseMarkerDrag)))
                e.Effects = target is null || target.CanEditQueue || target.CanEditFuture
                    ? DragDropEffects.Copy : DragDropEffects.None;''',
'''            else if (e.Data.GetDataPresent(typeof(PauseMarkerDrag)))
                e.Effects = PauseQueuePlacementPolicy.CanDrop(
                    target?.CanEditFuture == true, target?.QueuedItem is not null,
                    target?.State, target?.QueuedItem?.IsPauseCommand == true)
                    ? DragDropEffects.Copy : DragDropEffects.None;''',
'pause drag requires a real future block or AR queue target')
repl('MainWindow.xaml.cs',
'''        else if (e.Data.GetDataPresent(typeof(PauseMarkerDrag)))
        {
            if (target?.PlannedItem is not null && target.QueuedItem is null)
                TryInsertFuturePause(target, before: DropBeforeRow(e, row));
            else if (target is null || target.CanEditQueue)
                InsertPauseAfter(target?.QueuedItem?.Id);
            else SetStatus("Solte PAUSA em um item editável da playlist.", true);
        }''',
'''        else if (e.Data.GetDataPresent(typeof(PauseMarkerDrag)))
        {
            if (target is { CanEditFuture: true, PlannedItem: { }, QueuedItem: null })
                TryInsertFuturePause(target, before: DropBeforeRow(e, row));
            else if (target is { QueuedItem: { IsPauseCommand: false } } &&
                     (target.CanEditQueue || target.State == "NO AR"))
                InsertPauseAfter(target.QueuedItem!.Id);
            else SetStatus("PAUSA não inserida: selecione um cartão futuro editável " +
                "ou um áudio real da fila. Soltar no espaço vazio não acrescenta PAUSA.", true);
        }''',
'pause drop never silently appended to current queue')

# Empty future block is a placeholder at Position=0: no -1 index.
repl('MainWindow.xaml.cs',
'''            var index = before ? planned.Position - 1 : planned.Position;
            var updated = FutureAudioPinPolicy.InsertPause(block, visibleRows, index);''',
'''            var index = planned.Position <= 0 ? 0 :
                before ? planned.Position - 1 : planned.Position;
            var updated = FutureAudioPinPolicy.InsertPause(block, visibleRows, index);''',
'pause in an empty future block inserted at index zero')

# Explicit queue actions: repeated clicks cannot create adjacent PAUSAs,
# but distinct PAUSAs at different locations remain valid.
repl('MainWindow.xaml.cs',
'''    private void InsertPauseAfter(string? afterId)
    {
        _engine.Insert(QueueEntry.PauseMarker(), afterId);''',
'''    private void InsertPauseAfter(string? afterId)
    {
        if (PauseQueuePlacementPolicy.AlreadyPendingNext(
                _engine.QueueSnapshot(), afterId, _engine.CurrentEntrySnapshot()?.Id))
        {
            SetStatus("PAUSA já existe exatamente nesse ponto; marcador não duplicado.", true);
            return;
        }
        _engine.Insert(QueueEntry.PauseMarker(), afterId);
        SaveSession(silent: true);''',
'avoid adjacent duplicate pause and save immediately')

# Technical queue: dropping a pause outside a real row previously appended
# it at the end, creating the appearance of orphan/stuck PAUSAs.
repl('MainWindow.xaml.cs',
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
            else SetStatus("PAUSA não inserida: solte sobre um item real da fila.", true);
            e.Handled = true;
            return;
        }''',
'legacy queue blank drop cannot create orphan pause')

# Also avoid a reading marker in an unrelated queue end when dropped on
# blank WPF space. Future reading remains unsupported (unchanged).
repl('MainWindow.xaml.cs',
'''        else if (e.Data.GetData(typeof(ReadingItem)) is ReadingItem reading)
        {
            if (target?.PlannedItem is not null && target.QueuedItem is null)
                SetStatus("A leitura TXT ainda precisa de suporte próprio na sequência futura. " +
                    "Não foi movida ao início da fila.", true);
            else
            {
                var marker = BuildReadingMarker(reading);''',
'''        else if (e.Data.GetData(typeof(ReadingItem)) is ReadingItem reading)
        {
            if (target?.PlannedItem is not null && target.QueuedItem is null)
                SetStatus("A leitura TXT ainda precisa de suporte próprio na sequência futura. " +
                    "Não foi movida ao início da fila.", true);
            else if (target?.QueuedItem is null)
                SetStatus("Leitura não inserida: solte sobre um áudio real da fila.", true);
            else
            {
                var marker = BuildReadingMarker(reading);''',
'prevent accidental orphan reading marker')

# Queue/AR status must also be reflected when browsing a future day. Old
# calendar projection used null + EMPTY queue, showing loaded items as future
# EDITABLE even though TryCommit then correctly rejected the operation.
repl('MainWindow.xaml.cs',
'''            var browse = OperationalScheduleProjection.Create(null, [], planRows,
                currentTime: null).Select(row =>
            {
                if (row.PlannedItem is { } planned && planned.ScheduledAt < DateTime.Now)
                    return row with { State = "PASSADO" };
                return row;
            }).ToArray();''',
'''            var browse = BuildOperationalBrowseProjection(planRows);''',
'calendar browse now includes truly queued block entries')
repl('MainWindow.xaml.cs',
'''            _operationalBrowseRows = OperationalScheduleProjection.Create(null, [],
                _operationalBrowsePlanRows, currentTime: null).ToArray();''',
'''            _operationalBrowseRows = BuildOperationalBrowseProjection(
                _operationalBrowsePlanRows);''',
'journal-published future blocks reconcile real queue state')
repl('MainWindow.CacheMaintenance.cs',
'''                _operationalBrowseRows = OperationalScheduleProjection.Create(null, [], plan,
                    currentTime: null).Select(row =>
                    {
                        if (row.PlannedItem is { } pending && pending.ScheduledAt < DateTime.Now)
                            return row with { State = "PASSADO" };
                        return row;
                    }).ToArray();''',
'''                _operationalBrowseRows = BuildOperationalBrowseProjection(plan);''',
'cache repair reuses real queue status instead of masking it')
repl('MainWindow.xaml.cs',
'''        _engine.QueueChanged += () => OnUi(() =>
        {
            RefreshQueue();''',
'''        _engine.QueueChanged += () => OnUi(() =>
        {
            // A calendar day is a projection of the SAME queue/AR, never a
            // second stale copy whose cards keep claiming PROGRAMADO.
            if (_operationalBrowseRows is not null)
                _operationalBrowseRows = BuildOperationalBrowseProjection(
                    _operationalBrowsePlanRows);
            RefreshQueue();''',
'reconcile browsed future cards whenever the actual queue changes')

# PAUSA is a queue control, not subject to music/commercial deletion flags.
repl('MainWindow.Settings.cs',
'''    private bool CanDeleteOperationalRow(OperationalScheduleRow row)
    {
        if (OperationalIsVinheta(row) && !_allowDeleteVinhetas)''',
'''    private bool CanDeleteOperationalRow(OperationalScheduleRow row)
    {
        if (row.QueuedItem is { IsPauseCommand: true } marker &&
            string.Equals(marker.Code, "@PAUSA", StringComparison.OrdinalIgnoreCase))
            return true; // Comando PAUSA nao e musica/comercial.
        if (OperationalIsVinheta(row) && !_allowDeleteVinhetas)''',
'PAUSA pending always deletable by X/Del')

# Preserve PAUSA ATIVA: it is already consumed and must be released by PLAY.
repl('MainWindow.xaml.cs',
'''        if (selected.State is "NO AR" or "PAUSA ATIVA" or "HISTÓRICO" or "PASSADO" or "ESPACAMENTO")''',
'''        if (selected.State == "PAUSA ATIVA")
        {
            SetStatus("PAUSA ATIVA já saiu da fila. Use PLAY para prosseguir; " +
                "somente marcadores pendentes podem ser excluídos.", true);
            return;
        }
        if (selected.State is "NO AR" or "HISTÓRICO" or "PASSADO" or "ESPACAMENTO")''',
'active pause distinct from queued pause')

# A manual, explicit cleanup of ONLY pending PAUSA markers. This is not the
# ordinary visual-cache refresh: that must NEVER delete valid operator pauses.
repl('Services/StudioPlaybackEngine.cs',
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
'selective removal of pending PAUSA without affecting AR or readings')
repl('MainWindow.Settings.cs',
'''        panel.Children.Add(rebuildPlaylistCache);
        return WrapSettings(panel);''',
'''        panel.Children.Add(rebuildPlaylistCache);
        var cleanupPendingPauses = new Button
        {
            Content = "Ⅱ REMOVER PAUSAS PENDENTES DA FILA",
            MinWidth = 275, HorizontalContentAlignment = HorizontalAlignment.Left,
            ToolTip = "Remove apenas @PAUSA da fila pendente; não remove PAUSA ativa nem leitura."
        };
        cleanupPendingPauses.Click += (_, _) =>
        {
            var count = _engine.QueueSnapshot().Count(PauseQueuePlacementPolicy.IsManualPause);
            if (count == 0)
            {
                SetStatus("Nenhuma PAUSA manual pendente na fila.");
                return;
            }
            if (MessageBox.Show(this,
                    $"Remover {count} PAUSA(s) pendente(s)?\\n\\n" +
                    "Não afeta áudio no AR, leituras nem PAUSA já ativa. " +
                    "Use somente se quiser cancelar essas pausas programadas.",
                    "Remoção de PAUSAS pendentes", MessageBoxButton.YesNo,
                    MessageBoxImage.Warning, MessageBoxResult.No) != MessageBoxResult.Yes)
                return;
            var removed = _engine.RemovePendingPauseMarkers();
            SaveSession(silent: true);
            _operationalScheduleSignature = "";
            RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
            StudioEventLog.Write("PAUSAS_PENDENTES_REMOVIDAS", $"count={removed}");
            SetStatus($"{removed} PAUSA(s) pendente(s) excluída(s) e salva(s). AR preservado.");
        };
        panel.Children.Add(cleanupPendingPauses);
        return WrapSettings(panel);''',
'provide explicit confirmed PAUSA queue cleanup')

# Keep queue-only actions in the technical queue. All future planned editing
# already uses TryInsertFutureAudio, TryInsertFuturePause and the journal.
(m/'Services'/'FutureBlockEditAdmission.cs').write_text('''namespace Catarina.Native.Services;

public static class FutureBlockEditAdmission
{
    public static bool CanEdit(string key, bool hardInProgress,
        string? liveAirKey, IEnumerable<string?> liveQueueKeys)
    {
        if (string.IsNullOrWhiteSpace(key) || hardInProgress) return false;
        if (string.Equals(liveAirKey, key, StringComparison.OrdinalIgnoreCase))
            return false;
        return !liveQueueKeys.Any(q => string.Equals(q, key,
            StringComparison.OrdinalIgnoreCase));
    }
}
''',encoding='utf-8')
(m/'Services'/'PauseQueuePlacementPolicy.cs').write_text('''using Catarina.Native.Models;
namespace Catarina.Native.Services;

public static class PauseQueuePlacementPolicy
{
    public static bool IsManualPause(QueueEntry entry) =>
        entry.IsPauseCommand && string.Equals(entry.Code, "@PAUSA",
            StringComparison.OrdinalIgnoreCase);

    public static bool CanDrop(bool futureEditable, bool hasQueuedItem,
        string? state, bool targetIsPause) =>
        !targetIsPause && (futureEditable || (hasQueuedItem &&
            state is "NA FILA" or "DESATIVADO" or "NO AR"));

    public static bool AlreadyPendingNext(IReadOnlyList<QueueEntry> queue,
        string? afterId, string? onAirId)
    {
        if (string.IsNullOrWhiteSpace(afterId))
            return queue.Count > 0 && IsManualPause(queue[^1]);
        if (string.Equals(afterId, onAirId, StringComparison.OrdinalIgnoreCase))
            return queue.Count > 0 && IsManualPause(queue[0]);
        for(var i=0;i<queue.Count;i++)
            if (string.Equals(queue[i].Id, afterId, StringComparison.OrdinalIgnoreCase))
                return i+1<queue.Count && IsManualPause(queue[i+1]);
        return false;
    }
}
''',encoding='utf-8')
(m/'Services'/'OperationalBrowseQueueFilter.cs').write_text('''using Catarina.Native.Models;
namespace Catarina.Native.Services;

// A calendar day is a VIEW of the same operational queue, not an empty
// duplicate projection. Only queued items that belong to this day's TXT
// blocks may be displayed as NA FILA on the browsed day.
public static class OperationalBrowseQueueFilter
{
    public static IReadOnlyList<QueueEntry> Match(
        IEnumerable<QueueEntry> queue, ISet<string> visibleBlockKeys) =>
        queue.Where(item => !string.IsNullOrWhiteSpace(item.BlockKey) &&
            visibleBlockKeys.Contains(item.BlockKey)).ToArray();
}
''',encoding='utf-8')
(m/'MainWindow.Rev856Browse.cs').write_text('''using Catarina.Native.Models;
using Catarina.Native.Services;
namespace Catarina.Native;

public partial class MainWindow
{
    // Always reconcile calendar cards with the REAL audio queue/AR.
    // Never mutate any transport state or journal here.
    private IReadOnlyList<OperationalScheduleRow> BuildOperationalBrowseProjection(
        IReadOnlyList<PlannedAudioRow> dayPlan)
    {
        var keys = dayPlan.Select(row => ManualBatchPreparationPlanner.Key(row.Block))
            .ToHashSet(StringComparer.OrdinalIgnoreCase);
        var queued = OperationalBrowseQueueFilter.Match(_engine.QueueSnapshot(), keys);
        var air = _engine.CurrentEntrySnapshot();
        if (air is null || !keys.Contains(air.BlockKey ?? "")) air = null;
        var rows = OperationalScheduleProjection.Create(air, queued, dayPlan,
            currentTime: null, suppressedPlanKeys: _operatorSuppressedPlanKeys);
        return rows.Select(row => row.QueuedItem is null &&
            row.PlannedItem is { } plan && plan.ScheduledAt < DateTime.Now
                ? row with { State = "PASSADO" } : row).ToArray();
    }
}
''',encoding='utf-8')

# Standalone policy tests (no WASAPI/WPF runtime required).
t=m/'tests'/'FutureQueuePauseIntegritySmoke';t.mkdir(parents=True,exist_ok=True)
(t/'FutureQueuePauseIntegritySmoke.csproj').write_text('''<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup>
<OutputType>Exe</OutputType><TargetFramework>net10.0</TargetFramework>
<ImplicitUsings>enable</ImplicitUsings><Nullable>enable</Nullable></PropertyGroup>
<ItemGroup>
<Compile Include="../../Services/FutureBlockEditAdmission.cs" Link="FutureBlockEditAdmission.cs" />
<Compile Include="../../Services/PauseQueuePlacementPolicy.cs" Link="PauseQueuePlacementPolicy.cs" />
<Compile Include="../../Services/OperationalBrowseQueueFilter.cs" Link="OperationalBrowseQueueFilter.cs" />
<Compile Include="../../Models/QueueEntry.cs" Link="QueueEntry.cs" />
</ItemGroup></Project>
''',encoding='utf-8')
(t/'AcervoStub.cs').write_text('''namespace Catarina.Native.Services;
public static class AcervoCodeStore {
    public static Catarina.Native.Models.QueueEntry ApplyTo(Catarina.Native.Models.QueueEntry item) => item;
}
''',encoding='utf-8')
(t/'Program.cs').write_text('''using Catarina.Native.Services;
using Catarina.Native.Models;
static void Check(bool ok, string reason) { if (!ok) throw new Exception(reason); }
const string grade="GRADE|2026-11-12T03:00|grade.txt";
const string mapa="MAPA|2026-11-12T03:15|mapa.txt";
var prepared=new HashSet<string> {grade}; // saved, but NOT actually live
Check(FutureBlockEditAdmission.CanEdit(grade,false,null,Array.Empty<string>()),
    "an obsolete prepared marker must not block subsequent TXT edits");
Check(prepared.Contains(grade), "simulate stale marker still present");
Check(!FutureBlockEditAdmission.CanEdit(grade,false,grade,Array.Empty<string>()), "on-air cannot be edited by TXT journal");
Check(!FutureBlockEditAdmission.CanEdit(grade,false,null,new[]{grade}), "queued block stays locked until queue edit");
Check(!FutureBlockEditAdmission.CanEdit(grade,true,null,Array.Empty<string>()), "hard-clock in-flight stays locked");
Check(FutureBlockEditAdmission.CanEdit(mapa,false,null,new[]{grade}), "MAPA and GRADE keys independent");
var a=new QueueEntry {Id="a",Code="M100",BlockKey=grade};
var b=new QueueEntry {Id="b",Code="C100",BlockKey=mapa};
var p=QueueEntry.PauseMarker();
var reading=QueueEntry.ReadingMarker("bombeiros.txt");
Check(PauseQueuePlacementPolicy.IsManualPause(p) && !PauseQueuePlacementPolicy.IsManualPause(reading),
    "pending pause purge must never erase a reading command");
Check(PauseQueuePlacementPolicy.CanDrop(true,false,"PROGRAMADO",false), "valid future PAUSA remains supported");
Check(!PauseQueuePlacementPolicy.CanDrop(false,false,null,false), "blank drop must not append a phantom pause");
Check(PauseQueuePlacementPolicy.CanDrop(false,true,"NA FILA",false), "queued pause allowed");
Check(!PauseQueuePlacementPolicy.CanDrop(false,true,"PAUSA ATIVA",true), "active pause must not be duplicated");
Check(PauseQueuePlacementPolicy.AlreadyPendingNext(new[]{a,p,b},"a",null), "adjacent repeated pause must be rejected");
Check(PauseQueuePlacementPolicy.AlreadyPendingNext(new[]{p,b},"air","air"), "on-air duplicate pause rejected");
Check(!PauseQueuePlacementPolicy.AlreadyPendingNext(new[]{a,b,reading},"b",null), "distinct reading not a duplicate PAUSA");
var filtered=OperationalBrowseQueueFilter.Match(new[]{a,b,p,reading},
    new HashSet<string>(StringComparer.OrdinalIgnoreCase){grade});
Check(filtered.Count==1 && filtered[0].Id=="a", "calendar shows queued GRADE, not unrelated MAPA/manual pause");
Console.WriteLine("FUTURE_QUEUE_PAUSE_INTEGRITY_SMOKE_OK: false prepared, current queue, calendar, future pause, no orphan, reading safe");
''',encoding='utf-8')
print('REV856_INTEGRATED_SOURCE_OK',r)