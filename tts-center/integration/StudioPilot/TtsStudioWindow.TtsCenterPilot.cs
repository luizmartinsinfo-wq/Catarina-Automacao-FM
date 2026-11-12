// STUDIO PILOT — adds only a prefill API to the ORIGINAL TTS window.
// The user still chooses GENERATE and then ADD TO QUEUE manually.
using System;
using System.Linq;
using System.Windows;
using System.Windows.Controls;
using Catarina.Native.Services;
using Catarina.TtsCenter;

namespace Catarina.Native;

public partial class TtsStudioWindow
{
    private TtsProductionWorkOrder? _ttsCenterPreparedWork;

    public void LoadTtsCenterPreparedSpeech(TtsProductionWorkOrder work)
    {
        if (work is null || work.ReadyToSpeakText is null)
            throw new InvalidOperationException(
                "O texto final da locução ainda não foi confirmado. Não é permitido gerar um exemplo.");

        _loading = true;
        try
        {
            var matchingProvider = ProviderCombo.Items.OfType<ComboBoxItem>()
                .FirstOrDefault(i => string.Equals(i.Content?.ToString(),
                    work.Provider, StringComparison.OrdinalIgnoreCase));
            if (matchingProvider is null)
                throw new InvalidOperationException("Provedor TTS não disponível no Estúdio: " + work.Provider);
            ProviderCombo.SelectedItem = matchingProvider;
            SetProvider(work.Provider);
            ModelCombo.Text = work.Model;
            VoiceCombo.SelectedValue = work.ProviderVoiceId;
            InstructionTextBox.Text = work.DeliveryInstruction;
            ScriptTextBox.Text = work.ReadyToSpeakText;
            AudioNameBox.Text = work.Artist + " - " + work.Program + " - " + work.Name;
            _ttsCenterPreparedWork = work;
            if (VoiceCombo.SelectedValue?.ToString() != work.ProviderVoiceId)
            {
                // Never silently substitute a different speaker.
                VoiceCombo.SelectedIndex = -1;
                TtsStatus.Text = "A voz cadastrada (" + work.Artist + " / " +
                    work.ProviderVoiceId + ") ainda não está disponível. " +
                    "Busque as vozes do provedor ou verifique o cadastro; não gere com voz diferente.";
            }
            else
                TtsStatus.Text = "Locução preparada: " + work.Artist + " · " +
                    work.Program + " · " + work.Name +
                    ". Confira o texto e a voz. Clique GERAR VOZ; após ouvir, clique Adicionar à grade.";
        }
        finally { _loading = false; }
    }
}
