using System.Windows;
using Catarina.Native.Services;

namespace Catarina.Native;

public partial class TxtPreviewWindow : Window
{
    public TxtPreviewWindow(string folder, IReadOnlyList<PlannedTxtBlock> blocks)
    {
        InitializeComponent();
        SourceText.Text = folder;
        PreviewGrid.ItemsSource = blocks;
        CountText.Text = $"{blocks.Count} bloco(s) encontrados. A prévia não altera a grade que está tocando.";
    }
}
