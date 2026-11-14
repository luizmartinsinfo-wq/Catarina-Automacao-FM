using System;
using System.IO;
using System.Windows;
using System.Windows.Threading;
using Catarina.TtsCenter;

namespace Catarina.TtsCenter.Wpf;

/// <summary>
/// Presenter prompter. Does not invoke TTS, insert into the grade or touch AR.
/// Revalidates approval every two seconds so an edited script cannot remain
/// falsely "approved" on a previously opened presenter screen.
/// </summary>
public partial class TtsLiveTextWindow : Window
{
    private readonly TtsEditorialEditionStore _store;
    private readonly string _editionId;
    private readonly DispatcherTimer _recheck=new()
    {
        Interval=TimeSpan.FromSeconds(2)
    };
    private string? _lastHash;

    public TtsLiveTextWindow(TtsEditorialEditionStore store,
        string editionId,string displayTitle)
    {
        InitializeComponent();
        _store=store??throw new ArgumentNullException(nameof(store));
        _editionId=editionId??throw new ArgumentNullException(nameof(editionId));
        Header.Text=displayTitle;
        Subheader.Text="Roteiro aprovado da edição. "+
            "Atualizações são detectadas sem reiniciar a janela.";
        _recheck.Tick+=(_,_)=>RefreshEdition();
        _recheck.Start();
        RefreshEdition();
        Closed+=(_,_)=>_recheck.Stop();
    }

    private void RefreshEdition()
    {
        try
        {
            var edition=_store.Read(_editionId,validateMedia:false);
            if(edition is null ||
               string.IsNullOrWhiteSpace(edition.Script) ||
               edition.ScriptHash!=edition.ApprovedScriptHash ||
               edition.Phase is TtsEditionPhase.WaitingForLiveFacts or
                   TtsEditionPhase.WaitingForText or TtsEditionPhase.TextNeedsReview or
                   TtsEditionPhase.Failed)
            {
                _lastHash=null;
                Speech.Text="";
                ApprovalStatus.Text="ROTEIRO NÃO APROVADO OU ALTERADO. "+
                    "Volte à Central de Produção e aprove a versão atual.";
                ApprovalStatus.Foreground=System.Windows.Media.Brushes.Orange;
                return;
            }
            if(_lastHash!=edition.ScriptHash)
            {
                Speech.Text=edition.Script;
                _lastHash=edition.ScriptHash;
            }
            ApprovalStatus.Text="✓ TEXTO APROVADO · PRONTO PARA LEITURA AO VIVO";
            ApprovalStatus.Foreground=System.Windows.Media.Brushes.LightGreen;
        }
        catch(Exception ex) when(ex is InvalidDataException or IOException or
            UnauthorizedAccessException)
        {
            Speech.Text="";
            _lastHash=null;
            ApprovalStatus.Text="NÃO FOI POSSÍVEL VALIDAR O ROTEIRO: "+ex.Message;
            ApprovalStatus.Foreground=System.Windows.Media.Brushes.OrangeRed;
        }
    }

    private void Refresh_Click(object sender,RoutedEventArgs e) => RefreshEdition();
    private void Close_Click(object sender,RoutedEventArgs e) => Close();
}
