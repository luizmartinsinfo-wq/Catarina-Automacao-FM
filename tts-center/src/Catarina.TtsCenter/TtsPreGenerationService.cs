using System.Security.Cryptography;
using System.Text;
using System.Text.Json;

namespace Catarina.TtsCenter;

/// <summary>
/// Preparation is independent of the AR playback thread. The TTS engine is
/// injected by the host, rather than called directly from playlist callbacks.
/// </summary>
public enum TtsPreparationState
{
    WaitingForFacts,
    Scheduled,
    WritingText,
    GeneratingVoice,
    Ready,
    Reused,
    Failed
}

public sealed record TtsPreparationStatus(
    string Key,
    string Command,
    string Program,
    string SpeechName,
    string Locutor,
    string ProgramRunId,
    DateTimeOffset? PlannedFor,
    TtsPreparationState State,
    DateTimeOffset UpdatedAt,
    string? Error = null,
    string? ReadyFile = null,
    double? DurationSeconds = null);

public interface ITtsScriptPreparationService
{
    /// <summary>Generates a script using the validated prompt. Never return example text.</summary>
    Task<string> WriteAsync(TtsProductionWorkOrder work,
        CancellationToken cancellationToken);
}

public interface ITtsVoicePreparationService
{
    /// <summary>
    /// Generate into a distinct output path. The caller will verify the
    /// returned path, media type and measured duration before accepting it.
    /// </summary>
    Task<TtsRenderedAudio> RenderAsync(TtsProductionWorkOrder work,
        string finalSpeechText, CancellationToken cancellationToken);
}

public sealed record TtsRenderedAudio(
    string AbsolutePath,
    TimeSpan MeasuredDuration);

/// <summary>
/// Snapshot-oriented atomic store. It saves TTS scheduling metadata only:
/// no playlist, grade TXT, transport controls or credentials.
/// </summary>
public sealed class TtsPreparationStateStore
{
    private readonly string _path;
    private readonly object _lock = new();
    private readonly JsonSerializerOptions _json = new() { WriteIndented = true };
    private sealed record Envelope(int Schema, IReadOnlyList<TtsPreparationStatus> Entries);
    public TtsPreparationStateStore(string? root = null)
    {
        root ??= Path.Combine(Environment.GetFolderPath(
            Environment.SpecialFolder.LocalApplicationData), "CatarinaNative", "TtsCenter", "Jobs");
        _path = Path.Combine(root,"preparation-v1.json");
    }
    public string FilePath => _path;

    public IReadOnlyList<TtsPreparationStatus> ReadAll()
    {
        lock (_lock)
        {
            if (!File.Exists(_path)) return [];
            Envelope? envelope;
            try { envelope = JsonSerializer.Deserialize<Envelope>(File.ReadAllBytes(_path), _json); }
            catch (JsonException ex) { throw new InvalidDataException(
                "Histórico das locuções TTS corrompido; os registros antigos foram preservados.", ex); }
            if (envelope is null || envelope.Schema != 1 || envelope.Entries is null)
                throw new InvalidDataException("Formato desconhecido do histórico TTS.");
            if (envelope.Entries.Any(x => string.IsNullOrWhiteSpace(x.Key)))
                throw new InvalidDataException("Histórico TTS contém identificadores inválidos.");
            if (envelope.Entries.GroupBy(x=>x.Key,StringComparer.Ordinal).Any(g=>g.Count()>1))
                throw new InvalidDataException("Histórico TTS contém execuções duplicadas.");
            return envelope.Entries.ToArray();
        }
    }

    public void Put(TtsPreparationStatus update)
    {
        if (string.IsNullOrWhiteSpace(update.Key) || string.IsNullOrWhiteSpace(update.Command))
            throw new ArgumentException("Identificador e comando TTS são obrigatórios.");
        lock (_lock)
        {
            Directory.CreateDirectory(Path.GetDirectoryName(_path)!);
            // Exclusive file lock avoids cross-process last-writer-wins.
            using var fileLock = LockFile(_path + ".lock");
            var entries=ReadAll().ToDictionary(x=>x.Key,StringComparer.Ordinal);
            entries[update.Key] = update;
            var bytes=JsonSerializer.SerializeToUtf8Bytes(
                new Envelope(1,entries.Values.OrderByDescending(e=>e.UpdatedAt)
                    .Take(500).ToArray()),_json);
            var temp=_path+"."+Guid.NewGuid().ToString("N")+".tmp";
            try
            {
                using(var s=new FileStream(temp,FileMode.CreateNew,FileAccess.Write,
                    FileShare.None,65536,FileOptions.WriteThrough))
                {
                    s.Write(bytes);
                    s.Flush(flushToDisk:true);
                }
                if (File.Exists(_path)) File.Replace(temp,_path,_path+".bak",true);
                else File.Move(temp,_path);
            }
            finally { if (File.Exists(temp)) File.Delete(temp); }
        }
    }

    private static FileStream LockFile(string name)
    {
        var until=DateTime.UtcNow.AddSeconds(3);
        while (true)
        {
            try { return new FileStream(name,FileMode.OpenOrCreate,
                FileAccess.ReadWrite,FileShare.None); }
            catch(IOException) when(DateTime.UtcNow < until) { Thread.Sleep(30); }
        }
    }
}

/// <summary>
/// Accepts planned work, verifies deadlines/facts, performs one API operation
/// at a time and persists each lifecycle state. Does not need a running AR.
/// </summary>
public sealed class TtsPreGenerationService(
    TtsPreparationStateStore store,
    ITtsScriptPreparationService scripts,
    ITtsVoicePreparationService voices)
{
    private readonly SemaphoreSlim _apiGate = new(1,1);

    public event Action<TtsPreparationStatus>? StatusChanged;

    /// <param name="plannedFor">Time requested in the programming; may be far ahead.</param>
    /// <param name="now">Current wall clock supplied by the host.</param>
    /// <param name="horizon">How early to prepare future material (default suggested: 2h).</param>
    public async Task<TtsPreparationStatus> PrepareAsync(
        TtsProductionCatalogue catalogue,
        TtsProductionRequest request,
        DateTimeOffset? plannedFor,
        DateTimeOffset now,
        TimeSpan horizon,
        CancellationToken cancellationToken = default)
    {
        if (horizon < TimeSpan.Zero || horizon > TimeSpan.FromHours(48))
            throw new ArgumentOutOfRangeException(nameof(horizon));
        if (request.Trigger == TtsTrigger.Scheduled && plannedFor is null)
            throw new TtsProductionBlockedException(
                "Um comando diário precisa da previsão real de horário para a pré-geração.");

        TtsProductionWorkOrder work;
        try { work=TtsProductionPlanner.Plan(catalogue,request); }
        catch (TtsProductionBlockedException) { throw; }

        var status=new TtsPreparationStatus(
            work.IdempotencyKey,work.Command,work.Program,work.Name,
            work.Artist,request.ProgramRunId,plannedFor,
            TtsPreparationState.Scheduled,now);

        // Never generate when a far-future grade slot is still outside horizon.
        if (plannedFor is not null && plannedFor.Value-now > horizon)
            return Publish(status);

        // Only cached, validated media is reused. A file path in a state
        // database is not proof of a complete, playable recording.
        var prior=store.ReadAll().FirstOrDefault(x=>x.Key==status.Key);
        if (prior is not null && prior.State is TtsPreparationState.Ready or
            TtsPreparationState.Reused && ValidMedia(prior.ReadyFile,prior.DurationSeconds))
            return Publish(status with {
                State=TtsPreparationState.Reused,
                ReadyFile=prior.ReadyFile,DurationSeconds=prior.DurationSeconds
            });

        await _apiGate.WaitAsync(cancellationToken).ConfigureAwait(false);
        try
        {
            // Check again under gate: multiple same-key requests are deduped.
            prior=store.ReadAll().FirstOrDefault(x=>x.Key==status.Key);
            if(prior is not null && prior.State is TtsPreparationState.Ready or
                TtsPreparationState.Reused && ValidMedia(prior.ReadyFile,prior.DurationSeconds))
                return Publish(status with {
                    State=TtsPreparationState.Reused,ReadyFile=prior.ReadyFile,
                    DurationSeconds=prior.DurationSeconds
                });

            cancellationToken.ThrowIfCancellationRequested();
            var text=work.ReadyToSpeakText;
            if (text is null)
            {
                Publish(status with { State=TtsPreparationState.WritingText });
                text=await scripts.WriteAsync(work,cancellationToken).ConfigureAwait(false);
                if (string.IsNullOrWhiteSpace(text) || text.Length>20000)
                    throw new InvalidDataException("Texto automático ausente ou grande demais.");
            }
            if (text.Contains("{{",StringComparison.Ordinal) ||
                text.Contains("}}",StringComparison.Ordinal))
                throw new InvalidDataException("A locução contém variáveis não resolvidas.");
            Publish(status with { State=TtsPreparationState.GeneratingVoice });
            var media=await voices.RenderAsync(work,text,cancellationToken).ConfigureAwait(false);
            if(!ValidMedia(media.AbsolutePath,media.MeasuredDuration.TotalSeconds))
                throw new InvalidDataException(
                    "O TTS retornou áudio ausente, incompleto ou sem duração medida.");
            return Publish(status with {
                State=TtsPreparationState.Ready,
                ReadyFile=media.AbsolutePath,
                DurationSeconds=media.MeasuredDuration.TotalSeconds
            });
        }
        catch (OperationCanceledException) when(cancellationToken.IsCancellationRequested)
        {
            // Cancel is visible and recoverable; never block the AR or loop APIs.
            Publish(status with {State=TtsPreparationState.Failed,
                Error="Pré-geração cancelada pelo operador."});
            throw;
        }
        catch(Exception ex) when (ex is IOException or HttpRequestException or
            InvalidDataException or InvalidOperationException or TimeoutException)
        {
            return Publish(status with {
                State=TtsPreparationState.Failed,
                Error=ex.Message.Length>320 ? ex.Message[..320] : ex.Message
            });
        }
        finally { _apiGate.Release(); }
    }

    public TtsPreparationStatus ReportMissingFacts(
        string code,string program,string speech,string locutor,
        string run, DateTimeOffset? plannedFor, DateTimeOffset now)
    {
        var key="WAIT-"+Convert.ToHexString(SHA256.HashData(
            Encoding.UTF8.GetBytes(run+"|"+code+"|"+plannedFor?.ToString("O"))));
        return Publish(new(key,code,program,speech,locutor,run,
            plannedFor,TtsPreparationState.WaitingForFacts,now,
            Error:"Aguardando dados atuais e confirmados."));
    }

    private TtsPreparationStatus Publish(TtsPreparationStatus status)
    {
        var actual=status with {UpdatedAt=DateTimeOffset.UtcNow};
        store.Put(actual);
        try { StatusChanged?.Invoke(actual); } catch { /* observers do not control AR */ }
        return actual;
    }

    private static bool ValidMedia(string? path,double? seconds)
    {
        if(string.IsNullOrWhiteSpace(path) || !Path.IsPathFullyQualified(path) ||
           seconds is null || seconds<=0 || seconds>10800) return false;
        try
        {
            return File.Exists(path) && new FileInfo(path).Length>=128;
        }
        catch (IOException) { return false; }
        catch (UnauthorizedAccessException) { return false; }
    }
}
