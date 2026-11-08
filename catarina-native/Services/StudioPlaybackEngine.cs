using System.IO;
using Catarina.Native.Models;
using NAudio.CoreAudioApi;
using NAudio.Wave;
using NAudio.Wave.SampleProviders;

namespace Catarina.Native.Services;

public enum StudioRoute { Air, Cue, Auxiliary }

// This read-only tap forwards every sample unchanged. The broadcast VU is
// measured before its fader so it stays responsive at low on-air volume.
internal sealed class AudioPeakTap : ISampleProvider
{
    private readonly ISampleProvider _source;
    private float _left;
    private float _right;

    public AudioPeakTap(ISampleProvider source) => _source = source;
    public WaveFormat WaveFormat => _source.WaveFormat;
    public float Left => System.Threading.Volatile.Read(ref _left);
    public float Right => System.Threading.Volatile.Read(ref _right);

    public int Read(float[] buffer, int offset, int count)
    {
        var read = _source.Read(buffer.AsSpan(offset, count));
        Measure(buffer.AsSpan(offset, read));
        return read;
    }

    public int Read(Span<float> buffer)
    {
        var read = _source.Read(buffer);
        Measure(buffer[..read]);
        return read;
    }

    private void Measure(ReadOnlySpan<float> samples)
    {
        var channels = Math.Max(1, WaveFormat.Channels);
        float left = 0, right = 0;
        for (var i = 0; i < samples.Length; i += channels)
        {
            var a = Math.Abs(samples[i]);
            var b = channels > 1 && i + 1 < samples.Length
                ? Math.Abs(samples[i + 1]) : a;
            left = Math.Max(left, a);
            right = Math.Max(right, b);
        }
        System.Threading.Volatile.Write(ref _left, left);
        System.Threading.Volatile.Write(ref _right, right);
    }
}

// WASAPI encerra a pré-escuta ao consumir o trecho solicitado. O limite é
// aplicado aos samples, sem temporizador sujeito a atrasos da interface.
internal sealed class PreviewSegmentSampleProvider : ISampleProvider
{
    private readonly ISampleProvider _source;
    private long _remainingSamples;

    public PreviewSegmentSampleProvider(ISampleProvider source, TimeSpan duration)
    {
        _source = source;
        var frames = (long)Math.Floor(duration.TotalSeconds * source.WaveFormat.SampleRate);
        _remainingSamples = Math.Max(1, frames) * source.WaveFormat.Channels;
    }

    public WaveFormat WaveFormat => _source.WaveFormat;

    public int Read(float[] buffer, int offset, int count) =>
        Read(buffer.AsSpan(offset, count));

    public int Read(Span<float> buffer)
    {
        var channels = Math.Max(1, WaveFormat.Channels);
        var take = (int)Math.Min(buffer.Length, _remainingSamples);
        take -= take % channels;
        if (take <= 0) return 0;
        var read = _source.Read(buffer[..take]);
        _remainingSamples -= read;
        return read;
    }
}

// Each deck owns its WASAPI stream. AR uses two independent decks for overlaps;
// preview and auxiliary never take over the broadcast route.
internal sealed class AudioDeck : IDisposable
{
    private readonly object _sync = new();
    private WasapiPlayer? _player;
    private AudioFileReader? _reader;
    private AudioPeakTap? _meter;
    private string? _currentFile;
    private bool _shortPreview;
    private VolumeSampleProvider? _volumeProvider;
    private MMDevice? _device;
    private string? _outputDeviceId;
    private float _volume = 1f;
    private float _envelope = 1f;
    private double _tailSilenceSeconds;
    private long _playGeneration;
    private bool _disposed;

    // The completion callback is dispatched on another thread. Include the
    // playback generation so a delayed completion from the previous track
    // cannot advance a newly started track on the same WASAPI deck.
    public event Action<Exception?, long>? Finished;

    public long PlayGeneration
    {
        get { lock (_sync) return _playGeneration; }
    }

    public string? OutputDeviceId
    {
        get { lock (_sync) return _outputDeviceId; }
        set
        {
            lock (_sync)
            {
                ThrowIfDisposed();
                if (_player is not null)
                    throw new InvalidOperationException("Pare este canal antes de trocar a saída de áudio.");
                _outputDeviceId = value;
            }
        }
    }

    public float Volume
    {
        get { lock (_sync) return _volume; }
        set
        {
            lock (_sync)
            {
                _volume = Math.Clamp(value, 0f, 1f);
                ApplyGain();
            }
        }
    }

    public float Envelope
    {
        set
        {
            lock (_sync)
            {
                _envelope = Math.Clamp(value, 0f, 1f);
                ApplyGain();
            }
        }
    }

    public double RemainingSeconds
    {
        get
        {
            lock (_sync)
            {
                if (_reader is null) return double.PositiveInfinity;
                return Math.Max(0, (_reader.TotalTime - _reader.CurrentTime).TotalSeconds
                    - _tailSilenceSeconds);
            }
        }
    }

    private void ApplyGain()
    {
        if (_volumeProvider is not null) _volumeProvider.Volume = _volume * _envelope;
    }

    public bool IsActive
    {
        get { lock (_sync) return _player is not null; }
    }

    public (float Left, float Right) Peaks
    {
        get { lock (_sync) return (_meter?.Left ?? 0f, _meter?.Right ?? 0f); }
    }

    public (TimeSpan Position, TimeSpan Duration, bool Active, bool CanSeek) Progress
    {
        get
        {
            lock (_sync)
            {
                if (_reader is null || _player is null)
                    return (TimeSpan.Zero, TimeSpan.Zero, false, false);
                return (_reader.CurrentTime, _reader.TotalTime, true, !_shortPreview);
            }
        }
    }

    public bool Seek(TimeSpan position)
    {
        string? file;
        lock (_sync)
        {
            if (_reader is null || _player is null || _shortPreview) return false;
            file = _currentFile;
        }
        if (file is null) return false;
        // Reinicia somente este deck CUE, sem tocar nos decks do AR.
        Play(file, startAt: position);
        return true;
    }

    public void Play(string file, bool skipSilence = false, TimeSpan? previewLength = null,
        TimeSpan? startAt = null)
    {
        if (!File.Exists(file)) throw new FileNotFoundException("Áudio não encontrado", file);
        lock (_sync)
        {
            ThrowIfDisposed();
            _playGeneration++;
            ReleaseCurrent();
            try
            {
                _reader = new AudioFileReader(file);
                _currentFile = file;
                _shortPreview = previewLength is not null;
                var silence = skipSilence ? SilenceBoundaryAnalyzer.Get(file) : default;
                _tailSilenceSeconds = silence.TailSeconds;
                if (previewLength is not null)
                {
                    var segment = ChorusPreviewPolicy.Calculate(_reader.TotalTime, previewLength);
                    _reader.CurrentTime = segment.Start;
                }
                else if (startAt is not null)
                    _reader.CurrentTime = TimeSpan.FromSeconds(Math.Clamp(
                        startAt.Value.TotalSeconds, 0,
                        Math.Max(0, _reader.TotalTime.TotalSeconds - 0.25)));
                else if (silence.HeadSeconds > 0)
                    _reader.CurrentTime = TimeSpan.FromSeconds(silence.HeadSeconds);
                var samples = previewLength is not null
                    ? new PreviewSegmentSampleProvider(_reader, ChorusPreviewPolicy.Calculate(
                        _reader.TotalTime, previewLength).Duration)
                    : (ISampleProvider)_reader;
                _meter = new AudioPeakTap(samples);
                _volumeProvider = new VolumeSampleProvider(_meter) { Volume = _volume * _envelope };
                try
                {
                    var builder = new WasapiPlayerBuilder()
                        .WithSharedMode()
                        .WithEventSync()
                        .WithLatency(100);
                    if (!string.IsNullOrWhiteSpace(_outputDeviceId))
                    {
                        using var enumerator = new MMDeviceEnumerator();
                        _device = enumerator.GetDevice(_outputDeviceId);
                        builder.WithDevice(_device);
                    }
                    _player = builder.Build();
                    _player.PlaybackStopped += OnPlaybackStopped;
                    _player.Init(_volumeProvider);
                    _player.Play();
                }
                catch (Exception ex)
                {
                    throw new AudioOutputUnavailableException(
                        "Não foi possível iniciar a saída de áudio configurada.", ex);
                }
            }
            catch
            {
                ReleaseCurrent();
                throw;
            }
        }
    }

    public void Pause()
    {
        lock (_sync) _player?.Pause();
    }

    public void Resume()
    {
        lock (_sync) _player?.Play();
    }

    public void Stop()
    {
        lock (_sync)
        {
            _playGeneration++;
            ReleaseCurrent();
        }
    }

    private void OnPlaybackStopped(object? sender, StoppedEventArgs args)
    {
        // Avoid disposing a WASAPI player on its own playback callback thread.
        _ = Task.Run(() =>
        {
            bool notify;
            long completedGeneration = 0;
            lock (_sync)
            {
                notify = ReferenceEquals(_player, sender) && !_disposed;
                if (notify)
                {
                    completedGeneration = _playGeneration;
                    ReleaseCurrent();
                }
            }
            if (notify) Finished?.Invoke(
                AudioOutputFailurePolicy.ClassifyPlaybackStop(args.Exception), completedGeneration);
        });
    }

    private void ReleaseCurrent()
    {
        var player = _player;
        _player = null;
        if (player is not null)
        {
            player.PlaybackStopped -= OnPlaybackStopped;
            try { player.Stop(); } catch { /* device may have been disconnected */ }
            player.Dispose();
        }
        _volumeProvider = null;
        _meter = null;
        _reader?.Dispose();
        _reader = null;
        _currentFile = null;
        _shortPreview = false;
        _tailSilenceSeconds = 0;
        _device?.Dispose();
        _device = null;
    }

    private void ThrowIfDisposed()
    {
        if (_disposed) throw new ObjectDisposedException(nameof(AudioDeck));
    }

    public void Dispose()
    {
        lock (_sync)
        {
            if (_disposed) return;
            _disposed = true;
            _playGeneration++;
            ReleaseCurrent();
        }
    }
}

// Audio commands are independent of WPF's dispatcher: a UI render or drag
// cannot synchronously consume/replace an already playing WASAPI stream.
public sealed class StudioPlaybackEngine : IDisposable
{
    private readonly object _sync = new();
    private readonly List<QueueEntry> _queue = [];
    private readonly AudioDeck _airA = new();
    private readonly AudioDeck _airB = new();
    private readonly AudioDeck _cue = new();
    private readonly AudioDeck _auxiliary = new();
    private float _airMasterVolume = 1f;
    private float _gradeVolume = 1f;
    private readonly System.Threading.Timer _transitionTimer;
    private AudioDeck _currentDeck;
    private AudioDeck? _outgoingDeck;
    private bool _transitioning;
    private long _lastFadeTick;
    private double _fadeElapsed;
    private double _fadeDuration = 2;
    private double _crossfadeSeconds = 2;
    private TransitionStyle _transitionStyle = TransitionStyle.Crossfade;
    private bool _playing;
    private bool _paused;
    private bool _waitingPauseCommand;
    private bool _disposed;
    private bool _pendingAdvance;
    private bool _deferTransition;
    private bool _requiresManualAudioRecovery;
    private bool _skipSilence;
    private QueueEntry? _current;
    private string? _activeHardBlockKey;
    private bool _activeHardBlockStarted;

    public event Action? QueueChanged;
    public event Action<QueueEntry?>? NowPlayingChanged;
    public event Action<string>? Warning;

    public StudioPlaybackEngine()
    {
        _currentDeck = _airA;
        _airA.Finished += (error, generation) => OnAirFinished(_airA, error, generation);
        _airB.Finished += (error, generation) => OnAirFinished(_airB, error, generation);
        _transitionTimer = new System.Threading.Timer(_ => TransitionTick(), null, 50, 50);
    }

    public double CrossfadeSeconds
    {
        get { lock (_sync) return _crossfadeSeconds; }
        set { lock (_sync) _crossfadeSeconds = Math.Clamp(value, 0, 6); }
    }

    public bool SkipSilence
    {
        get { lock (_sync) return _skipSilence; }
        set
        {
            string[] paths;
            lock (_sync)
            {
                _skipSilence = value;
                paths = value ? _queue.Select(x => x.Path).Where(File.Exists).Distinct().ToArray() : [];
            }
            foreach (var path in paths) SilenceBoundaryAnalyzer.WarmUp(path);
        }
    }

    public bool IsPlaying { get { lock (_sync) return _playing; } }
    public bool IsPaused { get { lock (_sync) return _paused; } }
    public bool IsWaitingOnPauseCommand { get { lock (_sync) return _waitingPauseCommand; } }
    public (float Left, float Right) GetAirPeaks()
    {
        lock (_sync)
            if (!_playing || _paused) return (0f, 0f);
        var a = _airA.Peaks;
        var b = _airB.Peaks;
        return (Math.Clamp(a.Left + b.Left, 0f, 1f),
            Math.Clamp(a.Right + b.Right, 0f, 1f));
    }
    public float GradeVolume
    {
        get { lock (_sync) return _gradeVolume; }
        set
        {
            lock (_sync)
            {
                _gradeVolume = Math.Clamp(value, 0f, 1f);
                ApplyAirVolumes();
            }
        }
    }
    public bool RequiresManualAudioRecovery
    {
        get { lock (_sync) return _requiresManualAudioRecovery; }
    }
    public TimeSpan? CurrentRemaining
    {
        get
        {
            lock (_sync)
                return _playing && !_paused && _currentDeck.IsActive
                    ? TimeSpan.FromSeconds(_currentDeck.RemainingSeconds) : null;
        }
    }
    public QueueEntry? CurrentEntrySnapshot()
    {
        lock (_sync) return _playing && _current is not null ? Copy(_current) : null;
    }

    public IReadOnlyList<QueueEntry> QueueSnapshot()
    {
        lock (_sync) return _queue.Select(Copy).ToArray();
    }

    // Replace only future TXT material, never a current deck or a manually
    // inserted entry. The feeder will prepare and insert the updated block.
    public int RemoveFutureTxtBlock(string blockKey, DateTime now)
    {
        if (!HardClockQueuePolicy.TryReadTime(blockKey, out var scheduled) ||
            scheduled <= now) return 0;
        int removed;
        lock (_sync)
        {
            if (string.Equals(_current?.BlockKey, blockKey,
                    StringComparison.OrdinalIgnoreCase)) return 0;
            removed = _queue.RemoveAll(item => !item.IsHardSchedule &&
                string.Equals(item.BlockKey, blockKey, StringComparison.OrdinalIgnoreCase));
        }
        if (removed > 0) QueueChanged?.Invoke();
        return removed;
    }

    public int DiscardExpiredWaiting(DateTime now)
    {
        int removed;
        lock (_sync)
        {
            removed = _queue.RemoveAll(item =>
                !string.IsNullOrWhiteSpace(item.BlockKey) &&
                (item.IsHardSchedule
                    ? !(_activeHardBlockStarted && string.Equals(item.BlockKey,
                        _activeHardBlockKey, StringComparison.OrdinalIgnoreCase)) &&
                      HardClockQueuePolicy.TryReadTime(item.BlockKey, out var at) &&
                      HardDeadlinePolicy.Check(at, now) == HardDeadlineState.Missed
                    : ChronologicalSchedulePolicy.Check(item, now) == ScheduledEntryState.Expired));
        }
        if (removed > 0)
        {
            QueueChanged?.Invoke();
            Warning?.Invoke($"{removed} item(ns) de blocos TXT vencidos descartados pelo relógio.");
        }
        return removed;
    }

    public void RestoreQueue(IEnumerable<QueueEntry> items)
    {
        string[] paths;
        lock (_sync)
        {
            if (_playing) throw new InvalidOperationException("Pare a grade antes de restaurá-la.");
            _queue.Clear();
            _queue.AddRange(items.Where(i => i.IsPauseCommand ||
                !string.IsNullOrWhiteSpace(i.Path) ||
                !string.IsNullOrWhiteSpace(i.ClockFolder)).Select(Copy));
            paths = _skipSilence ? _queue.Select(x => x.Path).Where(File.Exists).Distinct().ToArray() : [];
        }
        foreach (var path in paths) SilenceBoundaryAnalyzer.WarmUp(path);
        QueueChanged?.Invoke();
    }

    public void Insert(QueueEntry entry, string? afterId = null)
    {
        bool warm;
        lock (_sync)
        {
            ThrowIfDisposed();
            var i = afterId is null ? -1 : _queue.FindIndex(x => x.Id == afterId);
            // "After the audio on air" means NEXT, not the end of the
            // internal look-ahead buffer. Do not alter the planned TXT feed.
            if (afterId is not null && afterId == _current?.Id)
                _queue.Insert(0, Copy(entry));
            else if (i < 0) _queue.Add(Copy(entry));
            else _queue.Insert(i + 1, Copy(entry));
            warm = _skipSilence;
        }
        if (warm) SilenceBoundaryAnalyzer.WarmUp(entry.Path);
        QueueChanged?.Invoke();
    }

    // A block is inserted atomically; no half-commercial block appears in the
    // queue if one of its codes cannot be resolved.
    public bool TryAppendTestBlock(IReadOnlyList<QueueEntry> entries, string blockKey,
        bool allowWhilePlaying = false)
    {
        if (!AtomicQueueAdmissionPolicy.ValidBlock(entries, blockKey)) return false;
        lock (_sync)
        {
            ThrowIfDisposed();
            if ((_playing && !allowWhilePlaying) ||
                !AtomicQueueAdmissionPolicy.CanAppend(_queue, entries, blockKey,
                    _playing ? _current?.BlockKey : null)) return false;
            // Ordens TXT sao cronologicas, independentemente da ordem de
            // chegada da geracao TTS ou de uma nova leitura da pasta.
            var insertAt = ChronologicalSchedulePolicy.InsertBeforeLaterBlock(_queue, blockKey);
            _queue.InsertRange(insertAt, entries.Select(Copy));
        }
        QueueChanged?.Invoke();
        return true;
    }

    // A clock-bound block is an atomic cutover. Only prototype TXT queue items
    // can be interrupted; manual entries are never discarded by the scheduler.
    public bool TryStartHardBlock(IReadOnlyList<QueueEntry> entries, string blockKey)
    {
        if (!AtomicQueueAdmissionPolicy.ValidBlock(entries, blockKey)) return false;
        lock (_sync)
        {
            ThrowIfDisposed();
            // A disconnected output must not silently consume a commercial
            // cut or repeatedly retry the broken WASAPI stream.
            if (_requiresManualAudioRecovery) return false;
            if ((_current is not null && string.IsNullOrWhiteSpace(_current.BlockKey)) ||
                _queue.Any(x => !x.IsPauseCommand && string.IsNullOrWhiteSpace(x.BlockKey))) return false;
            // Do not replay tracks from a superseded automatic block after
            // its hard-clock cut. Preserve later scheduled blocks in order.
            var remaining = HardClockQueuePolicy.KeepAfterCut(_queue, blockKey);
            _queue.Clear();
            _queue.AddRange(remaining);
            _queue.InsertRange(0, entries.Select(item =>
            {
                var queued = Copy(item);
                queued.IsHardSchedule = true;
                return queued;
            }));
            _activeHardBlockKey = blockKey;
            _activeHardBlockStarted = false;
            _playing = true;
            _paused = false;
            _waitingPauseCommand = false;
            _current = null;
            ResetAirDecks();
        }
        QueueChanged?.Invoke();
        // An output failure or a file removed after preflight must not be
        // reported as an executed commercial. Do not start a future block in
        // place of this failed exact-time break.
        var started = PlayNext(requiredBlockKey: blockKey);
        if (!started)
        {
            bool discarded;
            lock (_sync)
                discarded = _queue.RemoveAll(item =>
                    string.Equals(item.BlockKey, blockKey, StringComparison.OrdinalIgnoreCase)) > 0;
            if (discarded) QueueChanged?.Invoke();
        }
        return started;
    }

    public void Remove(string id)
    {
        lock (_sync) _queue.RemoveAll(q => q.Id == id);
        QueueChanged?.Invoke();
    }

    public void Move(string id, int direction)
    {
        bool moved = false;
        lock (_sync)
        {
            var i = _queue.FindIndex(q => q.Id == id);
            if (i < 0 || i + direction < 0 || i + direction >= _queue.Count) return;
            (_queue[i], _queue[i + direction]) = (_queue[i + direction], _queue[i]);
            if (ChronologicalSchedulePolicy.IsChronological(_queue)) moved = true;
            else (_queue[i], _queue[i + direction]) = (_queue[i + direction], _queue[i]);
        }
        if (moved) QueueChanged?.Invoke();
    }

    public void MoveToAfter(string id, string? afterId)
    {
        bool changed;
        lock (_sync)
        {
            var previous = _queue.ToArray();
            changed = QueueReorder.MoveAfter(_queue, id, afterId, q => q.Id);
            if (changed && !ChronologicalSchedulePolicy.IsChronological(_queue))
            {
                _queue.Clear();
                _queue.AddRange(previous);
                changed = false;
            }
        }
        if (changed) QueueChanged?.Invoke();
    }

    public void ToggleLoop(string id)
    {
        lock (_sync)
        {
            var entry = _queue.Find(x => x.Id == id);
            if (entry is null) return;
            entry.Loop = !entry.Loop;
        }
        QueueChanged?.Invoke();
    }

    public void ToggleEnabled(string id)
    {
        lock (_sync)
        {
            var entry = _queue.Find(x => x.Id == id);
            if (entry is null) return;
            entry.Enabled = !entry.Enabled;
        }
        QueueChanged?.Invoke();
    }

    public int SetQueuedBlockEnabled(string blockKey, bool enabled)
    {
        int count;
        lock (_sync)
        {
            ThrowIfDisposed();
            count = QueuedBlockControls.SetEnabled(_queue, blockKey, enabled);
        }
        if (count > 0) QueueChanged?.Invoke();
        return count;
    }

    public void SetOutput(StudioRoute route, string? deviceId)
    {
        lock (_sync)
        {
            if (route == StudioRoute.Air)
            {
                if (_airA.IsActive || _airB.IsActive)
                    throw new InvalidOperationException("Pare o AR antes de trocar a placa de áudio.");
                _airA.OutputDeviceId = deviceId;
                _airB.OutputDeviceId = deviceId;
            }
            else GetDeck(route).OutputDeviceId = deviceId;
        }
    }

    public string? GetOutput(StudioRoute route) => GetDeck(route).OutputDeviceId;
    public void SetVolume(StudioRoute route, float volume)
    {
        if (route == StudioRoute.Air)
        {
            lock (_sync)
            {
                _airMasterVolume = Math.Clamp(volume, 0f, 1f);
                ApplyAirVolumes();
            }
        }
        else GetDeck(route).Volume = volume;
    }
    private void ApplyAirVolumes()
    {
        var effective = _airMasterVolume * _gradeVolume;
        _airA.Volume = effective;
        _airB.Volume = effective;
    }
    public float GetVolume(StudioRoute route) => route == StudioRoute.Air
        ? _airMasterVolume : GetDeck(route).Volume;

    public void Play() => PlayCore(userInitiated: true);

    // Auto-continue may refill an empty queue, but it cannot clear a device
    // fault. Only the operator's PLAY/NEXT can authorize another attempt.
    public bool TryPlayAutomatically()
    {
        PlayCore(userInitiated: false);
        return IsPlaying;
    }

    private void PlayCore(bool userInitiated)
    {
        bool advanceAfterPause = false;
        lock (_sync)
        {
            ThrowIfDisposed();
            if (!userInitiated && (_requiresManualAudioRecovery ||
                !PauseMarkerPolicy.CanAutoResume(_paused))) return;
            if (userInitiated) _requiresManualAudioRecovery = false;
            if (_playing && !_paused) return;
            if (_playing && _paused)
            {
                _paused = false;
                _waitingPauseCommand = false;
                advanceAfterPause = _pendingAdvance;
                _pendingAdvance = false;
                if (!advanceAfterPause)
                {
                    _airA.Resume();
                    _airB.Resume();
                    _lastFadeTick = System.Diagnostics.Stopwatch.GetTimestamp();
                    return;
                }
            }
            else
            {
                _playing = true;
                _paused = false;
                _waitingPauseCommand = false;
            }
        }
        PlayNext();
    }

    public void Pause()
    {
        lock (_sync)
        {
            if (!_playing || _paused) return;
            _paused = true;
            _waitingPauseCommand = false;
            _airA.Pause();
            _airB.Pause();
        }
    }

    public void Next()
    {
        lock (_sync)
        {
            _requiresManualAudioRecovery = false;
            _playing = true;
            _paused = false;
            _waitingPauseCommand = false;
            ResetAirDecks();
        }
        PlayNext();
    }

    public void Stop()
    {
        lock (_sync)
        {
            _requiresManualAudioRecovery = false;
            _activeHardBlockKey = null;
            _activeHardBlockStarted = false;
            _playing = false;
            _paused = false;
            _waitingPauseCommand = false;
            _current = null;
            ResetAirDecks();
        }
        NowPlayingChanged?.Invoke(null);
    }

    public void Preview(string path) => _cue.Play(path);
    public void PreviewChorus(string path) => _cue.Play(path, previewLength: TimeSpan.FromSeconds(20));
    public void StopPreview() => _cue.Stop();
    public (TimeSpan Position, TimeSpan Duration, bool Active, bool CanSeek) CueProgress => _cue.Progress;
    public bool SeekPreview(TimeSpan position) => _cue.Seek(position);
    public void TriggerAuxiliary(string path) => _auxiliary.Play(path);
    public void StopAuxiliary() => _auxiliary.Stop();

    private void OnAirFinished(AudioDeck deck, Exception? error, long generation)
    {
        bool advance;
        bool outputFailed = false;
        bool hardCommercialInterrupted = false;
        lock (_sync)
        {
            // A saída antiga pode acabar enquanto a nova já está no ar.
            // A newer track may also have started on this very same deck
            // while the previous completion waited to acquire this lock.
            if (!AudioCompletionPolicy.CanAdvance(_playing, _disposed,
                    ReferenceEquals(_currentDeck, deck), generation,
                    deck.PlayGeneration)) return;
            _deferTransition = false;
            if (error is not null && _current is not null)
            {
                var recovery = AudioOutputFailurePolicy.RecoverInterrupted(_queue,
                    Copy(_current), error, item =>
                        !string.IsNullOrWhiteSpace(_activeHardBlockKey) &&
                        string.Equals(item.BlockKey, _activeHardBlockKey,
                            StringComparison.OrdinalIgnoreCase));
                outputFailed = recovery != InterruptedAudioRecovery.NotOutputFailure;
                hardCommercialInterrupted = recovery == InterruptedAudioRecovery.DiscardedHardBlock;
                if (outputFailed)
                {
                    _requiresManualAudioRecovery = true;
                    _current = null;
                    _playing = false;
                    _paused = false;
                    _waitingPauseCommand = false;
                    _pendingAdvance = false;
                }
            }
            if (error is null && _current?.Loop == true)
                _queue.Insert(0, Copy(_current));
            _outgoingDeck?.Stop();
            _outgoingDeck = null;
            _transitioning = false;
            if (!outputFailed) _pendingAdvance = _paused;
            advance = !outputFailed && !_paused;
        }
        if (outputFailed)
        {
            QueueChanged?.Invoke();
            Warning?.Invoke(hardCommercialInterrupted
                ? "Saída AR interrompida durante comercial de horário exato; " +
                  "o bloco não será repetido fora do horário. " + error!.Message
                : "Saída AR interrompida; áudio preservado na fila. " + error!.Message +
                  " Confira a placa e pressione PLAY para tentar novamente.");
            NowPlayingChanged?.Invoke(null);
            return;
        }
        if (error is not null) Warning?.Invoke("Saída AR: " + error.Message);
        // Recheck the same completion inside PlayNext's lock. A manual NEXT,
        // a hard-time cut or PAUSE may occur after the lock above is released.
        if (advance) PlayNext(deck, generation);
    }

    private void TransitionTick()
    {
        try { TransitionTickCore(); }
        catch (Exception ex) { Warning?.Invoke("Falha no controle de transição: " + ex.Message); }
    }

    private void TransitionTickCore()
    {
        QueueEntry? newCurrent = null;
        bool queueChanged = false;
        bool advanceAfterSilence = false;
        AudioDeck? silenceDeck = null;
        long silenceGeneration = 0;
        List<string> warnings = [];
        lock (_sync)
        {
            if (_disposed || !_playing || _paused) return;
            if (_transitioning)
            {
                var now = System.Diagnostics.Stopwatch.GetTimestamp();
                _fadeElapsed += System.Diagnostics.Stopwatch.GetElapsedTime(_lastFadeTick, now).TotalSeconds;
                _lastFadeTick = now;
                var fraction = (float)Math.Clamp(_fadeElapsed / _fadeDuration, 0, 1);
                // Vinheta never fades: only the other audio may be ramped.
                var gains = VinhetaTransitionPolicy.Gains(_transitionStyle, fraction);
                _currentDeck.Envelope = gains.Incoming;
                if (_outgoingDeck is not null) _outgoingDeck.Envelope = gains.Outgoing;
                if (fraction >= 1)
                {
                    // Let the old vinheta finish naturally at its full level.
                    // Other transitions can release the outgoing deck now.
                    if (_transitionStyle is not (TransitionStyle.VinhetaLeaving or
                        TransitionStyle.VinhetaToVinheta)) _outgoingDeck?.Stop();
                    _outgoingDeck = null;
                    _transitioning = false;
                }
            }
            else if (!_deferTransition &&
                     PauseMarkerPolicy.MayPreload(_current, PauseMarkerPolicy.FirstEnabled(_queue)) &&
                     _currentDeck.IsActive &&
                     _currentDeck.RemainingSeconds <= VinhetaTransitionPolicy.TriggerSeconds(
                         VinhetaTransitionPolicy.Style(_current, _queue.First(x => x.Enabled)), _crossfadeSeconds) &&
                     VinhetaTransitionPolicy.TriggerSeconds(
                         VinhetaTransitionPolicy.Style(_current, _queue.First(x => x.Enabled)), _crossfadeSeconds) > 0)
            {
                var idle = ReferenceEquals(_currentDeck, _airA) ? _airB : _airA;
                while (_queue.Count > 0)
                {
                    var candidate = _queue[0];
                    var slotState = ChronologicalSchedulePolicy.Check(candidate, DateTime.Now);
                    if (slotState == ScheduledEntryState.Early) break;
                    if (slotState == ScheduledEntryState.Expired)
                    {
                        _queue.RemoveAll(item => string.Equals(item.BlockKey,
                            candidate.BlockKey, StringComparison.OrdinalIgnoreCase));
                        queueChanged = true;
                        warnings.Add("Bloco TXT vencido descartado antes da transição: " +
                            candidate.BlockKey);
                        continue;
                    }
                    _queue.RemoveAt(0);
                    queueChanged = true;
                    if (!CanStartQueuedHardAudio(candidate))
                    {
                        _queue.RemoveAll(item => item.IsHardSchedule &&
                            string.Equals(item.BlockKey, candidate.BlockKey,
                                StringComparison.OrdinalIgnoreCase));
                        warnings.Add("Comercial rígido vencido retirado da fila: " + candidate.BlockLabel);
                        continue;
                    }
                    if (!candidate.Enabled) continue;
                    try
                    {
                        var style = VinhetaTransitionPolicy.Style(_current, candidate);
                        idle.Envelope = VinhetaTransitionPolicy.Gains(style, 0).Incoming;
                        if (!string.IsNullOrWhiteSpace(candidate.ClockFolder))
                            candidate.Path = HourClockBank.Resolve(candidate.ClockFolder, DateTime.Now)
                                ?? throw new FileNotFoundException("Hora certa HHmm não encontrada no banco de MP3.");
                        idle.Play(candidate.Path, _skipSilence);
                        _outgoingDeck = _currentDeck;
                        _currentDeck = idle;
                        _current = candidate;
                        UpdateHardBlockContext(candidate);
                        _fadeElapsed = 0;
                        _transitionStyle = style;
                        _fadeDuration = style == TransitionStyle.Crossfade
                            ? TransitionFadePolicy.Duration(_crossfadeSeconds, idle.RemainingSeconds)
                            : Math.Min(VinhetaTransitionPolicy.TriggerSeconds(style, _crossfadeSeconds),
                                Math.Max(0.05, idle.RemainingSeconds / 2));
                        if (_fadeDuration <= 0) _fadeDuration = 0.05;
                        _lastFadeTick = System.Diagnostics.Stopwatch.GetTimestamp();
                        _transitioning = true;
                        newCurrent = Copy(candidate);
                        break;
                    }
                    catch (Exception ex)
                    {
                        if (candidate.IsHardSchedule &&
                            AudioOutputFailurePolicy.PreserveQueue(ex))
                        {
                            // A spare WASAPI deck failed before this spot
                            // started. Never leave hard spots queued for an
                            // eventual manual replay outside the deadline.
                            _queue.RemoveAll(item => item.IsHardSchedule &&
                                string.Equals(item.BlockKey, candidate.BlockKey,
                                    StringComparison.OrdinalIgnoreCase));
                            warnings.Add("Saída AR indisponível: bloco rígido não iniciado/continuado; " +
                                "comerciais restantes descartados. " + ex.Message);
                            continue;
                        }
                        if (AudioOutputFailurePolicy.RestoreFront(_queue, candidate, ex))
                        {
                            // The file is good. The spare WASAPI deck could
                            // not open, so preserve this candidate and let
                            // the currently playing audio finish normally.
                            _deferTransition = true;
                            warnings.Add("Transição adiada; arquivo preservado na fila: " + ex.Message);
                            break;
                        }
                        warnings.Add("Áudio ignorado (" + candidate.Title + "): " + ex.Message);
                    }
                }
            }
            else if (!_deferTransition && _skipSilence && _crossfadeSeconds == 0 &&
                     PauseMarkerPolicy.MayPreload(_current, PauseMarkerPolicy.FirstEnabled(_queue)) &&
                     _currentDeck.IsActive && _currentDeck.RemainingSeconds <= 0.12)
            {
                _currentDeck.Stop();
                advanceAfterSilence = true;
                silenceDeck = _currentDeck;
                silenceGeneration = silenceDeck.PlayGeneration;
            }
        }
        if (queueChanged) QueueChanged?.Invoke();
        foreach (var warning in warnings) Warning?.Invoke(warning);
        if (newCurrent is not null) NowPlayingChanged?.Invoke(newCurrent);
        if (advanceAfterSilence) PlayNext(silenceDeck, silenceGeneration);
    }

    private void ResetAirDecks()
    {
        _transitioning = false;
        _pendingAdvance = false;
        _deferTransition = false;
        _outgoingDeck = null;
        _airA.Stop();
        _airB.Stop();
        _airA.Envelope = 1;
        _airB.Envelope = 1;
        _currentDeck = _airA;
    }

    private bool CanStartQueuedHardAudio(QueueEntry entry)
    {
        if (!entry.IsHardSchedule) return true;
        if (_activeHardBlockStarted && string.Equals(entry.BlockKey,
                _activeHardBlockKey, StringComparison.OrdinalIgnoreCase)) return true;
        return HardClockQueuePolicy.TryReadTime(entry.BlockKey, out var scheduled) &&
            HardDeadlinePolicy.Check(scheduled, DateTime.Now) == HardDeadlineState.OnTime;
    }

    private void UpdateHardBlockContext(QueueEntry started)
    {
        if (started.IsHardSchedule)
        {
            _activeHardBlockKey = started.BlockKey;
            _activeHardBlockStarted = true;
        }
        else
        {
            _activeHardBlockKey = null;
            _activeHardBlockStarted = false;
        }
    }

    private bool PlayNext(AudioDeck? completedDeck = null, long completedGeneration = 0,
        string? requiredBlockKey = null)
    {
        QueueEntry? started = null;
        bool queueChanged = false;
        bool ended = false;
        bool pausedAtMarker = false;
        List<string> warnings = [];
        // Hold the transport lock through selection *and* deck start. Without
        // this, a hard-clock cut can replace the queue after an item has been
        // dequeued but before it actually starts playing on the old deck.
        lock (_sync)
        {
            if (completedDeck is not null)
            {
                if (!AudioCompletionPolicy.CanAdvance(_playing, _disposed,
                        ReferenceEquals(_currentDeck, completedDeck),
                        completedGeneration, completedDeck.PlayGeneration)) return false;
                if (_paused)
                {
                    // PAUSE may have arrived between the completion event
                    // and this lock. PLAY must advance rather than resume
                    // a deck whose file has already finished.
                    _pendingAdvance = true;
                    return false;
                }
            }
            while (_playing && !_paused && !_disposed)
            {
                if (_queue.Count == 0)
                {
                    _playing = false;
                    _current = null;
                    _waitingPauseCommand = false;
                    ended = true;
                    break;
                }
                if (requiredBlockKey is not null && !string.Equals(
                        _queue[0].BlockKey, requiredBlockKey, StringComparison.OrdinalIgnoreCase))
                {
                    // Every audio in the hard block failed or was disabled.
                    // Keep later scheduled items queued instead of playing
                    // them prematurely at the failed commercial boundary.
                    _playing = false;
                    _current = null;
                    ended = true;
                    break;
                }
                var eligibility = ChronologicalSchedulePolicy.Check(_queue[0], DateTime.Now);
                if (eligibility == ScheduledEntryState.Early)
                {
                    // Nao antecipar a proxima hora da GRADE/MAPA. O leitor
                    // automatico reinicia no horario, sem alterar a fila.
                    _playing = false;
                    _current = null;
                    ended = true;
                    break;
                }
                if (eligibility == ScheduledEntryState.Expired)
                {
                    var expiredBlock = _queue[0].BlockKey;
                    _queue.RemoveAll(item => string.Equals(item.BlockKey,
                        expiredBlock, StringComparison.OrdinalIgnoreCase));
                    queueChanged = true;
                    warnings.Add("Bloco TXT fora da hora descartado: " + expiredBlock);
                    continue;
                }
                if (!CanStartQueuedHardAudio(_queue[0]))
                {
                    var expired = _queue[0];
                    _queue.RemoveAll(item => item.IsHardSchedule &&
                        string.Equals(item.BlockKey, expired.BlockKey,
                            StringComparison.OrdinalIgnoreCase));
                    queueChanged = true;
                    warnings.Add("Comercial rígido vencido retirado da fila: " + expired.BlockLabel);
                    continue;
                }
                var next = _queue[0];
                _queue.RemoveAt(0);
                queueChanged = true;
                if (!next.Enabled) continue;
                if (next.IsPauseCommand)
                {
                    // A pause is a queue boundary, never an audio decode or
                    // early crossfade. The only way past it is operator PLAY.
                    ResetAirDecks();
                    _current = null;
                    _playing = true;
                    _paused = true;
                    _waitingPauseCommand = true;
                    _pendingAdvance = true;
                    pausedAtMarker = true;
                    break;
                }
                _current = next;
                try
                {
                    _currentDeck.Envelope = 1;
                    if (!string.IsNullOrWhiteSpace(next.ClockFolder))
                        next.Path = HourClockBank.Resolve(next.ClockFolder, DateTime.Now)
                            ?? throw new FileNotFoundException("Hora certa HHmm não encontrada no banco de MP3.");
                    _currentDeck.Play(next.Path, _skipSilence);
                    _deferTransition = false;
                    _waitingPauseCommand = false;
                    UpdateHardBlockContext(next);
                    started = Copy(next);
                    break;
                }
                catch (Exception ex)
                {
                    if (next.IsHardSchedule && AudioOutputFailurePolicy.PreserveQueue(ex))
                    {
                        // Hard spots are the exception to front-of-queue
                        // recovery: keeping them could replay a commercial
                        // minutes after its exact-time window.
                        _queue.RemoveAll(item => item.IsHardSchedule &&
                            string.Equals(item.BlockKey, next.BlockKey,
                                StringComparison.OrdinalIgnoreCase));
                        _activeHardBlockKey = null;
                        _activeHardBlockStarted = false;
                        _requiresManualAudioRecovery = true;
                        _current = null;
                        _playing = false;
                        ended = true;
                        warnings.Add("Saída AR indisponível durante comercial rígido; " +
                            "bloco não será repetido após recuperar a placa. " + ex.Message);
                        break;
                    }
                    if (AudioOutputFailurePolicy.RestoreFront(_queue, next, ex))
                    {
                        // A device failure must never drain the remaining
                        // music/commercial queue. The operator can reselect
                        // the device and explicitly press PLAY. Auto-resume
                        // cannot clear a device fault on its own.
                        _requiresManualAudioRecovery = true;
                        _current = null;
                        _playing = false;
                        ended = true;
                        warnings.Add("Saída AR indisponível; programação preservada. " + ex.Message);
                        break;
                    }
                    warnings.Add("Áudio ignorado (" + next.Title + "): " + ex.Message);
                    // One corrupt MP3 must not block the remaining queue.
                }
            }
        }
        if (queueChanged) QueueChanged?.Invoke();
        foreach (var warning in warnings) Warning?.Invoke(warning);
        if (started is not null) NowPlayingChanged?.Invoke(started);
        else if (pausedAtMarker) NowPlayingChanged?.Invoke(null);
        else if (ended) NowPlayingChanged?.Invoke(null);
        return started is not null;
    }

    private AudioDeck GetDeck(StudioRoute route) => route switch
    {
        StudioRoute.Air => _airA,
        StudioRoute.Cue => _cue,
        StudioRoute.Auxiliary => _auxiliary,
        _ => throw new ArgumentOutOfRangeException(nameof(route))
    };

    private static QueueEntry Copy(QueueEntry item) => new()
    {
        Id = item.Id, Code = item.Code, Title = item.Title,
        Kind = item.Kind, Path = item.Path, Loop = item.Loop, Enabled = item.Enabled,
        BlockKey = item.BlockKey, BlockLabel = item.BlockLabel,
        PlanFingerprint = item.PlanFingerprint,
        ValidUntil = item.ValidUntil,
        ClockFolder = item.ClockFolder, IsHardSchedule = item.IsHardSchedule,
        IsPauseCommand = item.IsPauseCommand
    };

    private void ThrowIfDisposed()
    {
        if (_disposed) throw new ObjectDisposedException(nameof(StudioPlaybackEngine));
    }

    public void Dispose()
    {
        lock (_sync)
        {
            if (_disposed) return;
            _disposed = true;
            _playing = false;
            _transitionTimer.Dispose();
            _airA.Dispose();
            _airB.Dispose();
            _cue.Dispose();
            _auxiliary.Dispose();
        }
    }
}
