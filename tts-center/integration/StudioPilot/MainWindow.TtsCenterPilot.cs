// STUDIO PILOT — this file is injected only in an isolated build.
// No playback engine, playlist, queue, TXT, ETA or approved XAML changes.
using System;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using Catarina.Native.Models;
using Catarina.Native.Services;
using System.Linq;
using System.Security.Cryptography;
using System.Text.Json;
using System.Threading.Tasks;
using NAudio.Wave;
using Catarina.TtsCenter;
using Catarina.TtsCenter.Wpf;

namespace Catarina.Native;

public partial class MainWindow
{
    // Experimental single-operator workflow, as requested. Only the Windows
    // account holding the credentials can use the providers. Do NOT use this
    // local pilot authorization as a remotely accessible admin token.
    private sealed class TtsPilotLocalAuthorization : ITtsEditorAuthorization
    {
        public bool CanEditTtsConfiguration => true;
    }

    private void AppendTtsCenterPilotButtons()
    {
        InstallTtsGradeDropHooks();
        if (IntelligentTtsSummaryPanel is null) return;
        // One entry point in the native studio instead of six unrelated
        // buttons crowding the operator's on-air screen.
        var open = new Button
        {
            Content = "✦ CENTRAL DE OPERAÇÕES · TTS",
            Padding = new Thickness(14,11,14,11),
            Margin = new Thickness(4),
            Background = new System.Windows.Media.SolidColorBrush(
                System.Windows.Media.Color.FromRgb(22,105,108)),
            Foreground = System.Windows.Media.Brushes.White,
            FontWeight = FontWeights.SemiBold,
            ToolTip = "Quadros, códigos, locutores e produção TTS. Este botão não altera nem dispara a grade."
        };
        open.Click += (_,_) => OpenTtsOperationsCenter();

        // Replace only the old preset/demo BUTTONS in the intelligent TTS
        // region. The approved Studio XAML and entire AR engine stay intact.
        // Keep the original refrain-preview action already wired by V41.
        var refrain=IntelligentTtsSummaryPanel.Children
            .OfType<Button>()
            .FirstOrDefault(b=>b.Content?.ToString()?.Contains("refrão",
                StringComparison.OrdinalIgnoreCase)==true);
        IntelligentTtsSummaryPanel.Children.Clear();
        var acervo=new TtsAcervoControl
        {
            MinWidth=360,
            Width=740,
            Height=440,
            Margin=new Thickness(4,4,4,10)
        };
        try
        {
            acervo.LoadCatalogue(new TtsCatalogueRepository().Read().Catalogue);
            IntelligentTtsSummaryPanel.Children.Add(acervo);
            // On return from an administration screen, reload the saved
            // recipes; no restart or phantom cached cards.
            this.Activated+=(_,_) =>
            {
                try
                {
                    acervo.LoadCatalogue(
                        new TtsCatalogueRepository().Read().Catalogue);
                }
                catch(Exception ex) when(ex is IOException or InvalidDataException or
                    UnauthorizedAccessException or System.Text.Json.JsonException)
                {
                    SetStatus("Acervo TTS: "+ex.Message,true);
                }
            };
        }
        catch(Exception ex) when(ex is IOException or InvalidDataException or
            UnauthorizedAccessException or System.Text.Json.JsonException)
        {
            IntelligentTtsSummaryPanel.Children.Add(new TextBlock
            {
                Text="ACERVO TTS indisponível: "+ex.Message,
                Foreground=System.Windows.Media.Brushes.Orange,
                TextWrapping=TextWrapping.Wrap,
                Margin=new Thickness(8)
            });
        }
        if(refrain is not null)
            IntelligentTtsSummaryPanel.Children.Add(refrain);
        IntelligentTtsSummaryPanel.Children.Add(open);
    }

    private void OpenTtsOperationsCenter()
    {
        try
        {
            var catalogue=TtsDialogueCatalogueBootstrap.WithOptionalDemoDialogues(
                new TtsCatalogueRepository().Read().Catalogue);
            var dashboard = new TtsOperationsCenterWindow(
                catalogue,
                OpenTtsProgrammeProducer,
                OpenTtsCenterOperator,
                OpenTtsDialoguePilot,
                OpenTtsLiveOperator,
                OpenTtsPreparationMonitor,
                OpenTtsCenterAdmin,
                OpenTtsVoiceStyles,
                OpenTtsProviderSettings,
                () => TtsDialogueCatalogueBootstrap.WithOptionalDemoDialogues(
                    new TtsCatalogueRepository().Read().Catalogue))
            {
                Owner=this
            };
            dashboard.Show();
        }
        catch(Exception ex) when(ex is IOException or UnauthorizedAccessException or
            InvalidDataException or InvalidOperationException or
            System.Text.Json.JsonException)
        {
            MessageBox.Show(this,
                "Não foi possível abrir a Central TTS: "+ex.Message,
                "Central de Operações",
                MessageBoxButton.OK,MessageBoxImage.Warning);
        }
    }

    private void OpenTtsProviderSettings()
    {
        try
        {
            new TtsProviderSettingsWindow { Owner=this }.ShowDialog();
        }
        catch(Exception ex) when(ex is InvalidOperationException or IOException or
            UnauthorizedAccessException)
        {
            MessageBox.Show(this,
                "Não foi possível abrir o cadastro protegido de chaves de IA.",
                "Credenciais de IA",MessageBoxButton.OK,MessageBoxImage.Warning);
        }
    }

    private void OpenTtsLiveOperator()
    {
        try
        {
            var catalogue=TtsDialogueCatalogueBootstrap.WithOptionalDemoDialogues(
                new TtsCatalogueRepository().Read().Catalogue);
            new TtsLiveDialogueWindow(catalogue) { Owner=this }.Show();
        }
        catch(Exception ex) when(ex is InvalidOperationException or IOException or
            UnauthorizedAccessException or System.Text.Json.JsonException)
        {
            MessageBox.Show(this,
                "O painel do locutor não pode ser aberto. Confira o cadastro de diálogos.",
                "Painel do locutor",MessageBoxButton.OK,MessageBoxImage.Warning);
        }
    }

    private void OpenTtsDialoguePilot()
    {
        try
        {
            var catalogue = TtsDialogueCatalogueBootstrap.WithOptionalDemoDialogues(
                new TtsCatalogueRepository().Read().Catalogue);
            new TtsDialogueWindow(catalogue, GenerateDialogueGuestAsync,
                GetDialogueAudioDuration) { Owner = this }.Show();
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or
            InvalidDataException or InvalidOperationException or
            System.Text.Json.JsonException)
        {
            MessageBox.Show(this,"Não foi possível abrir o diálogo TTS: "+ex.Message,
                "Diálogo TTS",MessageBoxButton.OK,MessageBoxImage.Warning);
        }
    }

    private static TimeSpan GetDialogueAudioDuration(string file)
    {
        using var reader = new AudioFileReader(file);
        return reader.TotalTime;
    }

    private static async Task<TtsReadyAudio> GenerateDialogueGuestAsync(
        TtsProductionWorkOrder work,string unusedManualKey)
    {
        if(work.ReadyToSpeakText is null ||
           work.ReadyToSpeakText.Contains("{{",StringComparison.Ordinal))
            throw new InvalidDataException(
                "Somente o texto final conferido pode ser convertido em áudio.");
        // The API is called only by the operator pressing GERAR RESPOSTA TTS,
        // not by a timer, the host playlist or a TTS background process.
        if(!string.Equals(work.Provider,"Google",StringComparison.OrdinalIgnoreCase))
            throw new InvalidOperationException(
                "O diálogo usa Google AI Studio TTS. Configure uma voz Google para este quadro.");
        var googleKey=TtsProviderCredentialVault.ReadForRequest("Google");
        var result=await TtsGateway.GenerateAsync("Google",googleKey,work.Model,
            work.ProviderVoiceId,work.DeliveryInstruction,work.ReadyToSpeakText);
        return TtsReadyAudio.FromVerifiedOutput(work,result.Path,
            GetDialogueAudioDuration(result.Path),DateTimeOffset.Now);
    }

    private void OpenTtsPreparationMonitor()
    {
        try
        {
            new TtsPreparationMonitorWindow(new TtsPreparationStateStore())
                { Owner = this }.Show();
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or
            InvalidDataException or InvalidOperationException or
            System.Text.Json.JsonException)
        {
            MessageBox.Show(this, "Não foi possível abrir o acompanhamento TTS: " +
                ex.Message, "Acompanhamento TTS", MessageBoxButton.OK, MessageBoxImage.Warning);
        }
    }

    private void OpenTtsVoiceStyles()
    {
        try
        {
            var catalogue=new TtsCatalogueRepository().Read().Catalogue;
            new TtsVoicePerformanceWindow(catalogue) {Owner=this}.Show();
        }
        catch(Exception ex) when(ex is IOException or UnauthorizedAccessException or
            InvalidDataException or InvalidOperationException or
            System.Text.Json.JsonException)
        {
            MessageBox.Show(this,"Não foi possível abrir os estilos: "+
                ex.Message,"Locutores TTS",MessageBoxButton.OK,
                MessageBoxImage.Warning);
        }
    }

    private void OpenTtsCenterAdmin()
    {
        try
        {
            var window = new TtsCenterAdminWindow(new TtsCatalogueRepository(),
                new TtsPilotLocalAuthorization(), PublishTtsCenterFixedCommand)
                { Owner = this };
            window.Show();
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or
            InvalidDataException or InvalidOperationException or
            System.Text.Json.JsonException)
        {
            MessageBox.Show(this, "O cadastro TTS não pode ser aberto com segurança: " +
                ex.Message, "Central TTS", MessageBoxButton.OK, MessageBoxImage.Warning);
        }
    }

    private void PublishTtsCenterFixedCommand(NativeTtsCommandDraft draft)
    {
        // This is an explicit *administrator* action from the new editor.
        // Only validated fixed text can be sent to native TtsCommandStore.
        // Never write, import or update the playlist or the official TXT.
        var stateFile = Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
            "CatarinaNative", "tts-commands.json");
        var command = new TtsCommand(draft.Code, draft.Name, draft.Provider,
            draft.Model, draft.Voice, draft.Instruction, draft.Text,
            draft.BackgroundTrackPath);

        byte[]? originalBytes = null;
        TtsCommand? previous = null;
        if (File.Exists(stateFile))
        {
            originalBytes = File.ReadAllBytes(stateFile);
            // The legacy load method treats invalid JSON as empty; that is
            // unacceptable for an admin migration. Fail instead of clearing.
            var existing = JsonSerializer.Deserialize<System.Collections.Generic.List<TtsCommand>>(
                originalBytes) ?? throw new InvalidDataException(
                "O arquivo de comandos TTS está vazio ou inválido. Nada foi sobrescrito.");
            if (existing.Any(c => string.IsNullOrWhiteSpace(c.Code)) ||
                existing.GroupBy(c => c.Code, StringComparer.OrdinalIgnoreCase).Any(g=>g.Count()>1))
                throw new InvalidDataException("Há comandos duplicados ou sem código no cadastro TTS; revisão necessária.");
            previous = existing.FirstOrDefault(c =>
                string.Equals(c.Code,command.Code,StringComparison.OrdinalIgnoreCase));
            if (Equals(previous,command)) return;
        }

        if (previous is not null && MessageBox.Show(this,
                "O código " + command.Code + " já está cadastrado no Estúdio TTS. " +
                "Confirma substituir a voz e o texto anteriores? " +
                "Será feita uma cópia de segurança antes de gravar.",
                "Substituir comando TTS existente?",
                MessageBoxButton.YesNo,MessageBoxImage.Warning) != MessageBoxResult.Yes)
            throw new InvalidOperationException("Publicação cancelada; o comando antigo foi preservado.");

        var latest = File.Exists(stateFile) ? File.ReadAllBytes(stateFile) : null;
        var unchanged = originalBytes is null
            ? latest is null
            : latest is not null && CryptographicOperations.FixedTimeEquals(
                SHA256.HashData(originalBytes),SHA256.HashData(latest));
        if (!unchanged)
            throw new InvalidOperationException("O cadastro TTS mudou em outra janela. Recarregue antes de publicar.");
        Directory.CreateDirectory(Path.GetDirectoryName(stateFile)!);
        if (originalBytes is not null)
        {
            var backup=stateFile+".backup-"+DateTime.Now.ToString("yyyyMMdd-HHmmssfff");
            using var stream=new FileStream(backup,FileMode.CreateNew,FileAccess.Write,FileShare.None);
            stream.Write(originalBytes);
            stream.Flush(flushToDisk:true);
        }
        TtsCommandStore.Save(command);
        var check=TtsCommandStore.Load();
        if(!check.TryGetValue(command.Code,out var saved) || !Equals(command,saved))
            throw new InvalidDataException(
                "Não foi possível confirmar a gravação do comando TTS. Verifique o backup.");
        SetStatus("TTS fixo cadastrado: " + command.Code +
            ". Para executar automaticamente, insira o código em um bloco TXT.");
    }

    private string PublishTtsApprovedProgrammeSpeech(
        TtsEditorialEdition edition,TtsSpeechPreset preset)
    {
        if(edition.DependsOnLiveData ||
           edition.Delivery==TtsEditionDelivery.LivePresenterText ||
           string.IsNullOrWhiteSpace(edition.Script) ||
           edition.ScriptHash!=edition.ApprovedScriptHash)
            throw new InvalidDataException(
                "Somente fala fixa com texto aprovado pode ser publicada.");
        var repository=new TtsCatalogueRepository();
        var snapshot=repository.Read();
        var catalogue=snapshot.Catalogue;
        if(!catalogue.Presets.Any(p=>p.Id==preset.Id &&
            p.ProgramId==edition.ProgramId))
        {
            // FALA LIVRE is deliberately ephemeral during editing. Register
            // its backing preset only when the user EXPLICITLY publishes a
            // fixed speech; otherwise editing never changes the native acervo.
            var programme=catalogue.Programs.FirstOrDefault(p=>
                p.Id==edition.ProgramId);
            if(programme is null ||
               !new[]{TtsFreeSpeechPreset.ForProgram(programme)}
                   .Concat(TtsFreeSpeechPreset.ProductionSlots(programme))
                   .Any(x=>x.Id==preset.Id &&
                       x.Kind==preset.Kind &&
                       x.ProgramId==preset.ProgramId))
                throw new InvalidDataException(
                    "O programa ou o quadro mudou desde a produção. Reabra a Central.");
            catalogue.Presets.Add(preset);
        }
        var used=catalogue.Recipes.Select(x=>x.Code)
            .ToHashSet(StringComparer.OrdinalIgnoreCase);
        var code="";
        for(var i=1;i<=9999;i++)
        {
            var next="@TTS_P"+i.ToString("0000");
            if(used.Contains(next))continue;
            code=next;
            break;
        }
        if(code.Length==0)
            throw new InvalidDataException("Não há mais códigos TTS livres.");
        var order=edition.BlockId.StartsWith("fala-",
            StringComparison.OrdinalIgnoreCase)
            ? edition.BlockId.Split('-').ElementAtOrDefault(1)??""
            : "";
        var title=(order.Length==3?order+" · ":"")+preset.Name;
        var recipe=new TtsProductionRecipe(
            "published_"+Guid.NewGuid().ToString("N"),
            edition.ProgramId,preset.Id,code,title,
            TtsRecipeTrigger.PlaylistCode,
            TtsRecipeContent.FixedScript,TtsRecipeOutput.VoiceOnly,
            Enabled:true,PreGenerationMinutes:5,
            FixedText:edition.Script);
        catalogue.Recipes.Add(recipe);
        // The revision guard rejects simultaneous editor writes.
        var saved=repository.Save(catalogue,snapshot.Revision,
            new TtsPilotLocalAuthorization());
        var draft=TtsNativeRecipePublisher.ForEnabledFixedRecipe(
            saved.Catalogue,recipe.Id);
        if(!string.IsNullOrWhiteSpace(edition.VoiceStyleId))
        {
            var style=new TtsVoicePerformanceStore().ForVoice(
                preset.VoiceId,edition.ProgramId)
                .FirstOrDefault(x=>x.Id==edition.VoiceStyleId);
            if(style is null)
                throw new InvalidDataException(
                    "O perfil de voz publicado não existe mais.");
            draft=draft with
            {
                Instruction=draft.Instruction+"\nESTILO '"+style.Name+
                    "': "+style.Direction
            };
        }
        // The native store verifies the saved command after writing.
        // If this fails, the grade pilot denies the missing native code.
        PublishTtsCenterFixedCommand(draft);
        return code;
    }

    private void OpenTtsProgrammeProducer()
    {
        try
        {
            var catalogue=TtsDialogueCatalogueBootstrap.WithOptionalDemoDialogues(
                new TtsCatalogueRepository().Read().Catalogue);
            var window=new TtsProgrammeProductionWindow(
                catalogue,OpenTtsCenterNativeProducer,
                async work=>await GenerateDialogueGuestAsync(work,string.Empty),
                PublishTtsApprovedProgrammeSpeech)
            { Owner=this };
            window.Show();
        }
        catch(Exception ex) when(ex is IOException or UnauthorizedAccessException or
            InvalidDataException or InvalidOperationException or
            System.Text.Json.JsonException)
        {
            MessageBox.Show(this,
                "Não foi possível abrir a produção de programa: "+ex.Message,
                "Produção TTS",MessageBoxButton.OK,MessageBoxImage.Warning);
        }
    }

    private void OpenTtsCenterOperator()
    {
        try
        {
            var snapshot = new TtsCatalogueRepository().Read();
            var window = new TtsCenterOperatorWindow(snapshot.Catalogue,
                OpenTtsCenterNativeProducer) { Owner = this };
            window.Show();
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or
            InvalidDataException or InvalidOperationException or
            System.Text.Json.JsonException)
        {
            MessageBox.Show(this, "O acervo TTS não está disponível: " + ex.Message,
                "Acervo TTS", MessageBoxButton.OK, MessageBoxImage.Warning);
        }
    }

    private void OpenTtsCenterNativeProducer(TtsProductionWorkOrder work)
    {
        // Reuse the ORIGINAL queue insertion contract and TtsGateway UI.
        // The new area never calls _engine directly and never auto-plays.
        var native = new TtsStudioWindow(entry =>
        {
            if (!TryGetStudioInsertionPoint(out var afterId)) return;
            _engine.Insert(entry, afterId);
            SaveSession(silent: true);
        }) { Owner = this };
        native.LoadTtsCenterPreparedSpeech(work);
        native.Show();
    }
}
