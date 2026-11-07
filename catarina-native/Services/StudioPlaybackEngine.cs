using System.IO;
using Catarina.Native.Models;
using NAudio.CoreAudioApi;
using NAudio.Wave;
using NAudio.Wave.SampleProviders;

namespace Catarina.Native.Services;

public enum StudioRoute { Air, Cue, Auxiliary }

// Each route has its own WASAPI stream. The preview never takes over AR.
// This first prototype deliberately plays one file at a time on each route.
internal sealed class AudioDeck : IDisposable
{
    private readonly object _sync = new();
    private WasapiPlayer? _player;
    private AudioFileReader? _reader;
    private VolumeSampleProvider? _volumeProvider;
    private MMDevice? _device;
    private string? _outputDeviceId;
    private float _volume = 1f;
    private bool _disposed;

    public event Action<Exception?>? Finished;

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
                if (_volumeProvider is not null) _volumeProvider.Volume = _volume;
            }
        }
    }

    public bool IsActive
    {
        get { lock (_sync) return _player is not null; }
    }

    public void Play(string file)
    {
        if (!File.Exists(file)) throw new FileNotFoundException("Áudio não encontrado", file);
        lock (_sync)
        {
            ThrowIfDisposed();
            ReleaseCurrent();
            try
            {
                _reader = new AudioFileReader(file);
                _volumeProvider = new VolumeSampleProvider(_reader) { Volume = _volume };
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
        lock (_sync) ReleaseCurrent();
    }

    private void OnPlaybackStopped(object? sender, StoppedEventArgs args)
    {
        // Avoid disposing a WASAPI player on its own playback callback thread.
        _ = Task.Run(() =>
        {
            bool notify;
            lock (_sync)
            {
                notify = ReferenceEquals(_player, sender) && !_disposed;
                if (notify) ReleaseCurrent();
            }
            if (notify) Finished?.Invoke(args.Exception);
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
        _reader?.Dispose();
        _reader = null;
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
    private readonly AudioDeck _air = new();
    private readonly AudioDeck _cue = new();
    private readonly AudioDeck _auxiliary = new();
    private bool _playing;
    private bool _paused;
    private bool _disposed;
    private QueueEntry? _current;

    public event Action? QueueChanged;
    public event Action<QueueEntry?>? NowPlayingChanged;
    public event Action<string>? Warning;

    public StudioPlaybackEngine() => _air.Finished += OnAirFinished;

    public bool IsPlaying { get { lock (_sync) return _playing; } }
    public bool IsPaused { get { lock (_sync) return _paused; } }

    public IReadOnlyList<QueueEntry> QueueSnapshot()
    {
        lock (_sync) return _queue.Select(Copy).ToArray();
    }

    public void RestoreQueue(IEnumerable<QueueEntry> items)
    {
        lock (_sync)
        {
            if (_playing) throw new InvalidOperationException("Pare a grade antes de restaurá-la.");
            _queue.Clear();
            _queue.AddRange(items.Where(i => !string.IsNullOrWhiteSpace(i.Path)).Select(Copy));
        }
        QueueChanged?.Invoke();
    }

    public void Insert(QueueEntry entry, string? afterId = null)
    {
        lock (_sync)
        {
            ThrowIfDisposed();
            var i = afterId is null ? -1 : _queue.FindIndex(x => x.Id == afterId);
            if (i < 0) _queue.Add(Copy(entry));
            else _queue.Insert(i + 1, Copy(entry));
        }
        QueueChanged?.Invoke();
    }

    public void Remove(string id)
    {
        lock (_sync) _queue.RemoveAll(q => q.Id == id);
        QueueChanged?.Invoke();
    }

    public void Move(string id, int direction)
    {
        lock (_sync)
        {
            var i = _queue.FindIndex(q => q.Id == id);
            if (i < 0 || i + direction < 0 || i + direction >= _queue.Count) return;
            (_queue[i], _queue[i + direction]) = (_queue[i + direction], _queue[i]);
        }
        QueueChanged?.Invoke();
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

    public void SetOutput(StudioRoute route, string? deviceId)
    {
        GetDeck(route).OutputDeviceId = deviceId;
    }

    public string? GetOutput(StudioRoute route) => GetDeck(route).OutputDeviceId;
    public void SetVolume(StudioRoute route, float volume) => GetDeck(route).Volume = volume;
    public float GetVolume(StudioRoute route) => GetDeck(route).Volume;

    public void Play()
    {
        lock (_sync)
        {
            ThrowIfDisposed();
            if (_playing && !_paused) return;
            if (_playing && _paused)
            {
                _paused = false;
                _air.Resume();
                return;
            }
            _playing = true;
            _paused = false;
        }
        PlayNext();
    }

    public void Pause()
    {
        lock (_sync)
        {
            if (!_playing || _paused) return;
            _paused = true;
            _air.Pause();
        }
    }

    public void Next()
    {
        lock (_sync)
        {
            _playing = true;
            _paused = false;
            _air.Stop();
        }
        PlayNext();
    }

    public void Stop()
    {
        lock (_sync)
        {
            _playing = false;
            _paused = false;
            _current = null;
            _air.Stop();
        }
        NowPlayingChanged?.Invoke(null);
    }

    public void Preview(string path) => _cue.Play(path);
    public void StopPreview() => _cue.Stop();
    public void TriggerAuxiliary(string path) => _auxiliary.Play(path);
    public void StopAuxiliary() => _auxiliary.Stop();

    private void OnAirFinished(Exception? error)
    {
        if (error is not null) Warning?.Invoke("Saída AR: " + error.Message);
        lock (_sync)
        {
            if (!_playing || _paused || _disposed) return;
            if (error is null && _current?.Loop == true)
            {
                // Repete apenas no término natural. Próximo ignora o LOOP.
                _queue.Insert(0, Copy(_current));
            }
        }
        PlayNext();
    }

    private void PlayNext()
    {
        while (true)
        {
            QueueEntry? next;
            lock (_sync)
            {
                if (!_playing || _paused || _disposed) return;
                if (_queue.Count == 0)
                {
                    _playing = false;
                    _current = null;
                    next = null;
                }
                else
                {
                    next = _queue[0];
                    _queue.RemoveAt(0);
                    _current = next;
                }
            }
            QueueChanged?.Invoke();
            if (next is null)
            {
                NowPlayingChanged?.Invoke(null);
                return;
            }
            try
            {
                _air.Play(next.Path);
                NowPlayingChanged?.Invoke(Copy(next));
                return;
            }
            catch (Exception ex)
            {
                Warning?.Invoke("Áudio ignorado (" + next.Title + "): " + ex.Message);
                // A missing/corrupt file must not stop the rest of the grade.
            }
        }
    }

    private AudioDeck GetDeck(StudioRoute route) => route switch
    {
        StudioRoute.Air => _air,
        StudioRoute.Cue => _cue,
        StudioRoute.Auxiliary => _auxiliary,
        _ => throw new ArgumentOutOfRangeException(nameof(route))
    };

    private static QueueEntry Copy(QueueEntry item) => new()
    {
        Id = item.Id, Code = item.Code, Title = item.Title,
        Kind = item.Kind, Path = item.Path, Loop = item.Loop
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
            _air.Finished -= OnAirFinished;
            _air.Dispose();
            _cue.Dispose();
            _auxiliary.Dispose();
        }
    }
}
