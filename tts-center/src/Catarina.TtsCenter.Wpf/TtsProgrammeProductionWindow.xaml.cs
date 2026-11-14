using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.ComponentModel;
using System.IO;
using System.Net.Http;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using Catarina.TtsCenter;

namespace Catarina.TtsCenter.Wpf;

/// <summary>
/// Text-first programme production in a separate, OFF-AIR window.
/// The native playlist is not changed. Dragging a completed audio file
/// requests FileDrop; the native grade must explicitly accept that drop.
/// </summary>
public partial class TtsProgrammeProductionWindow : Window
{
    private sealed record DeliveryOption(string Label,TtsEditionDelivery Value);
    private sealed record TextModelOption(string Label,string Model);

    private sealed class ProductionBlock : INotifyPropertyChanged
    {
        public event PropertyChangedEventHandler? PropertyChanged;
        public TtsSpeechPreset Preset { get; }
        public string Code { get; }
        public string Title { get; }
        public TtsEditorialEdition Edition { get; private set; }
        public string StateLabel => Edition.Phase switch
        {
            TtsEditionPhase.WaitingForLiveFacts=>"DINÂMICO · aguarda dados do AR/relógio",
            TtsEditionPhase.WaitingForText=>"AGUARDANDO TEXTO",
            TtsEditionPhase.TextNeedsReview=>"TEXTO GERADO · REVISAR",
            TtsEditionPhase.ReadyForPresenter=>"TEXTO PRONTO PARA LEITURA",
            TtsEditionPhase.TextApproved=>"TEXTO APROVADO · FALTA VOZ",
            TtsEditionPhase.GeneratingVoice=>"GERANDO VOZ",
            TtsEditionPhase.AudioReady=>"ÁUDIO PRONTO · "+Edition.Audio?.Duration.ToString(@"mm\:ss"),
            _=>"FALHA · "+Edition.Error
        };

        public ProductionBlock(TtsSpeechPreset preset,string code,
            string title,TtsEditorialEdition edition)
        {
            Preset=preset;
            Code=code;
            Title=title;
            Edition=edition;
        }

        public void Replace(TtsEditorialEdition edition)
        {
            Edition=edition;
            PropertyChanged?.Invoke(this,new PropertyChangedEventArgs(nameof(StateLabel)));
        }
    }

    private readonly TtsProductionCatalogue _catalogue;
    private readonly Action<TtsProductionWorkOrder> _openNative;
    private readonly Func<TtsProductionWorkOrder,Task<TtsReadyAudio>> _generateVoice;
    private readonly Func<TtsEditorialEdition,TtsSpeechPreset,string> _publish;
    private readonly TtsEditorialEditionStore _store=new();
    private readonly TtsVoicePerformanceStore _voiceStyles=new();
    private readonly ObservableCollection<ProductionBlock> _blocks=[];
    private readonly MediaPlayer _preview=new();
    private readonly CancellationTokenSource _closeToken=new();
    private readonly Dictionary<string,string> _blockNotes=new(StringComparer.Ordinal);
    private bool _initializing;
    private bool _loading;
    private bool _busy;
    private Point _dragStart;

    public TtsProgrammeProductionWindow(TtsProductionCatalogue catalogue,
        Action<TtsProductionWorkOrder> openNative,
        Func<TtsProductionWorkOrder,Task<TtsReadyAudio>> generateVoice,
        Func<TtsEditorialEdition,TtsSpeechPreset,string> publish)
    {
        InitializeComponent();
        _catalogue=catalogue??throw new ArgumentNullException(nameof(catalogue));
        // These are ephemeral production helpers. They are NOT silently
        // published as executable recipes to the persistent catalogue.
        foreach(var program in _catalogue.Programs)
        {
            var helpers=new[]{TtsFreeSpeechPreset.ForProgram(program)}
                .Concat(TtsFreeSpeechPreset.ProductionSlots(program));
            foreach(var helper in helpers)
                if(!_catalogue.Presets.Any(p=>p.Id==helper.Id))
                    _catalogue.Presets.Add(helper);
        }
        _openNative=openNative??throw new ArgumentNullException(nameof(openNative));
        _generateVoice=generateVoice??throw new ArgumentNullException(nameof(generateVoice));
        _publish=publish??throw new ArgumentNullException(nameof(publish));
        _initializing=true;
        BlocksList.ItemsSource=_blocks;
        ProgramPicker.ItemsSource=_catalogue.Programs.OrderBy(x=>x.Name).ToArray();
        DeliveryPicker.ItemsSource=new[]
        {
            new DeliveryOption("Somente texto · locutor ao vivo",
                TtsEditionDelivery.LivePresenterText),
            new DeliveryOption("Revisar texto e depois gerar voz",
                TtsEditionDelivery.ReviewThenVoice)
        };
        DeliveryPicker.SelectedIndex=1;
        TextModelPicker.ItemsSource=new[]
        {
            new TextModelOption("MÁXIMA · GPT-6 Astra","gpt-6-astra"),
            new TextModelOption("ALTA · GPT-6.1 Sol","gpt-6.1-sol"),
            new TextModelOption("ECONÔMICA · GPT-4.1 mini","gpt-4.1-mini")
        };
        TextModelPicker.SelectedIndex=0;
        _initializing=false;
        if(_catalogue.Programs.Count>0)
            ProgramPicker.SelectedIndex=0;
        _preview.MediaFailed+=(_,args)=>
            Dispatcher.Invoke(()=>Status.Text="Falha na pré-escuta: "+
                args.ErrorException?.Message);
        _preview.MediaEnded+=(_,_)=>Dispatcher.Invoke(()=>
            Status.Text="Pré-escuta concluída. O retorno ao ar não é automático.");
        Closed+=(_,_)=>
        {
            _closeToken.Cancel();
            _preview.Stop();
            _preview.Close();
            _closeToken.Dispose();
        };
    }

    private TtsProgramProfile? SelectedProgram =>
        ProgramPicker.SelectedItem as TtsProgramProfile;

    private ProductionBlock? SelectedBlock =>
        BlocksList.SelectedItem as ProductionBlock;

    private void ProgramPicker_SelectionChanged(object sender,SelectionChangedEventArgs e)
    {
        if(_initializing)return;
        _blocks.Clear();
        var program=SelectedProgram;
        PresetPicker.ItemsSource=program is null
            ? Array.Empty<TtsSpeechPreset>()
            : _catalogue.Presets.Where(p=>p.ProgramId==program.Id)
                .OrderBy(p=>p.Id==TtsFreeSpeechPreset.ForProgram(program).Id?0:1)
                .ThenBy(p=>p.Name).ToArray();
        PresetPicker.SelectedIndex=0;
        RunIdBox.Text=DateTime.Now.ToString("yyyy-MM-dd")+"/"+
            (program?.Id??"programa");
        BatchStatus.Text="Para começar sem cadastro, clique FALA LIVRE. "+
            "Texto e voz não exigem hora certa nem comando da grade.";
        DisplaySelected();
    }

    private static bool NeedsLiveFacts(TtsSpeechPreset preset) =>
        preset.Kind is SpeechKind.Clock or SpeechKind.BeforeMusic or
            SpeechKind.AfterMusic or SpeechKind.MusicRecap ||
        TtsScriptVariables.NeedsLiveResolution(preset.VariableTemplate);

    private ProductionBlock AddBlock(TtsSpeechPreset preset)
    {
        var program=SelectedProgram ??
            throw new InvalidOperationException("Selecione um programa.");
        var mode=(DeliveryPicker.SelectedItem as DeliveryOption)?.Value ??
            TtsEditionDelivery.ReviewThenVoice;
        var run=RunIdBox.Text.Trim();
        if(run.Length<3 || run.Length>120)
            throw new InvalidDataException("Informe a edição e data do programa.");
        var source=TtsFreeSpeechPreset.IsProductionHelper(preset)
            ? null
            : _catalogue.Recipes.FirstOrDefault(r=>
                r.PresetId.Equals(preset.Id,StringComparison.OrdinalIgnoreCase));
        var code=source?.Code??CommandCode.ForPreset(preset.Id);
        var localCatalogue=TtsProductionCatalogue.ImportJson(
            TtsProductionCatalogue.ExportJson(_catalogue));
        if(source is null)
            localCatalogue.Recipes.Add(new TtsProductionRecipe(
                "manual_"+preset.Id,program.Id,preset.Id,code,preset.Name,
                TtsRecipeTrigger.Manual,
                NeedsLiveFacts(preset)
                    ? TtsRecipeContent.NextConfirmedSong
                    : TtsRecipeContent.OpenAiCurrentResearch,
                mode==TtsEditionDelivery.LivePresenterText
                    ? TtsRecipeOutput.ScriptOnly
                    : TtsRecipeOutput.ScriptAndVoice));
        // Every occurrence is unique. Reusing the command does not reuse
        // yesterday's speech or another block's generated audio.
        var blockId="fala-"+(_blocks.Count+1).ToString("000")+
            "-"+Guid.NewGuid().ToString("N")[..8];
        var plan=TtsProgrammeBatchPlanner.Build(localCatalogue,
            program.Id,run,[new TtsProgramBlockAssignment(blockId,code)],mode);
        var edition=plan.Editions.Single();
        if(NeedsLiveFacts(preset) &&
           edition.Phase!=TtsEditionPhase.WaitingForLiveFacts)
            edition=edition with {Phase=TtsEditionPhase.WaitingForLiveFacts};
        var loaded=_store.Read(edition.EditionId);
        if(loaded is not null)
            edition=loaded;
        _store.Save(edition);
        var row=new ProductionBlock(preset,code,
            (_blocks.Count+1).ToString("00")+" · "+preset.Name,edition);
        _blocks.Add(row);
        BlocksList.SelectedItem=row;
        return row;
    }

    private void AddFreeSpeech_Click(object sender,RoutedEventArgs e)
    {
        if(_busy)return;
        var program=SelectedProgram;
        if(program is null)
        {
            Status.Text="Escolha primeiro o programa.";
            return;
        }
        try
        {
            DeliveryPicker.SelectedIndex=1;
            var preset=_catalogue.Presets.Single(p=>
                p.Id==TtsFreeSpeechPreset.ForProgram(program).Id);
            AddBlock(preset);
            Status.Text="FALA LIVRE criada. Escreva sua orientação e clique "+
                "GERAR TEXTO E VOZ, ou cole um roteiro e aprove.";
        }
        catch(Exception ex) when(ex is InvalidOperationException or
            InvalidDataException or IOException)
        {
            Status.Text="Não foi possível criar fala livre: "+ex.Message;
        }
    }

    private void AddBlock_Click(object sender,RoutedEventArgs e)
    {
        if(_busy)return;
        try
        {
            if(PresetPicker.SelectedItem is not TtsSpeechPreset preset)
                throw new InvalidOperationException("Selecione uma fala.");
            AddBlock(preset);
            Status.Text="Bloco adicionado. Você pode gerar texto, revisar ou inserir outra fala.";
        }
        catch(Exception ex) when(ex is InvalidOperationException or
            InvalidDataException or IOException)
        {
            Status.Text="Não foi possível adicionar: "+ex.Message;
        }
    }

    private void RemoveSelected_Click(object sender,RoutedEventArgs e)
    {
        if(_busy || SelectedBlock is not ProductionBlock block)
        {
            Status.Text="Selecione uma fala para excluir.";
            return;
        }
        if(MessageBox.Show(this,
            "Remover apenas esta fala da edição?\n"+
            block.Title+" ("+block.Code+")\n\n"+
            "O comando reutilizável e o áudio original não serão apagados. "+
            "O registro da fala será arquivado para recuperação.",
            "Excluir fala da edição",
            MessageBoxButton.YesNo,MessageBoxImage.Warning)!=MessageBoxResult.Yes)
            return;
        try
        {
            var index=_blocks.IndexOf(block);
            _store.ArchiveEdition(block.Edition.EditionId);
            _blocks.Remove(block);
            BlocksList.SelectedIndex=Math.Min(index,_blocks.Count-1);
            BatchStatus.Text=_blocks.Count+" fala(s) nesta edição.";
            Status.Text="Fala excluída da edição. O comando permanece no acervo.";
        }
        catch(Exception ex) when(ex is IOException or InvalidDataException or
            UnauthorizedAccessException or InvalidOperationException)
        {
            Status.Text="A exclusão não foi concluída: "+ex.Message;
        }
    }

    private void AddEntire_Click(object sender,RoutedEventArgs e)
    {
        if(_busy)return;
        var program=SelectedProgram;
        if(program is null)return;
        var presets=_catalogue.Presets.Where(p=>p.ProgramId==program.Id &&
            p.Id!=TtsFreeSpeechPreset.ForProgram(program).Id &&
            !NeedsLiveFacts(p))
            .OrderBy(p=>p.Name).ToArray();
        if(presets.Length==0)
        {
            Status.Text="Cadastre primeiro as falas deste programa em PROGRAMAS E PROMPTS.";
            return;
        }
        if(_blocks.Count>0 && MessageBox.Show(this,
            "Adicionar novamente as "+presets.Length+
            " falas? Cada uma terá uma nova ocorrência nesta edição.",
            "Montar programa",MessageBoxButton.YesNo,MessageBoxImage.Question)
            !=MessageBoxResult.Yes)return;
        foreach(var preset in presets)AddBlock(preset);
        BatchStatus.Text=_blocks.Count+
            " falas no programa. Comandos dinâmicos ficam aguardando dados reais.";
    }

    private void LoadSaved_Click(object sender,RoutedEventArgs e)
    {
        if(_busy)return;
        var program=SelectedProgram;
        if(program is null)return;
        var run=RunIdBox.Text.Trim();
        try
        {
            var saved=_store.ReadProgramme(program.Id,run);
            if(saved.Count==0)
            {
                BatchStatus.Text="Não há falas salvas para esta edição.";
                return;
            }
            if(_blocks.Count>0 && MessageBox.Show(this,
                "Substituir apenas a lista desta janela pelos "+
                saved.Count+" blocos salvos? Nenhum arquivo de áudio será apagado.",
                "Reabrir programa",MessageBoxButton.YesNo,
                MessageBoxImage.Question)!=MessageBoxResult.Yes)return;
            _blocks.Clear();
            int missing=0;
            foreach(var item in saved)
            {
                var preset=_catalogue.Recipes
                    .Where(r=>r.Code.Equals(item.RecipeCode,
                        StringComparison.OrdinalIgnoreCase))
                    .Select(r=>_catalogue.Presets.FirstOrDefault(p=>p.Id==r.PresetId))
                    .FirstOrDefault(p=>p is not null)
                    ??_catalogue.Presets.FirstOrDefault(p=>
                        CommandCode.ForPreset(p.Id).Equals(item.RecipeCode,
                            StringComparison.OrdinalIgnoreCase));
                if(preset is null || preset.ProgramId!=program.Id)
                {
                    missing++;
                    continue;
                }
                _blocks.Add(new ProductionBlock(preset,item.RecipeCode,
                    (_blocks.Count+1).ToString("00")+" · "+preset.Name,item));
            }
            BlocksList.SelectedIndex=0;
            BatchStatus.Text=_blocks.Count+" falas recuperadas; "+
                missing+" códigos não encontrados no cadastro atual.";
        }
        catch(Exception ex) when(ex is InvalidOperationException or
            InvalidDataException or IOException or UnauthorizedAccessException)
        {
            BatchStatus.Text="Falha ao reabrir: "+ex.Message+
                ". Os registros originais foram preservados.";
        }
    }

    private void BlocksList_SelectionChanged(object sender,SelectionChangedEventArgs e)
    {
        DisplaySelected();
        if(SelectedBlock is {Edition.Phase:TtsEditionPhase.WaitingForLiveFacts})
            Status.Text="HORA CERTA / DADOS AO VIVO: este comando depende "+
                "do instante real de reprodução e não é produzido aqui. "+
                "Para escrever, aprovar e gerar voz agora, clique "+
                "+ FALA LIVRE ou selecione um dos 6 blocos do programa.";
    }

    private void DisplaySelected()
    {
        _loading=true;
        try
        {
            var block=SelectedBlock;
            SelectedTitle.Text=block?.Title??"Selecione uma fala";
            SelectedInfo.Text=block is null?"Nenhum bloco selecionado.":
                block.Code+" · "+_catalogue.Voices.FirstOrDefault(v=>
                    v.Id==block.Preset.VoiceId)?.StageName+" · "+block.StateLabel;
            var savedStyles=block is null?Array.Empty<TtsVoicePerformanceProfile>():
                _voiceStyles.ForVoice(block.Preset.VoiceId,
                    block.Edition.ProgramId).ToArray();
            VoiceStylePicker.ItemsSource=
                new[]{new TtsVoicePerformanceProfile("","",
                    "Padrão do cadastro","",null)}.Concat(savedStyles).ToArray();
            VoiceStylePicker.SelectedItem=
                ((IEnumerable<TtsVoicePerformanceProfile>)VoiceStylePicker.ItemsSource)
                    .FirstOrDefault(x=>x.Id==(block?.Edition.VoiceStyleId??"")) ??
                ((IEnumerable<TtsVoicePerformanceProfile>)VoiceStylePicker.ItemsSource)
                    .First();
            ScriptBox.Text=block?.Edition.Script??"";
            NotesBox.Text=block?.Edition.OperatorNotes??"";
            SourcesText.Text=block?.Edition.Sources is {Count:>0} citations
                ? "FONTES: "+string.Join(" · ",
                    citations.Take(4).Select(x=>x.Title+" "+x.Url))
                : "Fontes: nenhuma nesta edição.";
            AudioDragText.Text=block?.Edition.IsReadyToPlay==true
                ? "✓ ÁUDIO PRONTO · ARRASTE DAQUI PARA A GRADE"
                : "Áudio ainda não preparado ou texto pendente de aprovação";
        }
        finally {_loading=false;}
    }

    private void Update(ProductionBlock block,TtsEditorialEdition edition,
        bool refreshEditor=true)
    {
        _store.Save(edition);
        block.Replace(edition);
        if(ReferenceEquals(block,SelectedBlock))
        {
            if(refreshEditor) DisplaySelected();
            else
            {
                SelectedInfo.Text=block.Code+" · "+block.StateLabel;
                AudioDragText.Text=edition.IsReadyToPlay
                    ? "✓ ÁUDIO PRONTO · ARRASTE DAQUI PARA A GRADE"
                    : "Áudio ainda não preparado ou texto pendente de aprovação";
                SourcesText.Text=edition.Sources is {Count:>0} sources
                    ? "FONTES: "+string.Join(" · ",
                        sources.Take(4).Select(x=>x.Title+" "+x.Url))
                    : "Fontes: nenhuma nesta edição.";
            }
        }
    }

    private void VoiceStylePicker_SelectionChanged(
        object sender,SelectionChangedEventArgs e)
    {
        if(_loading || _busy || SelectedBlock is not ProductionBlock block)
            return;
        var id=(VoiceStylePicker.SelectedItem as TtsVoicePerformanceProfile)?.Id;
        if(string.IsNullOrWhiteSpace(id))id=null;
        if(string.Equals(id,block.Edition.VoiceStyleId,StringComparison.Ordinal))
            return;
        try
        {
            var previous=block.Edition;
            // Style changes invalidate approval/audio. Preserve any edited
            // script in review state until the operator regenerates it.
            var next=previous with
            {
                VoiceStyleId=id,ApprovedScriptHash=null,
                Audio=null,AudioSha256=null,
                Phase=previous.DependsOnLiveData
                    ? TtsEditionPhase.WaitingForLiveFacts
                    : string.IsNullOrWhiteSpace(previous.Script)
                        ? TtsEditionPhase.WaitingForText
                        : TtsEditionPhase.TextNeedsReview
            };
            Update(block,next,refreshEditor:false);
            Status.Text="Estilo alterado. Gere ou revise o texto e aprove novamente.";
        }
        catch(Exception ex) when(ex is IOException or InvalidDataException or
            UnauthorizedAccessException)
        {
            Status.Text="Não foi possível aplicar o estilo: "+ex.Message;
        }
    }

    private TtsVoicePerformanceProfile? CurrentStyle(ProductionBlock block)
    {
        if(string.IsNullOrWhiteSpace(block.Edition.VoiceStyleId))return null;
        var matching=_voiceStyles.ForVoice(block.Preset.VoiceId,
            block.Edition.ProgramId).FirstOrDefault(x=>
                x.Id==block.Edition.VoiceStyleId);
        if(matching is null)
            throw new InvalidDataException("O estilo selecionado não existe "+
                "mais para este programa. Selecione outro estilo.");
        return matching;
    }

    private TtsProductionWorkOrder ApplyStyleToVoice(
        ProductionBlock block,TtsProductionWorkOrder work)
    {
        var style=CurrentStyle(block);
        if(style is null)return work;
        var direction=work.DeliveryInstruction+"\nESTILO '"+style.Name+
            "': "+style.Direction;
        var fingerprint=Convert.ToHexString(SHA256.HashData(
            Encoding.UTF8.GetBytes(work.IdempotencyKey+"|"+
                style.Id+"|"+style.Direction)));
        return work with
        {
            DeliveryInstruction=direction,
            IdempotencyKey=fingerprint
        };
    }

    private void ScriptBox_TextChanged(object sender,TextChangedEventArgs e)
    {
        if(_loading || SelectedBlock is not ProductionBlock block)return;
        try
        {
            var newText=ScriptBox.Text;
            if(string.Equals(newText,block.Edition.Script,StringComparison.Ordinal))
                return;
            var edited=string.IsNullOrWhiteSpace(newText)
                ? block.Edition with
                {
                    Script=null,ScriptHash=null,ApprovedScriptHash=null,
                    Audio=null,AudioSha256=null,Sources=null,
                    Phase=TtsEditionPhase.WaitingForText
                }
                : TtsEditorialWorkflow.SetGeneratedOrEditedText(
                    block.Edition,newText);
            Update(block,edited,refreshEditor:false);
            Status.Text="Texto editado. Aprovação anterior e áudio antigo invalidados.";
        }
        catch(InvalidDataException)
        {
            Status.Text="Texto vazio, longo demais ou com campos não resolvidos.";
        }
        catch(InvalidOperationException ex)
        {
            Status.Text=ex.Message;
        }
    }

    private void NotesBox_TextChanged(object sender,TextChangedEventArgs e)
    {
        if(_loading || SelectedBlock is not ProductionBlock block)return;
        if(NotesBox.Text.Length>12000)
        {
            Status.Text="Orientações muito longas (limite 12 mil caracteres).";
            return;
        }
        var updated=block.Edition with
        {
            OperatorNotes=NotesBox.Text,
            Audio=null,
            ApprovedScriptHash=null,
            Sources=null,
            AudioSha256=null,
            Phase=block.Edition.DependsOnLiveData
                ? TtsEditionPhase.WaitingForLiveFacts
                : TtsEditionPhase.WaitingForText
        };
        Update(block,updated,refreshEditor:false);
    }

    private void SetBusy(bool busy)
    {
        _busy=busy;
        ProgramPicker.IsEnabled=!busy;
        RunIdBox.IsEnabled=!busy;
        DeliveryPicker.IsEnabled=!busy;
        PresetPicker.IsEnabled=!busy;
        TextModelPicker.IsEnabled=!busy;
        VoiceStylePicker.IsEnabled=!busy;
        ScriptBox.IsReadOnly=busy;
        NotesBox.IsReadOnly=busy;
    }

    private async Task GenerateTextForAsync(ProductionBlock block)
    {
        if(block.Edition.Phase==TtsEditionPhase.WaitingForLiveFacts)
        {
            throw new InvalidOperationException(
                "Esta fala usa hora, temperatura ou músicas no AR. "+
                "Aguarde o adaptador de dados reais no momento de execução.");
        }
        var program=_catalogue.Programs.Single(p=>p.Id==block.Edition.ProgramId);
        var preset=block.Preset;
        var style=CurrentStyle(block);
        var notes=block.Edition.OperatorNotes??"";
        if(style is not null)
            preset=preset with
            {
                ScriptPrompt=preset.ScriptPrompt+
                    "\nMODO DE APRESENTAÇÃO '"+style.Name+
                    "': "+style.Direction
            };
        var expectedPhase=block.Edition.Phase;
        string text;
        IReadOnlyList<TtsEditionSource> sources=[];
        if(preset.ScriptSource==ScriptSource.FixedText)
        {
            text=preset.FixedSpeech??throw new InvalidDataException("Texto fixo ausente.");
        }
        else if(preset.ScriptSource==ScriptSource.TemplateWithVariables)
        {
            text=TtsScriptVariables.ResolveStatic(
                preset.VariableTemplate??"",program.Name,DateTimeOffset.Now);
        }
        else
        {
            var model=(TextModelPicker.SelectedItem as TextModelOption)?.Model
                ?? "gpt-6-astra";
            var draft=await TtsOpenAiProgrammeTextService.GenerateAsync(
                program,preset,notes,DateTimeOffset.Now,
                _closeToken.Token,model);
            text=draft.Speech;
            sources=draft.Sources.Select(s=>new TtsEditionSource(s.Title,s.Url))
                .ToArray();
        }
        if(!string.Equals(block.Edition.OperatorNotes??"",notes,
            StringComparison.Ordinal) || block.Edition.Phase!=expectedPhase)
            throw new InvalidOperationException(
                "Orientações ou texto mudaram durante a geração. "+
                "O resultado antigo não será usado.");
        var revised=TtsEditorialWorkflow.SetGeneratedOrEditedText(
            block.Edition,text) with {Sources=sources};
        Update(block,revised);
    }

    private async void OneClickVoice_Click(object sender,RoutedEventArgs e)
    {
        if(_busy || SelectedBlock is not ProductionBlock block)return;
        if(!TtsFreeSpeechPreset.MayUseOneClickVoice(
            block.Preset,block.Edition))
        {
            Status.Text="Geração direta de texto e voz está disponível "+
                "para FALA LIVRE e modelos editoriais simples. "+
                "Hora certa, notícias e músicas dependem de dados reais.";
            return;
        }
        // Changing the topic/notes invalidates an old script. A one-click
        // request must regenerate it rather than approve stale material.
        if(block.Edition.IsReadyToPlay)
        {
            Status.Text="Este áudio já está pronto. Use OUVIR (TESTE) "+
                "ou arraste o arquivo para a grade.";
            return;
        }
        var hasScript=!string.IsNullOrWhiteSpace(block.Edition.Script) &&
            block.Edition.Phase is (TtsEditionPhase.TextNeedsReview or
                TtsEditionPhase.TextApproved);
        if(MessageBox.Show(this,
            (hasScript
              ? "Usar o texto que está no editor, aprovar e gerar voz sem outra confirmação?"
              : "Gerar uma fala inédita pela OpenAI, aprovar automaticamente e gerar voz Google?")+
            "\n\nA geração utiliza créditos das APIs e o resultado deverá "+
            "ser ouvido antes de ir ao ar.",
            "FALA LIVRE · Produção rápida",
            MessageBoxButton.YesNo,MessageBoxImage.Question)!=MessageBoxResult.Yes)
            return;
        SetBusy(true);
        try
        {
            if(!hasScript)
            {
                Status.Text="FALA LIVRE: criando texto de rádio...";
                await GenerateTextForAsync(block);
            }
            if(block.Edition.Phase==TtsEditionPhase.TextNeedsReview)
            {
                var approved=TtsEditorialWorkflow.ApproveText(block.Edition);
                Update(block,approved);
            }
            if(block.Edition.Phase!=TtsEditionPhase.TextApproved)
                throw new InvalidOperationException(
                    "O texto não está pronto para gerar voz. "+
                    "Confira o roteiro no editor.");
            Status.Text="Texto aprovado; gerando áudio com o Google...";
            await GenerateVoiceForAsync(block);
            Status.Text="Áudio gerado e salvo! Clique OUVIR (TESTE) "+
                "antes de arrastar para a grade.";
        }
        catch(OperationCanceledException)
        {
            Status.Text="Produção cancelada. A fala foi preservada.";
        }
        catch(Exception ex) when(ex is IOException or InvalidDataException or
            InvalidOperationException or HttpRequestException or TimeoutException)
        {
            Status.Text="Produção rápida interrompida: "+ex.Message;
        }
        finally{SetBusy(false);}
    }

    private async void GenerateText_Click(object sender,RoutedEventArgs e)
    {
        if(_busy || SelectedBlock is not ProductionBlock block)return;
        SetBusy(true);
        try
        {
            Status.Text="OpenAI preparando o texto do quadro...";
            await GenerateTextForAsync(block);
            Status.Text="Texto preparado. Revise e clique APROVAR TEXTO.";
        }
        catch(OperationCanceledException) {Status.Text="Geração cancelada."; }
        catch(Exception ex) when(ex is IOException or InvalidDataException or
            InvalidOperationException or HttpRequestException or TimeoutException)
        {
            Status.Text="Não foi possível gerar: "+ex.Message;
        }
        finally{SetBusy(false);}
    }

    private async void GenerateAll_Click(object sender,RoutedEventArgs e)
    {
        if(_busy || _blocks.Count==0)return;
        var available=_blocks.Where(b=>b.Edition.Phase!=TtsEditionPhase.WaitingForLiveFacts)
            .ToArray();
        if(available.Length==0)
        {
            BatchStatus.Text="Todas as falas dependem de informações dinâmicas.";
            return;
        }
        if(MessageBox.Show(this,"Preparar "+available.Length+
            " textos pela OpenAI? Cada fala pode consumir uma chamada da API.",
            "Gerar textos do programa",MessageBoxButton.YesNo,MessageBoxImage.Question)
            !=MessageBoxResult.Yes)return;
        SetBusy(true);
        int success=0,failed=0;
        try
        {
            foreach(var block in available)
            {
                BatchStatus.Text="Gerando texto "+(success+failed+1)+"/"+
                    available.Length+" · "+block.Preset.Name;
                try{await GenerateTextForAsync(block);success++;}
                catch(Exception ex) when(ex is IOException or InvalidDataException or
                    InvalidOperationException or HttpRequestException or TimeoutException)
                {
                    failed++;
                    Update(block,block.Edition with
                    {
                        Phase=TtsEditionPhase.Failed,Error=ex.Message,
                        Audio=null,ApprovedScriptHash=null
                    });
                }
            }
            BatchStatus.Text=success+" textos preparados para revisão; "+
                failed+" falharam. Os dinâmicos não foram pré-gerados.";
        }
        catch(OperationCanceledException)
        {
            BatchStatus.Text="Geração cancelada. Blocos já salvos permanecem disponíveis.";
        }
        finally{SetBusy(false);}
    }

    private void Approve_Click(object sender,RoutedEventArgs e)
    {
        if(_busy || SelectedBlock is not ProductionBlock block)return;
        try
        {
            var approved=TtsEditorialWorkflow.ApproveText(block.Edition);
            Update(block,approved);
            Status.Text=approved.IsReadyToRead
                ? "Texto aprovado para leitura ao vivo. Não será gerada voz."
                : "Texto aprovado. Agora pode solicitar a voz Google.";
        }
        catch(InvalidOperationException ex){Status.Text=ex.Message;}
    }

    private async Task GenerateVoiceForAsync(ProductionBlock block)
    {
        var stage=TtsEditorialWorkflow.StartVoice(block.Edition);
        Update(block,stage);
        try
        {
            var plan=ApplyStyleToVoice(block,
                TtsProductionPlanner.Plan(_catalogue,new TtsProductionRequest(
                    block.Preset.Id,
                    stage.ProgramRunId+"|"+stage.BlockId,
                    TtsTrigger.Manual,
                    DateTimeOffset.Now,
                    ManualEditedScript:stage.Script)));
            if(!string.Equals(plan.Provider,"Google",
                StringComparison.OrdinalIgnoreCase))
                throw new InvalidOperationException(
                    "Esta rotina usa "+plan.Provider+
                    ". A geração em lote Google ainda não suporta esse provedor.");
            var audio=await _generateVoice(plan);
            if(!string.Equals(audio.Command,plan.Command,
                StringComparison.OrdinalIgnoreCase) ||
               !string.Equals(audio.IdempotencyKey,plan.IdempotencyKey,
                    StringComparison.Ordinal))
                throw new InvalidDataException(
                    "O Google devolveu áudio de outra versão do roteiro.");
            if(block.Edition.Phase!=TtsEditionPhase.GeneratingVoice ||
               block.Edition.ScriptHash!=stage.ScriptHash ||
               block.Edition.ApprovedScriptHash!=stage.ApprovedScriptHash)
                throw new InvalidOperationException(
                    "O roteiro mudou durante a geração da voz. "+
                    "O áudio antigo foi descartado.");
            var complete=TtsEditorialWorkflow.FinishVoice(
                block.Edition,audio,stage.ApprovedScriptHash!);
            Update(block,complete);
        }
        catch
        {
            if(block.Edition.Phase==TtsEditionPhase.GeneratingVoice &&
               block.Edition.ScriptHash==stage.ScriptHash)
                Update(block,block.Edition with
                {
                    Audio=null,AudioSha256=null,
                    Phase=TtsEditionPhase.TextApproved
                });
            throw;
        }
    }

    private async void GenerateVoice_Click(object sender,RoutedEventArgs e)
    {
        if(_busy || SelectedBlock is not ProductionBlock block)return;
        SetBusy(true);
        try
        {
            Status.Text="Solicitando voz ao Google AI Studio...";
            await GenerateVoiceForAsync(block);
            Status.Text="Áudio pronto e salvo. Ouça antes de arrastar para a grade.";
        }
        catch(Exception ex) when(ex is IOException or InvalidDataException or
            InvalidOperationException or HttpRequestException or TimeoutException)
        {
            Status.Text="Falha na produção da voz: "+ex.Message;
        }
        finally{SetBusy(false);}
    }

    private async void GenerateAllVoice_Click(object sender,RoutedEventArgs e)
    {
        if(_busy)return;
        var ready=_blocks.Where(b=>
            b.Edition.Phase==TtsEditionPhase.TextApproved).ToArray();
        if(ready.Length==0)
        {
            BatchStatus.Text="Aprove os textos das falas antes de gerar as vozes.";
            return;
        }
        if(MessageBox.Show(this,"Gerar "+ready.Length+
            " vozes Google agora? Haverá consumo da API.",
            "Gerar vozes do programa",MessageBoxButton.YesNo,MessageBoxImage.Question)
            !=MessageBoxResult.Yes)return;
        SetBusy(true);
        int succeeded=0,failed=0;
        try
        {
            foreach(var block in ready)
            {
                BatchStatus.Text="Gerando voz "+(succeeded+failed+1)+"/"+
                    ready.Length+" · "+block.Preset.Name;
                try{await GenerateVoiceForAsync(block);succeeded++;}
                catch(Exception ex) when(ex is IOException or InvalidDataException or
                    InvalidOperationException or HttpRequestException or TimeoutException)
                {
                    failed++;
                    Status.Text=block.Preset.Name+": "+ex.Message;
                }
            }
            BatchStatus.Text=succeeded+" áudios validados; "+failed+
                " falhas. Os textos aprovados foram preservados.";
        }
        catch(OperationCanceledException)
        {
            BatchStatus.Text="Geração cancelada. Áudios já gerados foram preservados.";
        }
        finally{SetBusy(false);}
    }

    private void CopyText_Click(object sender,RoutedEventArgs e)
    {
        var edition=SelectedBlock?.Edition;
        if(edition?.Script is not {Length:>0} ||
           edition.ScriptHash!=edition.ApprovedScriptHash)
        {
            Status.Text="Revise e aprove o texto antes de copiar para leitura.";
            return;
        }
        Clipboard.SetText(edition.Script);
        Status.Text="Roteiro aprovado copiado para leitura do locutor ao vivo.";
    }

    private void PublishToAcervo_Click(object sender,RoutedEventArgs e)
    {
        if(_busy || SelectedBlock is not ProductionBlock block)
            return;
        var edition=block.Edition;
        if(edition.DependsOnLiveData)
        {
            Status.Text="Comando dinâmico: precisa dos dados reais e do gerador "+
                "automático da grade, não pode virar texto fixo.";
            return;
        }
        if(string.IsNullOrWhiteSpace(edition.Script) ||
           edition.ScriptHash!=edition.ApprovedScriptHash ||
           edition.Delivery==TtsEditionDelivery.LivePresenterText)
        {
            Status.Text="Aprove o texto no modo de voz antes de publicar "+
                "a fala fixa no acervo de reprodução.";
            return;
        }
        if(!string.IsNullOrWhiteSpace(edition.PublishedRecipeCode))
        {
            Status.Text="Esta versão já foi publicada como "+
                edition.PublishedRecipeCode+". Para alterar, revise "+
                "a publicação na Central de Rotinas.";
            return;
        }
        if(MessageBox.Show(this,
            "Publicar esta fala como comando FIXO da grade?\n"+
            "O texto aprovado será reutilizado nas próximas inserções. "+
            "Para falar algo diferente a cada execução, use a rotina "+
            "automática dinâmica, ainda em homologação.",
            "Publicar comando no acervo",
            MessageBoxButton.YesNo,MessageBoxImage.Question)!=MessageBoxResult.Yes)
            return;
        try
        {
            var code=_publish(edition,block.Preset);
            Update(block,edition with {PublishedRecipeCode=code});
            Status.Text="Comando publicado: "+code+
                ". Ele aparecerá no Acervo após retornar ao Estúdio.";
        }
        catch(Exception ex) when(ex is InvalidDataException or IOException or
            InvalidOperationException or UnauthorizedAccessException or
            ArgumentException)
        {
            Status.Text="Não foi possível publicar: "+ex.Message;
        }
    }

    private void Prompter_Click(object sender,RoutedEventArgs e)
    {
        var block=SelectedBlock;
        if(block is null ||
           block.Edition.ScriptHash!=block.Edition.ApprovedScriptHash ||
           string.IsNullOrWhiteSpace(block.Edition.Script))
        {
            Status.Text="Aprove o texto antes de abri-lo para locução ao vivo.";
            return;
        }
        var reader=new TtsLiveTextWindow(_store,
            block.Edition.EditionId,block.Title) {Owner=this};
        reader.Show();
    }

    private void Native_Click(object sender,RoutedEventArgs e)
    {
        if(SelectedBlock is not ProductionBlock block ||
           block.Edition.ScriptHash!=block.Edition.ApprovedScriptHash ||
           block.Edition.Script is null)
        {
            Status.Text="Aprove o roteiro antes de abrir o Estúdio TTS.";
            return;
        }
        try
        {
            var stage=block.Edition;
            var work=ApplyStyleToVoice(block,
                TtsProductionPlanner.Plan(_catalogue,
                    new TtsProductionRequest(block.Preset.Id,
                        stage.ProgramRunId+"|"+stage.BlockId,TtsTrigger.Manual,
                        DateTimeOffset.Now,ManualEditedScript:stage.Script)));
            _openNative(work);
            Status.Text="Texto aprovado aberto no Estúdio TTS nativo. "+
                "A inserção depende da confirmação no Estúdio.";
        }
        catch(Exception ex) when(ex is InvalidOperationException or
            InvalidDataException or IOException)
        {
            Status.Text="Não foi possível abrir no Estúdio: "+ex.Message;
        }
    }

    private void Listen_Click(object sender,RoutedEventArgs e)
    {
        var audio=SelectedBlock?.Edition.Audio;
        if(SelectedBlock?.Edition.IsReadyToPlay!=true ||
           audio is null || !File.Exists(audio.Path))
        {
            Status.Text="Gere e valide a voz antes de ouvir.";
            return;
        }
        if(MessageBox.Show(this,
            "O áudio será ouvido na SAÍDA PADRÃO DO WINDOWS. "+
            "Confirme que essa saída NÃO está ligada ao AR/transmissor.",
            "Pré-escuta fora do ar",
            MessageBoxButton.YesNo,MessageBoxImage.Warning)!=MessageBoxResult.Yes)
            return;
        _preview.Stop();
        _preview.Open(new Uri(audio.Path,UriKind.Absolute));
        _preview.Play();
        Status.Text="Pré-escuta no Windows. Não é a saída AR do Catarina.";
    }

    private void Stop_Click(object sender,RoutedEventArgs e)
    {
        _preview.Stop();
        Status.Text="Pré-escuta interrompida.";
    }

    private void AudioDrag_MouseDown(object sender,MouseButtonEventArgs e)
    {
        _dragStart=e.GetPosition(AudioDragArea);
    }

    private void AudioDrag_MouseMove(object sender,MouseEventArgs e)
    {
        if(e.LeftButton!=MouseButtonState.Pressed ||
           SelectedBlock?.Edition is not {IsReadyToPlay:true,Audio: { } audio} ||
           !File.Exists(audio.Path))return;
        var at=e.GetPosition(AudioDragArea);
        if(Math.Abs(at.X-_dragStart.X)<SystemParameters.MinimumHorizontalDragDistance &&
           Math.Abs(at.Y-_dragStart.Y)<SystemParameters.MinimumVerticalDragDistance)
            return;
        // Native grade must explicitly accept FileDrop; do not synthesize
        // a playlist entry, or report successful insertion here.
        var payload=new DataObject(DataFormats.FileDrop,new[]{audio.Path});
        DragDrop.DoDragDrop(AudioDragArea,payload,DragDropEffects.Copy);
        Status.Text="Arquivo oferecido por arrastar/soltar. "+
            "Confira na grade se foi realmente aceito.";
    }
}
