using System.IO;
using System.Text.Json;
using System.Windows;
using System.Windows.Controls;
using Catarina.Native.Models;
using Catarina.Native.Services;
using Microsoft.Win32;

namespace Catarina.Native;

public partial class TtsStudioWindow : Window
{
    private readonly Action<QueueEntry> _insert;
    private readonly Dictionary<string, string> _instructions = new(StringComparer.OrdinalIgnoreCase);
    private string? _generatedFile;
    private bool _loading = true;

    private static string InstructionsFile => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "CatarinaNative", "tts-instructions.json");

    public TtsStudioWindow(Action<QueueEntry> insert)
    {
        InitializeComponent();
        _insert = insert;
        LoadInstructions();
        SetProvider("Google");
        _loading = false;
    }

    private string Provider => (ProviderCombo.SelectedItem as ComboBoxItem)?.Content?.ToString() ?? "Google";

    private void ProviderCombo_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (!_loading) SetProvider(Provider);
    }

    private void SetProvider(string provider)
    {
        ModelCombo.Items.Clear();
        VoiceCombo.ItemsSource = null;
        if (provider == "Google")
        {
            ModelCombo.Items.Add("gemini-3.8-flash-tts");
            ModelCombo.Items.Add("gemini-3.8-flash-lite-tts");
            ModelCombo.SelectedIndex = 0;
            VoiceCombo.ItemsSource = TtsGateway.GoogleVoices.Select(x => new TtsVoice(x, x)).ToArray();
            VoiceCombo.SelectedValue = "Kore";
            LoadVoicesButton.IsEnabled = false;
        }
        else
        {
            ModelCombo.Items.Add("eleven_multilingual_v2");
            ModelCombo.Items.Add("eleven_v4");
            ModelCombo.SelectedIndex = 0;
            LoadVoicesButton.IsEnabled = true;
            TtsStatus.Text = "Busque as vozes ElevenLabs. Neste motor, a direção em texto fica salva como referência; a API utiliza os ajustes próprios da voz.";
        }
        _generatedFile = null;
        AddToQueueButton.IsEnabled = ExportButton.IsEnabled = false;
    }

    private async void LoadVoicesButton_Click(object sender, RoutedEventArgs e)
    {
        if (string.IsNullOrWhiteSpace(ApiKeyBox.Password))
        {
            TtsStatus.Text = "Informe a chave ElevenLabs para consultar seus locutores.";
            return;
        }
        LoadVoicesButton.IsEnabled = false;
        try
        {
            TtsStatus.Text = "Consultando vozes ElevenLabs…";
            var voices = await TtsGateway.ElevenVoicesAsync(ApiKeyBox.Password);
            VoiceCombo.ItemsSource = voices;
            if (voices.Count > 0) VoiceCombo.SelectedIndex = 0;
            TtsStatus.Text = $"{voices.Count} vozes disponíveis carregadas. Selecione o locutor.";
        }
        catch (Exception ex) { TtsStatus.Text = "Falha ao buscar vozes: " + ex.Message; }
        finally { LoadVoicesButton.IsEnabled = true; }
    }

    private async void GenerateButton_Click(object sender, RoutedEventArgs e)
    {
        var model = ModelCombo.Text.Trim();
        var voice = VoiceCombo.SelectedValue?.ToString() ?? "";
        if (model.Length == 0 || voice.Length == 0)
        {
            TtsStatus.Text = "Selecione modelo e locutor antes de gerar.";
            return;
        }
        GenerateButton.IsEnabled = false;
        AddToQueueButton.IsEnabled = ExportButton.IsEnabled = false;
        _generatedFile = null;
        try
        {
            TtsCommandStore.SetSessionKey(Provider, ApiKeyBox.Password);
            TtsStatus.Text = "Gerando voz… aguarde a resposta do provedor.";
            var result = await TtsGateway.GenerateAsync(Provider, ApiKeyBox.Password, model,
                voice, InstructionTextBox.Text, ScriptTextBox.Text);
            _generatedFile = result.Path;
            AddToQueueButton.IsEnabled = ExportButton.IsEnabled = true;
            TtsStatus.Text = result.FromCache
                ? "Áudio já existente no cache. Reutilizado sem nova cobrança de geração."
                : "Áudio gerado e armazenado com sucesso. Pronto para prévia na grade.";
        }
        catch (Exception ex) { TtsStatus.Text = "Não foi possível gerar: " + ex.Message; }
        finally { GenerateButton.IsEnabled = true; }
    }

    private void SessionKeyButton_Click(object sender, RoutedEventArgs e)
    {
        if (string.IsNullOrWhiteSpace(ApiKeyBox.Password))
        {
            TtsStatus.Text = "Informe a chave antes de ativá-la para esta sessão.";
            return;
        }
        TtsCommandStore.SetSessionKey(Provider, ApiKeyBox.Password);
        TtsStatus.Text = $"Chave {Provider} disponível somente enquanto o programa estiver aberto. Não foi gravada.";
    }

    private void VariablesButton_Click(object sender, RoutedEventArgs e) =>
        new TtsVariablesWindow { Owner = this }.ShowDialog();

    private void SaveCommandButton_Click(object sender, RoutedEventArgs e)
    {
        var model = ModelCombo.Text.Trim();
        var voice = VoiceCombo.SelectedValue?.ToString() ?? "";
        var name = AudioNameBox.Text.Trim();
        if (model.Length == 0 || voice.Length == 0 || name.Length == 0 ||
            string.IsNullOrWhiteSpace(ScriptTextBox.Text))
        {
            TtsStatus.Text = "Para salvar um comando, preencha nome, voz, modelo e texto.";
            return;
        }
        var code = TtsCommandStore.MakeCode(name);
        var previous = TtsCommandStore.Load();
        if (previous.ContainsKey(code) && MessageBox.Show(this,
                $"O comando {code} já existe. Substituir o texto e a voz?",
                "Atualizar comando TTS", MessageBoxButton.YesNo, MessageBoxImage.Question) != MessageBoxResult.Yes)
            return;
        try
        {
            TtsCommandStore.Save(new TtsCommand(code, name, Provider, model, voice,
                InstructionTextBox.Text, ScriptTextBox.Text));
            TtsStatus.Text = $"Comando salvo: {code}. Inclua este código em um bloco TXT. Não houve geração nem cobrança.";
        }
        catch (Exception ex) { TtsStatus.Text = "Não foi possível salvar: " + ex.Message; }
    }

    private async void InsertCommandButton_Click(object sender, RoutedEventArgs e)
    {
        var code = TtsCommandStore.MakeCode(AudioNameBox.Text);
        if (!TtsCommandStore.Load().TryGetValue(code, out var command))
        {
            TtsStatus.Text = "Salve o comando com este nome antes de inseri-lo.";
            return;
        }
        try
        {
            TtsStatus.Text = $"Preparando {code} sem duplicar geração já concluída…";
            TtsCommandStore.SetSessionKey(Provider, ApiKeyBox.Password);
            var paths = await TtsCommandStore.PrepareCodesAsync(code, true);
            _insert(new QueueEntry
            {
                Code = command.Code, Kind = "Locução", Title = command.Name,
                Path = paths[code]
            });
            TtsStatus.Text = $"{code} pronto e inserido na grade. Não inicia o PLAY.";
        }
        catch (Exception ex) { TtsStatus.Text = "Não foi possível inserir comando: " + ex.Message; }
    }

    private void AddToQueueButton_Click(object sender, RoutedEventArgs e)
    {
        if (_generatedFile is null || !File.Exists(_generatedFile)) return;
        _insert(new QueueEntry
        {
            Code = "TTS", Kind = "Locução", Path = _generatedFile,
            Title = string.IsNullOrWhiteSpace(AudioNameBox.Text) ? "Locução TTS" : AudioNameBox.Text.Trim()
        });
        TtsStatus.Text = "Locução inserida na fila do estúdio (não começou a tocar).";
    }

    private void ExportButton_Click(object sender, RoutedEventArgs e)
    {
        if (_generatedFile is null || !File.Exists(_generatedFile)) return;
        var ext = Path.GetExtension(_generatedFile);
        var dialog = new SaveFileDialog
        {
            Title = "Salvar locução",
            Filter = ext == ".mp3" ? "Áudio MP3|*.mp3" : "Áudio WAV|*.wav",
            DefaultExt = ext,
            FileName = SanitizeName(AudioNameBox.Text) + ext
        };
        if (dialog.ShowDialog(this) != true) return;
        File.Copy(_generatedFile, dialog.FileName, overwrite: true);
        TtsStatus.Text = "Cópia salva em: " + dialog.FileName;
    }

    private static string SanitizeName(string value)
    {
        var clean = string.Concat((value.Length > 0 ? value : "Locucao_Catarina")
            .Select(c => Path.GetInvalidFileNameChars().Contains(c) ? '_' : c)).Trim();
        return clean.Length > 0 ? clean : "Locucao_Catarina";
    }

    private void SaveInstructionButton_Click(object sender, RoutedEventArgs e)
    {
        var name = InstructionNameBox.Text.Trim();
        if (name.Length == 0) { TtsStatus.Text = "Informe o nome da instrução."; return; }
        _instructions[name] = InstructionTextBox.Text;
        try
        {
            Directory.CreateDirectory(Path.GetDirectoryName(InstructionsFile)!);
            File.WriteAllText(InstructionsFile,
                JsonSerializer.Serialize(_instructions, new JsonSerializerOptions { WriteIndented = true }));
            RefreshInstructions();
            InstructionsCombo.SelectedItem = name;
            TtsStatus.Text = "Instrução salva para próximas locuções.";
        }
        catch (Exception ex) { TtsStatus.Text = "Falha ao salvar instrução: " + ex.Message; }
    }

    private void InstructionsCombo_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (InstructionsCombo.SelectedItem is not string name || !_instructions.TryGetValue(name, out var value)) return;
        InstructionNameBox.Text = name;
        InstructionTextBox.Text = value;
    }

    private void LoadInstructions()
    {
        try
        {
            if (File.Exists(InstructionsFile))
                foreach (var item in JsonSerializer.Deserialize<Dictionary<string, string>>(
                    File.ReadAllText(InstructionsFile)) ?? []) _instructions[item.Key] = item.Value;
        }
        catch { /* damaged presets do not block the studio */ }
        RefreshInstructions();
    }

    private void RefreshInstructions() => InstructionsCombo.ItemsSource = _instructions.Keys.OrderBy(x => x).ToArray();
}
