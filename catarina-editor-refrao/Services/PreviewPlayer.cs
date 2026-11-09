using System.IO;
using NAudio.CoreAudioApi;
using NAudio.Wave;
using NAudio.Wave.SampleProviders;

namespace Catarina.Editor.Refrao.Services;

public sealed record AudioDeviceOption(string Id, string Name);

internal sealed class SegmentSampleProvider : ISampleProvider
{
    private readonly ISampleProvider _source;
    private long _remaining;

    public SegmentSampleProvider(ISampleProvider source, TimeSpan duration)
    {
        _source = source;
        var frames = (long)Math.Ceiling(
            Math.Max(0.05, duration.TotalSeconds) * source.WaveFormat.SampleRate);
        _remaining = Math.Max(1, frames * source.WaveFormat.Channels);
    }

    public WaveFormat WaveFormat => _source.WaveFormat;

    public int Read(float[] buffer, int offset, int count) =>
        Read(buffer.AsSpan(offset, count));

    public int Read(Span<float> buffer)
    {
        var channels = Math.Max(1, WaveFormat.Channels);
        var take = (int)Math.Min(buffer.Length, _remaining);
        take -= take % channels;
        if (take <= 0) return 0;

        var read = _source.Read(buffer[..take]);
        _remaining -= read;
        return read;
    }
}

public sealed class PreviewPlayer : IDisposable
{
    private readonly object _sync = new();
    private WasapiPlayer? _player;
    private AudioFileReader? _reader;
    private MMDevice? _device;
    private VolumeSampleProvider? _gainProvider;
    private AutoLevelSampleProvider? _levelProvider;
    private VolumeSampleProvider? _volumeProvider;
    private string? _deviceId;
    private float _volume = 1f;
    private double _gainDb;
    private bool _autoLevelEnabled;
    private double _autoLevelTargetDbfs = -16.0;
    private double _autoLevelStrength = 0.85;
    private double _ceilingPercent = 99.9;
    private bool _disposed;

    public event Action? PlaybackStopped;

    public bool IsActive
    {
        get { lock (_sync) return _player is not null && _reader is not null; }
    }

    public double PositionSeconds
    {
        get { lock (_sync) return _reader?.CurrentTime.TotalSeconds ?? 0; }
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

    public double GainDb
    {
        get { lock (_sync) return _gainDb; }
        set
        {
            lock (_sync)
            {
                _gainDb = Math.Clamp(double.IsFinite(value) ? value : 0, -24, 24);
                if (_gainProvider is not null)
                    _gainProvider.Volume = (float)Math.Pow(10d, _gainDb / 20d);
            }
        }
    }

    public bool AutoLevelEnabled
    {
        get { lock (_sync) return _autoLevelEnabled; }
        set
        {
            lock (_sync)
            {
                _autoLevelEnabled = value;
                if (_levelProvider is not null) _levelProvider.Enabled = value;
            }
        }
    }

    public double AutoLevelTargetDbfs
    {
        get { lock (_sync) return _autoLevelTargetDbfs; }
        set
        {
            lock (_sync)
            {
                _autoLevelTargetDbfs = Math.Clamp(double.IsFinite(value) ? value : -16, -24, -8);
                if (_levelProvider is not null) _levelProvider.TargetDbfs = _autoLevelTargetDbfs;
            }
        }
    }

    public double AutoLevelStrength
    {
        get { lock (_sync) return _autoLevelStrength; }
        set
        {
            lock (_sync)
            {
                _autoLevelStrength = Math.Clamp(double.IsFinite(value) ? value : 0.85, 0, 1);
                if (_levelProvider is not null) _levelProvider.Strength = _autoLevelStrength;
            }
        }
    }

    public double CeilingPercent
    {
        get { lock (_sync) return _ceilingPercent; }
        set
        {
            lock (_sync)
            {
                _ceilingPercent = Math.Clamp(double.IsFinite(value) ? value : 99.9, 1, 100);
                if (_levelProvider is not null) _levelProvider.CeilingPercent = _ceilingPercent;
            }
        }
    }

    public string? OutputDeviceId
    {
        get { lock (_sync) return _deviceId; }
        set
        {
            lock (_sync)
            {
                if (string.Equals(_deviceId, value, StringComparison.OrdinalIgnoreCase)) return;
                ReleaseCurrent();
                _deviceId = value;
            }
        }
    }

    public static IReadOnlyList<AudioDeviceOption> GetDevices()
    {
        using var enumerator = new MMDeviceEnumerator();
        return enumerator.EnumerateAudioEndPoints(DataFlow.Render, DeviceState.Active)
            .Select(x => new AudioDeviceOption(x.ID, x.FriendlyName))
            .OrderBy(x => x.Name, StringComparer.CurrentCultureIgnoreCase)
            .ToArray();
    }

    public static string? DefaultDeviceId()
    {
        try
        {
            using var enumerator = new MMDeviceEnumerator();
            using var device = enumerator.GetDefaultAudioEndpoint(DataFlow.Render, Role.Multimedia);
            return device.ID;
        }
        catch { return null; }
    }

    public void Play(string path, TimeSpan start, TimeSpan duration)
    {
        if (!File.Exists(path)) throw new FileNotFoundException("Áudio não encontrado.", path);

        lock (_sync)
        {
            ThrowIfDisposed();
            ReleaseCurrent();

            try
            {
                _reader = new AudioFileReader(path);
                var maxStart = Math.Max(0, _reader.TotalTime.TotalSeconds - 0.05);
                _reader.CurrentTime = TimeSpan.FromSeconds(
                    Math.Clamp(start.TotalSeconds, 0, maxStart));

                var remaining = Math.Max(0.05,
                    _reader.TotalTime.TotalSeconds - _reader.CurrentTime.TotalSeconds);
                var effectiveDuration = TimeSpan.FromSeconds(
                    Math.Min(Math.Max(0.05, duration.TotalSeconds), remaining));

                var segment = new SegmentSampleProvider(_reader, effectiveDuration);
                _gainProvider = new VolumeSampleProvider(segment)
                {
                    Volume = (float)Math.Pow(10d, _gainDb / 20d)
                };
                _levelProvider = new AutoLevelSampleProvider(_gainProvider)
                {
                    Enabled = _autoLevelEnabled,
                    TargetDbfs = _autoLevelTargetDbfs,
                    Strength = _autoLevelStrength,
                    CeilingPercent = _ceilingPercent
                };
                _volumeProvider = new VolumeSampleProvider(_levelProvider) { Volume = _volume };

                var builder = new WasapiPlayerBuilder()
                    .WithSharedMode()
                    .WithEventSync()
                    .WithLatency(80);

                if (!string.IsNullOrWhiteSpace(_deviceId))
                {
                    using var enumerator = new MMDeviceEnumerator();
                    _device = enumerator.GetDevice(_deviceId);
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

    public void Stop()
    {
        lock (_sync) ReleaseCurrent();
    }

    private void OnPlaybackStopped(object? sender, StoppedEventArgs e)
    {
        _ = Task.Run(() =>
        {
            bool notify;
            lock (_sync)
            {
                notify = ReferenceEquals(sender, _player) && !_disposed;
                if (notify) ReleaseCurrent();
            }
            if (notify) PlaybackStopped?.Invoke();
        });
    }

    private void ReleaseCurrent()
    {
        var player = _player;
        _player = null;
        if (player is not null)
        {
            player.PlaybackStopped -= OnPlaybackStopped;
            try { player.Stop(); } catch { }
            player.Dispose();
        }

        _volumeProvider = null;
        _levelProvider = null;
        _gainProvider = null;
        _reader?.Dispose();
        _reader = null;
        _device?.Dispose();
        _device = null;
    }

    private void ThrowIfDisposed()
    {
        if (_disposed) throw new ObjectDisposedException(nameof(PreviewPlayer));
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
