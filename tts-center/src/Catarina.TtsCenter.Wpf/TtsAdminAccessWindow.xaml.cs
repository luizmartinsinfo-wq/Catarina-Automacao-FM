using System;
using System.Collections.Generic;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using System.IO;
using System.Windows;
using Catarina.TtsCenter;

namespace Catarina.TtsCenter.Wpf;

/// <summary>
/// The first operator to configure this window must be the station owner.
/// Subsequent edits require their password; unauthenticated operators can
/// still use the read-only acervo. Never expose the password as a prompt.
/// </summary>
public partial class TtsAdminAccessWindow : Window
{
    private readonly TtsAdminAccessStore _access;
    private readonly bool _enrolling;
    public ITtsEditorAuthorization? Authorization { get; private set; }

    public TtsAdminAccessWindow(TtsAdminAccessStore access)
    {
        InitializeComponent();
        _access=access ?? throw new ArgumentNullException(nameof(access));
        _enrolling=!access.IsConfigured;
        if(_enrolling)
        {
            Description.Text="Primeiro acesso: configure uma senha exclusiva de administração " +
                "com pelo menos 12 caracteres. Somente a pessoa responsável deve realizar este cadastro.";
            EnterButton.Content="Configurar e abrir administração";
            Status.Text="A senha não será gravada. Será salvo apenas um hash com salt no perfil local do Windows.";
        }
        else
        {
            Description.Text="Área restrita aos responsáveis pela configuração de locutores, programas e prompts.";
            ConfirmLabel.Visibility=Visibility.Collapsed;
            Confirmation.Visibility=Visibility.Collapsed;
            Status.Text="Insira a senha de administração cadastrada.";
        }
    }

    private void EnterButton_Click(object sender,RoutedEventArgs e)
    {
        try
        {
            Authorization=_enrolling
                ? _access.Enroll(Password.Password,Confirmation.Password)
                : _access.SignIn(Password.Password);
            Password.Clear();
            Confirmation.Clear();
            DialogResult=true;
        }
        catch(Exception ex) when(ex is IOException or UnauthorizedAccessException or
            ArgumentException or InvalidOperationException)
        {
            Password.Clear();
            Confirmation.Clear();
            Authorization=null;
            Status.Text="Não foi possível autorizar: "+ex.Message;
        }
    }
}
