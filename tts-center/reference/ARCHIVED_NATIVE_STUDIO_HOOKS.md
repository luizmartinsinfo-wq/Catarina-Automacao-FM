# Archived native studio analysis — read-only reference

Extracted from file Catarina_V40_Rev8_5_Fonte_Playlist_Plano_WPF.zip in the GitHub repo. This is historical unpatched reference, **NOT** production source and **NOT** the final patched V41 compiled source. The post-archive v8.5.1–8.5.6 and playlist-v2 modifications must be respected.

## Native MainWindow.xaml.cs selected baseline (from Rev8.5 ZIP)

### 2457-2650
2457:     private void OperationalScheduleGrid_DragOver(object sender, DragEventArgs e)
2458:     {
2459:         _lastOperationalInteraction = DateTime.Now;
2460:         var row = ItemsControl.ContainerFromElement(OperationalScheduleGrid,
2461:             e.OriginalSource as DependencyObject) as DataGridRow;
2462:         var target = row?.Item as OperationalScheduleRow;
2463:         if (e.Data.GetData(typeof(FuturePlanMoveDrag)) is FuturePlanMoveDrag future)
2464:             e.Effects = target is { CanEditFuture: true, PlannedItem: { } planned } &&
2465:                 string.Equals(ManualBatchPreparationPlanner.Key(planned.Block),
2466:                     future.BlockKey, StringComparison.OrdinalIgnoreCase) &&
2467:                 string.Equals(planned.Block.Codes, future.Codes, StringComparison.Ordinal)
2468:                     ? DragDropEffects.Move : DragDropEffects.None;
2469:         else
2470:         {
2471:             if (e.Data.GetData(typeof(QueueMoveDrag)) is QueueMoveDrag moveDrag)
2472:             {
2473:                 var sourceRow = (RowsInOperationalGrid())?
2474:                     .FirstOrDefault(r => r.QueuedItem?.Id == moveDrag.Id);
2475:                 e.Effects = (target is null || target.CanEditQueue) &&
2476:                     CanDropAcrossOperationalCategories(sourceRow, target)
2477:                     ? DragDropEffects.Move : DragDropEffects.None;
2478:             }
2479:             else if (e.Data.GetDataPresent(typeof(PauseMarkerDrag)))
2480:                 e.Effects = target is null || target.CanEditQueue || target.CanEditFuture
2481:                     ? DragDropEffects.Copy : DragDropEffects.None;
2482:             else if (e.Data.GetData("Catarina.QuickFolderPath") is string quickFolder &&
2483:                      Directory.Exists(quickFolder))
2484:                 e.Effects = (target is null || target.CanEditQueue || target.CanEditFuture)
2485:                     ? DragDropEffects.Copy : DragDropEffects.None;
2486:             else if (e.Data.GetData(typeof(ReadingItem)) is ReadingItem) e.Effects = DragDropEffects.Copy;
2487:             else if (e.Data.GetData(typeof(QueueEntry)) is QueueEntry incoming)
2488:                 e.Effects = CanDropAcrossOperationalCategories(null, target, incoming)
2489:                     ? DragDropEffects.Copy : DragDropEffects.None;
2490:             else if (AudioPathFromDrop(e.Data) is { } audioPath && File.Exists(audioPath))
2491:                 e.Effects = CanDropAcrossOperationalCategories(null, target, QueueEntry.FromFile(audioPath))
2492:                     ? DragDropEffects.Copy : DragDropEffects.None;
2493:             else e.Effects = DragDropEffects.None;
2494:         }
2495:         HighlightOperationalDropRow(e.Effects != DragDropEffects.None ? row : null);
2496:         e.Handled = true;
2497:     }
2498: 
2499:     private void HighlightOperationalDropRow(DataGridRow? row)
2500:     {
2501:         if (ReferenceEquals(_operationalDropHighlightRow, row)) return;
2502:         if (_operationalDropHighlightRow is { } prior) prior.Tag = null;
2503:         _operationalDropHighlightRow = row;
2504:         if (row is not null) row.Tag = true;
2505:     }
2506: 
2507:     private void OperationalScheduleGrid_DragLeave(object sender, DragEventArgs e)
2508:     {
2509:         // Moving between the buttons/text inside a card can raise DragLeave.
2510:         // Clear the insertion line only after exiting the entire grid.
2511:         var point = e.GetPosition(OperationalScheduleGrid);
2512:         if (point.X >= 0 && point.Y >= 0 &&
2513:             point.X <= OperationalScheduleGrid.ActualWidth &&
2514:             point.Y <= OperationalScheduleGrid.ActualHeight) return;
2515:         HighlightOperationalDropRow(null);
2516:     }
2517: 
2518:     private async void OperationalScheduleGrid_Drop(object sender, DragEventArgs e)
2519:     {
2520:         var row = ItemsControl.ContainerFromElement(OperationalScheduleGrid,
2521:             e.OriginalSource as DependencyObject) as DataGridRow;
2522:         var target = row?.Item as OperationalScheduleRow;
2523:         HighlightOperationalDropRow(null);
2524:         // O alvo jÃ¡ estÃ¡ visÃ­vel aqui. FixÃ¡-lo antes que o motor emita eventos
2525:         // QueueChanged e antes da reconstruÃ§Ã£o da projeÃ§Ã£o WPF.
2526:         KeepOperationalPositionWhileEditing(target);
2527:         if (e.Data.GetData(typeof(FuturePlanMoveDrag)) is FuturePlanMoveDrag future)
2528:         {
2529:             if (target is { CanEditFuture: true, PlannedItem: { } planned } &&
2530:                 string.Equals(ManualBatchPreparationPlanner.Key(planned.Block),
2531:                     future.BlockKey, StringComparison.OrdinalIgnoreCase) &&
2532:                 string.Equals(planned.Block.Codes, future.Codes, StringComparison.Ordinal))
2533:             {
2534:                 // Drop in upper half means before, lower half means after.
2535:                 var boundary = planned.Position - 1 + (DropBeforeRow(e, row) ? 0 : 1);
2536:                 var from = future.Position - 1;
2537:                 var to = boundary - (from < boundary ? 1 : 0);
2538:                 TryMoveFutureCode(planned.Block, from, to);
2539:             }
2540:             else SetStatus("Solte dentro do mesmo bloco futuro da GRADE ou MAPA.", true);
2541:             e.Handled = true;
2542:             return;
2543:         }
2544: 
2545:         if (e.Data.GetData(typeof(QueueMoveDrag)) is QueueMoveDrag moving)
2546:         {
2547:             var sourceRow = (RowsInOperationalGrid())?
2548:                 .FirstOrDefault(r => r.QueuedItem?.Id == moving.Id);
2549:             if (!CanDropAcrossOperationalCategories(sourceRow, target))
2550:                 SetStatus("Movimento bloqueado pelas permissÃµes de categoria em Ajustes > ProgramaÃ§Ã£o.", true);
2551:             else
2552:             {
2553:                 _engine.MoveToAfter(moving.Id, DropBeforeRow(e, row)
2554:                     ? ResolveInsertionBeforeId(target) : target?.QueuedItem?.Id);
2555:                 SetStatus("Ãudio movido na mesma fila contÃ­nua do AR.");
2556:             }
2557:         }
2558:         else if (e.Data.GetDataPresent(typeof(PauseMarkerDrag)))
2559:         {
2560:             if (target?.PlannedItem is not null && target.QueuedItem is null)
2561:                 TryInsertFuturePause(target, before: DropBeforeRow(e, row));
2562:             else if (target is null || target.CanEditQueue)
2563:                 InsertPauseAfter(target?.QueuedItem?.Id);
2564:             else SetStatus("Solte PAUSA em um item editÃ¡vel da playlist.", true);
2565:         }
2566:         else if (e.Data.GetData(typeof(ReadingItem)) is ReadingItem reading)
2567:         {
2568:             if (target?.PlannedItem is not null && target.QueuedItem is null)
2569:                 SetStatus("A leitura TXT ainda precisa de suporte prÃ³prio na sequÃªncia futura. " +
2570:                     "NÃ£o foi movida ao inÃ­cio da fila.", true);
2571:             else
2572:             {
2573:                 var marker = BuildReadingMarker(reading);
2574:                 if (DropBeforeRow(e, row) && target?.QueuedItem is { } next)
2575:                     _engine.InsertBefore(marker, next.Id);
2576:                 else _engine.Insert(marker, ResolveInsertionAfterId(target));
2577:                 SetStatus("Leitura adicionada Ã  playlist: " + reading.Name);
2578:             }
2579:         }
2580:         else if (e.Data.GetData("Catarina.QuickFolderPath") is string quickFolder &&
2581:                  Directory.Exists(quickFolder))
2582:         {
2583:             SetStatus("Sorteando Ã¡udio da pasta " + Path.GetFileName(quickFolder) + "â¦");
2584:             try
2585:             {
2586:                 var picked = await Task.Run(() =>
2587:                 {
2588:                     try
2589:                     {
2590:                         var candidates = Directory.EnumerateFiles(quickFolder, "*.*",
2591:                                 SearchOption.AllDirectories)
2592:                             .Where(file => AudioExtensions.Contains(Path.GetExtension(file)))
2593:                             .ToArray();
2594:                         if (candidates.Length == 0) return null;
2595:                         return candidates[Random.Shared.Next(candidates.Length)];
2596:                     }
2597:                     catch
2598:                     {
2599:                         return null;
2600:                     }
2601:                 });
2602: 
2603:                 if (string.IsNullOrWhiteSpace(picked) || !File.Exists(picked))
2604:                 {
2605:                     SetStatus("Nenhum MP3/WAV encontrado na pasta " +
2606:                         Path.GetFileName(quickFolder) + ".", true);
2607:                 }
2608:                 else
2609:                 {
2610:                     var randomAudio = QueueEntry.FromFile(picked);
2611:                     if (CanDropAcrossOperationalCategories(null, target, randomAudio))
2612:                     {
2613:                         DropAudioAt(randomAudio, target, DropBeforeRow(e, row));
2614:                         SetStatus("ð² " + Path.GetFileName(quickFolder) + ": " +
2615:                             randomAudio.Title + " Â· sorteado e fixado na grade.");
2616:                     }
2617:                     else
2618:                     {
2619:                         SetStatus("InserÃ§Ã£o bloqueada pelas permissÃµes de categoria em Ajustes > ProgramaÃ§Ã£o.", true);
2620:                     }
2621:                 }
2622:             }
2623:             catch (Exception ex)
2624:             {
2625:                 SetStatus("NÃ£o foi possÃ­vel sortear a pasta: " + ex.Message, true);
2626:             }
2627:         }
2628:         else if (e.Data.GetData(typeof(QueueEntry)) is QueueEntry audio)
2629:         {
2630:             if (CanDropAcrossOperationalCategories(null, target, audio))
2631:                 DropAudioAt(audio, target, DropBeforeRow(e, row));
2632:             else SetStatus("InserÃ§Ã£o bloqueada pelas permissÃµes de categoria em Ajustes > ProgramaÃ§Ã£o.", true);
2633:         }
2634:         else if (AudioPathFromDrop(e.Data) is { } localAudio && File.Exists(localAudio))
2635:         {
2636:             var droppedAudio = QueueEntry.FromFile(localAudio);
2637:             if (CanDropAcrossOperationalCategories(null, target, droppedAudio))
2638:                 DropAudioAt(droppedAudio, target, DropBeforeRow(e, row));
2639:             else SetStatus("InserÃ§Ã£o bloqueada pelas permissÃµes de categoria em Ajustes > ProgramaÃ§Ã£o.", true);
2640:         }
2641:         e.Handled = true;
2642:     }
2643: 
2644:     private void OperationalScheduleGrid_MouseDoubleClick(object sender, MouseButtonEventArgs e)
2645:     {
2646:         // A double click on the CUE button must not cancel/restart its own click.
2647:         if (IsMouseInsideButton(e.OriginalSource as DependencyObject, OperationalScheduleGrid))
2648:             return;
2649:         var row = ItemsControl.ContainerFromElement(OperationalScheduleGrid,
2650:             e.OriginalSource as DependencyObject) as DataGridRow;

### 2823-2856
2823:     private void TryInsertFuturePause(OperationalScheduleRow selected, bool before)
2824:     {
2825:         KeepOperationalPositionWhileEditing(selected);
2826:         if (selected is not { CanEditFuture: true, PlannedItem: { } planned })
2827:         {
2828:             SetStatus("A PAUSA futura exige um bloco GRADE/MAPA editÃ¡vel, com antecedÃªncia " +
2829:                 "e sem conflito com o TXT ou a fila jÃ¡ preparada.", true);
2830:             return;
2831:         }
2832:         try
2833:         {
2834:             var block = planned.Block;
2835:             var sameBlock = _mainAllRows.Any(row =>
2836:                 string.Equals(ManualBatchPreparationPlanner.Key(row.Block),
2837:                     ManualBatchPreparationPlanner.Key(block), StringComparison.OrdinalIgnoreCase));
2838:             IReadOnlyList<PlannedAudioRow> visibleRows = sameBlock ? _mainAllRows :
2839:                 _operationalBrowseRows?.Where(row => row.PlannedItem is not null)
2840:                     .Select(row => row.PlannedItem!)
2841:                     .ToArray() ?? _mainAllRows;
2842:             // Positions in a block are one-based. Before item 1 => index 0;
2843:             // after item 1 => index 1. This also supports midnight and next day.
2844:             var index = before ? planned.Position - 1 : planned.Position;
2845:             var updated = FutureAudioPinPolicy.InsertPause(block, visibleRows, index);
2846:             TryCommitFutureCodes(block, updated.Codes,
2847:                 "PAUSA PROGRAMADA " + (before ? "antes" : "depois") + " do item",
2848:                 updated.AudioPaths);
2849:         }
2850:         catch (Exception ex) when (ex is ArgumentException or InvalidOperationException)
2851:         {
2852:             SetStatus("PAUSA futura nÃ£o inserida: " + ex.Message, true);
2853:         }
2854:     }
2855: 
2856:     private void InsertPauseAfter(string? afterId)

### 2978-3036
2978:         e.Handled = true;
2979:     }
2980: 
2981:     // A future TXT row is not a queued entry. Commit its operator sequence to a
2982:     // separate atomic journal, then let the regular feeder/clock read it. AR,
2983:     // queued blocks and the official Maker/Mapa files are never rewritten.
2984:     private bool TryCommitFutureCodes(PlannedTxtBlock block, IReadOnlyList<string> codes,
2985:         string description, IReadOnlyList<string>? pinnedAudioPaths = null)
2986:     {
2987:         try
2988:         {
2989:             var key = ManualBatchPreparationPlanner.Key(block);
2990:             if (_operatorJournal.IsReadOnly)
2991:                 throw new InvalidOperationException(_operatorJournal.LoadError);
2992:             if (block.ScheduledAt <= DateTime.Now.AddMinutes(block.HardStart ? 4 : 1))
2993:                 throw new InvalidOperationException("O bloco estÃ¡ prÃ³ximo demais da execuÃ§Ã£o. " +
2994:                     "Edite a fila jÃ¡ carregada; horÃ¡rios rÃ­gidos exigem antecedÃªncia de 4 minutos.");
2995:             if (_preparedKeys.Contains(key) || _hardStartInProgress.Contains(key) ||
2996:                 _engine.QueueSnapshot().Any(item => string.Equals(item.BlockKey, key,
2997:                     StringComparison.OrdinalIgnoreCase)))
2998:                 throw new InvalidOperationException("Este bloco jÃ¡ foi preparado ou entrou na fila. " +
2999:                     "FaÃ§a a alteraÃ§Ã£o diretamente na fila de reproduÃ§Ã£o.");
3000:             var read = ReadOnlyTxtPlanReader.ReadStationSources(_txtGradeFolder,
3001:                 _txtMapFolder, block.ScheduledAt.AddSeconds(-1));
3002:             if (read.Errors.Count > 0 && read.Errors.Any(error =>
3003:                     error.StartsWith(block.Source + ":", StringComparison.OrdinalIgnoreCase)))
3004:                 throw new InvalidOperationException("NÃ£o foi possÃ­vel conferir o TXT oficial: " +
3005:                     string.Join("; ", read.Errors.Where(error =>
3006:                         error.StartsWith(block.Source + ":", StringComparison.OrdinalIgnoreCase))));
3007:             var latest = read.Blocks.FirstOrDefault(item => string.Equals(
3008:                 ManualBatchPreparationPlanner.Key(item), key,
3009:                 StringComparison.OrdinalIgnoreCase));
3010:             if (latest is null)
3011:                 throw new InvalidOperationException("O bloco nÃ£o foi localizado no TXT oficial atualizado.");
3012:             var pins = pinnedAudioPaths ??
3013:                 FutureAudioPinPolicy.Align(block, _mainAllRows, codes).AudioPaths;
3014:             _operatorJournal.Commit(block, codes, latest, _txtGradeFolder, _txtMapFolder, pins);
3015:             System.Threading.Interlocked.Increment(ref _operatorPlanRevision);
3016:             _lastClockRefresh = DateTime.MinValue;
3017:             _mainTimelineSignature = "";
3018:             _operationalScheduleSignature = "";
3019:             _ = RefreshMainTimelineAsync();
3020:             // "Ir para" may be viewing tomorrow or another future day rather
3021:             // than the rolling 24h list. Reload that view so the PAUSA saved
3022:             // in the operator journal appears immediately after the action.
3023:             if (_operationalBrowseRows is not null)
3024:                 _ = RefreshOperationalBrowseAfterEditAsync();
3025:             SetStatus($"{description}: {block.Source} {block.ScheduledAt:dd/MM HH:mm}. " +
3026:                 "AlteraÃ§Ã£o operacional salva; GRADE/MAPA TXT preservados.");
3027:             return true;
3028:         }
3029:         catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or
3030:             InvalidOperationException or ArgumentException or FormatException)
3031:         {
3032:             SetStatus("EdiÃ§Ã£o futura nÃ£o aplicada: " + ex.Message, true);
3033:             return false;
3034:         }
3035:     }
3036: 

### 4405-4480
4405:     private void LibraryAddSelectedButton_Click(object sender, RoutedEventArgs e)
4406:     {
4407:         if (LibraryGrid.SelectedItem is not QueueEntry audio)
4408:         {
4409:             SetStatus("Selecione um Ã¡udio no acervo para adicionar Ã  grade.", true);
4410:             return;
4411:         }
4412:         AddLibraryAudio(audio);
4413:     }
4414: 
4415: 
4416:     private bool TryGetStudioInsertionPoint(out string? afterId, bool? insertAbove = null)
4417:     {
4418:         var selected = SelectedOperationalRow();
4419:         if (selected?.PlannedItem is not null && selected.QueuedItem is null)
4420:         {
4421:             afterId = null;
4422:             SetStatus("Item programado ainda nÃ£o entrou na fila. Use a ediÃ§Ã£o futura " +
4423:                 "para inserir uma PAUSA, sem deslocar a grade atual.", true);
4424:             return false;
4425:         }
4426:         var above = insertAbove ?? _studioShortcuts.InsertAboveByDefault;
4427:         afterId = above ? ResolveInsertionBeforeId(selected) : ResolveInsertionAfterId(selected);
4428:         return true;
4429:     }
4430: 
4431:     private string? ResolveInsertionBeforeId(OperationalScheduleRow? target)
4432:     {
4433:         if (target?.QueuedItem is not { } queued) return ResolveInsertionAfterId(target);
4434:         var waiting = _engine.QueueSnapshot();
4435:         var index = Array.FindIndex(waiting.ToArray(), item => item.Id == queued.Id);
4436:         if (index < 0) return ResolveInsertionAfterId(target);
4437:         if (index > 0) return waiting[index - 1].Id;
4438:         // Insert before the first waiting audio, immediately after the current AR.
4439:         return _engine.CurrentEntrySnapshot()?.Id;
4440:     }
4441: 
4442:     private string? ResolveInsertionAfterId(OperationalScheduleRow? target)
4443:     {
4444:         if (target?.QueuedItem is { } queued) return queued.Id;
4445:         if (OperationalScheduleGrid is null || target is null) return null;
4446:         var rows = RowsInOperationalGrid();
4447:         string? previous = null;
4448:         foreach (var row in rows)
4449:         {
4450:             if (ReferenceEquals(row, target) || row.Key == target.Key) break;
4451:             if (row.QueuedItem is { } q) previous = q.Id;
4452:         }
4453:         return previous;
4454:     }
4455: 
4456:     private void AddLibraryAudio(QueueEntry audio, string? afterId = null, bool? insertAbove = null)
4457:     {
4458:         // The Studio's card selection is the operator's insertion point.
4459:         // Explicit drag positions keep their own insertion rule.
4460:         if (afterId is null && SelectedOperationalRow() is { CanEditFuture: true } futureTarget)
4461:         {
4462:             TryInsertFutureAudio(futureTarget, audio,
4463:                 insertAbove ?? _studioShortcuts.InsertAboveByDefault);
4464:             return;
4465:         }
4466:         if (afterId is null && !TryGetStudioInsertionPoint(out afterId, insertAbove)) return;
4467:         var inserted = QueueEntry.FromFile(audio.Path);
4468:         inserted.Code = AcervoCodeStore.ResolveForPath(audio.Path);
4469:         var selectedQueued = SelectedOperationalRow()?.QueuedItem;
4470:         if ((insertAbove ?? _studioShortcuts.InsertAboveByDefault) &&
4471:             selectedQueued is not null && afterId is null)
4472:             _engine.InsertBefore(inserted, selectedQueued.Id);
4473:         else
4474:             _engine.Insert(inserted, afterId);
4475:         SetStatus("Ãudio incluÃ­do na grade: " + audio.Title);
4476:     }
4477: 
4478:     private void LibraryGrid_PreviewMouseLeftButtonDown(object sender, MouseButtonEventArgs e)
4479:     {
4480:         // PreviewMouseLeftButtonDown happens before the DataGrid updates SelectedItem.

## Native future pin policy

using System.IO;

namespace Catarina.Native.Services;

public sealed record FuturePinnedSequence(string[] Codes, string[] AudioPaths);

// Reorder the actual resolved file and its code as a single indivisible item.
// Never use a newly generated positional sort key to pick a different MP3.
public static class FutureAudioPinPolicy
{
    public static FuturePinnedSequence Current(PlannedTxtBlock block,
        IReadOnlyList<PlannedAudioRow> rows)
    {
        var codes = PlanDraftEditor.Tokens(block).ToArray();
        var paths = new string[codes.Length];
        for (var i = 0; i < codes.Length && i < block.PinnedAudioPaths.Count; i++)
            paths[i] = block.PinnedAudioPaths[i] ?? "";

        var key = ManualBatchPreparationPlanner.Key(block);
        foreach (var row in rows)
        {
            if (row.Position < 1 || row.Position > codes.Length ||
                !string.Equals(ManualBatchPreparationPlanner.Key(row.Block), key,
                    StringComparison.OrdinalIgnoreCase) ||
                !string.Equals(row.Code, codes[row.Position - 1],
                    StringComparison.OrdinalIgnoreCase)) continue;
            if (!string.IsNullOrWhiteSpace(row.AudioPath) &&
                !row.Code.StartsWith("@TTS_", StringComparison.OrdinalIgnoreCase))
                paths[row.Position - 1] = row.AudioPath;
        }
        return new FuturePinnedSequence(codes, paths);
    }

    public static FuturePinnedSequence Move(PlannedTxtBlock block,
        IReadOnlyList<PlannedAudioRow> rows, int from, int to)
    {
        var current = Current(block, rows);
        if (from < 0 || from >= current.Codes.Length || to < 0 ||
            to >= current.Codes.Length)
            throw new ArgumentOutOfRangeException(nameof(from));
        var codes = current.Codes.ToList();
        var paths = current.AudioPaths.ToList();
        var code = codes[from];
        var path = paths[from];
        codes.RemoveAt(from);
        paths.RemoveAt(from);
        codes.Insert(to, code);
        paths.Insert(to, path);
        return new FuturePinnedSequence(codes.ToArray(), paths.ToArray());
    }

    // Insert in the persistent future block without disturbing manually pinned MP3s.
    // Index is a 0-based insertion boundary, NOT the selected row's position.
    public static FuturePinnedSequence InsertPause(PlannedTxtBlock block,
        IReadOnlyList<PlannedAudioRow> rows, int insertAt)
    {
        var current = Current(block, rows);
        if (insertAt < 0 || insertAt > current.Codes.Length)
            throw new ArgumentOutOfRangeException(nameof(insertAt));
        if ((insertAt > 0 && ScheduledPauseCode.IsPause(current.Codes[insertAt - 1])) ||
            (insertAt < current.Codes.Length && ScheduledPauseCode.IsPause(current.Codes[insertAt])))
            throw new InvalidOperationException("JÃ¡ existe uma PAUSA nesta posiÃ§Ã£o. Evite pausas consecutivas.");
        var codes = current.Codes.ToList();
        var paths = current.AudioPaths.ToList();
        codes.Insert(insertAt, ScheduledPauseCode.Token);
        paths.Insert(insertAt, "");
        return new FuturePinnedSequence(codes.ToArray(), paths.ToArray());
    }

    // A dragged file uses an explicit pinned token; it must stay at the exact
    // insertion index when the TXT snapshot is reconstructed and loaded later.
    public static FuturePinnedSequence InsertFile(PlannedTxtBlock block,
        IReadOnlyList<PlannedAudioRow> rows, int insertAt, string audioPath,
        bool isBackgroundTrack = false)
    {
        var current = Current(block, rows);
        if (insertAt < 0 || insertAt > current.Codes.Length)
            throw new ArgumentOutOfRangeException(nameof(insertAt));
        if (!Path.IsPathFullyQualified(audioPath) ||
            !new[] { ".mp3", ".wav" }.Contains(Path.GetExtension(audioPath),
                StringComparer.OrdinalIgnoreCase) || !File.Exists(audioPath))
            throw new ArgumentException("Arquivo MP3/WAV indisponÃ­vel para fixar na playlist.");
        var codes = current.Codes.ToList();
        var paths = current.AudioPaths.ToList();
        codes.Insert(insertAt, isBackgroundTrack ? "@TRILHA_LOCAL" : "@AUDIO_LOCAL");
        paths.Insert(insertAt, Path.GetFullPath(audioPath));
        return new FuturePinnedSequence(codes.ToArray(), paths.ToArray());
    }

    public static FuturePinnedSequence Remove(PlannedTxtBlock block,
        IReadOnlyList<PlannedAudioRow> rows, int position)
    {
        var current = Current(block, rows);
        if (position < 0 || position >= current.Codes.Length)
            throw new ArgumentOutOfRangeException(nameof(position));
        var codes = current.Codes.ToList();
        var paths = current.AudioPaths.ToList();
        codes.RemoveAt(position);
        paths.RemoveAt(position);
        return new FuturePinnedSequence(codes.ToArray(), paths.ToArray());
    }

    // Generic editing (e.g. the draft editor) preserves the existing file
    // for the same code occurrence whenever possible.
    public static FuturePinnedSequence Align(PlannedTxtBlock block,
        IReadOnlyList<PlannedAudioRow> rows, IReadOnlyList<string> desiredCodes)
    {
        var current = Current(block, rows);
        var candidates = new Dictionary<string, Queue<string>>(StringComparer.OrdinalIgnoreCase);
        for (var i = 0; i < current.Codes.Length; i++)
        {
            if (!candidates.TryGetValue(current.Codes[i], out var paths))
                candidates[current.Codes[i]] = paths = new Queue<string>();
            paths.Enqueue(current.AudioPaths[i]);
        }
        return new FuturePinnedSequence(desiredCodes.ToArray(),
            desiredCodes.Select(code => candidates.TryGetValue(code, out var paths) &&
                paths.Count > 0 ? paths.Dequeue() : "").ToArray());
    }
}


## Native TTS command feeder

using System.IO;
using System.Collections.Concurrent;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace Catarina.Native.Services;

public sealed record TtsCommand(string Code, string Name, string Provider,
    string Model, string Voice, string Instruction, string Text, string BackgroundTrackPath = "");

public static class TtsCommandStore
{
    private static readonly SemaphoreSlim GenerationGate = new(1, 1);
    private static readonly ConcurrentDictionary<string, string> SessionKeys = new(StringComparer.OrdinalIgnoreCase);
    private static string StateFile => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "CatarinaNative", "tts-commands.json");

    public static void SetSessionKey(string provider, string key)
    {
        if (!string.IsNullOrWhiteSpace(key)) SessionKeys[provider] = key;
    }

    public static string MakeCode(string title)
    {
        var slug = Regex.Replace(title.Trim().ToUpperInvariant().Normalize(System.Text.NormalizationForm.FormD),
            @"[^A-Z0-9]+", "_").Trim('_');
        if (slug.Length == 0) slug = "LOCUCAO";
        return "@TTS_" + slug[..Math.Min(35, slug.Length)];
    }

    public static IReadOnlyDictionary<string, TtsCommand> Load()
    {
        try
        {
            if (!File.Exists(StateFile)) return new Dictionary<string, TtsCommand>();
            return (JsonSerializer.Deserialize<List<TtsCommand>>(File.ReadAllText(StateFile)) ?? [])
                .GroupBy(x => x.Code, StringComparer.OrdinalIgnoreCase)
                .ToDictionary(x => x.Key, x => x.Last(), StringComparer.OrdinalIgnoreCase);
        }
        catch { return new Dictionary<string, TtsCommand>(); }
    }

    public static void Save(TtsCommand command)
    {
        var all = Load().Values.ToDictionary(x => x.Code, StringComparer.OrdinalIgnoreCase);
        all[command.Code] = command;
        Directory.CreateDirectory(Path.GetDirectoryName(StateFile)!);
        var tmp = StateFile + ".tmp";
        File.WriteAllText(tmp, JsonSerializer.Serialize(all.Values.OrderBy(x => x.Code).ToArray(),
            new JsonSerializerOptions { WriteIndented = true }));
        File.Move(tmp, StateFile, true);
    }

    public static async Task<IReadOnlyDictionary<string, string>> PrepareCodesAsync(
        string rawCodes, bool permitApiCalls, PlannedTxtBlock? block = null)
    {
        var commands = Load();
        var resolved = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        foreach (var code in Regex.Split(rawCodes, @"[\s,;|]+")
                     .Where(x => x.StartsWith("@TTS_", StringComparison.OrdinalIgnoreCase))
                     .Distinct(StringComparer.OrdinalIgnoreCase))
        {
            if (!commands.TryGetValue(code, out var preset))
                throw new InvalidDataException($"{code}: comando TTS nÃ£o cadastrado.");
            await GenerationGate.WaitAsync();
            try
            {
                string? preparedFingerprint = null;
                if (block is not null)
                {
                    var identity = $"{block.Source}|{block.ScheduledAt:O}|{block.SourceFile}|{code}";
                    var signature = string.Join("\u001f", preset.Provider, preset.Model,
                        preset.Voice, preset.Instruction, preset.Text);
                    preparedFingerprint = TtsPreparedAudioIndex.Fingerprint(identity, signature);
                    var already = TtsPreparedAudioIndex.Find(preparedFingerprint,
                        preset.Provider == "ElevenLabs");
                    if (already is not null)
                    {
                        resolved[code] = already;
                        continue;
                    }
                }
                var key = permitApiCalls && SessionKeys.TryGetValue(preset.Provider, out var value) ? value : "";
                var spoken = TtsTemplateResolver.Resolve(preset.Text, block, DateTime.Now);
                var direction = TtsTemplateResolver.Resolve(preset.Instruction, block, DateTime.Now);
                var result = await TtsGateway.GenerateAsync(preset.Provider, key, preset.Model,
                    preset.Voice, direction, spoken);
                resolved[code] = result.Path;
                if (preparedFingerprint is not null)
                {
                    try { TtsPreparedAudioIndex.Remember(preparedFingerprint, result.Path); }
                    catch (IOException) { /* the generated audio remains valid without the index */ }
                    catch (UnauthorizedAccessException) { /* keep playing from the fresh cache */ }
                }
            }
            catch (Exception ex)
            {
                throw new InvalidOperationException($"{code}: Ã¡udio nÃ£o preparado. {ex.Message}", ex);
            }
            finally { GenerationGate.Release(); }
        }
        return resolved;
    }
}


## Native manual batch planner

using Catarina.Native.Models;

namespace Catarina.Native.Services;

public sealed record ManualBatchItem(PlannedTxtBlock Block, string Key,
    IReadOnlyList<QueueEntry> Items);

public sealed record ManualBatchPlan(IReadOnlyList<ManualBatchItem> Ready,
    IReadOnlyList<string> Skipped, int OriginalQueueCount)
{
    public int AudioCount => Ready.Sum(x => x.Items.Count);
}

// Conservative explicit operator action. All blocks remain outside the AR
// engine until the user confirms the full plan; preparation itself is read-only.
public static class ManualBatchPreparationPlanner
{
    public static string Key(PlannedTxtBlock block) =>
        $"{block.Source}|{block.ScheduledAt:yyyy-MM-ddTHH:mm}|{block.SourceFile}";

    public static ManualBatchPlan Create(IEnumerable<PlannedTxtBlock> blocks,
        DateTime now, IReadOnlyCollection<string> alreadyPrepared,
        IReadOnlyList<QueueEntry> currentQueue,
        Func<PlannedTxtBlock, BlockPreparation> prepare,
        int maxBlocks = 2, int maxQueue = 12)
    {
        ArgumentNullException.ThrowIfNull(prepare);
        if (maxBlocks < 1)
            throw new ArgumentOutOfRangeException(nameof(maxBlocks));
        if (maxQueue < 1)
            throw new ArgumentOutOfRangeException(nameof(maxQueue));
        var ready = new List<ManualBatchItem>();
        var skipped = new List<string>();
        var known = new HashSet<string>(alreadyPrepared, StringComparer.OrdinalIgnoreCase);
        foreach (var queued in currentQueue)
            if (!string.IsNullOrWhiteSpace(queued.BlockKey)) known.Add(queued.BlockKey);
        var count = currentQueue.Count;
        var ordered = ChronologicalSchedulePolicy.InOrder(blocks);
        foreach (var block in ordered)
        {
            if (ready.Count >= maxBlocks || count >= maxQueue) break;
            if (block.ScheduledAt < now ||
                block.ScheduledAt > now.AddHours(4)) continue;
            var key = Key(block);
            if (known.Contains(key)) continue;
            if (block.HardStart)
            {
                skipped.Add($"{block.Source} {block.Start}: horÃ¡rio rÃ­gido; reservado ao agendador.");
                continue;
            }
            var expected = BlockPreparationCapacity.ExpectedItems(block.Codes);
            if (expected == 0 || expected > maxQueue - count)
            {
                skipped.Add($"{block.Source} {block.Start}: sem espaÃ§o para {expected} Ã¡udio(s) na fila.");
                continue;
            }
            BlockPreparation prepared;
            try { prepared = prepare(block); }
            catch (Exception ex)
            {
                skipped.Add($"{block.Source} {block.Start}: {ex.Message}");
                continue;
            }
            if (!prepared.IsReady || prepared.Items.Count != expected ||
                prepared.Items.Any(item => !key.Equals(item.BlockKey, StringComparison.OrdinalIgnoreCase)))
            {
                skipped.Add($"{block.Source} {block.Start}: " +
                    (prepared.Error.Length > 0 ? prepared.Error : "bloco incompleto ou inconsistente."));
                continue;
            }
            var validUntil = ChronologicalSchedulePolicy.Expiration(block, ordered);
            foreach (var audio in prepared.Items) audio.ValidUntil = validUntil;
            ready.Add(new ManualBatchItem(block, key, prepared.Items));
            count += prepared.Items.Count;
            known.Add(key);
        }
        return new ManualBatchPlan(ready, skipped, currentQueue.Count);
    }
}


## Engine path/TTS playback code excerpts

595: 
596:     private void WarmUpTransition(QueueEntry item)
597:     {
598:         AudioTransitionProfile profile;
599:         lock (_sync) profile = _audioTransitions.For(item);
600:         if (profile.Mode == AudioTransitionMode.Inteligente && File.Exists(item.Path))
601:             SilenceBoundaryAnalyzer.WarmUp(item.Path,
602:                 profile.SilenceThresholdDb, profile.AnalysisWindowSeconds);
603:     }
604: 
605:     public bool IsPlaying { get { lock (_sync) return _playing; } }
746:             if (_playing) throw new InvalidOperationException("Pare a grade antes de restaurÃ¡-la.");
747:             _activePauseMarker = null;
748:             _pauseContinuationBlockKey = null;
749:             _waitingPauseCommand = false;
750:             _queue.Clear();
751:             _queue.AddRange(items.Where(i => i.IsPauseCommand ||
752:                 !string.IsNullOrWhiteSpace(i.Path) ||
753:                 !string.IsNullOrWhiteSpace(i.ClockFolder)).Select(Copy));
754:             paths = _skipSilence ? _queue.Select(x => x.Path).Where(File.Exists).Distinct().ToArray() : [];
755:             restored = _queue.ToArray();
756:         }
809:             ThrowIfDisposed();
810:             if ((_playing && !allowWhilePlaying) ||
811:                 !AtomicQueueAdmissionPolicy.CanAppend(_queue, entries, blockKey,
812:                     _playing ? _current?.BlockKey : null)) return false;
813:             // Ordens TXT sao cronologicas, independentemente da ordem de
814:             // chegada da geracao TTS ou de uma nova leitura da pasta.
815:             var insertAt = ChronologicalSchedulePolicy.InsertBeforeLaterBlock(_queue, blockKey);
816:             _queue.InsertRange(insertAt, entries.Select(Copy));
817:         }
818:         foreach (var entry in entries) WarmUpTransition(entry);
819:         QueueChanged?.Invoke();
830:             ThrowIfDisposed();
831:             // A disconnected output must not silently consume a commercial
832:             // cut or repeatedly retry the broken WASAPI stream.
833:             if (_requiresManualAudioRecovery) return false;
834:             if ((_current is not null && string.IsNullOrWhiteSpace(_current.BlockKey)) ||
835:                 _queue.Any(x => !x.IsPauseCommand && string.IsNullOrWhiteSpace(x.BlockKey))) return false;
836:             // Do not replay tracks from a superseded automatic block after
837:             // its hard-clock cut. Preserve later scheduled blocks in order.
838:             var remaining = HardClockQueuePolicy.KeepAfterCut(_queue, blockKey);
839:             _queue.Clear();
840:             _queue.AddRange(remaining);
855:         }
856:         QueueChanged?.Invoke();
857:         // An output failure or a file removed after preflight must not be
858:         // reported as an executed commercial. Do not start a future block in
859:         // place of this failed exact-time break.
860:         var started = PlayNext(requiredBlockKey: blockKey);
861:         // PLAY cannot clear a scheduled pause; only the operator can. A PAUSA
862:         // at the beginning of a hard block is a successful scheduling action,
863:         // even though no audio file starts yet. Keep all following items.
864:         bool waitingAtScheduledPause;
865:         lock (_sync) waitingAtScheduledPause = _waitingPauseCommand &&
1036:                 _paused = false;
1037:                 _waitingPauseCommand = false;
1038:                 _activePauseMarker = null;
1039:             }
1040:         }
1041:         PlayNext();
1042:     }
1043: 
1044:     public void Pause()
1045:     {
1046:         lock (_sync)
1084:             _waitingPauseCommand = false;
1085:             _activePauseMarker = null;
1086:             ResetAirDecks();
1087:             immediateEpoch = _transportEpoch;
1088:         }
1089:         PlayNext(expectedTransportEpoch: immediateEpoch);
1090:     }
1091: 
1092:     public void Stop()
1093:     {
1094:         lock (_sync)
1196:             return;
1197:         }
1198:         if (error is not null) Warning?.Invoke("SaÃ­da AR: " + error.Message);
1199:         // Recheck the same completion inside PlayNext's lock. A manual NEXT,
1200:         // a hard-time cut or PAUSE may occur after the lock above is released.
1201:         if (advance) PlayNext(deck, generation);
1202:     }
1203: 
1204:     private void TransitionTick()
1205:     {
1206:         try { TransitionTickCore(); }
1284:                         queueChanged = true;
1285:                         warnings.Add("Bloco TXT vencido descartado antes da transiÃ§Ã£o: " +
1286:                             candidate.BlockKey);
1287:                         continue;
1288:                     }
1289:                     _queue.RemoveAt(0);
1290:                     queueChanged = true;
1291:                     if (!CanStartQueuedHardAudio(candidate))
1292:                     {
1293:                         _queue.RemoveAll(item => item.IsHardSchedule &&
1294:                             string.Equals(item.BlockKey, candidate.BlockKey,
1383:             } // Automatic transition path (not manual NEXT fade).
1384:         }
1385:         if (queueChanged) QueueChanged?.Invoke();
1386:         foreach (var warning in warnings) Warning?.Invoke(warning);
1387:         if (newCurrent is not null) NowPlayingChanged?.Invoke(newCurrent);
1388:         if (advanceAfterSilence) PlayNext(silenceDeck, silenceGeneration);
1389:         if (completedManualNextEpoch is { } ticket)
1390:             PlayNext(expectedTransportEpoch: ticket);
1391:     }
1392: 
1393:     private bool TransitionReady(QueueEntry outgoing, QueueEntry incoming,
1394:         AudioDeck deck, out CueTransitionTrigger trigger)
1395:     {
1442:             _activeHardBlockKey = null;
1443:             _activeHardBlockStarted = false;
1444:         }
1445:     }
1446: 
1447:     private bool PlayNext(AudioDeck? completedDeck = null, long completedGeneration = 0,
1448:         string? requiredBlockKey = null, long? expectedTransportEpoch = null)
1449:     {
1450:         QueueEntry? started = null;
1451:         bool queueChanged = false;
1452:         bool ended = false;
1534:                     queueChanged = true;
1535:                     warnings.Add("Comercial rÃ­gido vencido retirado da fila: " + expired.BlockLabel);
1536:                     continue;
1537:                 }
1538:                 var next = _queue[0];
1539:                 _queue.RemoveAt(0);
1540:                 queueChanged = true;
1541:                 if (!next.Enabled) continue;
1542:                 if (next.IsPauseCommand)
1543:                 {
1544:                     // A pause is a queue boundary, never an audio decode or
1545:                     // early crossfade. The only way past it is operator PLAY.
1546:                     ResetAirDecks();
1547:                     _current = null;
1650:         Kind = item.Kind, Path = item.Path, Loop = item.Loop, Enabled = item.Enabled,
1651:         BlockKey = item.BlockKey, BlockLabel = item.BlockLabel,
1652:         ValidUntil = item.ValidUntil,
1653:         ClockFolder = item.ClockFolder, IsHardSchedule = item.IsHardSchedule,
1654:         OperatorStartOverride = item.OperatorStartOverride,
1655:         IsPauseCommand = item.IsPauseCommand, ReadingTextPath = item.ReadingTextPath,
1656:         BackgroundTrackPath = item.BackgroundTrackPath, BackgroundTrackVolume = item.BackgroundTrackVolume
1657:     };
1658: 
1659:     private void ThrowIfDisposed()
1660:     {