using System;
using System.IO;
using System.Collections.Generic;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Animation;
using Catarina.TtsCenter;

namespace Catarina.TtsCenter.Wpf;

/// <summary>
/// Supplementary TTS information occupies normal layout space.
/// It is never placed over a grade card, player or editing controls.
/// </summary>
public partial class TtsGradeCardIndicator : UserControl
{
    private TtsGradeCardModel? _model;
    public TtsGradeCardIndicator()
    {
        InitializeComponent();
    }

    public TtsGradeCardModel? Model
    {
        get => _model;
        set { _model=value; Refresh(); }
    }

    private void Refresh()
    {
        if (_model is not {IsTts:true} m)
        {
            Visibility=Visibility.Collapsed;
            StatusGlyph.BeginAnimation(OpacityProperty,null);
            return;
        }
        Visibility=Visibility.Visible;
        Title.Text=m.DisplayHeader;
        Subtitle.Text=m.DisplaySubline;
        Duration.Text=m.DisplayDuration;
        StatusText.Text=m.StateText;
        StatusGlyph.Text=m.StateIcon;
        ErrorText.Text=m.Error ?? "";
        ErrorText.Visibility=string.IsNullOrWhiteSpace(m.Error)
            ? Visibility.Collapsed : Visibility.Visible;

        string frame;
        string strip;
        switch(m.State)
        {
            case TtsGradeIndicatorState.Ready:
            case TtsGradeIndicatorState.Reused:
                frame="#164C42"; strip="#16745A"; break;
            case TtsGradeIndicatorState.Generating:
            case TtsGradeIndicatorState.WritingText:
                frame="#194C63"; strip="#176F9A"; break;
            case TtsGradeIndicatorState.AwaitingFacts:
            case TtsGradeIndicatorState.Scheduled:
                frame="#4E3F23"; strip="#856823"; break;
            case TtsGradeIndicatorState.Failed:
            case TtsGradeIndicatorState.Unverified:
                frame="#5D2B2D"; strip="#A13D3D"; break;
            default: frame="#194C63"; strip="#2A5970"; break;
        }
        Frame.Background=new SolidColorBrush((Color)ColorConverter.ConvertFromString(frame));
        StatusFrame.Background=new SolidColorBrush((Color)ColorConverter.ConvertFromString(strip));

        if (m.State is TtsGradeIndicatorState.Generating or TtsGradeIndicatorState.WritingText)
        {
            // A gentle pulsing generation glyph, not a blinking overlay.
            var animation=new DoubleAnimation(0.4,1,TimeSpan.FromMilliseconds(700))
            {AutoReverse=true,RepeatBehavior=RepeatBehavior.Forever};
            StatusGlyph.BeginAnimation(OpacityProperty,animation);
        }
        else
        {
            StatusGlyph.BeginAnimation(OpacityProperty,null);
            StatusGlyph.Opacity=1;
        }
    }
}
