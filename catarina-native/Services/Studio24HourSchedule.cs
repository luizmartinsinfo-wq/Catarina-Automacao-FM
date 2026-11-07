using System.IO;

namespace Catarina.Native.Services;

// Read-only projection for the main Studio. It never inserts an audio into
// the playback queue and never writes to GRADE, MAPA or cadastro.json.
public sealed record Studio24HourSnapshot(
    IReadOnlyList<PlannedTxtBlock> Blocks,
    IReadOnlyList<PlannedAudioRow> Audio,
    int CatalogCodes)
{
    public int Pending => Audio.Count(row =>
        row.Status is "PENDENTE" or "DINÂMICO" or "SEM CADASTRO");
    public int Ready => Audio.Count(row =>
        row.Status is "SELECIONADO" or "RESOLVIDO");
    public int CommercialBlocks => Blocks.Count(block => block.Source == "MAPA");
    public int MusicBlocks => Blocks.Count(block => block.Source == "GRADE");
    public string Summary => $"{Blocks.Count} blocos · {Audio.Count} posições · " +
        $"{Ready} áudios identificados · {Pending} pendências · " +
        $"{MusicBlocks} GRADE / {CommercialBlocks} MAPA";
}

public static class Studio24HourSchedule
{
    public static Studio24HourSnapshot Build(
        string gradeFolder, string mapFolder, LegacyCatalogReader? catalog,
        DateTime from, string clockFolder = "")
    {
        var blocks = new List<PlannedTxtBlock>();
        if (Directory.Exists(gradeFolder))
            blocks.AddRange(ReadOnlyTxtPlanReader.Read24Hours(gradeFolder, from, "GRADE"));
        if (Directory.Exists(mapFolder))
            blocks.AddRange(ReadOnlyTxtPlanReader.Read24Hours(mapFolder, from, "MAPA"));

        var ordered = blocks
            .OrderBy(block => block.ScheduledAt)
            .ThenBy(block => block.Source == "MAPA" ? 0 : 1)
            .Select(block =>
            {
                if (catalog is null) return block;
                var result = catalog.Resolve(block.Codes);
                return block with
                {
                    Resolution = result.Summary,
                    ResolutionDetails = result.Details
                };
            })
            .ToArray();

        // The catalog preview does not generate TTS or trigger playback.
        // A block with missing codes is shown, not silently hidden.
        Func<string, CodePreview>? resolve = catalog is null ? null : catalog.Resolve;
        Func<PlannedTxtBlock, BlockPreparation>? prepare = catalog is null ? null :
            block => catalog.PrepareTestBlock(block,
                allowHardStart: true, clockFolder: clockFolder);
        var rows = PlannedAudioProjection.Create(ordered, resolve, prepare);

        return new Studio24HourSnapshot(ordered, rows, catalog?.RegisteredCodes ?? 0);
    }
}
