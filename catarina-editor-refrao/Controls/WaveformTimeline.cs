using System.IO;
using System.Windows;
using System.Windows.Input;
using System.Windows.Media;
using NAudio.Wave;

namespace Catarina.Editor.Refrao.Controls;

public enum CueMarker
{
    PlayStart,
    IntroEnd,
    TransitionIn,
    ChorusStart,
    ChorusEnd,
    OutroStart,
    TransitionStart,
    EndAt
}

public sealed class CueMarkersChangedEventArgs(CueMarker marker, double seconds) : EventArgs
{
    public CueMarker Marker { get; } = marker;
    public double Seconds { get; } = seconds;
}

public sealed class WaveformTimeline : FrameworkElement
{
    private readonly Dictionary<CueMarker, double> _markers = new();
    private double[] _peaks = [];
    private CueMarker? _dragging;
    private double _duration;
    private double _playhead = double.NaN;

    public event EventHandler<CueMarkersChangedEventArgs>? MarkerChanged;

    public double DurationSeconds => _duration;

    public WaveformTimeline()
    {
        Focusable = true;
        SnapsToDevicePixels = true;
        Cursor = Cursors.Arrow;

        _markers[CueMarker.PlayStart] = 0;
        _markers[CueMarker.IntroEnd] = 0;
        _markers[CueMarker.TransitionIn] = 0;
        _markers[CueMarker.ChorusStart] = 0;
        _markers[CueMarker.ChorusEnd] = 0;
        _markers[CueMarker.OutroStart] = 0;
        _markers[CueMarker.TransitionStart] = 0;
        _markers[CueMarker.EndAt] = 0;
    }

    public async Task<double> LoadAudioAsync(string path)
    {
        if (!File.Exists(path))
            throw new FileNotFoundException("Áudio não encontrado.", path);

        var result = await Task.Run(() => ReadPeaks(path, 1800));
        _peaks = result.Peaks;
        _duration = Math.Max(0.05,
            double.IsFinite(result.DurationSeconds) ? result.DurationSeconds : 0.05);
        _playhead = double.NaN;

        if (_markers[CueMarker.EndAt] <= 0)
            _markers[CueMarker.EndAt] = _duration;

        InvalidateVisual();
        return _duration;
    }

    public void SetMarkers(double playStart, double introEnd, double transitionIn,
        double chorusStart, double chorusEnd, double outroStart,
        double transitionStart, double endAt)
    {
        _markers[CueMarker.PlayStart] = Clamp(playStart);
        _markers[CueMarker.IntroEnd] = Clamp(introEnd);
        _markers[CueMarker.TransitionIn] = Clamp(transitionIn);
        _markers[CueMarker.ChorusStart] = Clamp(chorusStart);
        _markers[CueMarker.ChorusEnd] = Clamp(chorusEnd);
        _markers[CueMarker.OutroStart] = Clamp(outroStart);
        _markers[CueMarker.TransitionStart] = Clamp(transitionStart);
        _markers[CueMarker.EndAt] = Clamp(endAt <= 0 ? _duration : endAt);
        NormalizeOrdering();
        InvalidateVisual();
    }

    public double GetMarker(CueMarker marker) =>
        _markers.TryGetValue(marker, out var value) ? value : 0;

    public void SetMarker(CueMarker marker, double seconds, bool raiseEvent = false)
    {
        _markers[marker] = Clamp(seconds);
        NormalizeOrdering(marker);
        if (raiseEvent)
            MarkerChanged?.Invoke(this,
                new CueMarkersChangedEventArgs(marker, _markers[marker]));
        InvalidateVisual();
    }

    public void SetPlayhead(double seconds)
    {
        _playhead = double.IsFinite(seconds)
            ? Math.Clamp(seconds, 0, Math.Max(0, _duration))
            : double.NaN;
        InvalidateVisual();
    }

    protected override void OnRender(DrawingContext dc)
    {
        base.OnRender(dc);

        var width = ActualWidth;
        var height = ActualHeight;
        if (!FinitePositive(width) || !FinitePositive(height))
            return;

        dc.DrawRectangle(new SolidColorBrush(Color.FromRgb(10, 31, 46)),
            null, new Rect(0, 0, width, height));

        DrawGrid(dc, width, height);
        DrawWaveform(dc, width, height);
        DrawMarkers(dc, width, height);
        DrawPlayhead(dc, width, height);
    }

    private void DrawGrid(DrawingContext dc, double width, double height)
    {
        if (_duration <= 0) return;

        var majorPen = new Pen(new SolidColorBrush(Color.FromArgb(75, 110, 150, 169)), 1);
        var minorPen = new Pen(new SolidColorBrush(Color.FromArgb(35, 110, 150, 169)), 1);
        var label = new SolidColorBrush(Color.FromRgb(141, 173, 188));

        var secondsPerMajor = ChooseMajorInterval(_duration, width);
        if (!FinitePositive(secondsPerMajor)) return;

        var minor = secondsPerMajor / 5d;
        for (double sec = 0; sec <= _duration + 0.0001; sec += minor)
        {
            var x = SecondsToX(sec, width);
            if (!double.IsFinite(x)) continue;
            var major = Math.Abs((sec / secondsPerMajor) -
                Math.Round(sec / secondsPerMajor)) < 0.001;
            dc.DrawLine(major ? majorPen : minorPen,
                new Point(x, 0), new Point(x, height));

            if (major)
            {
                var ft = Formatted($"{TimeSpan.FromSeconds(sec):mm\\:ss}",
                    10, label);
                dc.DrawText(ft, new Point(Math.Min(x + 3, Math.Max(0, width - 42)), 5));
            }
        }

        dc.DrawLine(new Pen(new SolidColorBrush(Color.FromArgb(90, 110, 188, 196)), 1),
            new Point(0, height / 2), new Point(width, height / 2));
    }

    private void DrawWaveform(DrawingContext dc, double width, double height)
    {
        if (_peaks.Length == 0) return;

        var pen = new Pen(new SolidColorBrush(Color.FromRgb(89, 221, 202)), 1);
        var center = height / 2;
        var usable = Math.Max(1, height * 0.37);

        var step = Math.Max(1, _peaks.Length / Math.Max(1, (int)width));
        for (var i = 0; i < _peaks.Length; i += step)
        {
            var x = i * width / Math.Max(1, _peaks.Length - 1);
            var peak = Math.Clamp(_peaks[i], 0, 1);
            var amplitude = Math.Pow(peak, 0.68) * usable;
            if (!double.IsFinite(x) || !double.IsFinite(amplitude)) continue;
            dc.DrawLine(pen,
                new Point(x, center - amplitude),
                new Point(x, center + amplitude));
        }
    }

    private void DrawMarkers(DrawingContext dc, double width, double height)
    {
        var definitions = new[]
        {
            (CueMarker.PlayStart, "INÍCIO ÚTIL", Color.FromRgb(105, 231, 155), 0),
            (CueMarker.IntroEnd, "INTRO", Color.FromRgb(106, 214, 255), 1),
            (CueMarker.TransitionIn, "ENTRADA MIX", Color.FromRgb(189, 140, 255), 2),
            (CueMarker.ChorusStart, "REFRÃO IN", Color.FromRgb(255, 213, 80), 3),
            (CueMarker.ChorusEnd, "REFRÃO OUT", Color.FromRgb(255, 165, 66), 4),
            (CueMarker.OutroStart, "OUTRO", Color.FromRgb(255, 152, 204), 5),
            (CueMarker.TransitionStart, "TRANSIÇÃO OUT", Color.FromRgb(88, 190, 255), 6),
            (CueMarker.EndAt, "FINAL", Color.FromRgb(255, 105, 112), 7)
        };

        foreach (var (marker, name, color, lane) in definitions)
        {
            var x = SecondsToX(GetMarker(marker), width);
            if (!double.IsFinite(x)) continue;

            var brush = new SolidColorBrush(color);
            var pen = new Pen(brush, _dragging == marker ? 3 : 2);
            dc.DrawLine(pen, new Point(x, 0), new Point(x, height));

            var value = GetMarker(marker);
            var text = Formatted($"{name}  {FormatTime(value)}", 10, brush,
                FontWeights.SemiBold);
            var top = 25 + (lane % 3) * 20;
            var left = Math.Clamp(x + 5, 2, Math.Max(2, width - text.Width - 5));
            dc.DrawRoundedRectangle(
                new SolidColorBrush(Color.FromArgb(190, 14, 29, 39)),
                new Pen(new SolidColorBrush(Color.FromArgb(130, color.R, color.G, color.B)), 1),
                new Rect(left - 3, top - 2, text.Width + 6, text.Height + 4), 3, 3);
            dc.DrawText(text, new Point(left, top));
        }
    }

    private void DrawPlayhead(DrawingContext dc, double width, double height)
    {
        if (!double.IsFinite(_playhead) || _duration <= 0) return;
        var x = SecondsToX(_playhead, width);
        if (!double.IsFinite(x)) return;

        var pen = new Pen(Brushes.White, 1);
        pen.DashStyle = DashStyles.Dash;
        dc.DrawLine(pen, new Point(x, 0), new Point(x, height));
    }

    protected override void OnMouseLeftButtonDown(MouseButtonEventArgs e)
    {
        base.OnMouseLeftButtonDown(e);
        Focus();

        var width = ActualWidth;
        if (!FinitePositive(width) || _duration <= 0) return;

        var x = e.GetPosition(this).X;
        var nearest = _markers
            .Select(item => new
            {
                item.Key,
                Distance = Math.Abs(SecondsToX(item.Value, width) - x)
            })
            .Where(item => double.IsFinite(item.Distance))
            .OrderBy(item => item.Distance)
            .FirstOrDefault();

        if (nearest is not null && nearest.Distance <= 14)
        {
            _dragging = nearest.Key;
            CaptureMouse();
            Cursor = Cursors.SizeWE;
            e.Handled = true;
            return;
        }

        _playhead = XToSeconds(x, width);
        InvalidateVisual();
    }

    protected override void OnMouseMove(MouseEventArgs e)
    {
        base.OnMouseMove(e);
        if (_dragging is null || e.LeftButton != MouseButtonState.Pressed)
            return;

        var width = ActualWidth;
        if (!FinitePositive(width)) return;

        var seconds = XToSeconds(e.GetPosition(this).X, width);
        SetMarker(_dragging.Value, seconds, raiseEvent: true);
        e.Handled = true;
    }

    protected override void OnMouseLeftButtonUp(MouseButtonEventArgs e)
    {
        base.OnMouseLeftButtonUp(e);
        if (_dragging is null) return;

        _dragging = null;
        ReleaseMouseCapture();
        Cursor = Cursors.Arrow;
        InvalidateVisual();
        e.Handled = true;
    }

    protected override void OnLostMouseCapture(MouseEventArgs e)
    {
        base.OnLostMouseCapture(e);
        _dragging = null;
        Cursor = Cursors.Arrow;
        InvalidateVisual();
    }

    private void NormalizeOrdering(CueMarker? changed = null)
    {
        if (_duration <= 0) return;

        var play = Clamp(_markers[CueMarker.PlayStart]);
        var end = Clamp(_markers[CueMarker.EndAt]);
        if (end < play + 0.05)
        {
            if (changed == CueMarker.PlayStart)
                play = Math.Max(0, end - 0.05);
            else
                end = Math.Min(_duration, play + 0.05);
        }

        var chorusIn = Clamp(_markers[CueMarker.ChorusStart]);
        var chorusOut = Clamp(_markers[CueMarker.ChorusEnd]);
        if (chorusOut < chorusIn + 0.05)
        {
            if (changed == CueMarker.ChorusStart)
                chorusIn = Math.Max(0, chorusOut - 0.05);
            else
                chorusOut = Math.Min(_duration, chorusIn + 0.05);
        }

        var introEnd = Math.Clamp(Clamp(_markers[CueMarker.IntroEnd]), 0, end);
        var transitionIn = Math.Clamp(Clamp(_markers[CueMarker.TransitionIn]), 0, end);
        var outroStart = Math.Clamp(Clamp(_markers[CueMarker.OutroStart]), 0, end);
        var transition = Math.Clamp(Clamp(_markers[CueMarker.TransitionStart]), play, end);

        _markers[CueMarker.PlayStart] = play;
        _markers[CueMarker.IntroEnd] = introEnd;
        _markers[CueMarker.TransitionIn] = transitionIn;
        _markers[CueMarker.EndAt] = end;
        _markers[CueMarker.ChorusStart] = chorusIn;
        _markers[CueMarker.ChorusEnd] = chorusOut;
        _markers[CueMarker.OutroStart] = outroStart;
        _markers[CueMarker.TransitionStart] = transition;
    }

    private double Clamp(double seconds) =>
        Math.Clamp(double.IsFinite(seconds) ? seconds : 0, 0, Math.Max(0, _duration));

    private double SecondsToX(double seconds, double width)
    {
        if (!FinitePositive(width) || !FinitePositive(_duration)) return 0;
        return Math.Clamp(seconds, 0, _duration) / _duration * width;
    }

    private double XToSeconds(double x, double width)
    {
        if (!FinitePositive(width) || !FinitePositive(_duration)) return 0;
        return Math.Clamp(x, 0, width) / width * _duration;
    }

    private static bool FinitePositive(double value) =>
        double.IsFinite(value) && value > 0.001;

    private static double ChooseMajorInterval(double duration, double width)
    {
        var targetLines = Math.Clamp(width / 110d, 5, 18);
        var raw = duration / targetLines;
        var options = new[] { 1d, 2d, 5d, 10d, 15d, 30d, 60d, 120d, 300d, 600d };
        return options.FirstOrDefault(x => x >= raw, options[^1]);
    }

    private static FormattedText Formatted(string text, double size, Brush brush,
        FontWeight? weight = null) =>
        new(text,
            System.Globalization.CultureInfo.CurrentCulture,
            FlowDirection.LeftToRight,
            new Typeface(new FontFamily("Segoe UI"),
                FontStyles.Normal, weight ?? FontWeights.Normal, FontStretches.Normal),
            size, brush, 1.0);

    private static string FormatTime(double seconds)
    {
        if (!double.IsFinite(seconds)) seconds = 0;
        var t = TimeSpan.FromSeconds(Math.Max(0, seconds));
        return t.TotalHours >= 1 ? t.ToString(@"h\:mm\:ss\.f") : t.ToString(@"m\:ss\.f");
    }

    private static (double DurationSeconds, double[] Peaks) ReadPeaks(string path, int buckets)
    {
        using var reader = new AudioFileReader(path);
        var duration = Math.Max(0.05, reader.TotalTime.TotalSeconds);
        var peaks = new double[Math.Max(100, buckets)];
        var buffer = new float[8192];

        var totalSamples = Math.Max(1d,
            duration * reader.WaveFormat.SampleRate * reader.WaveFormat.Channels);
        long position = 0;
        int read;

        while ((read = reader.Read(buffer.AsSpan())) > 0)
        {
            for (var i = 0; i < read; i++)
            {
                var bucket = (int)Math.Clamp(
                    (position + i) / totalSamples * peaks.Length,
                    0, peaks.Length - 1);
                var value = Math.Abs(buffer[i]);
                if (double.IsFinite(value) && value > peaks[bucket])
                    peaks[bucket] = value;
            }
            position += read;
        }

        var max = Math.Max(0.0001, peaks.Max());
        for (var i = 0; i < peaks.Length; i++)
            peaks[i] = Math.Clamp(peaks[i] / max, 0, 1);

        return (duration, peaks);
    }
}
