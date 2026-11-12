"""Catarina V40 Rev8.5.5: only in-memory UI/catalog/duration cache reset.
Apply AFTER the exact Rev8.5.4 fixes. Never touch AR engine, queue or operator journal.
"""
import sys
from pathlib import Path
root=Path(sys.argv[1]); main=root/'main'

def replace_file(name, a, b, label):
    p=main/name
    s=p.read_text(encoding='utf-8-sig')
    n=s.count(a)
    if n != 1: raise RuntimeError(f'{label}: expected 1 anchor, got {n}')
    p.write_text(s.replace(a,b,1),encoding='utf-8')
    print('UPDATED',name,label)

replace_file('MainWindow.Settings.cs',
'''        diag.Click += DiagnosticsButton_Click; panel.Children.Add(diag);
        return WrapSettings(panel);
    }
''',
'''        diag.Click += DiagnosticsButton_Click; panel.Children.Add(diag);

        panel.Children.Add(SettingsTitle("MANUTENÇÃO DA PLAYLIST"));
        panel.Children.Add(new TextBlock
        {
            Text = "Reconstrói os cartões e os caches de consulta a partir dos TXT e " +
                   "das alterações já salvas. NÃO apaga músicas, códigos, exclusões ou " +
                   "a fila em execução e não reinicia o áudio no AR.",
            Foreground = Brushes.LightGray, TextWrapping = TextWrapping.Wrap,
            Margin = new Thickness(7, 2, 7, 7)
        });
        var rebuildPlaylistCache = new Button
        {
            Content = "↻ LIMPAR CACHE E RECONSTRUIR PLAYLIST",
            MinWidth = 275, HorizontalContentAlignment = HorizontalAlignment.Left,
            ToolTip = "Recarrega apenas a visão da grade; não toca na execução, na fila nem nas edições salvas."
        };
        rebuildPlaylistCache.Click += async (_, _) =>
        {
            rebuildPlaylistCache.IsEnabled = false;
            try { await RebuildOperationalCacheAsync(); }
            finally { rebuildPlaylistCache.IsEnabled = true; }
        };
        panel.Children.Add(rebuildPlaylistCache);
        return WrapSettings(panel);
    }
''', 'safe cache maintenance button')

replace_file('MainWindow.xaml.cs',
'''    private void RefreshOperationalSchedule(QueueEntry? onAir, IReadOnlyList<QueueEntry> queue)
    {
        if (OperationalScheduleGrid is null) return;''',
'''    private void RefreshOperationalSchedule(QueueEntry? onAir, IReadOnlyList<QueueEntry> queue)
    {
        if (OperationalScheduleGrid is null || _studioCacheMaintenanceBusy) return;''',
    'prevent mid-maintenance stale WPF projections')

# A separate WPF partial to avoid touching AR transport, scheduler and journal.
(main/'MainWindow.CacheMaintenance.cs').write_text('''using System;
using System.IO;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Threading;
using Catarina.Native.Models;
using Catarina.Native.Services;

namespace Catarina.Native;

public partial class MainWindow
{
    private bool _studioCacheMaintenanceBusy;

    // Manual reconstruction is a query/UI operation, not a transport command.
    // NEVER clear _preparedKeys, _airedTimelineRows, _operatorSuppressedPlanKeys,
    // _playedHistory, _operatorJournal, AR, QueueSnapshot, pause or TTS state.
    private async Task RebuildOperationalCacheAsync()
    {
        if (_studioCacheMaintenanceBusy)
        {
            SetStatus("A reconstrução da playlist já está em execução.");
            return;
        }
        if (_operationalDragging)
        {
            SetStatus("Conclua o arraste antes de reconstruir a playlist.", true);
            return;
        }
        if (!Directory.Exists(_txtGradeFolder) && !Directory.Exists(_txtMapFolder))
        {
            SetStatus("Não é possível reconstruir: selecione as pastas GRADE e MAPA.", true);
            return;
        }

        var oldSelected = OperationalScheduleGrid?.SelectedItem as OperationalScheduleRow;
        var previousKey = oldSelected?.Key;
        var oldPlan = oldSelected?.PlannedItem;
        var beforeQueue = _engine.QueueSnapshot().Select(entry => entry.Id).ToArray();
        var beforeAir = _engine.CurrentEntrySnapshot()?.Id;
        var oldScroll = FindTimelineScrollViewer(OperationalScheduleGrid)?.VerticalOffset ?? 0;
        var browsingDate = _operationalBrowseRows is null
            ? (DateTime?)null : _operationalBrowsePlanRows.FirstOrDefault()?.ScheduledAt.Date;
        var savedEdits = _mainAllBlocks.Count(block => block.IsOperatorEdited);

        _studioCacheMaintenanceBusy = true;
        SetStatus("Limpando cache de consulta e reconstruindo GRADE/MAPA; AR e fila preservados...");
        try
        {
            // Lock-protected immutable catalogue: any in-flight old background
            // reader may finish but will be rejected by the revision gate.
            _catalogCache.Invalidate();
            _durationCache.Clear();
            Interlocked.Increment(ref _libraryDurationRevision);
            Interlocked.Increment(ref _mainTimelineRevision);
            // Invalidate hard-clock feeder *snapshots*, not executed-key history.
            _lastClockRefresh = DateTime.MinValue;
            _mainTimelineSignature = "";
            _mainHoursSignature = "";
            _operationalScheduleSignature = "";
            ++_operationalViewRevision; // invalidate old deferred viewport restores

            // This reads TXT + persistent operator journal again, leaving the
            // current audio and already loaded queue entirely untouched.
            await RefreshMainTimelineAsync();
            if (Dispatcher.HasShutdownStarted) return;

            // A calendar/browse view has its own independent day snapshot.
            // Reload that date too; otherwise the old cards survive the reset.
            if (browsingDate is { } day)
            {
                var plan = await LoadOperationalBrowseRowsAsync(day);
                if (Dispatcher.HasShutdownStarted) return;
                _operationalBrowsePlanRows = plan;
                _operationalBrowseRows = OperationalScheduleProjection.Create(null, [], plan,
                    currentTime: null).Select(row =>
                    {
                        if (row.PlannedItem is { } pending && pending.ScheduledAt < DateTime.Now)
                            return row with { State = "PASSADO" };
                        return row;
                    }).ToArray();
            }

            // Deliberately rebuild the WPF rows only when the fresh model is
            // ready. This clears recycled DataGridRow associations and stale
            // positional keys WITHOUT editing the engine queue/journal.
            OperationalScheduleGrid.ItemsSource = null;
            OperationalScheduleGrid.SelectedItem = null;
            _operationalVisibleRows.Clear();
            _operationalRowsBound = false;
            _selectedOperationalKey = null;
            _operationalScheduleSignature = "";

            _studioCacheMaintenanceBusy = false;
            RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());

            // Restore selection by stable file+code within the same block,
            // never by TXT positional key alone (the position may have moved).
            var visible = _operationalVisibleRows.ToArray();
            OperationalScheduleRow? selected = null;
            if (oldPlan is not null)
            {
                var blockKey = ManualBatchPreparationPlanner.Key(oldPlan.Block);
                var matches = visible.Where(row => row.PlannedItem is { } plan &&
                    string.Equals(ManualBatchPreparationPlanner.Key(plan.Block), blockKey,
                        StringComparison.OrdinalIgnoreCase) &&
                    string.Equals(row.Code, oldPlan.Code, StringComparison.OrdinalIgnoreCase) &&
                    string.Equals(plan.AudioPath, oldPlan.AudioPath,
                        StringComparison.OrdinalIgnoreCase)).ToArray();
                if (matches.Length == 1) selected = matches[0];
            }
            else if (!string.IsNullOrWhiteSpace(previousKey))
                selected = visible.FirstOrDefault(row => string.Equals(row.Key, previousKey,
                    StringComparison.OrdinalIgnoreCase));
            if (selected is not null)
            {
                OperationalScheduleGrid.SelectedItem = selected;
                _selectedOperationalKey = selected.Key;
            }
            // Maintain current viewport. Do not call ScrollIntoView on recycled
            // data; the operator may be editing several blocks into the future.
            _ = Dispatcher.BeginInvoke(new Action(() =>
            {
                var viewer = FindTimelineScrollViewer(OperationalScheduleGrid);
                if (viewer is not null)
                    viewer.ScrollToVerticalOffset(Math.Min(oldScroll,
                        Math.Max(0, viewer.ExtentHeight - viewer.ViewportHeight)));
            }), DispatcherPriority.Loaded);

            var afterQueue = _engine.QueueSnapshot().Select(entry => entry.Id).ToArray();
            var afterAir = _engine.CurrentEntrySnapshot()?.Id;
            var queueChangedNaturally = !beforeQueue.SequenceEqual(afterQueue);
            StudioEventLog.Write("PLAYLIST_CACHE_RECONSTRUIDO",
                $"Cartões={visible.Length}; edições salvas={savedEdits}; " +
                $"fila no início={beforeQueue.Length}; fila agora={afterQueue.Length}; " +
                $"AR início={beforeAir}; AR agora={afterAir}; " +
                $"mudança natural da fila durante atualização={queueChangedNaturally}");
            SetStatus("Cache visual e de consulta reconstruído. TXT, alterações salvas e " +
                "execução preservados; confira os blocos futuros na tela.");
        }
        catch (Exception ex)
        {
            StudioEventLog.Write("PLAYLIST_CACHE_RECONSTRUCAO_FALHOU", ex.Message);
            SetStatus("Falha ao reconstruir cache; nenhuma alteração salva foi apagada: " +
                ex.Message, true);
        }
        finally
        {
            _studioCacheMaintenanceBusy = false;
            _operationalScheduleSignature = "";
            RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
        }
    }
}
''',encoding='utf-8')
print('SAFE_STUDIO_CACHE_PATCH_OK',main)