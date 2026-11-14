using System.Security.Cryptography;

namespace Catarina.TtsCenter;

/// <summary>
/// Trilha é uma camada opcional da LOCUÇÃO TTS, não um item que modifica
/// a fila musical. O player/mixer ainda será conectado e homologado.
/// </summary>
public enum TtsBackgroundSource { Off, General, Program, ProgramThenGeneral }
public enum TtsBackgroundSelection { Fixed, Rotate, ShuffleNoRepeat }

public sealed record TtsGeneralBackgroundSettings(
    string GeneralFolder = "",
    int DefaultVolumePercent = 18);

public sealed record TtsProgramBackgroundSettings(
    TtsBackgroundSource Source = TtsBackgroundSource.Off,
    string ProgramFolder = "",
    TtsBackgroundSelection Selection = TtsBackgroundSelection.Rotate,
    string FixedTrackFileName = "",
    bool Loop = true,
    int VolumePercent = -1,
    int FadeInMilliseconds = 100,
    int FadeOutMilliseconds = 350);

public sealed record TtsBackgroundPlaybackPlan(
    string ProgramId,
    string TrackPath,
    string SourceLabel,
    bool Loop,
    int VolumePercent,
    int FadeInMilliseconds,
    int FadeOutMilliseconds)
{
    // Tocar somente DURANTE a locução, nunca continuar no próximo áudio da grade.
    public bool StartWithSpeech => true;
    public bool StopWithSpeech => true;
}

public sealed record TtsBackgroundPickResult(
    bool Enabled,
    TtsBackgroundPlaybackPlan? Plan,
    string Message)
{
    public bool Ready => Plan is not null;
}

/// <summary>
/// Seleciona uma trilha sem tocar áudio. Pasta do programa tem prioridade;
/// pasta geral serve de fallback EXCLUSIVAMENTE se a política permitir.
/// O último caminho usado pode ser persistido pelo host para rodízio pós-reinício.
/// </summary>
public static class TtsBackgroundTrackPlanner
{
    private static readonly HashSet<string> AcceptedExtensions =
        new(StringComparer.OrdinalIgnoreCase) { ".mp3", ".wav" };

    public static IReadOnlyList<string> Validate(TtsGeneralBackgroundSettings? general,
        TtsProgramBackgroundSettings? bed)
    {
        var errors = new List<string>();
        general ??= new();
        bed ??= new();
        if (general.DefaultVolumePercent is < 0 or > 100 ||
            bed.VolumePercent is < -1 or > 100)
            errors.Add("Volume da trilha deve ser de 0 a 100% (ou -1 para herdar o volume geral).");
        if (bed.FadeInMilliseconds is < 0 or > 15000 ||
            bed.FadeOutMilliseconds is < 0 or > 15000)
            errors.Add("Fade das trilhas deve estar entre 0 e 15000 milissegundos.");
        if (!Enum.IsDefined(bed.Source) || !Enum.IsDefined(bed.Selection))
            errors.Add("Modo de escolha da trilha desconhecido.");
        if (bed.Source != TtsBackgroundSource.Off)
        {
            if (bed.Source is TtsBackgroundSource.Program or
                TtsBackgroundSource.ProgramThenGeneral &&
                string.IsNullOrWhiteSpace(bed.ProgramFolder))
                errors.Add("Configure a pasta de trilhas desse programa.");
            if (bed.Source == TtsBackgroundSource.General &&
                string.IsNullOrWhiteSpace(general.GeneralFolder))
                errors.Add("Configure a pasta geral de trilhas.");
            if (bed.Source == TtsBackgroundSource.ProgramThenGeneral &&
                string.IsNullOrWhiteSpace(general.GeneralFolder))
                errors.Add("Configure a pasta geral para fallback do programa.");
            if (bed.Selection == TtsBackgroundSelection.Fixed &&
                (string.IsNullOrWhiteSpace(bed.FixedTrackFileName) ||
                 Path.GetFileName(bed.FixedTrackFileName) != bed.FixedTrackFileName ||
                 !AcceptedExtensions.Contains(Path.GetExtension(bed.FixedTrackFileName))))
                errors.Add("A trilha fixa precisa ser um nome de MP3/WAV, sem caminho.");
        }
        foreach (var dir in new[] { general.GeneralFolder, bed.ProgramFolder })
        {
            if (!string.IsNullOrWhiteSpace(dir) && !Path.IsPathFullyQualified(dir))
                errors.Add("Pastas de trilhas precisam usar caminho absoluto do Windows.");
        }
        return errors;
    }

    public static TtsBackgroundPickResult Select(
        TtsProductionCatalogue catalogue,
        string programId,
        string? lastTrackPath = null)
    {
        ArgumentNullException.ThrowIfNull(catalogue);
        var program=catalogue.Programs.FirstOrDefault(p =>
            string.Equals(p.Id,programId,StringComparison.OrdinalIgnoreCase));
        if (program is null)
            return new(false,null,"Programa TTS não encontrado.");
        var bed=program.Background ?? new();
        if (bed.Source == TtsBackgroundSource.Off)
            return new(false,null,"Trilha desativada para este programa.");

        var issues=Validate(catalogue.GeneralBackground,bed);
        if (issues.Count>0)
            return new(true,null,string.Join(" ",issues));

        var general=catalogue.GeneralBackground ?? new();
        var fromProgram=bed.Source is TtsBackgroundSource.Program or
            TtsBackgroundSource.ProgramThenGeneral
            ? ListAudioFiles(bed.ProgramFolder) : [];
        var fromGeneral=bed.Source is TtsBackgroundSource.General or
            TtsBackgroundSource.ProgramThenGeneral
            ? ListAudioFiles(general.GeneralFolder) : [];
        var files=fromProgram.Count>0 ? fromProgram : fromGeneral;
        var label=fromProgram.Count>0 ? "PASTA DO PROGRAMA" : "PASTA GERAL";
        if(files.Count==0)
            return new(true,null,"Nenhuma trilha MP3/WAV válida encontrada na pasta selecionada.");

        string selected;
        if(bed.Selection == TtsBackgroundSelection.Fixed)
        {
            selected=files.FirstOrDefault(f => string.Equals(
                Path.GetFileName(f), bed.FixedTrackFileName,
                StringComparison.OrdinalIgnoreCase)) ?? "";
            if(selected.Length==0)
                return new(true,null,
                    "Trilha fixa não encontrada. Nenhuma trilha diferente será substituída sem autorização.");
        }
        else if(bed.Selection == TtsBackgroundSelection.Rotate)
        {
            var previous=files.FindIndex(f=>string.Equals(f,lastTrackPath,
                StringComparison.OrdinalIgnoreCase));
            selected=files[(previous+1)%files.Count];
        }
        else
        {
            var eligible=files.Where(f=>files.Count==1 ||
                !string.Equals(f,lastTrackPath,StringComparison.OrdinalIgnoreCase)).ToArray();
            selected=eligible[RandomNumberGenerator.GetInt32(eligible.Length)];
        }
        return new(true,
            new(program.Id,selected,label,bed.Loop,
                bed.VolumePercent == -1 ? general.DefaultVolumePercent : bed.VolumePercent,
                bed.FadeInMilliseconds,bed.FadeOutMilliseconds),
            "Trilha selecionada. O mixer iniciará e encerrará junto da fala.");
    }

    private static List<string> ListAudioFiles(string folder)
    {
        if (string.IsNullOrWhiteSpace(folder) || !Directory.Exists(folder)) return [];
        try
        {
            return Directory.EnumerateFiles(folder, "*",SearchOption.TopDirectoryOnly)
                .Where(f=>AcceptedExtensions.Contains(Path.GetExtension(f)))
                .Where(f=>new FileInfo(f).Length>=128)
                .OrderBy(f=>Path.GetFileName(f),StringComparer.OrdinalIgnoreCase)
                .ToList();
        }
        catch(IOException) { return []; }
        catch(UnauthorizedAccessException) { return []; }
    }
}
