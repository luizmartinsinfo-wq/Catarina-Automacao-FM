// V41 TTS grade ingress. Experimental, on-air motor is unchanged.
// Preview events are used because native Drop consumes all normal drops.
// No queue placeholder is created without a verified audio file.
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Windows;
using System.Windows.Controls;
using Catarina.Native.Models;
using Catarina.Native.Services;
using Catarina.TtsCenter;
using Catarina.TtsCenter.Wpf;

namespace Catarina.Native;

public partial class MainWindow
{
    private bool _ttsGradeDropHooksInstalled;

    private void InstallTtsGradeDropHooks()
    {
        if(_ttsGradeDropHooksInstalled || OperationalScheduleGrid is null)return;
        OperationalScheduleGrid.AddHandler(
            UIElement.PreviewDragOverEvent,
            new DragEventHandler(TtsGrade_PreviewDragOver),true);
        OperationalScheduleGrid.AddHandler(
            UIElement.PreviewDropEvent,
            new DragEventHandler(TtsGrade_PreviewDrop),true);
        _ttsGradeDropHooksInstalled=true;
        StartTtsFixedPreparationPilot();
    }

    private static bool IsTtsDrag(DragEventArgs e) =>
        e.Data.GetDataPresent(TtsAcervoControl.DragDataFormat);

    private OperationalScheduleRow? TtsDropTarget(DragEventArgs e,
        out DataGridRow? displayRow)
    {
        displayRow=ItemsControl.ContainerFromElement(
            OperationalScheduleGrid,e.OriginalSource as DependencyObject)
            as DataGridRow;
        return displayRow?.Item as OperationalScheduleRow;
    }

    private static bool MatchesRegisteredFixedScript(
        TtsProductionCatalogue catalogue,TtsProductionRecipe recipe,
        TtsCommand? native)
    {
        if(native is null || recipe.Content!=TtsRecipeContent.FixedScript ||
           recipe.IsLiveDynamic || string.IsNullOrWhiteSpace(recipe.FixedText) ||
           TtsScriptVariables.NeedsLiveResolution(recipe.FixedText))
            return false;
        var preset=catalogue.Presets.SingleOrDefault(p=>
            p.Id.Equals(recipe.PresetId,StringComparison.OrdinalIgnoreCase));
        var voice=catalogue.Voices.SingleOrDefault(v=>
            v.Id.Equals(preset?.VoiceId,StringComparison.OrdinalIgnoreCase));
        return voice is not null && native.Text is {Length:>0} &&
            string.Equals(voice.Provider,"Google",StringComparison.OrdinalIgnoreCase) &&
            string.Equals(native.Code,recipe.Code,StringComparison.OrdinalIgnoreCase) &&
            string.Equals(native.Provider,voice.Provider,StringComparison.OrdinalIgnoreCase) &&
            string.Equals(native.Model,voice.Model,StringComparison.OrdinalIgnoreCase) &&
            string.Equals(native.Voice,voice.ProviderVoiceId,StringComparison.OrdinalIgnoreCase) &&
            string.Equals(native.Text.Trim(),recipe.FixedText.Trim(),StringComparison.Ordinal) &&
            !string.IsNullOrWhiteSpace(native.Text);
    }

    private (TtsNativeDropDecision Decision,TtsProductionRecipe? Recipe)
        TtsDropPreflight(string code,OperationalScheduleRow? target)
    {
        var catalogue=new TtsCatalogueRepository().Read().Catalogue;
        if(!TtsGradeCommandGate.TryAuthorize(catalogue,code,
            out var offer,out var reason) || offer is null)
            return (new(TtsNativeDropResultKind.Rejected,reason),null);
        var recipe=TtsRecipeRules.GetByCode(catalogue,offer.Code);
        var loaded=TtsCommandStore.Load();
        loaded.TryGetValue(recipe.Code,out var native);
        var future=target is {CanEditFuture:true,PlannedItem:not null,
            QueuedItem:null} &&
            string.Equals(target.PlannedItem!.Block.Source,"GRADE",
                StringComparison.OrdinalIgnoreCase);
        var queued=target?.CanEditQueue==true;
        var decision=TtsNativeDropPolicy.Decide(
            recipe,offer,future,queued,native is not null,
            MatchesRegisteredFixedScript(catalogue,recipe,native),
            validatedReadyAudioPath:null);
        return (decision,recipe);
    }

    private void TtsGrade_PreviewDragOver(object sender,DragEventArgs e)
    {
        if(!IsTtsDrag(e))return;
        e.Handled=true;
        e.Effects=DragDropEffects.None;
        try
        {
            var target=TtsDropTarget(e,out var visual);
            var code=e.Data.GetData(TtsAcervoControl.DragDataFormat) as string;
            // No JSON, credential vault, filesystem or API work during
            // MouseMove/DragOver. The actual Drop rechecks ALL permissions.
            var seemsValidCode=!string.IsNullOrWhiteSpace(code) &&
                code.StartsWith("@TTS_",StringComparison.OrdinalIgnoreCase) &&
                code.Length<=45;
            var inFuture=target?.CanEditFuture==true &&
                target.PlannedItem is not null && target.QueuedItem is null &&
                string.Equals(target.PlannedItem.Block.Source,"GRADE",
                    StringComparison.OrdinalIgnoreCase);
            e.Effects=seemsValidCode && inFuture
                ? DragDropEffects.Copy : DragDropEffects.None;
            HighlightOperationalDropRow(
                e.Effects==DragDropEffects.Copy?visual:null);
        }
        catch(Exception ex) when(ex is IOException or InvalidDataException or
            InvalidOperationException or UnauthorizedAccessException)
        {
            HighlightOperationalDropRow(null);
        }
    }

    private void TtsGrade_PreviewDrop(object sender,DragEventArgs e)
    {
        if(!IsTtsDrag(e))return;
        e.Handled=true; // never allow the original audio drop to consume it
        e.Effects=DragDropEffects.None;
        var target=TtsDropTarget(e,out var displayRow);
        HighlightOperationalDropRow(null);
        try
        {
            var code=e.Data.GetData(TtsAcervoControl.DragDataFormat) as string;
            if(string.IsNullOrWhiteSpace(code))
                throw new InvalidDataException("Arraste não contém código TTS.");
            var (decision,recipe)=TtsDropPreflight(code,target);
            if(!decision.Allowed || recipe is null)
            {
                SetStatus("TTS não inserido: "+decision.Reason,true);
                return;
            }
            if(decision.Kind!=TtsNativeDropResultKind.InsertFutureCode ||
               target?.PlannedItem is not { } planned)
            {
                SetStatus("TTS não inserido: áudio ainda não pronto para a fila.",true);
                return;
            }
            var native=TtsCommandStore.Load();
            if(!native.TryGetValue(recipe.Code,out var registered) ||
               !string.Equals(registered.Provider,"Google",
                   StringComparison.OrdinalIgnoreCase) ||
               !TtsProviderCredentialVault.HasKey("Google"))
            {
                SetStatus("TTS não inserido: cadastre a chave Google "+
                    "nas configurações antes de usar o comando na grade.",true);
                return;
            }
            KeepOperationalPositionWhileEditing(target);
            var block=planned.Block;
            var key=ManualBatchPreparationPlanner.Key(block);
            var sameBlock=_mainAllRows.Any(row=>string.Equals(
                ManualBatchPreparationPlanner.Key(row.Block),key,
                StringComparison.OrdinalIgnoreCase));
            IReadOnlyList<PlannedAudioRow> source=sameBlock?_mainAllRows:
                _operationalBrowseRows?.Where(row=>row.PlannedItem is not null)
                    .Select(row=>row.PlannedItem!).ToArray() ??_mainAllRows;
            var current=FutureAudioPinPolicy.Current(block,source);
            var boundary=DropBeforeRow(e,displayRow)
                ? planned.Position-1 : planned.Position;
            var prepared=TtsNativeDropPolicy.FutureInsertion(
                current.Codes,current.AudioPaths,boundary,recipe.Code);

            // Reuse existing transactional journal, including V41's
            // conflict checks and synchronous projection update.
            if(!TryCommitFutureCodes(block,prepared.Codes,
                "COMANDO TTS INSERIDO "+recipe.Code,prepared.Pins))
                return;
            e.Effects=DragDropEffects.Copy;
            StudioEventLog.Write("TTS_FUTURO_INSERIDO",
                recipe.Code+"|"+key+"|"+boundary);
            SetStatus("Comando "+recipe.Code+" salvo no bloco futuro. "+
                "A voz precisa estar validada antes de o bloco entrar no AR.");
        }
        catch(Exception ex) when(ex is IOException or InvalidDataException or
            InvalidOperationException or UnauthorizedAccessException or
            ArgumentException)
        {
            SetStatus("TTS não inserido: "+ex.Message,true);
            StudioEventLog.Write("TTS_DROP_RECUSADO",ex.Message);
        }
    }
}
