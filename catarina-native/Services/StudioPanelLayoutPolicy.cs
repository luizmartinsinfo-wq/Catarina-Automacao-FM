namespace Catarina.Native.Services;

public readonly record struct StudioPanelShares(
    double Grade, double Acervo, double Mixer, double Buttons);

/// <summary>
/// Presets das quatro áreas do Estúdio. Separar a geometria da interface
/// permite testar migração sem abrir ou afetar a execução do AR.
/// </summary>
public static class StudioPanelLayoutPolicy
{
    public static StudioPanelShares Preset(string? name) => name switch
    {
        "grade" => new(52, 24, 11, 13),
        "acervo" => new(29, 46, 11, 14),
        "mixer" => new(31, 29, 26, 14),
        "buttons" => new(32, 29, 12, 27),
        _ => new(40, 32, 13, 15)
    };

    public static StudioPanelShares MigrateThreePanels(
        double grade, double acervo, double mixer) =>
        new(grade, acervo, Math.Max(10, mixer * 0.6), Math.Max(12, mixer * 0.8));

    public static bool IsValid(StudioPanelShares sizes) =>
        double.IsFinite(sizes.Grade) && sizes.Grade >= 10 &&
        double.IsFinite(sizes.Acervo) && sizes.Acervo >= 10 &&
        double.IsFinite(sizes.Mixer) && sizes.Mixer >= 8 &&
        double.IsFinite(sizes.Buttons) && sizes.Buttons >= 8;
}
