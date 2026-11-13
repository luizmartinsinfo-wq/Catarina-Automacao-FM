using System.IO;
using System.Net.Http;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using Catarina.TtsCenter;
using Microsoft.Win32;

namespace Catarina.TtsCenter.Wpf;

/// <summary>
/// Manual-only rehearsal: MediaPlayer goes to the DEFAULT Windows device.
/// Never routes audio to the actual station AR. The eventual AR integration
/// must replace the preview transport with an explicit configured AR output.
/// </summary>
public partial class TtsDialogueWindow : Window
{
    private readonly TtsProductionCatalogue _catalogue;
    private readonly Func<TtsProductionWorkOrder,string,Task<TtsReadyAudio>> _generate;
    private readonly Func<string,TimeSpan> _probe;
    private readonly MediaPlayer _player = new();
    private TtsDialogueManualSession? _session;
    private bool _choosing;

    public TtsDialogueWindow(TtsProductionCatalogue catalogue,
        Func<TtsProductionWorkOrder,string,Task<TtsReadyAudio>> generate,
        Func<string,TimeSpan> probe)
    {
        InitializeComponent();
        _catalogue=catalogue ?? throw new ArgumentNullException(nameof(catalogue));
        _generate=generate ?? throw new ArgumentNullException(nameof(generate));
        _probe=probe ?? throw new ArgumentNullException(nameof(probe));

        _player.MediaOpened += (_,_) => OnOpened();
        _player.MediaEnded += (_,_) => OnEnded();
        _player.MediaFailed += (_,e) => OnFailed(e.ErrorException);
        Closed += (_,_) => { _player.Stop(); _player.Close(); };

        DialoguePicker.ItemsSource = _catalogue.Dialogues;
        GuestResponse.TextChanged += (_,_) => InvalidatePreparedVoice();
        VerifiedContext.TextChanged += (_,_) => InvalidatePreparedVoice();
        DialoguePicker.SelectedIndex = _catalogue.Dialogues.FindIndex(x=>
            x.Id=="bd87_previsao");
        if(DialoguePicker.SelectedIndex<0 && _catalogue.Dialogues.Count>0)
            DialoguePicker.SelectedIndex=0;
    }

    private void DialoguePicker_SelectionChanged(object sender,SelectionChangedEventArgs e)
    {
        if(DialoguePicker.SelectedItem is not TtsDialogueTemplate item)return;
        _choosing=true;
        try
        {
            StopPreview();
            HostOpeningLabel.Text="1 · "+item.PresenterName.ToUpperInvariant()+" · AO VIVO";
            GuestLabel.Text="2 · RESPOSTA TTS · ÁUDIO PRÉ-GRAVADO";
            HostReturnLabel.Text="3 · "+item.PresenterName.ToUpperInvariant()+" · RETORNO AO VIVO";
            var example=item.ExampleExchange.Split('\n');
            static string Unlabel(string line) => line.Contains(':')
                ? line[(line.IndexOf(':')+1)..].Trim() : line.Trim();
            HostOpening.Text=example.Length>0 ? Unlabel(example[0]) : "";
            GuestResponse.Text="";
            HostReturn.Text=example.Length>2 ? Unlabel(example[^1]) : "";
            VerifiedContext.Text="";
            var guest=_catalogue.Presets.FirstOrDefault(p=>p.Id==item.GuestPresetId);
            var voice=_catalogue.Voices.FirstOrDefault(v=>v.Id==guest?.VoiceId);
            GuestLabel.Text="2 · "+(voice?.StageName ?? "CONVIDADO")+" · TTS GRAVADO";
            GuestStyle.Text="Objetivo: "+(guest?.ScriptPrompt ?? "")+
                "\nExemplo de como o convidado responde (não é texto gerado): "+
                (guest?.ExampleSpeech ?? "");
            Status.Text="Roteiro carregado. Revise a chamada e escreva a resposta TTS final.";
        }
        finally
        {
            _choosing=false;
            InvalidatePreparedVoice();
        }
    }

    private void InvalidatePreparedVoice()
    {
        if(_choosing)return;
        StopPreview();
        _session=null;
        GuestStateText.Text="Resposta editada ou dados alterados — gere novamente ou escolha o arquivo correto.";
        PlayButton.IsEnabled=false;
        StopButton.IsEnabled=false;
        DoneButton.IsEnabled=false;
    }

    private TtsDialogueScript PrepareScript()
    {
        if(DialoguePicker.SelectedItem is not TtsDialogueTemplate d)
            throw new InvalidOperationException("Selecione o diálogo.");
        if(string.IsNullOrWhiteSpace(GuestResponse.Text))
            throw new TtsProductionBlockedException(
                "Escreva ou cole o texto FINAL da resposta do convidado antes de gerar a voz.");
        var facts=new Dictionary<string,string>();
        if(!string.IsNullOrWhiteSpace(VerifiedContext.Text))
            facts["ROTEIRO_CONFERIDO"]=VerifiedContext.Text.Trim();
        var edition="dialogue-"+DateTime.Now.ToString("yyyy-MM-dd")+
                    "-"+d.Id;
        return TtsDialoguePlanner.Prepare(_catalogue,
            new TtsDialogueRequest(d.Id,edition,DateTimeOffset.Now,facts,
                HostOpening.Text,GuestResponse.Text,HostReturn.Text));
    }

    private async void Generate_Click(object sender,RoutedEventArgs e)
    {
        try
        {
            var plan=PrepareScript();
            GenerateButton.IsEnabled=false;
            PlayButton.IsEnabled=false;
            GuestStateText.Text="◌ GERANDO VOZ · resposta ainda não disponível.";
            Status.Text="A geração acontece fora da reprodução da grade. Sem PLAY automático.";
            _session=new TtsDialogueManualSession(plan);
            var audio=await _generate(plan.GuestWork,ApiKey.Password);
            _session.SetRenderedGuestAudio(audio);
            GuestStateText.Text="✓ ÁUDIO PRONTO · "+audio.Duration.ToString(@"mm\:ss")+
                " · clique PLAY MANUAL quando terminar de chamar o convidado.";
            PlayButton.IsEnabled=true;
            Status.Text="Resposta preparada. A voz só tocará por comando do locutor.";
        }
        catch(Exception ex) when(ex is InvalidOperationException or
            IOException or UnauthorizedAccessException or HttpRequestException)
        {
            _session=null;
            GuestStateText.Text="! ÁUDIO NÃO DISPONÍVEL · "+ex.Message;
            Status.Text="Nenhum áudio foi disparado.";
        }
        finally { GenerateButton.IsEnabled=true; }
    }

    private void ImportAudio_Click(object sender,RoutedEventArgs e)
    {
        try
        {
            var plan=PrepareScript();
            var picker=new OpenFileDialog
            {
                Title="Escolher resposta TTS já gerada (teste off-air)",
                Filter="Áudio|*.wav;*.mp3"
            };
            if(picker.ShowDialog(this)!=true)return;
            if(MessageBox.Show(this,
                "Confirme que ESTE ARQUIVO corresponde exatamente à resposta escrita na tela. "+
                "O programa não consegue verificar o conteúdo da voz importada.\n\n"+
                Path.GetFileName(picker.FileName),
                "Conferir resposta importada",MessageBoxButton.YesNo,
                MessageBoxImage.Warning)!=MessageBoxResult.Yes)return;
            var length=_probe(picker.FileName);
            var audio=TtsReadyAudio.FromVerifiedOutput(plan.GuestWork,
                Path.GetFullPath(picker.FileName),length,DateTimeOffset.Now);
            var session=new TtsDialogueManualSession(plan);
            session.SetRenderedGuestAudio(audio);
            StopPreview();
            _session=session;
            PlayButton.IsEnabled=true;
            GuestStateText.Text="✓ ARQUIVO PRONTO · "+length.ToString(@"mm\:ss")+
                " · reproduz somente após PLAY MANUAL.";
            Status.Text="Áudio importado para ensaio no dispositivo padrão do Windows.";
        }
        catch(Exception ex) when(ex is InvalidDataException or
            IOException or InvalidOperationException or UnauthorizedAccessException or
            ArgumentException)
        {
            GuestStateText.Text="! Não foi possível preparar: "+ex.Message;
        }
    }

    private void Play_Click(object sender,RoutedEventArgs e)
    {
        try
        {
            if(_session is null) return;
            if(MessageBox.Show(this,
                "TESTE OFF-AIR: a resposta sairá na saída padrão do Windows, NÃO " +
                "necessariamente na pré-escuta configurada do Catarina. " +
                "Confirme que essa saída NÃO está ligada ao transmissor/AR antes de continuar.",
                "Confirmar reprodução local",
                MessageBoxButton.YesNo,MessageBoxImage.Warning) != MessageBoxResult.Yes)
                return;
            var audio=_session.RequestPlayByOperator();
            PlayButton.IsEnabled=false;
            DoneButton.IsEnabled=false;
            StopButton.IsEnabled=true;
            GuestStateText.Text="▶ PLAY solicitado pelo locutor · pré-escuta Windows";
            _player.Open(new Uri(audio.Path,UriKind.Absolute));
        }
        catch(Exception ex) when(ex is InvalidOperationException or
            IOException or UriFormatException)
        {
            StopButton.IsEnabled=false;
            GuestStateText.Text="! PLAY não iniciado: "+ex.Message;
        }
    }

    private void OnOpened()
    {
        if(_session?.State!=TtsDialogueManualState.PlayRequested)return;
        try
        {
            _session.PlaybackStartedByAr();
            _player.Play();
            GuestStateText.Text="● REPRODUZINDO · pré-escuta no dispositivo Windows (não AR)";
        }
        catch(Exception ex)
        {
            OnFailed(ex);
        }
    }

    private void OnEnded()
    {
        if(_session?.State!=TtsDialogueManualState.GuestOnAir)return;
        _session.PlaybackEndedByAr(true);
        StopButton.IsEnabled=false;
        DoneButton.IsEnabled=true;
        GuestStateText.Text="✓ RESPOSTA CONCLUÍDA · sua vez de falar novamente!";
        Status.Text="Leia o retorno ao vivo. Depois clique RETORNO LIDO.";
    }

    private void OnFailed(Exception? exception)
    {
        if(_session?.State==TtsDialogueManualState.PlayRequested)
            _session.RequestFailed();
        else if(_session?.State==TtsDialogueManualState.GuestOnAir)
            _session.PlaybackEndedByAr(false);
        _player.Stop();
        StopButton.IsEnabled=false;
        PlayButton.IsEnabled=_session?.State==TtsDialogueManualState.ReadyForManualPlay;
        GuestStateText.Text="! Erro de reprodução: "+(exception?.Message ?? "dispositivo não disponível");
    }

    private void Stop_Click(object sender,RoutedEventArgs e)
    {
        StopPreview();
        GuestStateText.Text="■ Resposta interrompida pelo operador; retorno automático bloqueado.";
    }

    private void StopPreview()
    {
        _player.Stop();
        if(_session?.State==TtsDialogueManualState.PlayRequested)
            _session.RequestFailed();
        else if(_session?.State==TtsDialogueManualState.GuestOnAir)
            _session.PlaybackEndedByAr(false);
        StopButton.IsEnabled=false;
        PlayButton.IsEnabled=_session?.State==TtsDialogueManualState.ReadyForManualPlay;
    }

    private void Done_Click(object sender,RoutedEventArgs e)
    {
        if(_session?.State!=TtsDialogueManualState.AwaitingPresenterReturn)return;
        _session.MarkReturnReadByOperator();
        DoneButton.IsEnabled=false;
        PlayButton.IsEnabled=false;
        Status.Text="✓ Diálogo encerrado manualmente. Nenhum próximo item foi disparado.";
    }
}
