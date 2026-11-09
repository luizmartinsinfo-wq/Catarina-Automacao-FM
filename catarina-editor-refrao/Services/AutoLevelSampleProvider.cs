using NAudio.Wave;

namespace Catarina.Editor.Refrao.Services;

public sealed class AutoLevelSampleProvider : ISampleProvider
{
    private readonly ISampleProvider _source;
    private double _envelope;
    private double _gain = 1.0;

    public AutoLevelSampleProvider(ISampleProvider source)
    {
        _source = source;
    }

    public WaveFormat WaveFormat => _source.WaveFormat;

    public bool Enabled { get; set; } = true;
    public double TargetDbfs { get; set; } = -16.0;
    public double MaxGainDb { get; set; } = 18.0;
    public double GateDbfs { get; set; } = -48.0;
    public double CeilingPercent { get; set; } = 99.9;
    public double Strength { get; set; } = 0.85;

    public int Read(float[] buffer, int offset, int count) =>
        Read(buffer.AsSpan(offset, count));

    public int Read(Span<float> buffer)
    {
        var read = _source.Read(buffer);
        if (!Enabled || read <= 0) return read;

        var sampleRate = Math.Max(8000, WaveFormat.SampleRate);
        var channels = Math.Max(1, WaveFormat.Channels);
        var attack = Coefficient(0.010, sampleRate * channels);
        var release = Coefficient(0.280, sampleRate * channels);
        var gainAttack = Coefficient(0.035, sampleRate * channels);
        var gainRelease = Coefficient(0.420, sampleRate * channels);

        var target = DbToLinear(TargetDbfs);
        var gate = DbToLinear(GateDbfs);
        var maxGain = DbToLinear(MaxGainDb);
        var ceiling = Math.Clamp(CeilingPercent / 100d, 0.10, 1.0);
        var strength = Math.Clamp(Strength, 0, 1);

        for (var i = 0; i < read; i++)
        {
            var sample = buffer[i];
            if (!float.IsFinite(sample))
            {
                buffer[i] = 0;
                continue;
            }

            var abs = Math.Abs((double)sample);
            var envCoeff = abs > _envelope ? attack : release;
            _envelope = envCoeff * _envelope + (1 - envCoeff) * abs;

            double desired = 1.0;
            if (_envelope > gate)
            {
                var raw = target / Math.Max(_envelope, 1e-9);
                raw = Math.Clamp(raw, 0.25, maxGain);
                desired = 1.0 + (raw - 1.0) * strength;
            }

            var coeff = desired < _gain ? gainAttack : gainRelease;
            _gain = coeff * _gain + (1 - coeff) * desired;

            var output = sample * _gain;
            if (output > ceiling) output = ceiling;
            else if (output < -ceiling) output = -ceiling;

            buffer[i] = (float)output;
        }

        return read;
    }

    private static double Coefficient(double seconds, double samplesPerSecond)
    {
        var n = Math.Max(1, seconds * samplesPerSecond);
        return Math.Exp(-1.0 / n);
    }

    private static double DbToLinear(double db) =>
        Math.Pow(10d, db / 20d);
}
