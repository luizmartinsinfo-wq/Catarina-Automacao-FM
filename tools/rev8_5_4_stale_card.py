"""Rev8.5.4: fix stale PlannedTxtBlock snapshots retained in stable WPF cards.
Apply AFTER 8.5.1+8.5.2+8.5.3 patches. No EXE publishing here.
"""
import sys
from pathlib import Path
import base64
root=Path(sys.argv[1]); main=root/'main'
ASSETS={
    'OperationalBlockSnapshotPolicy.cs': 'bmFtZXNwYWNlIENhdGFyaW5hLk5hdGl2ZS5TZXJ2aWNlczsKCi8vIFRoZSBEYXRhR3JpZCByb3cga2V5IGluY2x1ZGVzIHRoZSBwb3NpdGlvbiwgbm90IHRoZSBmdWxsIGNvbnRlbnRzIG9mIHRoZQovLyBmdXR1cmUgYmxvY2suIFdoZW4gYSBzaWJsaW5nIGNhcmQgaXMgcmVtb3ZlZCBvciBpbnNlcnRlZCwgdGhlIHN1cnZpdmluZwovLyBjYXJkIGF0IHBvc2l0aW9uIDEgTVVTVCByZWNlaXZlIHRoZSBsYXRlc3QgUGxhbm5lZFR4dEJsb2NrIHNuYXBzaG90LgovLyBBIHN0YWxlIEJsb2NrIG1ha2VzIHRoZSBuZXh0IGVkaXQgZmFsc2VseSBmYWlsIG9wdGltaXN0aWMgY29uY3VycmVuY3kuCnB1YmxpYyBzdGF0aWMgY2xhc3MgT3BlcmF0aW9uYWxCbG9ja1NuYXBzaG90UG9saWN5CnsKICAgIHB1YmxpYyBzdGF0aWMgYm9vbCBTYW1lKFBsYW5uZWRUeHRCbG9jaz8gYSwgUGxhbm5lZFR4dEJsb2NrPyBiKQogICAgewogICAgICAgIGlmIChSZWZlcmVuY2VFcXVhbHMoYSwgYikpIHJldHVybiB0cnVlOwogICAgICAgIGlmIChhIGlzIG51bGwgfHwgYiBpcyBudWxsKSByZXR1cm4gZmFsc2U7CiAgICAgICAgcmV0dXJuIGEuQ29kZXMgPT0gYi5Db2RlcyAmJiBhLk9yaWdpbmFsQ29kZXMgPT0gYi5PcmlnaW5hbENvZGVzICYmCiAgICAgICAgICAgIGEuSXNPcGVyYXRvckVkaXRlZCA9PSBiLklzT3BlcmF0b3JFZGl0ZWQgJiYKICAgICAgICAgICAgYS5PcGVyYXRvckNvbmZsaWN0ID09IGIuT3BlcmF0b3JDb25mbGljdCAmJgogICAgICAgICAgICBhLkhhcmRTdGFydCA9PSBiLkhhcmRTdGFydCAmJgogICAgICAgICAgICBhLlBpbm5lZEF1ZGlvUGF0aHMuU2VxdWVuY2VFcXVhbChiLlBpbm5lZEF1ZGlvUGF0aHMsCiAgICAgICAgICAgICAgICBTdHJpbmdDb21wYXJlci5PcmRpbmFsSWdub3JlQ2FzZSk7CiAgICB9CgogICAgLy8gSW5jbHVkZSBjYW5vbmljYWwgZnV0dXJlLWJsb2NrIGNvbnRlbnRzIGluIHRoZSBVSSdzIHVwZGF0ZSBzaWduYXR1cmUuCiAgICAvLyBPdGhlcndpc2UgZWRpdHMgdGhhdCBkbyBub3QgY2hhbmdlIHRoZSBsYWJlbCBvZiB0aGUgY3VycmVudGx5IHZpc2libGUKICAgIC8vIGNhcmQgYXJlIGludmlzaWJsZSB0byB0aGUgaW5jcmVtZW50YWwgV1BGIHJvdyByZWNvbmNpbGVyLgogICAgcHVibGljIHN0YXRpYyBzdHJpbmcgU2lnbmF0dXJlKFBsYW5uZWRUeHRCbG9jaz8gYikgPT4gYiBpcyBudWxsID8gIiIgOgogICAgICAgICQie2IuQ29kZXN9XHUwMDFEe2IuT3JpZ2luYWxDb2Rlc31cdTAwMUR7Yi5Jc09wZXJhdG9yRWRpdGVkfVx1MDAxRCIgKwogICAgICAgICQie2IuT3BlcmF0b3JDb25mbGljdH1cdTAwMUR7Yi5IYXJkU3RhcnR9XHUwMDFEIiArCiAgICAgICAgc3RyaW5nLkpvaW4oIlx1MDAxRSIsIGIuUGlubmVkQXVkaW9QYXRocyk7Cn0K',
    'OperationalBlockSnapshotSmoke.csproj': 'PFByb2plY3QgU2RrPSJNaWNyb3NvZnQuTkVULlNkayI+CiAgPFByb3BlcnR5R3JvdXA+PE91dHB1dFR5cGU+RXhlPC9PdXRwdXRUeXBlPjxUYXJnZXRGcmFtZXdvcms+bmV0MTAuMDwvVGFyZ2V0RnJhbWV3b3JrPgogIDxOdWxsYWJsZT5lbmFibGU8L051bGxhYmxlPjxJbXBsaWNpdFVzaW5ncz5lbmFibGU8L0ltcGxpY2l0VXNpbmdzPjwvUHJvcGVydHlHcm91cD4KICA8SXRlbUdyb3VwPjxDb21waWxlIEluY2x1ZGU9Ii4uLy4uL1NlcnZpY2VzL09wZXJhdGlvbmFsQmxvY2tTbmFwc2hvdFBvbGljeS5jcyIgTGluaz0iT3BlcmF0aW9uYWxCbG9ja1NuYXBzaG90UG9saWN5LmNzIiAvPjwvSXRlbUdyb3VwPgo8L1Byb2plY3Q+Cg==',
    'Program.cs': 'dXNpbmcgQ2F0YXJpbmEuTmF0aXZlLlNlcnZpY2VzOwoKc3RhdGljIHZvaWQgQ2hlY2soYm9vbCBvaywgc3RyaW5nIG1zZykgeyBpZiAoIW9rKSB0aHJvdyBuZXcgRXhjZXB0aW9uKG1zZyk7IH0KdmFyIG9yaWdpbmFsID0gbmV3IFBsYW5uZWRUeHRCbG9jaygiTTAwMSBNMDAyIE0wMDMiLCBmYWxzZSwgZmFsc2UsIGZhbHNlLCAiIiwgWyJhLm1wMyIsImIubXAzIiwiYy5tcDMiXSk7CnZhciBzYW1lUmVsb2FkID0gb3JpZ2luYWwgd2l0aCB7IFBpbm5lZEF1ZGlvUGF0aHMgPSBbImEubXAzIiwiYi5tcDMiLCJjLm1wMyJdIH07CnZhciBhZnRlckRlbGV0ZSA9IG9yaWdpbmFsIHdpdGggeyBDb2RlcyA9ICJNMDAxIE0wMDMiLCBJc09wZXJhdG9yRWRpdGVkID0gdHJ1ZSwgT3JpZ2luYWxDb2RlcyA9IG9yaWdpbmFsLkNvZGVzLAogICAgUGlubmVkQXVkaW9QYXRocyA9IFsiYS5tcDMiLCJjLm1wMyJdIH07CnZhciBhZnRlck1vdmUgPSBhZnRlckRlbGV0ZSB3aXRoIHsgQ29kZXMgPSAiTTAwMyBNMDAxIiwgUGlubmVkQXVkaW9QYXRocyA9IFsiYy5tcDMiLCJhLm1wMyJdIH07CnZhciBjaGFuZ2VkU2libGluZyA9IGFmdGVyRGVsZXRlIHdpdGggeyBDb2RlcyA9ICJNMDAxIE0wMDMgTTAwNCIsIFBpbm5lZEF1ZGlvUGF0aHMgPSBbImEubXAzIiwiYy5tcDMiLCJkLm1wMyJdIH07CnZhciBjaGFuZ2VkUGluID0gYWZ0ZXJEZWxldGUgd2l0aCB7IFBpbm5lZEF1ZGlvUGF0aHMgPSBbImEubXAzIiwib3RoZXIubXAzIl0gfTsKQ2hlY2soT3BlcmF0aW9uYWxCbG9ja1NuYXBzaG90UG9saWN5LlNhbWUob3JpZ2luYWwsc2FtZVJlbG9hZCksICJ1bmNoYW5nZWQgVFhUIHJlcmVhZCBzaG91bGQgbm90IHJlcGxhY2UgdGhlIGNhcmQiKTsKQ2hlY2soIU9wZXJhdGlvbmFsQmxvY2tTbmFwc2hvdFBvbGljeS5TYW1lKG9yaWdpbmFsLGFmdGVyRGVsZXRlKSwgImRlbGV0ZSBNMDAyIG11c3QgcmVmcmVzaCBzdXJ2aXZpbmcgTTAwMSBjYXJkIik7CkNoZWNrKCFPcGVyYXRpb25hbEJsb2NrU25hcHNob3RQb2xpY3kuU2FtZShhZnRlckRlbGV0ZSxhZnRlck1vdmUpLCAibW92ZSBpbnNpZGUgc2FtZSBibG9jayBtdXN0IHVwZGF0ZSBzaWJsaW5nIGNhcmRzIik7CkNoZWNrKCFPcGVyYXRpb25hbEJsb2NrU25hcHNob3RQb2xpY3kuU2FtZShhZnRlckRlbGV0ZSxjaGFuZ2VkU2libGluZyksICJpbnNlcnQgTTAwNCBtdXN0IHJlZnJlc2ggdW5jaGFuZ2VkIE0wMDEgY2FyZCIpOwpDaGVjayghT3BlcmF0aW9uYWxCbG9ja1NuYXBzaG90UG9saWN5LlNhbWUoYWZ0ZXJEZWxldGUsY2hhbmdlZFBpbiksICJwaW5uZWQgcGF0aCBjaGFuZ2UgbXVzdCByZXBsYWNlIHRoZSBjYXJkIik7CkNoZWNrKE9wZXJhdGlvbmFsQmxvY2tTbmFwc2hvdFBvbGljeS5TaWduYXR1cmUoYWZ0ZXJEZWxldGUpIT1PcGVyYXRpb25hbEJsb2NrU25hcHNob3RQb2xpY3kuU2lnbmF0dXJlKGFmdGVyTW92ZSksCiAgICAiYmxvY2sgcmV2aXNpb24gbXVzdCBiZSBpbiBXUEYgc2NoZWR1bGUgc2lnbmF0dXJlIik7CkNoZWNrKCFPcGVyYXRpb25hbEJsb2NrU25hcHNob3RQb2xpY3kuU2FtZShhZnRlckRlbGV0ZSxudWxsKSwgIm1pc3NpbmcgYmxvY2sgY2Fubm90IGJlIHRyZWF0ZWQgYXMgY3VycmVudCIpOwpDb25zb2xlLldyaXRlTGluZSgiT1BFUkFUSU9OQUxfQkxPQ0tfU05BUFNIT1RfU01PS0VfT0s6IGRlbGV0ZSwgYWRkLCBtb3ZlLCBwaW5zLCBzdGFibGUgcmVsb2FkLCBubyBzdGFsZSBjYXJkIik7Cg==',
    'Stubs.cs': 'bmFtZXNwYWNlIENhdGFyaW5hLk5hdGl2ZS5TZXJ2aWNlczsKcHVibGljIHNlYWxlZCByZWNvcmQgUGxhbm5lZFR4dEJsb2NrKHN0cmluZyBDb2RlcywgYm9vbCBJc09wZXJhdG9yRWRpdGVkLCBib29sIE9wZXJhdG9yQ29uZmxpY3QsCiAgICBib29sIEhhcmRTdGFydCwgc3RyaW5nIE9yaWdpbmFsQ29kZXMsIElSZWFkT25seUxpc3Q8c3RyaW5nPiBQaW5uZWRBdWRpb1BhdGhzKTsK',
}
def read_asset(name): return base64.b64decode(ASSETS[name])

p=main/'MainWindow.xaml.cs';s=p.read_text(encoding='utf-8-sig')
old='''        a.PlannedItem?.Block.IsOperatorEdited == b.PlannedItem?.Block.IsOperatorEdited &&
        a.QueuedItem?.Id == b.QueuedItem?.Id;'''
new='''        a.PlannedItem?.Block.IsOperatorEdited == b.PlannedItem?.Block.IsOperatorEdited &&
        OperationalBlockSnapshotPolicy.Same(a.PlannedItem?.Block, b.PlannedItem?.Block) &&
        a.QueuedItem?.Id == b.QueuedItem?.Id;'''
assert s.count(old)==1,'row presentation anchor changed'
s=s.replace(old,new,1)
# Its update signature ignored the authoritative block-version payload.
start=s.index('        var signature = string.Join("\\n", rows.Select(row =>')
finish=s.index('));',start)+3
frag=s[start:finish]
i=frag.rfind('"')
assert i>0 and 'OperationalBlockSnapshotPolicy.Signature' not in frag
frag=frag[:i]+'|{OperationalBlockSnapshotPolicy.Signature(row.PlannedItem?.Block)}'+frag[i:]
s=s[:start]+frag+s[finish:]
# Always privilege the actual selected card, not a cached positional key.
old='''        var selectionKey = _selectedOperationalKey ??
            (OperationalScheduleGrid.SelectedItem as OperationalScheduleRow)?.Key;'''
new='''        var selectionKey = (OperationalScheduleGrid.SelectedItem as OperationalScheduleRow)?.Key ??
            _selectedOperationalKey;
        // After insertion/deletion, an old key TXT|block|position may name a
        // DIFFERENT file. Keep a selection only when we can resolve the same
        // code/path uniquely inside the newest block snapshot.
        var previousSelected = OperationalScheduleGrid.SelectedItem as OperationalScheduleRow;
        if (previousSelected?.PlannedItem is { } originalPlan &&
            rows.FirstOrDefault(row => string.Equals(row.Key, previousSelected.Key,
                StringComparison.OrdinalIgnoreCase))?.PlannedItem is { } newAtPosition &&
            !OperationalBlockSnapshotPolicy.Same(originalPlan.Block, newAtPosition.Block))
        {
            var originalBlockKey = ManualBatchPreparationPlanner.Key(originalPlan.Block);
            var candidateRows = rows.Where(row => row.PlannedItem is { } candidate &&
                string.Equals(ManualBatchPreparationPlanner.Key(candidate.Block), originalBlockKey,
                    StringComparison.OrdinalIgnoreCase) &&
                string.Equals(candidate.Code, originalPlan.Code, StringComparison.OrdinalIgnoreCase) &&
                string.Equals(candidate.AudioPath, originalPlan.AudioPath,
                    StringComparison.OrdinalIgnoreCase)).ToArray();
            selectionKey = candidateRows.Length == 1 ? candidateRows[0].Key : null;
            _selectedOperationalKey = selectionKey;
        }'''
assert s.count(old)==1,'selection key anchor changed'
s=s.replace(old,new,1)
# If the previously selected positional key points to a different file,
# do not leave the DataGrid selection bound to a recycled old card.
old='''            else if (selectionKey is not null)
                _selectedOperationalKey = null;'''
new='''            else
            {
                _selectedOperationalKey = null;
                if (OperationalScheduleGrid.SelectedItem is not null)
                    OperationalScheduleGrid.SelectedItem = null;
            }'''
assert s.count(old)==1,'selection clear anchor changed'
s=s.replace(old,new,1)
p.write_text(s,encoding='utf-8')
(main/'Services'/'OperationalBlockSnapshotPolicy.cs').write_bytes(read_asset('OperationalBlockSnapshotPolicy.cs'))
smoke=main/'tests'/'OperationalBlockSnapshotSmoke'
smoke.mkdir(parents=True,exist_ok=True)
for filename in ('OperationalBlockSnapshotSmoke.csproj','Program.cs','Stubs.cs'):
    (smoke/filename).write_bytes(read_asset(filename))
print('OPERATIONAL_BLOCK_SNAPSHOT_FIX_OK: signature, presentation, exact selection')