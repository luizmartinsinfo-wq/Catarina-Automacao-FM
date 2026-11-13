using System;
using System.IO;
using System.Collections.Generic;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;

namespace Catarina.TtsCenter.Wpf;

/// <summary>
/// Only for configuration. PasswordBox values are not restored/shown,
/// even when a credential already exists. No key stored in application JSON.
/// </summary>
public partial class TtsProviderSettingsWindow : Window
{
    public TtsProviderSettingsWindow()
    {
        InitializeComponent();
        UpdateIndicators();
        Closed += (_,_) => { OpenAiKey.Clear(); GoogleKey.Clear(); };
    }

    private void UpdateIndicators()
    {
        try
        {
            OpenAiState.Text=TtsProviderCredentialVault.HasKey("OpenAI")
                ? "✓ Chave cadastrada no Windows (não exibida)"
                : "Não cadastrada";
            GoogleState.Text=TtsProviderCredentialVault.HasKey("Google")
                ? "✓ Chave cadastrada no Windows (não exibida)"
                : "Não cadastrada";
        }
        catch (InvalidOperationException)
        {
            Status.Text="Não foi possível consultar o armazenamento protegido do Windows.";
        }
    }

    private void SaveKey(string provider,PasswordBox box)
    {
        try
        {
            var secret=box.Password;
            TtsProviderCredentialVault.Save(provider,secret);
            Status.Text="✓ Chave "+provider+" salva no Windows. Não será exibida no diálogo.";
        }
        catch(Exception ex) when(ex is InvalidOperationException or ArgumentException)
        {
            // No exception text here: avoid accidental API secret propagation.
            Status.Text="Falha ao salvar a chave "+provider+
                ". Verifique a entrada e o acesso ao Gerenciador de Credenciais.";
        }
        finally
        {
            box.Clear();
            UpdateIndicators();
        }
    }

    private void DeleteKey(string provider)
    {
        if(MessageBox.Show(this,
            "Remover a chave "+provider+" deste usuário do Windows? "+
            "Será necessário cadastrá-la novamente para gerar conteúdo.",
            "Confirmar remoção de chave",
            MessageBoxButton.YesNo,MessageBoxImage.Warning)!=MessageBoxResult.Yes)
            return;
        try
        {
            TtsProviderCredentialVault.Delete(provider);
            Status.Text="Chave "+provider+" removida do Windows.";
        }
        catch(InvalidOperationException)
        {
            Status.Text="Não foi possível remover a credencial protegida de "+provider+".";
        }
        UpdateIndicators();
    }

    private void SaveOpenAi_Click(object sender,RoutedEventArgs e) => SaveKey("OpenAI",OpenAiKey);
    private void SaveGoogle_Click(object sender,RoutedEventArgs e) => SaveKey("Google",GoogleKey);
    private void RemoveOpenAi_Click(object sender,RoutedEventArgs e) => DeleteKey("OpenAI");
    private void RemoveGoogle_Click(object sender,RoutedEventArgs e) => DeleteKey("Google");
}
