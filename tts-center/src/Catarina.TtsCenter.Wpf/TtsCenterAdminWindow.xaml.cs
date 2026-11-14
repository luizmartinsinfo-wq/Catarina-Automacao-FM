using System;
using System.Collections.Generic;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using System.IO;
using System.Collections.ObjectModel;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using Catarina.TtsCenter;

namespace Catarina.TtsCenter.Wpf;

/// <summary>
/// This isolated administration window has no reference to MainWindow,
/// AR, playlist editor, TXT, or audio transport. The host must provide
/// an actual access policy. Default is READ ONLY and cannot save.
/// </summary>
public partial class TtsCenterAdminWindow : Window
{
    private sealed class DenyEditor : ITtsEditorAuthorization
    {
        public bool CanEditTtsConfiguration => false;
    }
    private sealed record ItemRow(string Id, string Primary, string Secondary);
    private readonly TtsCatalogueRepository _repository;
    private readonly ITtsEditorAuthorization _access;
    private readonly Action<NativeTtsCommandDraft>? _publishFixed;
    private readonly ObservableCollection<ItemRow> _rows = [];
    private readonly Dictionary<string, Control> _editors = [];
    private TtsCatalogueSnapshot _snapshot;
    private string _section = "voices";
    private string? _selectedId;
    private bool _newItem;
    private bool _updatingSelection;

    public TtsCenterAdminWindow(TtsCatalogueRepository repository,
        ITtsEditorAuthorization? authorization = null,
        Action<NativeTtsCommandDraft>? publishFixed = null)
    {
        InitializeComponent();
        _repository = repository ?? throw new ArgumentNullException(nameof(repository));
        _access = authorization ?? new DenyEditor();
        _publishFixed = publishFixed;
        // Invalid storage must fail closed. Do not destroy saved presets.
        _snapshot = _repository.Read();
        RecordsList.ItemsSource = _rows;
        AccessLabel.Text = _access.CanEditTtsConfiguration
            ? "Administração autorizada" : "Modo operação · somente leitura";
        CreateButton.IsEnabled = _access.CanEditTtsConfiguration;
        ImportExamplesButton.IsEnabled = _access.CanEditTtsConfiguration;
        SaveButton.IsEnabled = false;
        RemoveButton.IsEnabled = false;
        StatusText.Text = _snapshot.IsNew
            ? "Exemplos iniciais carregados. Um editor autorizado pode salvar o primeiro catálogo."
            : "Catálogo carregado em modo seguro. O motor da grade não foi alterado.";
        ShowSection("voices");
    }

    private void VoicesButton_Click(object sender, RoutedEventArgs e) => ShowSection("voices");
    private void ProgramsButton_Click(object sender, RoutedEventArgs e) => ShowSection("programs");
    private void PresetsButton_Click(object sender, RoutedEventArgs e) => ShowSection("presets");

    private void ImportExamples_Click(object sender,RoutedEventArgs e)
    {
        if(!_access.CanEditTtsConfiguration) return;
        try
        {
            // The overlay is read-only until this explicit authorized action.
            // All example recipes are DISABLED by default.
            var updated=TtsDialogueCatalogueBootstrap.WithOptionalDemoDialogues(
                _snapshot.Catalogue);
            var newRecipes=updated.Recipes.Count-_snapshot.Catalogue.Recipes.Count;
            var newPresets=updated.Presets.Count-_snapshot.Catalogue.Presets.Count;
            var newPrograms=updated.Programs.Count-_snapshot.Catalogue.Programs.Count;
            if(newRecipes==0 && newPresets==0 && newPrograms==0)
            {
                StatusText.Text="Os modelos disponíveis já constam do catálogo.";
                return;
            }
            var prompt="Importar modelos iniciais sem alterar seus cadastros?"+
                "\n\nProgramas: "+newPrograms+
                "\nFalas: "+newPresets+
                "\nRotinas e códigos: "+newRecipes+
                "\n\nOs modelos de rotinas entram DESATIVADOS. "+
                "Nenhum áudio será gerado ou disparado agora.";
            if(MessageBox.Show(this,prompt,"Importar modelos da Central TTS",
                MessageBoxButton.YesNo,MessageBoxImage.Question)
                !=MessageBoxResult.Yes) return;
            _snapshot=_repository.Save(updated,_snapshot.Revision,_access);
            ShowSection("recipes");
            StatusText.Text="Modelos importados com backup. "+
                "Configure cada rotina antes de habilitá-la.";
        }
        catch(Exception ex) when(ex is IOException or UnauthorizedAccessException or
            InvalidOperationException or ArgumentException or System.Text.Json.JsonException)
        {
            MessageBox.Show(this,ex.Message,
                "Não foi possível importar os modelos",
                MessageBoxButton.OK,MessageBoxImage.Warning);
        }
    }

    private void RecipesButton_Click(object sender, RoutedEventArgs e) => ShowSection("recipes");
    private void GeneralTracksButton_Click(object sender, RoutedEventArgs e) => ShowSection("general-bed");

    private void ShowSection(string section)
    {
        _section = section;
        _selectedId = null;
        _newItem = false;
        SectionTitle.Text = section switch
        {
            "voices" => "Locutores",
            "programs" => "Programas",
            "recipes" => "Rotinas e códigos",
            "general-bed" => "Trilhas gerais",
            _ => "Prompts e falas"
        };
        _editors.Clear();
        EditorForm.Children.Clear();
        EditorTitle.Text = "Selecione um cadastro";
        EditorHint.Text = "As informações aparecem aqui em campos de edição organizados.";
        RefreshRows(section == "general-bed" ? "general" : null);
        if (section == "general-bed")
        {
            _selectedId = "general";
            RenderEditor();
        }
        UpdateButtons();
    }

    private void RefreshRows(string? selectId = null)
    {
        var term = (SearchBox.Text ?? "").Trim();
        var all = _section switch
        {
            "voices" => _snapshot.Catalogue.Voices.Select(v =>
                new ItemRow(v.Id, v.StageName, v.Provider + " · " + v.ProviderVoiceId)),
            "programs" => _snapshot.Catalogue.Programs.Select(p =>
                new ItemRow(p.Id, p.Name, "Locutor: " + p.DefaultVoiceId +
                    (p.Airtime is {Enabled:true} a
                        ? " · " + a.StartHour.ToString("00") + ":" +
                            a.StartMinute.ToString("00") + "–" +
                            a.EndHour.ToString("00") + ":" +
                            a.EndMinute.ToString("00")
                        : " · sem faixa horária definida"))),
            "general-bed" => new[] { new ItemRow("general", "Biblioteca geral",
                "Pasta padrão para programas sem trilha exclusiva") },
            "recipes" => _snapshot.Catalogue.Recipes.Select(r =>
                new ItemRow(r.Id,r.Title,r.Code+" · "+r.Trigger+" · "+
                    (r.Enabled ? "HABILITADO" : "DESATIVADO"))),
            _ => _snapshot.Catalogue.Presets.Select(p =>
                new ItemRow(p.Id, p.Name, p.ProgramId + " · " + p.Kind + " · " +
                    CommandCode.ForPreset(p.Id)))
        };
        _updatingSelection = true;
        try
        {
            _rows.Clear();
            foreach (var row in all.Where(r =>
                r.Primary.Contains(term, StringComparison.OrdinalIgnoreCase) ||
                r.Secondary.Contains(term, StringComparison.OrdinalIgnoreCase) ||
                r.Id.Contains(term, StringComparison.OrdinalIgnoreCase))
                .OrderBy(r => r.Primary, StringComparer.CurrentCultureIgnoreCase))
                _rows.Add(row);
            RecordsList.SelectedItem = selectId is null
                ? null : _rows.FirstOrDefault(x =>
                    x.Id.Equals(selectId, StringComparison.OrdinalIgnoreCase));
        }
        finally { _updatingSelection = false; }
    }

    private void SearchBox_TextChanged(object sender, TextChangedEventArgs e)
    {
        if (_rows is not null && _snapshot is not null) RefreshRows();
    }

    private void RecordsList_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (_updatingSelection || RecordsList.SelectedItem is not ItemRow row) return;
        _newItem = false;
        _selectedId = row.Id;
        RenderEditor();
    }

    private void CreateButton_Click(object sender, RoutedEventArgs e)
    {
        if (!_access.CanEditTtsConfiguration) return;
        _newItem = true;
        _selectedId = null;
        _updatingSelection = true;
        try { RecordsList.SelectedItem = null; }
        finally { _updatingSelection = false; }
        RenderEditor();
    }

    private void RenderEditor()
    {
        EditorForm.Children.Clear();
        _editors.Clear();
        var c = _snapshot.Catalogue;
        var creating = _newItem;
        EditorTitle.Text = creating ? "Novo cadastro" : "Editar " + _selectedId;
        EditorHint.Text = _access.CanEditTtsConfiguration
            ? "Altere os campos e salve. Os prompts são reutilizáveis por execução manual ou agendada."
            : "Este cadastro é protegido. O operador não pode alterar os prompts.";

        if (_section == "general-bed")
        {
            TextField("general_folder", "Pasta geral de trilhas MP3/WAV",
                c.GeneralBackground?.GeneralFolder ?? "");
            TextField("general_volume", "Volume padrão da trilha (0 a 100%)",
                (c.GeneralBackground?.DefaultVolumePercent ?? 18).ToString());
            EditorForm.Children.Add(new TextBlock
            {
                Text = "Cada programa pode usar esta pasta, uma pasta exclusiva ou a própria pasta com fallback geral. O loop encerra junto da locução.",
                Foreground = Brushes.LightGray, TextWrapping = TextWrapping.Wrap,
                Margin = new Thickness(0,8,0,18)
            });
        }
        else if (_section == "recipes")
        {
            var r=c.Recipes.FirstOrDefault(x=>x.Id==_selectedId);
            TextField("id","Identificação interna da rotina",r?.Id??"");
            TextField("name","Nome exibido no acervo",r?.Title??"");
            TextField("code","Código na grade (ex.: @TTS_HOROS_A)",
                r?.Code??"@TTS_");
            ChoiceField("program","Programa",
                c.Programs.Select(x=>x.Id).ToArray(),
                r?.ProgramId??c.Programs.FirstOrDefault()?.Id??"");
            ChoiceField("preset","Prompt e locutor que serão usados",
                c.Presets.Select(x=>x.Id).ToArray(),
                r?.PresetId??c.Presets.FirstOrDefault()?.Id??"");
            ChoiceField("trigger","Como iniciar a rotina",
                Enum.GetNames<TtsRecipeTrigger>(),
                (r?.Trigger??TtsRecipeTrigger.Manual).ToString());
            ChoiceField("content","Origem do texto",
                Enum.GetNames<TtsRecipeContent>(),
                (r?.Content??TtsRecipeContent.OpenAiCurrentResearch).ToString());
            ChoiceField("output","Produzir",
                Enum.GetNames<TtsRecipeOutput>(),
                (r?.Output??TtsRecipeOutput.VoiceOnly).ToString());
            CheckField("enabled","Habilitar rotina (não inicia o AR)",r?.Enabled??false);
            TextField("hour","Hora do programa (0 a 23)",
                (r?.Hour??8).ToString());
            TextField("minute","Minuto do programa (0 a 59)",
                (r?.Minute??0).ToString());
            TextField("pre_minutes","Gerar quantos minutos antes da execução real? (5 ou 10)",
                (r?.PreGenerationMinutes??5).ToString());
            TextField("research","Orientações de pesquisa e conteúdo",
                r?.ResearchInstructions??"",multiline:true);
            TextField("fixed_text","Texto fixo (se escolher FixedScript)",
                r?.FixedText??"",multiline:true);
            AppendVariableHelp();
            EditorForm.Children.Add(new TextBlock
            {
                Text="Os 5 ou 10 minutos são medidos pela previsão REAL da playlist, "+
                     "não pelo horário do bloco TXT. Hora certa, temperatura 'agora' "+
                     "e música tocando exigem conferência de dados no disparo. "+
                     "Este cadastro ainda não conecta o motor AR; homologação pendente.",
                Foreground=Brushes.LightGray,TextWrapping=TextWrapping.Wrap,
                Margin=new Thickness(0,8,0,15)
            });
        }
        else if (_section == "voices")
        {
            var v = c.Voices.FirstOrDefault(v => v.Id == _selectedId);
            TextField("id", "Código interno do locutor", v?.Id ?? "");
            TextField("name", "Nome artístico / nome exibido", v?.StageName ?? "");
            ChoiceField("provider", "Provedor TTS", ["Google", "ElevenLabs", "OpenAI"],
                v?.Provider ?? "Google");
            TextField("voice", "Voz do provedor (ex.: Kore, Iapetus, Charon)",
                v?.ProviderVoiceId ?? "");
            TextField("model", "Modelo de voz", v?.Model ?? "gemini-3.8-flash-tts");
            TextField("persona", "Personalidade, sotaque, ritmo e estilo do locutor",
                v?.VoicePersona ?? "", multiline: true);
            TextField("locale", "Idioma", v?.Locale ?? "pt-BR");
            CheckField("enabled", "Locutor ativo", v?.Enabled ?? true);
        }
        else if (_section == "programs")
        {
            var p = c.Programs.FirstOrDefault(p => p.Id == _selectedId);
            TextField("id", "Código do programa", p?.Id ?? "");
            TextField("name", "Nome do programa", p?.Name ?? "");
            ChoiceField("voice", "Locutor principal",
                c.Voices.Select(v => v.Id).ToArray(), p?.DefaultVoiceId ?? c.Voices.FirstOrDefault()?.Id ?? "");
            TextField("identity", "Identidade, formato e regras do programa",
                p?.ProgramIdentityPrompt ?? "", multiline: true);
            TextField("description", "Descrição adicional", p?.Description ?? "", multiline: true);
            var air = p?.Airtime ?? new TtsProgramAirtime();
            CheckField("air_enabled", "Usar horário de atuação deste programa",air.Enabled);
            TextField("air_start_h","Começa às (hora 0–23)",air.StartHour.ToString());
            TextField("air_start_m","Começa aos (minuto 0–59)",air.StartMinute.ToString());
            TextField("air_end_h","Termina às (hora 0–23; limite exclusivo)",air.EndHour.ToString());
            TextField("air_end_m","Termina aos (minuto 0–59)",air.EndMinute.ToString());
            var bed = p?.Background ?? new TtsProgramBackgroundSettings();
            ChoiceField("bed_source", "Origem da trilha do programa",
                Enum.GetNames<TtsBackgroundSource>(), bed.Source.ToString());
            TextField("bed_folder", "Pasta exclusiva deste programa",
                bed.ProgramFolder);
            ChoiceField("bed_select", "Seleção da trilha: fixa, rodízio ou sorteio",
                Enum.GetNames<TtsBackgroundSelection>(), bed.Selection.ToString());
            TextField("bed_fixed", "Nome do MP3/WAV escolhido (quando modo Fixed)",
                bed.FixedTrackFileName);
            CheckField("bed_loop", "Repetir trilha em loop enquanto houver locução", bed.Loop);
            TextField("bed_volume", "Volume (0 a 100%; -1 = usar padrão geral)",
                bed.VolumePercent.ToString());
            TextField("bed_fade_in", "Fade de entrada (ms)",
                bed.FadeInMilliseconds.ToString());
            TextField("bed_fade_out", "Fade de saída (ms)",
                bed.FadeOutMilliseconds.ToString());
        }
        else
        {
            var p = c.Presets.FirstOrDefault(p => p.Id == _selectedId);
            TextField("id", "Identificador da fala (forma o código @TTS_)", p?.Id ?? "");
            TextField("name", "Nome exibido (ex.: Desanúncio, Abertura)", p?.Name ?? "");
            ChoiceField("program", "Programa",
                c.Programs.Select(x => x.Id).ToArray(), p?.ProgramId ?? c.Programs.FirstOrDefault()?.Id ?? "");
            ChoiceField("voice", "Locutor desta fala",
                c.Voices.Where(v => v.Enabled).Select(v => v.Id).ToArray(),
                p?.VoiceId ?? c.Voices.FirstOrDefault()?.Id ?? "");
            ChoiceField("kind", "Tipo de fala",
                Enum.GetNames<SpeechKind>(), (p?.Kind ?? SpeechKind.Drop).ToString());
            ChoiceField("source", "Fonte do texto",
                Enum.GetNames<ScriptSource>(), (p?.ScriptSource ?? ScriptSource.GenerateFromVerifiedContext).ToString());
            ChoiceField("mode", "Uso permitido",
                Enum.GetNames<AutomationMode>(), (p?.AutomationMode ?? AutomationMode.Both).ToString());
            CheckField("verified", "Exigir informações confirmadas",
                p?.RequiresVerifiedContext ?? true);
            TextField("prompt", "Instrução para escrever a fala",
                p?.ScriptPrompt ?? "", multiline: true);
            TextField("example", "Texto de exemplo (referência, não copiar)",
                p?.ExampleSpeech ?? "", multiline: true);
            TextField("delivery", "Como o locutor deve interpretar a voz",
                p?.TtsDeliveryInstructions ?? "", multiline: true);
            TextField("fixed", "Texto fixo (somente para fonte FixedText)",
                p?.FixedSpeech ?? "", multiline: true);
            TextField("template", "Modelo com variáveis (ex.: {{HORA}})",
                p?.VariableTemplate ?? "", multiline: true);
            AppendVariableHelp();
            if (p is not null)
            {
                EditorForm.Children.Add(new TextBlock
                {
                    Text = "Comando previsto: " + CommandCode.ForPreset(p.Id),
                    FontWeight = FontWeights.SemiBold,
                    Foreground = new SolidColorBrush(Color.FromRgb(103, 221, 190)),
                    Margin = new Thickness(0, 4, 0, 16),
                    TextWrapping = TextWrapping.Wrap
                });
            }
        }
        UpdateButtons();
    }

    private void AppendVariableHelp()
    {
        var container=new StackPanel { Margin=new Thickness(5,8,5,8) };
        foreach(var item in TtsScriptVariables.Available)
        {
            container.Children.Add(new TextBlock
            {
                Text=item.Token+" — "+item.Description+
                    (item.RequiresLiveSource
                        ? " · resolvido perto da execução" : ""),
                Foreground=Brushes.LightGray,
                TextWrapping=TextWrapping.Wrap,
                Margin=new Thickness(2,3,2,3)
            });
        }
        EditorForm.Children.Add(new Expander
        {
            Header="DICAS DE VARIÁVEIS — nomes prontos para usar entre {{ }}",
            Content=container,
            IsExpanded=false,
            Foreground=Brushes.LightGray,
            Margin=new Thickness(0,8,0,10)
        });
    }

    private void TextField(string key, string title, string value, bool multiline = false)
    {
        AddLabel(title);
        var input = new TextBox
        {
            Text = value,
            MinHeight = multiline ? 110 : 36,
            AcceptsReturn = multiline,
            VerticalScrollBarVisibility = multiline ? ScrollBarVisibility.Auto :
                ScrollBarVisibility.Disabled,
            IsReadOnly = !_access.CanEditTtsConfiguration,
            Style = (Style)FindResource("InputBox")
        };
        _editors[key] = input;
        EditorForm.Children.Add(input);
        if (key is "general_folder" or "bed_folder" or "bed_fixed")
        {
            var browse = new Button
            {
                Content = key == "bed_fixed" ? "Escolher arquivo MP3/WAV..." :
                    "Escolher pasta...",
                Margin = new Thickness(0,-9,0,15),
                Padding = new Thickness(12,8,12,8),
                IsEnabled = _access.CanEditTtsConfiguration,
                Background = new SolidColorBrush(Color.FromRgb(42,91,99)),
                Foreground = Brushes.WhiteSmoke
            };
            browse.Click += (_,_) => BrowseBedLocation(key,input);
            EditorForm.Children.Add(browse);
        }
    }

    private void BrowseBedLocation(string key, TextBox destination)
    {
        if (!_access.CanEditTtsConfiguration) return;
        if (key == "bed_fixed")
        {
            var picker = new Microsoft.Win32.OpenFileDialog
            {
                Title = "Selecionar trilha da pasta cadastrada",
                Filter = "Trilhas MP3/WAV|*.mp3;*.wav"
            };
            if (_editors.TryGetValue("bed_folder",out var folder) &&
                folder is TextBox folderInput && Directory.Exists(folderInput.Text))
                picker.InitialDirectory = folderInput.Text;
            if (picker.ShowDialog(this) == true)
                destination.Text = Path.GetFileName(picker.FileName);
        }
        else
        {
            var picker = new Microsoft.Win32.OpenFolderDialog
            {
                Title = key == "general_folder" ?
                    "Selecionar pasta geral de trilhas" :
                    "Selecionar pasta de trilhas deste programa"
            };
            if (Directory.Exists(destination.Text))
                picker.InitialDirectory = destination.Text;
            if (picker.ShowDialog(this) == true)
                destination.Text = picker.FolderName;
        }
    }

    private int IntegerField(string key)
    {
        if (int.TryParse(Field(key),out var value)) return value;
        throw new InvalidDataException("Informe um número válido para "+key);
    }

    private void ChoiceField(string key, string title, IEnumerable<string> choices, string selected)
    {
        AddLabel(title);
        var box = new ComboBox
        {
            Style = (Style)FindResource("InputCombo"),
            IsEnabled = _access.CanEditTtsConfiguration,
            ItemsSource = choices.ToArray()
        };
        box.SelectedItem = selected;
        if (box.SelectedItem is null && box.Items.Count > 0) box.SelectedIndex = 0;
        _editors[key] = box;
        EditorForm.Children.Add(box);
    }

    private void CheckField(string key, string title, bool checkedValue)
    {
        var box = new CheckBox
        {
            Content = title,
            IsChecked = checkedValue,
            IsEnabled = _access.CanEditTtsConfiguration,
            Foreground = Brushes.WhiteSmoke,
            Margin = new Thickness(0, 4, 0, 18)
        };
        _editors[key] = box;
        EditorForm.Children.Add(box);
    }

    private void AddLabel(string title)
    {
        EditorForm.Children.Add(new TextBlock
        {
            Text = title,
            Foreground = Brushes.LightGray,
            FontSize = 12,
            FontWeight = FontWeights.SemiBold,
            TextWrapping = TextWrapping.Wrap
        });
    }

    private string Field(string key) => _editors[key] switch
    {
        TextBox b => b.Text.Trim(),
        ComboBox b => (b.SelectedItem as string ?? "").Trim(),
        _ => ""
    };
    private bool BoolField(string key) =>
        _editors.TryGetValue(key, out var control) &&
        control is CheckBox cb && cb.IsChecked == true;

    private void UpdateButtons()
    {
        var editing = (_selectedId is not null || _newItem) && _editors.Count > 0;
        SaveButton.IsEnabled = _access.CanEditTtsConfiguration && editing;
        RemoveButton.IsEnabled = _access.CanEditTtsConfiguration && !_newItem &&
                                 _selectedId is not null && _section != "general-bed";
        PublishFixedButton.IsEnabled = _access.CanEditTtsConfiguration &&
            _publishFixed is not null && _section == "presets" && !_newItem &&
            _selectedId is not null && _snapshot.Catalogue.Presets.Any(p =>
                string.Equals(p.Id,_selectedId,StringComparison.OrdinalIgnoreCase) &&
                p.ScriptSource == ScriptSource.FixedText &&
                p.AutomationMode != AutomationMode.Manual && !p.RequiresVerifiedContext);
    }

    private void SaveButton_Click(object sender, RoutedEventArgs e)
    {
        if (!_access.CanEditTtsConfiguration ||
            (!_newItem && _selectedId is null)) return;
        try
        {
            var id = _section == "general-bed" ? "general" : Field("id");
            if (_section != "general-bed" &&
                (id.Length == 0 || !System.Text.RegularExpressions.Regex.IsMatch(
                    id, @"^[a-zA-Z][a-zA-Z0-9_-]{1,50}$")))
                throw new InvalidDataException("Código deve ter 2 a 51 caracteres, sem espaços.");

            var c = TtsProductionCatalogue.ImportJson(
                TtsProductionCatalogue.ExportJson(_snapshot.Catalogue));
            if (_section == "general-bed")
            {
                c.GeneralBackground = new TtsGeneralBackgroundSettings(
                    Field("general_folder"),IntegerField("general_volume"));
            }
            else if (_section == "recipes")
            {
                if(!Enum.TryParse<TtsRecipeTrigger>(Field("trigger"),out var trigger) ||
                   !Enum.TryParse<TtsRecipeContent>(Field("content"),out var contentType) ||
                   !Enum.TryParse<TtsRecipeOutput>(Field("output"),out var output))
                    throw new InvalidDataException("Tipo de rotina inválido.");
                var recipe=new TtsProductionRecipe(
                    id,Field("program"),Field("preset"),
                    Field("code").ToUpperInvariant(),Field("name"),
                    trigger,contentType,output,BoolField("enabled"),
                    IntegerField("hour"),IntegerField("minute"),
                    IntegerField("pre_minutes"),Field("research"),Field("fixed_text"));
                if(_selectedId is not null)
                    c.Recipes.RemoveAll(x=>x.Id==_selectedId);
                c.Recipes.Add(recipe);
            }
            else if (_section == "voices")
            {
                var v = new TtsVoiceProfile(id, Field("name"), Field("provider"),
                    Field("voice"), Field("model"), Field("persona"), Field("locale"),
                    BoolField("enabled"));
                if (_selectedId is not null)
                    c.Voices.RemoveAll(x => x.Id == _selectedId);
                c.Voices.Add(v);
            }
            else if (_section == "programs")
            {
                if (!Enum.TryParse<TtsBackgroundSource>(Field("bed_source"), out var source) ||
                    !Enum.TryParse<TtsBackgroundSelection>(Field("bed_select"), out var choice))
                    throw new InvalidDataException("Origem ou tipo de seleção de trilha inválido.");
                var bed = new TtsProgramBackgroundSettings(
                    source, Field("bed_folder"),choice,Field("bed_fixed"),
                    BoolField("bed_loop"),IntegerField("bed_volume"),
                    IntegerField("bed_fade_in"),IntegerField("bed_fade_out"));
                var air=new TtsProgramAirtime(BoolField("air_enabled"),
                    IntegerField("air_start_h"),IntegerField("air_start_m"),
                    IntegerField("air_end_h"),IntegerField("air_end_m"));
                var p = new TtsProgramProfile(id, Field("name"), Field("voice"),
                    Field("identity"), Field("description"),bed,air);
                if (_selectedId is not null)
                    c.Programs.RemoveAll(x => x.Id == _selectedId);
                c.Programs.Add(p);
            }
            else
            {
                if (!Enum.TryParse<SpeechKind>(Field("kind"), out var kind) ||
                    !Enum.TryParse<ScriptSource>(Field("source"), out var source) ||
                    !Enum.TryParse<AutomationMode>(Field("mode"), out var mode))
                    throw new InvalidDataException("Tipo, fonte ou modo inválido.");
                var p = new TtsSpeechPreset(id, Field("program"), Field("name"),
                    kind, Field("voice"), Field("prompt"), Field("delivery"),
                    Field("example"), source, mode, BoolField("verified"),
                    Field("fixed"), Field("template"));
                if (_selectedId is not null)
                    c.Presets.RemoveAll(x => x.Id == _selectedId);
                c.Presets.Add(p);
            }
            _snapshot = _repository.Save(c, _snapshot.Revision, _access);
            _newItem = false;
            _selectedId = id;
            RefreshRows(id);
            RenderEditor();
            StatusText.Text = "Cadastro salvo com segurança. Código/identidade: " + id;
            // The operator should not have to register the same command in
            // two screens. Synchronize only an explicitly enabled native
            // fixed-script playlist recipe; never export research/live data
            // into TtsCommandStore's static text pipeline.
            if(_section=="recipes" && _publishFixed is not null)
            {
                var recipe=_snapshot.Catalogue.Recipes.Single(x=>x.Id==id);
                if(recipe.Enabled &&
                   recipe.Trigger==TtsRecipeTrigger.PlaylistCode &&
                   recipe.Content==TtsRecipeContent.FixedScript &&
                   recipe.Output!=TtsRecipeOutput.ScriptOnly)
                {
                    try
                    {
                        var draft=TtsNativeRecipePublisher.ForEnabledFixedRecipe(
                            _snapshot.Catalogue,id);
                        _publishFixed(draft);
                        StatusText.Text="Rotina salva e comando "+
                            draft.Code+" sincronizado com o motor nativo.";
                    }
                    catch(Exception ex) when(ex is IOException or
                        UnauthorizedAccessException or InvalidDataException or
                        InvalidOperationException or ArgumentException)
                    {
                        StatusText.Text="Rotina SALVA na Central, mas a "+
                            "sincronização do comando nativo NÃO foi confirmada: "+
                            ex.Message+" Confirme o cadastro antes de arrastar.";
                    }
                }
                else if(recipe.Enabled &&
                    recipe.Trigger==TtsRecipeTrigger.PlaylistCode)
                    StatusText.Text="Rotina salva. A geração dinâmica/OpenAI "+
                        "ainda exige o adaptador automático do AR; "+
                        "não foi publicada como texto fixo.";
            }
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or
            InvalidOperationException or ArgumentException or System.Text.Json.JsonException)
        {
            MessageBox.Show(this, ex.Message, "Cadastro TTS não foi salvo",
                MessageBoxButton.OK, MessageBoxImage.Warning);
            StatusText.Text = "Nenhuma alteração gravada: " + ex.Message;
        }
    }

    private void PublishFixedButton_Click(object sender, RoutedEventArgs e)
    {
        if (!_access.CanEditTtsConfiguration || _publishFixed is null ||
            _section != "presets" || _selectedId is null || _newItem) return;
        try
        {
            var draft = NativeTtsCommandDraftFactory.ForFixedRecurringCommand(
                _snapshot.Catalogue, _selectedId);
            if (MessageBox.Show(this,
                "Deseja disponibilizar o comando " + draft.Code +
                " para blocos TXT recorrentes?\n\nSomente o texto FIXO já salvo será usado. " +
                "Alterações ainda não salvas na janela não entram.\n\n" +
                draft.Text,
                "Confirmar TTS recorrente",
                MessageBoxButton.YesNo,MessageBoxImage.Question)
                != MessageBoxResult.Yes) return;
            _publishFixed(draft);
            StatusText.Text = "Comando " + draft.Code +
                " registrado no TTS. Para usá-lo automaticamente, ainda é preciso programá-lo no TXT.";
        }
        catch(Exception ex) when(ex is InvalidOperationException or InvalidDataException or
            IOException or UnauthorizedAccessException or ArgumentException)
        {
            MessageBox.Show(this,ex.Message,"Comando TTS não publicado",
                MessageBoxButton.OK,MessageBoxImage.Warning);
            StatusText.Text = "Comando não publicado: " + ex.Message;
        }
    }

    private void RemoveButton_Click(object sender, RoutedEventArgs e)
    {
        if (!_access.CanEditTtsConfiguration || _selectedId is null) return;
        if (MessageBox.Show(this,
                "Excluir o cadastro " + _selectedId + "? Se outros registros dependerem dele, a operação será recusada.",
                "Confirmar exclusão", MessageBoxButton.YesNo,
                MessageBoxImage.Question) != MessageBoxResult.Yes) return;
        try
        {
            var c = TtsProductionCatalogue.ImportJson(
                TtsProductionCatalogue.ExportJson(_snapshot.Catalogue));
            switch (_section)
            {
                case "voices": c.Voices.RemoveAll(x => x.Id == _selectedId); break;
                case "programs": c.Programs.RemoveAll(x => x.Id == _selectedId); break;
                case "recipes": c.Recipes.RemoveAll(x => x.Id == _selectedId); break;
                case "general-bed": return;
                default: c.Presets.RemoveAll(x => x.Id == _selectedId); break;
            }
            _snapshot = _repository.Save(c, _snapshot.Revision, _access);
            _selectedId = null;
            ShowSection(_section);
            StatusText.Text = "Cadastro excluído; configurações dependentes preservadas.";
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or
            InvalidOperationException or ArgumentException)
        {
            MessageBox.Show(this, ex.Message, "Exclusão não aplicada",
                MessageBoxButton.OK, MessageBoxImage.Warning);
        }
    }
}
