using System;
using System.Collections.Generic;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using Catarina.TtsCenter;

namespace Catarina.TtsCenter.Wpf;

/// <summary>
/// OPERATOR-ONLY VIEW. Cannot generate text/voice, edit the approved script,
/// read API secrets, modify TXT or touch the radio AR playback engine.
/// The MediaPlayer device is the DEFAULT Windows output for OFF-AIR tests.
/// </summary>
public partial class TtsLiveDialogueWindow : Window
{
    private readonly TtsPublishedDialogueStore _store=new();
    private readonly MediaPlayer _player=new();
    private TtsPublishedDialogue? _published;
    private TtsDialogueManualSession? _session;

    public TtsLiveDialogueWindow(TtsProductionCatalogue catalogue)
    {
        InitializeComponent();
        ArgumentNullException.ThrowIfNull(catalogue);
        _player.MediaOpened+=(_,_)=>PlaybackOpened();
        _player.MediaEnded+=(_,_)=>PlaybackEnded();
        _player.MediaFailed+=(_,args)=>PlaybackFailed(args.ErrorException);
        Closed+=(_,_)=>{_player.Stop();_player.Close();};
        DialoguePicker.ItemsSource=catalogue.Dialogues;
        if(catalogue.Dialogues.Count>0)
            DialoguePicker.SelectedIndex=0;
    }

    private void DialoguePicker_SelectionChanged(
        object sender, SelectionChangedEventArgs e) => LoadSelected();

    private void Refresh_Click(object sender,RoutedEventArgs e) => LoadSelected();

    private void LoadSelected()
    {
        HaltCurrent();
        _published=null;
        _session=null;
        PlayButton.IsEnabled=false;
        StopButton.IsEnabled=false;
        DoneButton.IsEnabled=false;
        AudioDuration.Text="--:--";
        GuestText.Text="Aguardando áudio publicado pela Central de Produção.";
        AudioStatus.Text="ÁUDIO NÃO PREPARADO";
        AudioStatus.Foreground=Brushes.White;
        if(DialoguePicker.SelectedItem is not TtsDialogueTemplate selection)
        {
            OpeningText.Text="Selecione o quadro acima.";
            ReturnText.Text="Aguardando.";
            return;
        }
        OpeningLabel.Text="1 · "+selection.PresenterName.ToUpperInvariant()+" · AO VIVO";
        ReturnLabel.Text="3 · "+selection.PresenterName.ToUpperInvariant()+" · RETORNO";
        GuestLabel.Text="2 · CONVIDADO · RESPOSTA GRAVADA";
        OpeningText.Text="Aguardando roteiro publicado.";
        ReturnText.Text="Aguardando roteiro publicado.";
        try
        {
            var published=_store.Load(selection.Id);
            if(published is null)
            {
                Status.Text="Sem edição pronta. Produza e publique este quadro antes de abrir o painel.";
                return;
            }
            // Snapshot verified by media hash+edition identity, never by a
            // status string or filename alone.
            _store.AssertPlayable(published);
            var session=new TtsDialogueManualSession(published.Script);
            session.SetRenderedGuestAudio(published.Audio);
            _published=published;
            _session=session;
            OpeningText.Text=published.Script.PresenterOpening;
            GuestLabel.Text="2 · "+published.Script.Guest.ToUpperInvariant()+" · RESPOSTA TTS";
            GuestText.Text=published.Script.GuestText;
            ReturnText.Text=published.Script.PresenterReturn;
            AudioDuration.Text=published.Audio.Duration.ToString(@"mm\:ss");
            AudioStatus.Text="✓ ÁUDIO PRONTO";
            AudioStatus.Foreground=Brushes.LightGreen;
            PlayButton.IsEnabled=true;
            Status.Text="Leia sua chamada; quando desejar, clique PLAY MANUAL (somente teste Windows).";
        }
        catch(Exception ex) when(ex is InvalidOperationException or IOException or
            UnauthorizedAccessException or ArgumentException or
            System.Text.Json.JsonException)
        {
            AudioStatus.Text="! INDISPONÍVEL";
            AudioStatus.Foreground=Brushes.OrangeRed;
            Status.Text="Esta edição não pode ser executada: "+ex.Message;
        }
    }

    private void Play_Click(object sender,RoutedEventArgs e)
    {
        if(_session is null || _published is null)return;
        if(MessageBox.Show(this,
            "TESTE FORA DO AR: o áudio será reproduzido na saída PADRÃO DO WINDOWS, "+
            "que pode ser diferente da pré-escuta configurada do Catarina. "+
            "Confirma que esta saída NÃO está ligada ao transmissor ou ao AR?",
            "Confirmar PLAY de teste",MessageBoxButton.YesNo,
            MessageBoxImage.Warning)!=MessageBoxResult.Yes) return;
        try
        {
            _store.AssertPlayable(_published);
            var audio=_session.RequestPlayByOperator();
            PlayButton.IsEnabled=false;
            StopButton.IsEnabled=true;
            DoneButton.IsEnabled=false;
            AudioStatus.Text="▶ ABRINDO ÁUDIO";
            _player.Open(new Uri(audio.Path,UriKind.Absolute));
        }
        catch(Exception ex) when(ex is InvalidOperationException or IOException or
            UnauthorizedAccessException or UriFormatException)
        {
            AudioStatus.Text="! FALHA NO PLAY";
            PlayButton.IsEnabled=_session.State==
                TtsDialogueManualState.ReadyForManualPlay;
            StopButton.IsEnabled=false;
            Status.Text="Áudio não iniciado: "+ex.Message;
        }
    }

    private void PlaybackOpened()
    {
        if(_session?.State!=TtsDialogueManualState.PlayRequested)return;
        try
        {
            _session.PlaybackStartedByAr();
            _player.Play();
            AudioStatus.Text="● REPRODUZINDO";
            AudioStatus.Foreground=Brushes.LightSkyBlue;
            Status.Text="Resposta do convidado em reprodução (teste off-air).";
        }
        catch(Exception ex) { PlaybackFailed(ex); }
    }

    private void PlaybackEnded()
    {
        if(_session?.State!=TtsDialogueManualState.GuestOnAir)return;
        _session.PlaybackEndedByAr(true);
        AudioStatus.Text="✓ RESPOSTA CONCLUÍDA";
        AudioStatus.Foreground=Brushes.LightGreen;
        StopButton.IsEnabled=false;
        DoneButton.IsEnabled=true;
        Status.Text="Agora leia o RETORNO AO VIVO e marque RETORNO LIDO.";
    }

    private void PlaybackFailed(Exception? ex)
    {
        _player.Stop();
        if(_session?.State==TtsDialogueManualState.PlayRequested)
            _session.RequestFailed();
        else if(_session?.State==TtsDialogueManualState.GuestOnAir)
            _session.PlaybackEndedByAr(false);
        AudioStatus.Text="! ERRO NO ÁUDIO";
        AudioStatus.Foreground=Brushes.OrangeRed;
        PlayButton.IsEnabled=_session?.State==
            TtsDialogueManualState.ReadyForManualPlay;
        StopButton.IsEnabled=false;
        DoneButton.IsEnabled=false;
        Status.Text="A reprodução não foi concluída: "+
            (ex?.Message??"dispositivo de áudio indisponível");
    }

    private void Stop_Click(object sender,RoutedEventArgs e)
    {
        HaltCurrent();
        AudioStatus.Text="■ INTERROMPIDO";
        AudioStatus.Foreground=Brushes.Orange;
        Status.Text="Reprodução interrompida. Atualize o quadro para preparar um novo disparo.";
    }

    private void HaltCurrent()
    {
        _player.Stop();
        if(_session?.State==TtsDialogueManualState.PlayRequested)
            _session.RequestFailed();
        else if(_session?.State==TtsDialogueManualState.GuestOnAir)
            _session.PlaybackEndedByAr(false);
        StopButton.IsEnabled=false;
        PlayButton.IsEnabled=false;
        DoneButton.IsEnabled=false;
    }

    private void Done_Click(object sender,RoutedEventArgs e)
    {
        if(_session?.State!=TtsDialogueManualState.AwaitingPresenterReturn)return;
        _session.MarkReturnReadByOperator();
        DoneButton.IsEnabled=false;
        PlayButton.IsEnabled=false;
        AudioStatus.Text="✓ FINALIZADO";
        Status.Text="Diálogo encerrado. O próximo áudio só poderá ser disparado manualmente.";
    }
}
