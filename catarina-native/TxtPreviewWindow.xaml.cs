using System.Windows;
using Catarina.Native.Services;

namespace Catarina.Native;

public partial class TxtPreviewWindow : Window
{
    private readonly Action<PlannedTxtBlock> _prepareBlock;

    public TxtPreviewWindow(string folder, IReadOnlyList<PlannedTxtBlock> blocks,
        Action<PlannedTxtBlock> prepareBlock)
    {
        InitializeComponent();
        _prepareBlock = prepareBlock;
        SourceText.Text = folder;
        PreviewGrid.ItemsSource = blocks;
        CountText.Text = $"{blocks.Count} bloco(s) encontrados. A prévia não altera a grade que está tocando.";
    }

    private void PrepareBlockButton_Click(object sender, RoutedEventArgs e)
    {
        if (PreviewGrid.SelectedItem is PlannedTxtBlock block) _prepareBlock(block);
        else MessageBox.Show(this, "Selecione um bloco na lista primeiro.",
            "Catarina Nativo", MessageBoxButton.OK, MessageBoxImage.Information);
    }
}
