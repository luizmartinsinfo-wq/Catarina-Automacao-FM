from pathlib import Path
import re
import sys

root = Path(sys.argv[1]) if len(sys.argv) > 1 else Path('.')
main = root / 'main'

def edit(name, callback):
    p=main/name
    s=p.read_text(encoding='utf-8-sig')
    out=callback(s)
    if out == s: raise RuntimeError('No changes made in '+name)
    p.write_text(out,encoding='utf-8')

def replace_exact(s, old, new, context):
    n=s.count(old)
    if n != 1:
        raise RuntimeError(f'Pattern mismatch {context}: {n} copies')
    return s.replace(old,new,1)

# 1. JOURNAL: optimistic, atomic revision check. A previously deleted audio
# cannot return via an edit calculated from a stale WPF card / old TXT block.
def patch_journal(s):
    old='''            var previous = new Dictionary<string, OperatorPlanChange>(_edits,
                StringComparer.OrdinalIgnoreCase);'''
    new='''            // A lista WPF pode conter um snapshot anterior ao ultimo
            // salvar do operador. Sem esta verificacao, EXCLUIR M002 e logo
            // INSERIR/MOVER com o cartao antigo regrava M002 na sequencia.
            // O lock protege esse teste e a gravacao numa unica transacao.
            if (_edits.TryGetValue(key, out var committed))
            {
                var shown = PlanDraftEditor.Tokens(visibleBlock).ToArray();
                var expected = committed.Codes;
                if (!visibleBlock.IsOperatorEdited ||
                    !shown.SequenceEqual(expected, StringComparer.Ordinal) ||
                    !(visibleBlock.PinnedAudioPaths ?? []).SequenceEqual(
                        committed.PinnedAudioPaths ?? [], StringComparer.OrdinalIgnoreCase))
                    throw new InvalidOperationException(
                        "Bloco atualizado por outra edicao: recarregue o trecho " +
                        "antes de inserir/mover. A exclusao anterior foi preservada.");
            }
            else if (visibleBlock.IsOperatorEdited)
                throw new InvalidOperationException(
                    "O bloco mudou desde que foi aberto. Atualize a playlist antes de editar.");
            var previous = new Dictionary<string, OperatorPlanChange>(_edits,
                StringComparer.OrdinalIgnoreCase);'''
    if s.count(old)!=2: raise RuntimeError('journal has changed or missing commit/reset anchors')
    return s.replace(old,new,1)
edit('Services/OperatorPlanJournal.cs',patch_journal)

# 2. DISALLOW ambiguous drag targets. Empty space must never mean end of queue.
(main/'Services'/'OperationalQueueMovePolicy.cs').write_text('''namespace Catarina.Native.Services;

// A movement must explicitly target another queued card in the same block.
// Between GRADE / MAPA, the automatic TXT sequence has precedence.
public static class OperationalQueueMovePolicy
{
    public static bool CanMove(string? fromId, string? toId,
        string? sourceBlockKey, string? targetBlockKey)
    {
        if (string.IsNullOrWhiteSpace(fromId) || string.IsNullOrWhiteSpace(toId) ||
            string.Equals(fromId, toId, StringComparison.OrdinalIgnoreCase)) return false;
        return string.Equals(sourceBlockKey ?? "", targetBlockKey ?? "",
            StringComparison.OrdinalIgnoreCase);
    }
}
''',encoding='utf-8')

def patch_reorder(s):
    old='''public static class QueueReorder
{'''
    new='''public static class QueueReorder
{
    public static bool MoveBefore<T>(List<T> items, string sourceId, string targetId,
        Func<T, string> getId)
    {
        var from = items.FindIndex(item => getId(item) == sourceId);
        var target = items.FindIndex(item => getId(item) == targetId);
        if (from < 0 || target < 0 || from == target || from + 1 == target)
            return false;
        var moving = items[from];
        items.RemoveAt(from);
        target = items.FindIndex(item => getId(item) == targetId);
        items.Insert(target, moving);
        return true;
    }
'''
    return replace_exact(s,old,new,'QueueReorder MoveBefore')
edit('Services/QueueReorder.cs',patch_reorder)

def patch_engine(s):
    marker='''    public void MoveToAfter(string id, string? afterId)'''
    if s.count(marker)!=1: raise RuntimeError('MoveToAfter unexpected signature')
    new='''    public bool MoveToBefore(string id, string beforeId)
    {
        bool changed;
        lock (_sync)
        {
            var original = _queue.ToArray();
            changed = QueueReorder.MoveBefore(_queue, id, beforeId, item => item.Id);
            if (changed && !ChronologicalSchedulePolicy.IsChronological(_queue))
            {
                _queue.Clear();
                _queue.AddRange(original);
                changed = false;
            }
        }
        if (changed) QueueChanged?.Invoke();
        return changed;
    }

'''+marker
    return s.replace(marker,new,1)
edit('Services/StudioPlaybackEngine.cs',patch_engine)

def patch_main(s):
    old='''                var updated = FutureAudioPinPolicy.Remove(planned.Block,
                    _mainAllRows, planned.Position - 1);'''
    new='''                var key = ManualBatchPreparationPlanner.Key(planned.Block);
                var visible = _mainAllRows.Any(row => string.Equals(
                    ManualBatchPreparationPlanner.Key(row.Block), key,
                    StringComparison.OrdinalIgnoreCase))
                    ? _mainAllRows : _operationalBrowsePlanRows;
                var updated = FutureAudioPinPolicy.Remove(planned.Block,
                    visible, planned.Position - 1);'''
    s=replace_exact(s,old,new,'future deletion from browsed day')

    # Stale snapshot causes a journal conflict instead of reviving deleted audio;
    # refresh promptly after conflict so a second click has a current row.
    old='''            SetStatus("Edição futura não aplicada: " + ex.Message, true);
            return false;'''
    new='''            if (ex.Message.Contains("atualizado por outra edicao", StringComparison.OrdinalIgnoreCase) ||
                ex.Message.Contains("mudou desde que", StringComparison.OrdinalIgnoreCase))
            {
                _operationalScheduleSignature = "";
                _mainTimelineSignature = "";
                _ = RefreshMainTimelineAsync();
                if (_operationalBrowseRows is not null)
                    _ = RefreshOperationalBrowseAfterEditAsync();
            }
            SetStatus("Edição futura não aplicada: " + ex.Message, true);
            return false;'''
    # 8.5 contains RefreshOperationalBrowseAfterEditAsync (since Rev8.3).
    if 'RefreshOperationalBrowseAfterEditAsync' not in s:
        raise RuntimeError('Browse refresh missing from 8.5')
    s=replace_exact(s,old,new,'future optimistic concurrency feedback')

    old='''        var selectedBefore = _mainAllRows.FirstOrDefault(row =>
            row.Position == from + 1 &&
            string.Equals(ManualBatchPreparationPlanner.Key(row.Block),
                ManualBatchPreparationPlanner.Key(block), StringComparison.OrdinalIgnoreCase));
        var moved = FutureAudioPinPolicy.Move(block, _mainAllRows, from, to);'''
    new='''        var key = ManualBatchPreparationPlanner.Key(block);
        var availableRows = _mainAllRows.Any(row => string.Equals(
            ManualBatchPreparationPlanner.Key(row.Block), key, StringComparison.OrdinalIgnoreCase))
            ? _mainAllRows : _operationalBrowsePlanRows;
        var selectedBefore = availableRows.FirstOrDefault(row =>
            row.Position == from + 1 &&
            string.Equals(ManualBatchPreparationPlanner.Key(row.Block), key,
                StringComparison.OrdinalIgnoreCase));
        var moved = FutureAudioPinPolicy.Move(block, availableRows, from, to);'''
    s=replace_exact(s,old,new,'move browsed future day')

    old='''                e.Effects = (target is null || target.CanEditQueue) &&
                    CanDropAcrossOperationalCategories(sourceRow, target)
                    ? DragDropEffects.Move : DragDropEffects.None;'''
    new='''                e.Effects = sourceRow is { QueuedItem: { } source, CanEditQueue: true } &&
                    target is { QueuedItem: { } destination, CanEditQueue: true } &&
                    OperationalQueueMovePolicy.CanMove(source.Id, destination.Id,
                        source.BlockKey, destination.BlockKey) &&
                    CanDropAcrossOperationalCategories(sourceRow, target)
                    ? DragDropEffects.Move : DragDropEffects.None;'''
    s=replace_exact(s,old,new,'DragOver queue move')

    # Replace the concrete MoveToAfter invocation in drag-and-drop only.
    rx=r'''(?ms)            if \(!CanDropAcrossOperationalCategories\(sourceRow, target\)\)
                SetStatus\("Movimento bloqueado pelas permissões de categoria em Ajustes > Programação\.", true\);
            else
            \{
                _engine\.MoveToAfter\(moving\.Id,.*?\);
                SetStatus\("Áudio movido na mesma fila contínua do AR\."\);
            \}'''
    replacement='''            if (sourceRow is not { QueuedItem: { } source, CanEditQueue: true } ||
                target is not { QueuedItem: { } destination, CanEditQueue: true } ||
                !OperationalQueueMovePolicy.CanMove(source.Id, destination.Id,
                    source.BlockKey, destination.BlockKey) ||
                !CanDropAcrossOperationalCategories(sourceRow, target))
                SetStatus("Movimento cancelado: solte sobre um audio do MESMO bloco; " +
                    "nenhum arquivo foi movido para o fim da fila.", true);
            else
            {
                var before = DropBeforeRow(e, row);
                KeepOperationalPositionWhileEditing(target);
                if (before) _engine.MoveToBefore(moving.Id, destination.Id);
                else _engine.MoveToAfter(moving.Id, destination.Id);
                SetStatus("Movimento solicitado dentro do mesmo bloco. A ordem TXT prevalece.");
            }'''
    s,n=re.subn(rx,replacement,s)
    if n!=1: raise RuntimeError(f'Queue move drop pattern not matched: {n}')
    return s
edit('MainWindow.xaml.cs',patch_main)

# The current source is based on Rev8.5 (last GitHub-compiled release).
# Rev8.6's predictive-timing work remains source-only and is not part of this
# hotfix. It must not be represented as compiled or silently included.

# Standalone journal regression test with full production journal implementation.
tests=main/'tests'/'OperatorJournalDeletionSmoke';tests.mkdir(parents=True,exist_ok=True)
(tests/'OperatorJournalDeletionSmoke.csproj').write_text('''<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup><OutputType>Exe</OutputType><TargetFramework>net10.0</TargetFramework>
    <ImplicitUsings>enable</ImplicitUsings><Nullable>enable</Nullable></PropertyGroup>
  <ItemGroup><Compile Include="../../Services/OperatorPlanJournal.cs" Link="OperatorPlanJournal.cs" /></ItemGroup>
</Project>
''',encoding='utf-8')
(tests/'Stubs.cs').write_text('''namespace Catarina.Native.Services;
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
''',encoding='utf-8')
(tests/'Program.cs').write_text('''using Catarina.Native.Services;

static void Check(bool value, string message) { if (!value) throw new Exception(message); }
var folder=Path.Combine(Path.GetTempPath(),"catarina-journal-test-"+Guid.NewGuid().ToString("N"));
Directory.CreateDirectory(folder);
try
{
    var file=Path.Combine(folder,"journal.json");
    var block=new PlannedTxtBlock(new DateTime(2026,11,12,8,0,0),
        "GRADE", "quinta.txt", "M001 M002 M003",false);
    var journal=new OperatorPlanJournal(file);
    // Delete M002: the source TXT remains untouched and future edits use the journal.
    journal.Commit(block,["M001","M003"],block,folder,folder,["",""]);
    var afterDelete=journal.Apply(block,folder,folder);
    Check(afterDelete.Codes=="M001 M003" && afterDelete.IsOperatorEdited,
        "delete must be persisted as an operator edit");
    // This WPF row was created BEFORE deletion and must never be accepted.
    var staleRejected=false;
    try { journal.Commit(block,["M001","M002","M003","M004"],
        block,folder,folder,["","","",""]); }
    catch(InvalidOperationException ex) { staleRejected = ex.Message.Contains("Bloco atualizado"); }
    Check(staleRejected,"old WPF snapshot resurrected deleted M002");
    Check(journal.Apply(block,folder,folder).Codes=="M001 M003",
        "deleted code must remain absent after failed concurrent edit");
    // Fresh edit adds M004 and preserves the deletion.
    journal.Commit(afterDelete,["M001","M003","M004"],block,folder,folder,["","",""]);
    var updated=journal.Apply(block,folder,folder);
    Check(updated.Codes=="M001 M003 M004","fresh insert lost prior deletion");
    // Reorder after removal, with a new snapshot; deletion still stays deleted.
    journal.Commit(updated,["M004","M001","M003"],block,folder,folder,["","",""]);
    var reopened=new OperatorPlanJournal(file).Apply(block,folder,folder);
    Check(reopened.Codes=="M004 M001 M003" && !reopened.Codes.Contains("M002"),
        "deleted audio reappeared after inserting/moving and reopening the program");
    // Duplicate code case: two copies are different slots.
    var dup=block with {ScheduledAt=block.ScheduledAt.AddMinutes(15),Codes="M001 M001 M003"};
    journal.Commit(dup,["M001","M003"],dup,folder,folder,["",""]);
    var duplicateSnapshot=journal.Apply(dup,folder,folder);
    Check(duplicateSnapshot.Codes=="M001 M003","duplicate slot deletion failed");
    Console.WriteLine("OPERATOR_JOURNAL_DELETION_SMOKE_OK: delete->stale reject->insert->move->restart->duplicate");
}
finally { Directory.Delete(folder,true); }
''',encoding='utf-8')

print('HOTFIX_OK patched',root)