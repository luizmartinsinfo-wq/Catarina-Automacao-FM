using System.IO;
using NAudio.CoreAudioApi;
using NAudio.Wave;
using NAudio.Wave.SampleProviders;

namespace Catarina.Editor.Refrao.Services;

public sealed class TransitionPreviewPlayer : IDisposable
{
    private readonly object _sync = new();
    private WasapiPlayer? _player;
    private MMDevice? _device;
    private readonly List<IDisposable> _resources = [];
    private bool _disposed;

    public event Action? PlaybackStopped;

    public void Play(
        string currentPath,
        AudioCueProfile current,
        string nextPath,
        AudioCueProfile next,
        double overlapSeconds,
        string? deviceId,
        float outputVolume)
    {
        if (!File.Exists(currentPath)) throw new FileNotFoundException("Áudio atual não encontrado.", currentPath);
        if (!File.Exists(nextPath)) throw new FileNotFoundException("Próximo áudio não encontrado.", nextPath);

        lock (_sync)
        {
            ThrowIfDisposed();
            ReleaseCurrent();

            var overlap = Math.Clamp(double.IsFinite(overlapSeconds) ? overlapSeconds : 2.0, 0.10, 8.0);
            var currentTransition = Math.Clamp(current.TransitionStartSeconds,
                current.PlayStartSeconds, current.EndAtSeconds);
            var previewLead = Math.Min(2.0, Math.Max(0, currentTransition - current.PlayStartSeconds));
            var previewStart = Math.Max(current.PlayStartSeconds, currentTransition - previewLead);
            var currentDuration = Math.Max(0.25, current.EndAtSeconds - previewStart);

            var currentReader = new AudioFileReader(currentPath);
            var nextReader = new AudioFileReader(nextPath);
            _resources.Add(currentReader);
            _resources.Add(nextReader);

            currentReader.CurrentTime = TimeSpan.FromSeconds(
                Math.Clamp(previewStart, 0, Math.Max(0, currentReader.TotalTime.TotalSeconds - 0.01)));
            nextReader.CurrentTime = TimeSpan.FromSeconds(
                Math.Clamp(next.TransitionInStartSeconds, 0, Math.Max(0, nextReader.TotalTime.TotalSeconds - 0.01)));

            ISampleProvider currentProvider = new SegmentSampleProvider(
                currentReader, TimeSpan.FromSeconds(currentDuration));
            currentProvider = ApplyProfile(currentProvider, current);

            var nextPreviewDuration = Math.Max(4.0,
                currentDuration - (currentTransition - previewStart) + 5.0);
            ISampleProvider nextProvider = new SegmentSampleProvider(
                nextReader, TimeSpan.FromSeconds(nextPreviewDuration));
            nextProvider = ApplyProfile(nextProvider, next);

            currentProvider = ToStereo44100(currentProvider);
            nextProvider = ToStereo44100(nextProvider);

            // A próxima faixa começa exatamente no TRANSIÇÃO OUT da atual.
            var nextDelay = Math.Max(0, currentTransition - previewStart);

            // Fade suave da faixa atual ao longo do overlap.
            var currentFade = new FadeInOutSampleProvider(currentProvider, true);
            var fadeStartFromPreview = Math.Max(0, currentTransition - previewStart);
            var fadeDelaySamples = (long)Math.Round(
                fadeStartFromPreview * currentFade.WaveFormat.SampleRate * currentFade.WaveFormat.Channels);

            ISampleProvider fadedCurrent = fadeDelaySamples > 0
                ? new DelayedFadeOutSampleProvider(currentFade, fadeDelaySamples, overlap)
                : CreateImmediateFade(currentFade, overlap);

            // Próxima faixa entra subindo durante o mesmo overlap.
            // O fade acontece depois do atraso, para não ser consumido durante o silêncio.
            var nextFade = new FadeInOutSampleProvider(nextProvider, true);
            nextFade.BeginFadeIn(Math.Max(10, overlap * 1000));
            var delayedNext = new OffsetSampleProvider(nextFade)
            {
                DelayBy = TimeSpan.FromSeconds(nextDelay)
            };

            var mixer = new MixingSampleProvider(new ISampleProvider[] { fadedCurrent, delayedNext })
            {
                ReadFully = false
            };

            var master = new VolumeSampleProvider(mixer)
            {
                Volume = Math.Clamp(outputVolume, 0f, 1f)
            };

            var builder = new WasapiPlayerBuilder()
                .WithSharedMode()
                .WithEventSync()
                .WithLatency(80);

            if (!string.IsNullOrWhiteSpace(deviceId))
            {
                using var enumerator = new MMDeviceEnumerator();
                _device = enumerator.GetDevice(deviceId);
                builder.WithDevice(_device);
            }

            _player = builder.Build();
            _player.PlaybackStopped += OnPlaybackStopped;
            _player.Init(master);
            _player.Play();
        }
    }

    private static ISampleProvider ApplyProfile(ISampleProvider source, AudioCueProfile profile)
    {
        ISampleProvider provider = new VolumeSampleProvider(source)
        {
            Volume = (float)Math.Pow(10d, Math.Clamp(profile.GainDb, -24, 24) / 20d)
        };

        if (profile.AutoLevelEnabled)
        {
            provider = new AutoLevelSampleProvider(provider)
            {
                Enabled = true,
                TargetDbfs = profile.AutoLevelTargetDbfs,
                Strength = profile.AutoLevelStrength,
                CeilingPercent = profile.NormalizeTargetPeakPercent
            };
        }

        return provider;
    }

    private static ISampleProvider ToStereo44100(ISampleProvider source)
    {
        ISampleProvider provider = source;

        if (provider.WaveFormat.Channels == 1)
            provider = new MonoToStereoSampleProvider(provider);
        else if (provider.WaveFormat.Channels != 2)
            throw new NotSupportedException("Pré-escuta MIX suporta áudio mono ou estéreo.");

        if (provider.WaveFormat.SampleRate != 44100)
            provider = new WdlResamplingSampleProvider(provider, 44100);

        return provider;
    }

    private static ISampleProvider CreateImmediateFade(FadeInOutSampleProvider provider, double overlap)
    {
        provider.BeginFadeOut(Math.Max(10, overlap * 1000));
        return provider;
    }

    private void OnPlaybackStopped(object? sender, StoppedEventArgs e)
    {
        bool notify;
        lock (_sync)
        {
            notify = ReferenceEquals(sender, _player) && !_disposed;
            if (notify) ReleaseCurrent();
        }

        if (notify) PlaybackStopped?.Invoke();
    }

    public void Stop()
    {
        lock (_sync) ReleaseCurrent();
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

        _device?.Dispose();
        _device = null;

        foreach (var resource in _resources)
        {
            try { resource.Dispose(); } catch { }
        }
        _resources.Clear();
    }

    private void ThrowIfDisposed()
    {
        if (_disposed) throw new ObjectDisposedException(nameof(TransitionPreviewPlayer));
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

internal sealed class DelayedFadeOutSampleProvider : ISampleProvider
{
    private readonly FadeInOutSampleProvider _source;
    private long _remainingBeforeFade;
    private readonly double _fadeMilliseconds;
    private bool _fadeStarted;

    public DelayedFadeOutSampleProvider(
        FadeInOutSampleProvider source,
        long samplesBeforeFade,
        double fadeSeconds)
    {
        _source = source;
        _remainingBeforeFade = Math.Max(0, samplesBeforeFade);
        _fadeMilliseconds = Math.Max(10, fadeSeconds * 1000);
    }

    public WaveFormat WaveFormat => _source.WaveFormat;

    public int Read(float[] buffer, int offset, int count) =>
        Read(buffer.AsSpan(offset, count));

    public int Read(Span<float> buffer)
    {
        if (!_fadeStarted && _remainingBeforeFade <= 0)
        {
            _source.BeginFadeOut(_fadeMilliseconds);
            _fadeStarted = true;
        }

        var read = _source.Read(buffer);

        if (!_fadeStarted)
        {
            _remainingBeforeFade -= read;
            if (_remainingBeforeFade <= 0)
            {
                _source.BeginFadeOut(_fadeMilliseconds);
                _fadeStarted = true;
            }
        }

        return read;
    }
}
