using System;
using System.Collections.Generic;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using System.IO;
using System.Net.Http;
using System.Diagnostics;
using System.Windows.Documents;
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
    private TtsDialogueScript? _preparedScript;
    private readonly TtsPublishedDialogueStore _publicationStore=new();
    private bool _choosing;
    private long _editVersion;
    private IReadOnlyList<TtsOpenAiSource> _sources=[];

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
        RefreshCredentialIndicators();
    }

    private void RefreshCredentialIndicators()
    {
        try
        {
            ApiConnectionsState.Text=
                (TtsProviderCredentialVault.HasKey("OpenAI")
                    ? "✓ OpenAI texto: configurada"
                    : "⚠ OpenAI texto: configure em AJUSTES → CHAVES IA")+
                "    |    "+
                (TtsProviderCredentialVault.HasKey("Google")
                    ? "✓ Google TTS: configurada"
                    : "⚠ Google TTS: configure em AJUSTES → CHAVES IA");
        }
        catch(InvalidOperationException)
        {
            ApiConnectionsState.Text="Não foi possível consultar as chaves do Windows.";
        }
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
            _sources=[];
            RenderSourceLinks();
            var guest=_catalogue.Presets.FirstOrDefault(p=>p.Id==item.GuestPresetId);
            var voice=_catalogue.Voices.FirstOrDefault(v=>v.Id==guest?.VoiceId);
            GuestLabel.Text="2 · "+(voice?.StageName ?? "CONVIDADO")+" · TTS GRAVADO";
            GuestStyle.Text="Objetivo: "+(guest?.ScriptPrompt ?? "")+
                "\nExemplo de como o convidado responde (não é texto gerado): "+
                (guest?.ExampleSpeech ?? "");
            Status.Text="Escolha PREPARAR TEXTO + VOZ. Você dá PLAY somente depois da chamada ao vivo.";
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
        _editVersion++;
        StopPreview();
        _session=null;
        _preparedScript=null;
        PublishButton.IsEnabled=false;
        GuestStateText.Text="Aguardando preparação do áudio da resposta.";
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
        if(_sources.Count>0)
            facts["FONTES_PESQUISA_OPENAI"]=string.Join("; ",_sources.Select(s=>s.Url));
        // Notes alone are NOT considered verified current weather/news.
        if(!string.IsNullOrWhiteSpace(VerifiedContext.Text) && _sources.Count>0)
            facts["OBSERVACOES_OPERADOR"]=VerifiedContext.Text.Trim();
        var edition="dialogue-"+DateTime.Now.ToString("yyyy-MM-dd")+
                    "-"+d.Id;
        return TtsDialoguePlanner.Prepare(_catalogue,
            new TtsDialogueRequest(d.Id,edition,DateTimeOffset.Now,facts,
                HostOpening.Text,GuestResponse.Text,HostReturn.Text));
    }

    private TtsSpeechPreset SelectedPreset()
    {
        if(DialoguePicker.SelectedItem is not TtsDialogueTemplate dialogue)
            throw new InvalidOperationException("Selecione o quadro.");
        return _catalogue.Presets.Single(x=>string.Equals(x.Id,
            dialogue.GuestPresetId,StringComparison.OrdinalIgnoreCase));
    }

    private void RenderSourceLinks()
    {
        SourceLinks.Inlines.Clear();
        if(_sources.Count==0)return;
        SourceLinks.Inlines.Add(new Run("FONTES CONSULTADAS (confira antes de ir ao ar): "));
        foreach(var src in _sources.Take(5))
        {
            if(!Uri.TryCreate(src.Url,UriKind.Absolute,out var uri))continue;
            var link=new Hyperlink(new Run("["+src.Title+"]"))
            {
                NavigateUri=uri,
                Foreground=System.Windows.Media.Brushes.LightSkyBlue
            };
            link.RequestNavigate+=(_,e)=>
            {
                try
                {
                    Process.Start(new ProcessStartInfo(e.Uri.AbsoluteUri)
                    {
                        UseShellExecute=true
                    });
                }
                catch(System.ComponentModel.Win32Exception)
                {
                    // Browsers are optional in isolated broadcast test machines.
                }
                e.Handled=true;
            };
            SourceLinks.Inlines.Add(link);
            SourceLinks.Inlines.Add(new Run("  "));
        }
    }

    private async Task<bool> GenerateTextAsync()
    {
        if(DialoguePicker.SelectedItem is not TtsDialogueTemplate dialogue)
            return false;
        var version=_editVersion;
        try
        {
            GenerateTextButton.IsEnabled=false;
            GuestStateText.Text="◌ OPENAI PESQUISANDO E ESCREVENDO TEXTO...";
            Status.Text="Pesquisando informações atuais e preparando a resposta para o locutor.";
            var draft=await TtsOpenAiTextService.GenerateAsync(
                dialogue,SelectedPreset(),VerifiedContext.Text);
            if(version!=_editVersion ||
               !ReferenceEquals(DialoguePicker.SelectedItem,dialogue))
            {
                Status.Text="O quadro foi alterado durante a pesquisa. Texto antigo descartado.";
                return false;
            }
            _sources=draft.Sources;
            GuestResponse.Text=draft.Speech;
            RenderSourceLinks();
            GuestStateText.Text="✓ TEXTO OPENAI PRONTO · revise antes de gerar a voz Google.";
            Status.Text="Texto preparado para revisão. Fontes da pesquisa disponíveis abaixo.";
            return true;
        }
        catch(Exception ex) when(ex is InvalidOperationException or InvalidDataException or
            HttpRequestException or TaskCanceledException or System.Text.Json.JsonException)
        {
            GuestStateText.Text="! TEXTO NÃO GERADO · "+ex.Message;
            Status.Text="Nenhuma voz foi gerada, nenhum áudio foi disparado.";
            return false;
        }
        finally
        {
            GenerateTextButton.IsEnabled=true;
            RefreshCredentialIndicators();
        }
    }

    private async void GenerateText_Click(object sender,RoutedEventArgs e)
    {
        await GenerateTextAsync();
    }

    private async void PrepareAll_Click(object sender,RoutedEventArgs e)
    {
        PrepareAllButton.IsEnabled=false;
        try
        {
            if(await GenerateTextAsync())
                await GenerateVoiceAsync();
        }
        finally { PrepareAllButton.IsEnabled=true; }
    }

    private async void Generate_Click(object sender,RoutedEventArgs e)
    {
        await GenerateVoiceAsync();
    }

    private async Task GenerateVoiceAsync()
    {
        var version=_editVersion;
        try
        {
            var plan=PrepareScript();
            GenerateButton.IsEnabled=false;
            PlayButton.IsEnabled=false;
            GuestStateText.Text="◌ GOOGLE GERANDO VOZ · resposta ainda não disponível.";
            Status.Text="Preparando áudio sem tocar na grade. O PLAY continua manual.";
            var pending=new TtsDialogueManualSession(plan);
            var audio=await _generate(plan.GuestWork,"");
            if(version!=_editVersion)
            {
                Status.Text="O roteiro foi alterado durante a geração. Áudio antigo descartado.";
                GuestStateText.Text="! RESPOSTA ALTERADA · gere novamente antes do PLAY.";
                return;
            }
            pending.SetRenderedGuestAudio(audio);
            _session=pending;
            _preparedScript=plan;
            PublishButton.IsEnabled=true;
            GuestStateText.Text="✓ ÁUDIO GOOGLE PRONTO · "+audio.Duration.ToString(@"mm\:ss")+
                " · confira o roteiro e clique PUBLICAR PARA O LOCUTOR.";
            Status.Text="Áudio pronto na PRODUÇÃO, ainda não enviado ao painel do locutor.";
        }
        catch(Exception ex) when(ex is InvalidOperationException or
            IOException or UnauthorizedAccessException or HttpRequestException)
        {
            _session=null;
            _preparedScript=null;
            PublishButton.IsEnabled=false;
            GuestStateText.Text="! VOZ NÃO DISPONÍVEL · "+ex.Message;
            Status.Text="Nenhum áudio foi disparado.";
        }
        finally
        {
            GenerateButton.IsEnabled=true;
            RefreshCredentialIndicators();
        }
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
            _preparedScript=plan;
            PublishButton.IsEnabled=true;
            GuestStateText.Text="✓ ARQUIVO PRONTO · "+length.ToString(@"mm\:ss")+
                " · confira e publique para o painel do locutor.";
            Status.Text="Arquivo importado na produção. Não foi reproduzido.";
        }
        catch(Exception ex) when(ex is InvalidDataException or
            IOException or InvalidOperationException or UnauthorizedAccessException or
            ArgumentException)
        {
            GuestStateText.Text="! Não foi possível preparar: "+ex.Message;
        }
    }

    private void Publish_Click(object sender,RoutedEventArgs e)
    {
        try
        {
            if(_preparedScript is null || _session?.ReadyAudio is not TtsReadyAudio audio)
                throw new InvalidDataException(
                    "Prepare primeiro um áudio válido para esta edição.");
            var current=PrepareScript();
            if(!string.Equals(current.GuestTtsKey,_preparedScript.GuestTtsKey,
                   StringComparison.Ordinal) ||
               !string.Equals(current.PresenterOpening,_preparedScript.PresenterOpening,
                   StringComparison.Ordinal) ||
               !string.Equals(current.PresenterReturn,_preparedScript.PresenterReturn,
                   StringComparison.Ordinal))
                throw new InvalidDataException(
                    "O roteiro mudou. Gere a resposta novamente antes de publicar.");
            var publication=_publicationStore.Publish(_preparedScript,audio);
            GuestStateText.Text="✓ PUBLICADO PARA O LOCUTOR · "+
                publication.Audio.Duration.ToString(@"mm\:ss")+
                " · áudio pronto para PLAY MANUAL no painel separado.";
            Status.Text="A produção terminou. Abra PAINEL DO LOCUTOR e atualize o quadro.";
        }
        catch(Exception ex) when(ex is InvalidOperationException or IOException or
            UnauthorizedAccessException or ArgumentException)
        {
            GuestStateText.Text="! NÃO PUBLICADO · "+ex.Message;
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
