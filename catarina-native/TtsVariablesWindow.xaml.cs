using System.Windows;
using Catarina.Native.Services;

namespace Catarina.Native;

public partial class TtsVariablesWindow : Window
{
    private readonly TtsVariables _values;

    public TtsVariablesWindow()
    {
        InitializeComponent();
        _values = TtsTemplateResolver.Load();
        DataContext = _values;
    }

    private void SaveButton_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            TtsTemplateResolver.Save(_values);
            StatusText.Text = "Dados salvos somente neste computador. Locuções novas usarão os valores atualizados.";
        }
        catch (Exception ex) { StatusText.Text = "Erro ao salvar: " + ex.Message; }
    }
}
