"""Source-only hotfix for Catarina V40 Rev8.5.1.
Apply INSIDE the extracted exact Rev8.5.1 source, not a historic source tree.
This script intentionally does NOT compile or publish an EXE.
"""
from pathlib import Path
import re, sys
root=Path(sys.argv[1]) if len(sys.argv)>1 else Path('.')
main=root/'main'

def change_file(path, modify):
 p=main/path;s=p.read_text(encoding='utf-8-sig');t=modify(s)
 if s==t:raise RuntimeError(f'No changes to {path}')
 p.write_text(t,encoding='utf-8')
 print('PATCHED',path)

def one(s,a,b,ctx):
 n=s.count(a)
 if n!=1:raise RuntimeError(f'{ctx}: expected one occurrence, got {n}')
 return s.replace(a,b,1)

def extract_method(s,signature):
 i=s.find(signature)
 if i<0:raise RuntimeError('Missing method '+signature)
 openbrace=s.find('{',i)
 if openbrace<0:raise RuntimeError('No method opening brace '+signature)
 # C# code supports braces in strings; these method bodies here contain no
 # interpolated blocks after source inspection. Prefer exact boundaries.
 depth=0
 for j in range(openbrace,len(s)):
  ch=s[j]
  if ch=='{':depth+=1
  elif ch=='}':
   depth-=1
   if depth==0:return i,j+1,s[i:j+1]
 raise RuntimeError('Unbalanced method '+signature)

def patch_engine(s):
 # Do not alter decks/transport: this changes only QueueEntry removal result.
 signature='    public void Remove(string id)'
 i,j,_=extract_method(s,signature)
 new='''    // Confirm removal of the EXACT pending queue ID. Do not send QueueChanged
    // and do not claim success when a card refers to a stale/recycled row.
    public bool Remove(string id)
    {
        int removed;
        lock (_sync) removed = _queue.RemoveAll(q => q.Id == id);
        if (removed > 0) QueueChanged?.Invoke();
        return removed > 0;
    }'''
 return s[:i]+new+s[j:]
change_file('Services/StudioPlaybackEngine.cs',patch_engine)

def patch_xaml(s):
 # The default event used both toolbar and ContextMenu; WPF ContextMenu lives
 # OUTSIDE the visual tree, so resolving SelectedItem during its Click is unsafe.
 match=re.search(r'<MenuItem\b[^>]*Header="[^"]*Excluir item da grade"[^>]*>',s)
 if not match:raise RuntimeError('Missing context menu Excluir item da grade')
 original=match.group(0)
 if 'Click="OperationalRemoveButton_Click"' not in original:
  raise RuntimeError('Unexpected context menu delete handler '+original)
 return s[:match.start()]+original.replace('Click="OperationalRemoveButton_Click"',
      'Click="OperationalContextRemoveMenu_Click"')+s[match.end():]
change_file('MainWindow.xaml',patch_xaml)

def patch_main(s):
 # stable ID for context menu row, captured when pointer is still over the card
 anchor='''    private void OperationalScheduleGrid_PreviewMouseRightButtonDown(object sender, MouseButtonEventArgs e)'''
 if s.count(anchor)!=1:raise RuntimeError('Right click method missing')
 s=s.replace(anchor,'    private string? _operationalContextDeleteKey;\n\n'+anchor,1)
 i,j,old=extract_method(s,anchor)
 new='''    private void OperationalScheduleGrid_PreviewMouseRightButtonDown(object sender, MouseButtonEventArgs e)
    {
        // Right-click the ACTUAL card before WPF opens its detached menu.
        // If not over a realized row, clear the previous context target:
        // never delete the previously highlighted song accidentally.
        var container = ItemsControl.ContainerFromElement(OperationalScheduleGrid,
            e.OriginalSource as DependencyObject) as DataGridRow;
        _operationalContextDeleteKey = (container?.Item as OperationalScheduleRow)?.Key;
        if (container?.Item is not OperationalScheduleRow selected) return;
        OperationalScheduleGrid.SelectedItem = selected;
        _selectedOperationalKey = selected.Key;
        _lastOperationalInteraction = DateTime.Now;
    }'''
 s=s[:i]+new+s[j:]
 # make operation key-anchored even if WPF selects a different/recycled row
 signature='    private void OperationalRemoveButton_Click(object sender, RoutedEventArgs e)'
 i,j,old=extract_method(s,signature)
 new='''    private void OperationalContextRemoveMenu_Click(object sender, RoutedEventArgs e)
    {
        var exactKey = _operationalContextDeleteKey;
        _operationalContextDeleteKey = null;
        RemoveOperationalRowByKey(exactKey);
    }

    private void OperationalRemoveButton_Click(object sender, RoutedEventArgs e)
    {
        // Toolbar X / Delete use the selected real row. They must never fall
        // back to a different ID because a virtualized row was recycled.
        var key = (OperationalScheduleGrid.SelectedItem as OperationalScheduleRow)?.Key;
        if (string.IsNullOrWhiteSpace(key)) key = _selectedOperationalKey;
        RemoveOperationalRowByKey(key);
    }

    private void RemoveOperationalRowByKey(string? requestedKey)
    {
        _lastOperationalInteraction = DateTime.Now;
        // Destructive commands deliberately do NOT call SelectedOperationalRow,
        // which has an identity-changing fallback used only for navigation.
        var visible = (OperationalScheduleGrid.ItemsSource as
            IEnumerable<OperationalScheduleRow>)?.ToArray() ?? [];
        var exactKey = OperationalDeletePolicy.ResolveExactKey(requestedKey,
            visible.Select(row => row.Key));
        var selected = visible.FirstOrDefault(row => string.Equals(row.Key,
            exactKey, StringComparison.OrdinalIgnoreCase));
        if (selected is null)
        {
            SetStatus("Exclusão não realizada: o cartão mudou durante a atualização. " +
                "Selecione novamente o áudio desejado.", true);
            return;
        }
        if (selected.State is "NO AR" or "PAUSA ATIVA" or "HISTÓRICO" or "PASSADO" or "ESPACAMENTO")
        {
            SetStatus("Este item já está no AR ou no histórico, não na fila pendente. " +
                "A exclusão não interrompe nem apaga áudios já executados.", true);
            return;
        }
        if (!CanDeleteOperationalRow(selected)) return;

        if (selected is { CanEditFuture: true, PlannedItem: { } planned })
        {
            var count = PlanDraftEditor.Tokens(planned.Block).Count;
            if (planned.Position < 1 || planned.Position > count)
            {
                SetStatus("Não foi possível excluir: posição antiga no bloco futuro. " +
                    "Atualize a playlist e selecione novamente.", true);
                return;
            }
            var blockKey = ManualBatchPreparationPlanner.Key(planned.Block);
            var rows = _mainAllRows.Any(row => string.Equals(
                ManualBatchPreparationPlanner.Key(row.Block), blockKey,
                StringComparison.OrdinalIgnoreCase))
                ? _mainAllRows : _operationalBrowsePlanRows;
            // Remove code and pinned physical file together; commit atomically.
            var updated = FutureAudioPinPolicy.Remove(planned.Block,
                rows, planned.Position - 1);
            if (TryCommitFutureCodes(planned.Block, updated.Codes,
                "Item futuro removido", updated.AudioPaths))
            {
                _selectedOperationalKey = null;
                _operationalScheduleSignature = "";
            }
            return;
        }

        if (selected is { CanEditQueue: true, QueuedItem: { } item })
        {
            // The queue is authoritative, not the WPF DataGrid's snapshot.
            if (!OperationalDeletePolicy.ExistsInQueue(item.Id,
                _engine.QueueSnapshot().Select(q => q.Id)))
            {
                SetStatus("Não excluído: este áudio já não está na fila atual. " +
                    "A playlist foi atualizada.", true);
                _operationalScheduleSignature = "";
                RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
                return;
            }
            // Suppress the TXT projection before QueueChanged updates the UI,
            // so an item removed from the buffer does not pop back as PROGRAMADO.
            var pendingPlan = selected.PlannedItem ??
                TimelineExecutionProjection.Match(item, _mainAllRows, _operatorSuppressedPlanKeys);
            var suppressedKey = pendingPlan is null ? null : TimelineExecutionProjection.RowKey(pendingPlan);
            var newlySuppressed = suppressedKey is not null &&
                _operatorSuppressedPlanKeys.Add(suppressedKey);
            var removed = _engine.Remove(item.Id);
            if (!removed)
            {
                if (newlySuppressed && suppressedKey is not null)
                    _operatorSuppressedPlanKeys.Remove(suppressedKey);
                SetStatus("Não excluído: a fila mudou. Selecione novamente o cartão.", true);
                return;
            }
            _selectedOperationalKey = null;
            _operationalScheduleSignature = "";
            RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
            SaveSession(silent: true);
            SetStatus($"Excluído da fila: {item.Title}. Operação confirmada.");
            return;
        }
        SetStatus("Exclusão não realizada: este áudio não está mais em uma parte " +
            "editável da playlist. Atualize e selecione novamente.", true);
    }'''
 s=s[:i]+new+s[j:]
 # Successful future commits must refresh the browse day as well as the
 # 6-hour window. Target the method body, not a particular SetStatus phrase.
 signature='    private bool TryCommitFutureCodes(PlannedTxtBlock block'
 i,j,method=extract_method(s,signature)
 success,separator,remainder=method.partition('        catch (Exception ex)')
 if not separator: raise RuntimeError('TryCommitFutureCodes catch boundary missing')
 refresh='            _ = RefreshMainTimelineAsync();'
 if success.count(refresh)!=1:
     raise RuntimeError('Future commit refresh anchor count: '+str(success.count(refresh)))
 success=success.replace(refresh, refresh+'\n            if (_operationalBrowseRows is not null)\n                _ = RefreshOperationalBrowseAfterEditAsync();',1)
 method=success+separator+remainder
 s=s[:i]+method+s[j:]
 return s
change_file('MainWindow.xaml.cs',patch_main)
(main/'Services'/'OperationalDeletePolicy.cs').write_text('''namespace Catarina.Native.Services;

// Never replace an exact destructive target with a fuzzy selection fallback.
// Navigating and centering may use approximate selection, deletion may not.
public static class OperationalDeletePolicy
{
    public static string? ResolveExactKey(string? clickedKey, IEnumerable<string> currentlyVisible)
    {
        if (string.IsNullOrWhiteSpace(clickedKey)) return null;
        return currentlyVisible.FirstOrDefault(key =>
            string.Equals(clickedKey, key, StringComparison.OrdinalIgnoreCase));
    }

    public static bool ExistsInQueue(string? id, IEnumerable<string> currentQueueIds) =>
        !string.IsNullOrWhiteSpace(id) && currentQueueIds.Any(key =>
            string.Equals(key, id, StringComparison.OrdinalIgnoreCase));
}
''',encoding='utf-8')

smoke=main/'tests'/'OperationalDeleteTargetSmoke'
smoke.mkdir(parents=True,exist_ok=True)
(smoke/'OperationalDeleteTargetSmoke.csproj').write_text('''<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup><OutputType>Exe</OutputType><TargetFramework>net10.0</TargetFramework>
    <ImplicitUsings>enable</ImplicitUsings><Nullable>enable</Nullable></PropertyGroup>
  <ItemGroup><Compile Include="../../Services/OperationalDeletePolicy.cs" Link="OperationalDeletePolicy.cs" /></ItemGroup>
</Project>
''',encoding='utf-8')
(smoke/'Program.cs').write_text('''using Catarina.Native.Services;
static void Check(bool condition, string message)
{ if (!condition) throw new Exception(message); }
var visible = new[] { "HIST|C010", "AR|W1", "FILA|A", "FILA|B", "TXT|FUTURE" };
Check(OperationalDeletePolicy.ResolveExactKey("FILA|B", visible) == "FILA|B",
    "clicked ANA must not fall back to C010, even with stale WPF selection");
Check(OperationalDeletePolicy.ResolveExactKey("FILA|C", visible) is null,
    "deleted/recycled row must not fall back to another queue ID");
Check(OperationalDeletePolicy.ResolveExactKey(null, visible) is null,
    "blank context menu target must never delete selected previous item");
Check(!OperationalDeletePolicy.ExistsInQueue("C010", ["A", "B"]),
    "historic audio is not in pending queue and cannot report successful removal");
Check(OperationalDeletePolicy.ExistsInQueue("B", ["A", "B"]),
    "pending queue ID is available for actual removal");
Console.WriteLine("OPERATIONAL_DELETE_TARGET_SMOKE_OK: exact row, recycled row, blank, history, queued");
''',encoding='utf-8')
print('DELETE_TARGET_HOTFIX_OK')