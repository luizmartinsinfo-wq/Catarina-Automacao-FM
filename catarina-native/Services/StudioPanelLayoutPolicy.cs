namespace Catarina.Native.Services;

public readonly record struct StudioPanelShares(
    double Grade, double Acervo, double Mixer, double Buttons, double Commands);

/// <summary>
/// Presets das cinco áreas do Estúdio. Separar a geometria da interface
/// permite testar migração sem abrir ou afetar a execução do AR.
/// </summary>
public static class StudioPanelLayoutPolicy
{
    public static StudioPanelShares Preset(string? name) => name switch
    {
        "grade" => new(48, 23, 10, 10, 9),
        "acervo" => new(27, 43, 10, 11, 9),
        "mixer" => new(29, 27, 23, 11, 10),
        "buttons" => new(29, 25, 11, 25, 10),
        "commands" => new(29, 25, 11, 11, 24),
        _ => new(36, 28, 12, 13, 11)
    };

    public static StudioPanelShares MigrateThreePanels(
        double grade, double acervo, double mixer) =>
        MigrateFourPanels(grade, acervo, Math.Max(10, mixer * 0.6),
            Math.Max(12, mixer * 0.8));

    // A coluna de comandos veio dos botoes na V30, mas as preferencias de
    // GRADE/ACERVO/MIXER sao preservadas proporcionalmente na migracao.
    public static StudioPanelShares MigrateFourPanels(
        double grade, double acervo, double mixer, double buttons) =>
        new(grade, acervo, mixer, Math.Max(8, buttons * 0.75),
            Math.Max(9, buttons * 0.7));

    public static bool IsValid(StudioPanelShares sizes) =>
        double.IsFinite(sizes.Grade) && sizes.Grade >= 10 &&
        double.IsFinite(sizes.Acervo) && sizes.Acervo >= 10 &&
        double.IsFinite(sizes.Mixer) && sizes.Mixer >= 8 &&
        double.IsFinite(sizes.Buttons) && sizes.Buttons >= 8 &&
        double.IsFinite(sizes.Commands) && sizes.Commands >= 8;
}
