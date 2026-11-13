using System;
using System.IO;
using System.Collections.Generic;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using System.Windows;
using Catarina.TtsCenter;

namespace Catarina.TtsCenter.Wpf;

/// <summary>
/// Provides a real manual-production workflow without changing or calling
/// AR transport. The host launches its ORIGINAL TtsStudioWindow with the
/// finalized text, and operator chooses whether to generate/insert it.
/// </summary>
public partial class TtsCenterOperatorWindow : Window
{
    private readonly TtsProductionCatalogue _catalogue;
    private readonly Action<TtsProductionWorkOrder> _openNativeTtsStudio;

    public TtsCenterOperatorWindow(TtsProductionCatalogue catalogue,
        Action<TtsProductionWorkOrder> openNativeTtsStudio)
    {
        InitializeComponent();
        _catalogue=catalogue ?? throw new ArgumentNullException(nameof(catalogue));
        _openNativeTtsStudio=openNativeTtsStudio ??
            throw new ArgumentNullException(nameof(openNativeTtsStudio));
        Shortcuts.LoadCatalogue(_catalogue);
        Shortcuts.InsertRequested += OnInsertRequested;
    }

    private void OnInsertRequested(object? sender,
        TtsCommandInsertRequestedEventArgs e)
    {
        try
        {
            var input = ManualScript.Text.Trim();
            var handEdited = input.Length > 0 ? input : null;
            var at = DateTimeOffset.Now;
            // Each manual preparation receives a unique edition ID unless
            // the finalized speech itself is identical. It never assumes
            // a scheduled Top10 run or mutates TXT/queue.
            var edition = "manual/" + at.ToString("yyyy-MM-dd") +
                          "/" + e.Shortcut.PresetId;
            var work=TtsProductionPlanner.Plan(_catalogue,
                new TtsProductionRequest(e.Shortcut.PresetId,edition,
                    TtsTrigger.Manual,at,ManualEditedScript:handEdited));
            if(work.ReadyToSpeakText is null)
            {
                Message.Text="Essa fala precisa de dados reais ou de um texto final. Preencha o campo à direita antes de gerar.";
                return;
            }
            _openNativeTtsStudio(work);
            Message.Text="Locução '" + work.Name +
                "' entregue ao Estúdio TTS para gerar, ouvir e inserir manualmente.";
        }
        catch(TtsProductionBlockedException ex)
        {
            Message.Text="Não foi possível preparar: "+ex.Message;
        }
        catch(InvalidOperationException ex)
        {
            Message.Text="O Estúdio não aceitou o comando: "+ex.Message;
        }
    }
}
