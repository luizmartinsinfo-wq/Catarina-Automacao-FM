// Optional pilot: pre-generate registered native fixed-script TTS off the AR
// transport and 3 minutes before the requested ready-by deadline.
// Calls only the original TtsCommandStore, so the feeder's original audio
// fingerprint cache is reused; no writes to the playlist or TXT happen here.
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Threading.Tasks;
using System.Windows.Threading;
using Catarina.Native.Models;
using Catarina.Native.Services;
using Catarina.TtsCenter;
using Catarina.TtsCenter.Wpf;
using NAudio.Wave;

namespace Catarina.Native;

public partial class MainWindow
{
    private readonly DispatcherTimer _ttsFixedPreparationTimer=new()
    {
        Interval=TimeSpan.FromSeconds(14)
    };
    private readonly HashSet<string> _ttsFixedBusy=
        new(StringComparer.OrdinalIgnoreCase);
    private readonly HashSet<string> _ttsFixedComplete=
        new(StringComparer.OrdinalIgnoreCase);
    private readonly Dictionary<string,DateTimeOffset> _ttsFixedFailures=
        new(StringComparer.OrdinalIgnoreCase);
    private bool _ttsFixedTimerStarted;
    private readonly TtsPreparationStateStore _ttsFixedMonitor=new();

    private void StartTtsFixedPreparationPilot()
    {
        if(_ttsFixedTimerStarted)return;
        _ttsFixedTimerStarted=true;
        _ttsFixedPreparationTimer.Tick+=(_,_)=>CheckFixedTtsPreparationWindows();
        _ttsFixedPreparationTimer.Start();
    }

    private void CheckFixedTtsPreparationWindows()
    {
        if(_loading || _operationalDragging || Dispatcher.HasShutdownStarted ||
           _v2EtaPublished.Count==0 ||
           _v2EtaPublishedSignature!=_v2EtaRequestedSignature)return;
        // The projected grade itself provides the item identity. The V2 ETA
        // (NOT a nominal TXT hour) supplies the only accepted deadline.
        TtsProductionCatalogue catalogue;
        IReadOnlyDictionary<string,TtsCommand> native;
        try
        {
            catalogue=new TtsCatalogueRepository().Read().Catalogue;
            native=TtsCommandStore.Load();
        }
        catch(Exception ex) when(ex is IOException or InvalidDataException or
            UnauthorizedAccessException or InvalidOperationException)
        {
            StudioEventLog.Write("TTS_PREPARO_CATALOGO_ERRO",ex.Message);
            return;
        }

        var now=DateTimeOffset.Now;
        var rows=RowsInOperationalGrid()??[];
        foreach(var row in rows)
        {
            if(row.PlannedItem is not { } planned ||
               row.QueuedItem is not null ||
               !row.Code.StartsWith("@TTS_",StringComparison.OrdinalIgnoreCase) ||
               !row.Key.StartsWith("V2|",StringComparison.OrdinalIgnoreCase) ||
               !Guid.TryParse(row.Key[3..],out var itemId) ||
               !_v2EtaPublished.TryGetValue(row.Key,out var label) ||
               label.ActualEta is null ||
               string.IsNullOrWhiteSpace(row.V2EtaCaption) ||
               !string.Equals(row.V2EtaCaption,label.Caption,
                   StringComparison.Ordinal))
                continue;
            if(!TtsGradeCommandGate.TryAuthorize(catalogue,row.Code,
                out var offer,out _) || offer is null)
                continue;
            var recipe=TtsRecipeRules.GetByCode(catalogue,offer.Code);
            if(recipe.Content!=TtsRecipeContent.FixedScript ||
               recipe.IsLiveDynamic ||
               TtsScriptVariables.NeedsLiveResolution(recipe.FixedText))
                continue;
            native.TryGetValue(recipe.Code,out var registered);
            if(registered is null ||
               !MatchesRegisteredFixedScript(catalogue,recipe,registered))
                continue;
            var runId=ManualBatchPreparationPlanner.Key(planned.Block);
            var occurrence=new TtsPlaylistOccurrenceForecast(
                itemId,recipe.Code,runId,label.ActualEta);
            var decision=TtsPlaylistPreparationPlanner.Evaluate(
                recipe,occurrence,now);
            if(!decision.ShouldPrepareNow)continue;
            // Provider configuration changes must produce a fresh identity,
            // unlike movement of the same visual card/unchanged script.
            var signature=string.Join("\u001f",itemId,runId,recipe.Code,
                registered.Provider,registered.Model,registered.Voice,
                registered.Instruction,registered.Text);
            var fingerprint=Convert.ToHexString(SHA256.HashData(
                Encoding.UTF8.GetBytes(signature)));
            if(_ttsFixedBusy.Contains(fingerprint) ||
               _ttsFixedComplete.Contains(fingerprint) ||
               (_ttsFixedFailures.TryGetValue(fingerprint,out var retryAt) &&
                now<retryAt))
                continue;
            if(_ttsFixedBusy.Count>=1)break; // One API job at a time.
            _ttsFixedBusy.Add(fingerprint);
            _=PrepareFixedTtsAsync(fingerprint,recipe,offer,
                registered,planned.Block,label.ActualEta.Value,now,itemId);
        }
    }

    private async Task PrepareFixedTtsAsync(
        string fingerprint,TtsProductionRecipe recipe,
        TtsGradeCommandOffer offer,TtsCommand native,
        PlannedTxtBlock block,DateTimeOffset eta,DateTimeOffset now,
        Guid occurrenceId)
    {
        var catalogue=new TtsCatalogueRepository().Read().Catalogue;
        var program=catalogue.Programs.First(p=>p.Id==recipe.ProgramId);
        var voice=catalogue.Voices.First(v=>v.Id==
            catalogue.Presets.First(p=>p.Id==recipe.PresetId).VoiceId);
        var monitorKey="NATIVE_"+occurrenceId.ToString("N");
        var status=new TtsPreparationStatus(
            monitorKey,recipe.Code,program.Name,recipe.Title,voice.StageName,
            ManualBatchPreparationPlanner.Key(block),eta,
            TtsPreparationState.GeneratingVoice,now);
        try
        {
            // Run every disk, Credential Manager, HTTP and audio decoding
            // operation on a worker. Never block Dispatcher or AR callbacks.
            var media=await Task.Run(async () =>
            {
                _ttsFixedMonitor.Put(status);
                var key=TtsProviderCredentialVault.ReadForRequest(native.Provider);
                TtsCommandStore.SetSessionKey(native.Provider,key);
                var output=await TtsCommandStore.PrepareCodesAsync(
                    recipe.Code,permitApiCalls:true,block).ConfigureAwait(false);
                if(!output.TryGetValue(recipe.Code,out var path) ||
                   !Path.IsPathFullyQualified(path) || !File.Exists(path) ||
                   new FileInfo(path).Length<128)
                    throw new InvalidDataException(
                        "A geração terminou sem áudio válido para o comando.");
                TimeSpan duration;
                using(var reader=new AudioFileReader(path))
                    duration=reader.TotalTime;
                if(duration<=TimeSpan.Zero || duration>TimeSpan.FromHours(3))
                    throw new InvalidDataException(
                        "Duração de áudio TTS inválida para reprodução.");
                return (Path:path,Duration:duration);
            });
            var path=media.Path;
            var duration=media.Duration;
            // The cache is keyed by the genuine native block. If the card
            // was removed while generating, no new queue item is inserted.
            _ttsFixedMonitor.Put(status with
            {
                State=TtsPreparationState.Ready,
                UpdatedAt=DateTimeOffset.Now,
                ReadyFile=path,DurationSeconds=duration.TotalSeconds
            });
            _ttsFixedComplete.Add(fingerprint);
            StudioEventLog.Write("TTS_PREPARADO_TEMPO_REAL",
                recipe.Code+"|"+occurrenceId+"|"+duration.TotalSeconds.ToString("F1"));
        }
        catch(Exception ex) when(ex is IOException or InvalidDataException or
            InvalidOperationException or UnauthorizedAccessException or
            System.Net.Http.HttpRequestException or TimeoutException or
            NotSupportedException or ArgumentException or
            System.Text.Json.JsonException)
        {
            _ttsFixedFailures[fingerprint]=DateTimeOffset.Now.AddMinutes(2);
            try
            {
                _ttsFixedMonitor.Put(status with
                {
                    State=TtsPreparationState.Failed,
                    Error=ex.Message.Length>250?ex.Message[..250]:ex.Message,
                    UpdatedAt=DateTimeOffset.Now
                });
            }
            catch(IOException) { /* Never interfere with AR. */ }
            StudioEventLog.Write("TTS_PREPARO_FALHA",recipe.Code+"|"+ex.Message);
        }
        finally
        {
            _ttsFixedBusy.Remove(fingerprint);
        }
    }
}
