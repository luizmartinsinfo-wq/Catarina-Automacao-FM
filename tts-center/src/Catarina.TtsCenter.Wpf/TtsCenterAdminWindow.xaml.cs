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

    private void ShowSection(string section)
    {
        _section = section;
        _selectedId = null;
        _newItem = false;
        SectionTitle.Text = section switch
        {
            "voices" => "Locutores",
            "programs" => "Programas",
            _ => "Prompts e falas"
        };
        _editors.Clear();
        EditorForm.Children.Clear();
        EditorTitle.Text = "Selecione um cadastro";
        EditorHint.Text = "As informações aparecem aqui em campos de edição organizados.";
        RefreshRows();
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
                new ItemRow(p.Id, p.Name, "Locutor: " + p.DefaultVoiceId)),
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

        if (_section == "voices")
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
                                 _selectedId is not null;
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
            var id = Field("id");
            if (id.Length == 0 || !System.Text.RegularExpressions.Regex.IsMatch(
                    id, @"^[a-zA-Z][a-zA-Z0-9_-]{1,50}$"))
                throw new InvalidDataException("Código deve ter 2 a 51 caracteres, sem espaços.");

            var c = TtsProductionCatalogue.ImportJson(
                TtsProductionCatalogue.ExportJson(_snapshot.Catalogue));
            if (_section == "voices")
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
                var p = new TtsProgramProfile(id, Field("name"), Field("voice"),
                    Field("identity"), Field("description"));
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
