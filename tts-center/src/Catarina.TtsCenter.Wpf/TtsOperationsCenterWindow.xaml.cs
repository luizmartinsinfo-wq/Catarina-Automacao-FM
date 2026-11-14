using System;
using System.Collections.Generic;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using System.IO;
using System.Collections.ObjectModel;
using System.Windows;
using System.Windows.Controls;
using Catarina.TtsCenter;

namespace Catarina.TtsCenter.Wpf;

/// <summary>
/// Dashboard is strictly read-only with respect to the playlist, TXT and AR.
/// Shows configured recipes, not fictitious "ready" audio. Real readiness is
/// reported only by verified media in the appropriate operator/monitor view.
/// </summary>
public partial class TtsOperationsCenterWindow : Window
{
    public sealed record ProgramOption(string Id,string Name);
    public sealed record RecipeRow(
        TtsProductionRecipe Recipe,string Title,string Subtitle,
        string Code,string State);

    private TtsProductionCatalogue _catalogue;
    private readonly Func<TtsProductionCatalogue> _reload;
    private readonly Action _manual;
    private readonly Action _acervo;
    private readonly Action _dialogue;
    private readonly Action _live;
    private readonly Action _monitor;
    private readonly Action _settings;
    private readonly Action _styles;
    private readonly Action _keys;

    private readonly ObservableCollection<RecipeRow> _visible=[];
    private readonly List<RecipeRow> _all=[];
    private bool _refreshing;

    public TtsOperationsCenterWindow(
        TtsProductionCatalogue catalogue,Action manual,
        Action acervo,Action dialogue,Action live,Action monitor,
        Action settings,Action styles,Action keys,
        Func<TtsProductionCatalogue> reload)
    {
        InitializeComponent();
        _catalogue=catalogue ?? throw new ArgumentNullException(nameof(catalogue));
        _reload=reload??throw new ArgumentNullException(nameof(reload));
        _manual=manual??throw new ArgumentNullException(nameof(manual));
        _acervo=acervo??throw new ArgumentNullException(nameof(acervo));
        _dialogue=dialogue??throw new ArgumentNullException(nameof(dialogue));
        _live=live??throw new ArgumentNullException(nameof(live));
        _monitor=monitor??throw new ArgumentNullException(nameof(monitor));
        _settings=settings??throw new ArgumentNullException(nameof(settings));
        _styles=styles??throw new ArgumentNullException(nameof(styles));
        _keys=keys??throw new ArgumentNullException(nameof(keys));
        RecipeList.ItemsSource=_visible;
        RefreshCatalogue();
    }

    private void RefreshCatalogue()
    {
        _refreshing=true;
        try
        {
            var currentId=(RecipeList.SelectedItem as RecipeRow)?.Recipe.Id;
            var filterId=(ProgramFilter.SelectedItem as ProgramOption)?.Id??"*";
            var now=DateTimeOffset.Now;
            NowLabel.Text=now.ToString("dd/MM/yyyy · HH:mm");
            var recipes=_catalogue.Recipes??[];
            var programmes=_catalogue.Programs??[];
            ProgramFilter.ItemsSource=
                new[]{new ProgramOption("*","Todos os programas")}
                    .Concat(programmes.OrderBy(x=>x.Name)
                        .Select(x=>new ProgramOption(x.Id,x.Name))).ToArray();
            ProgramFilter.SelectedItem=
                ((IEnumerable<ProgramOption>)ProgramFilter.ItemsSource)
                    .FirstOrDefault(x=>x.Id==filterId) ??
                ((IEnumerable<ProgramOption>)ProgramFilter.ItemsSource).First();

            _all.Clear();
            foreach(var recipe in recipes.OrderBy(r=>
                programmes.FirstOrDefault(p=>p.Id==r.ProgramId)?.Name??r.ProgramId)
                    .ThenBy(r=>r.Hour).ThenBy(r=>r.Minute).ThenBy(r=>r.Title))
            {
                var program=programmes.FirstOrDefault(p=>
                    string.Equals(p.Id,recipe.ProgramId,StringComparison.OrdinalIgnoreCase));
                var preset=_catalogue.Presets.FirstOrDefault(p=>
                    string.Equals(p.Id,recipe.PresetId,StringComparison.OrdinalIgnoreCase));
                var voice=_catalogue.Voices.FirstOrDefault(v=>v.Id==preset?.VoiceId);
                var state=recipe.Enabled
                    ? recipe.IsLiveDynamic ? "DINÂMICO" : "CONFIGURADO"
                    : "DESATIVADO";
                var secondary=(program?.Name??recipe.ProgramId)+"  ·  "+
                    (voice?.StageName??"Locutor a definir")+
                    "  ·  "+TriggerLabel(recipe);
                _all.Add(new RecipeRow(recipe,recipe.Title,secondary,
                    recipe.Code,state));
            }
            TotalCount.Text=recipes.Count.ToString();
            EnabledCount.Text=recipes.Count(x=>x.Enabled).ToString();
            DisabledCount.Text=recipes.Count(x=>!x.Enabled).ToString();
            DialogueCount.Text=(_catalogue.Dialogues?.Count??0).ToString();
            _refreshing=false;
            ApplyFilter(currentId);
            Footer.Text="Catálogo carregado. A habilitação da rotina não inicia nem modifica o AR.";
        }
        finally { _refreshing=false; }
    }

    private void ApplyFilter(string? selectionId=null)
    {
        if(_refreshing)return;
        var program=(ProgramFilter.SelectedItem as ProgramOption)?.Id??"*";
        var q=(SearchBox.Text??"").Trim();
        selectionId??=(RecipeList.SelectedItem as RecipeRow)?.Recipe.Id;
        _visible.Clear();
        foreach(var row in _all.Where(r=>
            (program=="*" || r.Recipe.ProgramId==program) &&
            (q.Length==0 ||
             r.Title.Contains(q,StringComparison.OrdinalIgnoreCase) ||
             r.Code.Contains(q,StringComparison.OrdinalIgnoreCase) ||
             r.Subtitle.Contains(q,StringComparison.OrdinalIgnoreCase))))
            _visible.Add(row);
        RecipeList.SelectedItem=_visible.FirstOrDefault(r=>r.Recipe.Id==selectionId)
            ??_visible.FirstOrDefault();
        if(RecipeList.SelectedItem is null) ClearDetails();
    }

    private void SearchBox_TextChanged(object sender,TextChangedEventArgs e) =>
        ApplyFilter();

    private void ProgramFilter_SelectionChanged(
        object sender,SelectionChangedEventArgs e) => ApplyFilter();

    private void RecipeList_SelectionChanged(
        object sender,SelectionChangedEventArgs e)
    {
        if(RecipeList.SelectedItem is not RecipeRow row)
        {
            ClearDetails();
            return;
        }
        var recipe=row.Recipe;
        var program=_catalogue.Programs.FirstOrDefault(p=>
            string.Equals(p.Id,recipe.ProgramId,StringComparison.OrdinalIgnoreCase));
        var preset=_catalogue.Presets.FirstOrDefault(p=>
            string.Equals(p.Id,recipe.PresetId,StringComparison.OrdinalIgnoreCase));
        var voice=_catalogue.Voices.FirstOrDefault(v=>v.Id==preset?.VoiceId);
        SelectedTitle.Text=recipe.Title;
        SelectedCode.Text=recipe.Code;
        SelectedVoice.Text=(program?.Name??recipe.ProgramId)+"  /  "+
            (voice?.StageName??"Locutor não cadastrado");
        SelectedSchedule.Text=TriggerLabel(recipe);
        SelectedWorkflow.Text=SourceLabel(recipe.Content)+" → "+OutputLabel(recipe.Output);
        SelectedStatus.Text=recipe.Enabled
            ? "Rotina habilitada no cadastro. A execução automática real "+
              "depende da integração com a grade e dos testes no Windows. "+
              "Nenhum áudio será disparado por esta tela."
            : "Rotina desativada. Configure e habilite em "+
              "PROGRAMAS, VOZES E ROTINAS quando estiver validada.";
    }

    private void ClearDetails()
    {
        SelectedTitle.Text="Selecione um quadro";
        SelectedCode.Text="@TTS_...";
        SelectedVoice.Text="—";
        SelectedSchedule.Text="—";
        SelectedWorkflow.Text="—";
        SelectedStatus.Text="Nenhum quadro selecionado.";
    }

    private static string TriggerLabel(TtsProductionRecipe recipe) =>
        recipe.Trigger switch
        {
            TtsRecipeTrigger.EveryDay =>
                "Todos os dias · "+recipe.Hour.ToString("00")+":"+
                    recipe.Minute.ToString("00")+
                    " · preparar até "+recipe.PreGenerationMinutes+
                    " min antes",
            TtsRecipeTrigger.PlaylistCode =>
                "Pelo código na grade · no instante real da execução",
            _ => "Produção sob comando do operador"
        };

    private static string SourceLabel(TtsRecipeContent content) =>
        content switch
        {
            TtsRecipeContent.OpenAiCurrentResearch => "Pesquisa + texto OpenAI",
            TtsRecipeContent.OperatorText => "Texto enviado pelo locutor",
            TtsRecipeContent.FixedScript => "Texto fixo cadastrado",
            TtsRecipeContent.CurrentClock => "Relógio real da emissora",
            TtsRecipeContent.NextConfirmedSong => "Próxima música confirmada",
            TtsRecipeContent.CurrentWeather => "Temperatura e condições atuais verificadas",
            TtsRecipeContent.PlayingSong => "Música efetivamente tocando no AR",
            _ => "Fonte não configurada"
        };

    private static string OutputLabel(TtsRecipeOutput output) =>
        output switch
        {
            TtsRecipeOutput.ScriptOnly => "Roteiro para leitura",
            TtsRecipeOutput.ScriptAndVoice => "Roteiro + voz Google TTS",
            _ => "Voz Google TTS"
        };

    private void Manual_Click(object sender,RoutedEventArgs e) => _manual();
    private void Acervo_Click(object sender,RoutedEventArgs e) => _acervo();
    private void Dialogue_Click(object sender,RoutedEventArgs e) => _dialogue();
    private void Live_Click(object sender,RoutedEventArgs e) => _live();
    private void Monitor_Click(object sender,RoutedEventArgs e) => _monitor();
    private void Settings_Click(object sender,RoutedEventArgs e) => _settings();
    private void Styles_Click(object sender,RoutedEventArgs e) => _styles();
    private void Keys_Click(object sender,RoutedEventArgs e) => _keys();
    private void Refresh_Click(object sender,RoutedEventArgs e)
    {
        try
        {
            var updated=_reload();
            _catalogue=updated;
            RefreshCatalogue();
            Footer.Text="Cadastro atualizado sem reiniciar a Central.";
        }
        catch(Exception ex) when(ex is IOException or UnauthorizedAccessException or
            InvalidDataException or InvalidOperationException)
        {
            Footer.Text="Falha ao atualizar: "+ex.Message+
                ". Os dados anteriores foram preservados.";
        }
    }
}
