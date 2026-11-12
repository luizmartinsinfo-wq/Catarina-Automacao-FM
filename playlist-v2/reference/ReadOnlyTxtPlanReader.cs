using System.IO;
using System.Globalization;
using System.Text;
using System.Text.RegularExpressions;

namespace Catarina.Native.Services;

public sealed record PlannedTxtBlock(DateTime ScheduledAt, string Start, string Codes,
    string Program, string SourceFile, bool HardStart)
{
    public string Source { get; init; } = "GRADE";
    public string Resolution { get; init; } = "Cadastro ainda não selecionado";
    public string ResolutionDetails { get; init; } = "";
    // Operator edits never rewrite the authoritative GRADE/MAPA TXT.
    public string OriginalCodes { get; init; } = "";
    public bool IsOperatorEdited { get; init; }
    public bool OperatorConflict { get; init; }
    // Concrete files pinned by the operator for each position of this block.
    // Only the local journal sets this; the official TXT is still read-only.
    public IReadOnlyList<string> PinnedAudioPaths { get; init; } = [];
}

public sealed record StationPlanReadResult(IReadOnlyList<PlannedTxtBlock> Blocks,
    IReadOnlyList<string> Errors);

// Compatible with the legacy text_plan.go grammar, strictly read-only.
public static class ReadOnlyTxtPlanReader
{
    private static readonly string[] Weekdays =
        ["DOMINGO", "SEGUNDA", "TERCA", "QUARTA", "QUINTA", "SEXTA", "SABADO"];

    private static readonly Regex TimeLine = new(
        @"^(!?)(\d{1,2}):(\d{2})(!?)(?:[ \t,;|:\-]+(.*))?$",
        RegexOptions.Compiled | RegexOptions.CultureInvariant);

    private static readonly Regex ProgramComment = new(
        @"^\s*PROGRAMA\s*:\s*(.+?)\s*$",
        RegexOptions.IgnoreCase | RegexOptions.Compiled);

    // GRADE and MAPA are independent daily sources. A malformed or temporarily
    // inaccessible TXT in one must not discard valid blocks from the other.
    // Return the failure explicitly so the operator sees the real problem.
    public static StationPlanReadResult ReadStationSources(
        string gradeFolder, string mapFolder, DateTime from)
    {
        var blocks = new List<PlannedTxtBlock>();
        var errors = new List<string>();
        var end = from.AddHours(24);
        foreach (var (folder, source) in new[]
                 { (gradeFolder, "GRADE"), (mapFolder, "MAPA") })
        {
            // An intentionally unconfigured source is optional, but a source
            // that was configured and then disappeared must be reported. A
            // lost MAPA network folder cannot silently become "no commercials".
            if (string.IsNullOrWhiteSpace(folder)) continue;
            if (!Directory.Exists(folder))
            {
                errors.Add($"{source}: pasta configurada indisponível: {folder}");
                continue;
            }
            for (var day = from.Date; day < end; day = day.AddDays(1))
            {
                try
                {
                    // Parse each calendar date separately: a corrupted
                    // Sunday must not erase Saturday's valid on-air queue.
                    blocks.AddRange(Read24Hours(folder, day, source)
                        .Where(b => b.ScheduledAt >= from && b.ScheduledAt < end));
                }
                catch (IOException ex) { errors.Add($"{source}: {day:dd/MM}: {ex.Message}"); }
                catch (UnauthorizedAccessException ex) { errors.Add($"{source}: {day:dd/MM}: {ex.Message}"); }
                catch (FormatException ex) { errors.Add($"{source}: {day:dd/MM}: {ex.Message}"); }
            }
        }
        return new StationPlanReadResult(blocks.OrderBy(x => x.ScheduledAt)
            .ThenBy(x => x.Source == "MAPA" ? 0 : 1).ToArray(), errors);
    }

    public static IReadOnlyList<PlannedTxtBlock> Read24Hours(
        string folder, DateTime from, string sourceName = "GRADE")
    {
        if (!Directory.Exists(folder)) throw new DirectoryNotFoundException("Pasta GRADE não encontrada.");
        var end = from.AddHours(24);
        var rows = new List<PlannedTxtBlock>();
        for (var day = from.Date; day < end; day = day.AddDays(1))
        {
            var source = ResolveDayFile(folder, day, sourceName);
            if (source is null) continue;
            if (new FileInfo(source).Length > 1024 * 1024)
                throw new FormatException($"{Path.GetFileName(source)}: TXT maior que 1 MB.");
            var activeWeekday = (int)day.DayOfWeek;
            var sectionWeekday = activeWeekday;
            var anyDay = false;
            var activeProgram = "";
            var lineNo = 0;
            var dailyTimes = new HashSet<DateTime>();
            foreach (var original in ReadStationLines(source))
            {
                lineNo++;
                var line = original.Trim().TrimStart('\uFEFF');
                var program = "";
                var hash = line.IndexOf('#');
                if (hash >= 0)
                {
                    var match = ProgramComment.Match(line[(hash + 1)..]);
                    if (match.Success) program = match.Groups[1].Value.Trim();
                    line = line[..hash].Trim();
                    // Standalone # PROGRAMA: sets the program for subsequent
                    // blocks. An inline comment overrides only its own block.
                    if (line.Length == 0 && program.Length > 0) activeProgram = program;
                }
                if (line.Length == 0) continue;
                var section = NormalizeDayName(line.Trim('[', ']', ' '));
                if (section == "TODOS") { anyDay = true; continue; }
                var namedDay = Array.FindIndex(Weekdays, x => x == section);
                if (namedDay >= 0) { sectionWeekday = namedDay; anyDay = false; continue; }
                // The generic GRADE.txt/MAPA.txt can contain seven weekday
                // sections. A broken line for a *different* weekday should
                // not invalidate the date currently being loaded.
                if (!anyDay && sectionWeekday != activeWeekday) continue;
                var parts = TimeLine.Match(line);
                if (!parts.Success)
                    throw new FormatException($"{Path.GetFileName(source)}, linha {lineNo}: horário ou códigos inválidos.");
                var hour = int.Parse(parts.Groups[2].Value);
                var minute = int.Parse(parts.Groups[3].Value);
                if (hour > 23 || minute > 59)
                    throw new FormatException($"{Path.GetFileName(source)}, linha {lineNo}: horário inválido.");
                var at = day.AddHours(hour).AddMinutes(minute);
                if (!dailyTimes.Add(at))
                    throw new FormatException($"{Path.GetFileName(source)}, linha {lineNo}: horário repetido {at:HH:mm}.");
                if (at < from || at >= end) continue;
                rows.Add(new PlannedTxtBlock(at, at.ToString("HH:mm"),
                    parts.Groups[5].Value.Trim(), program.Length > 0 ? program : activeProgram,
                    Path.GetFileName(source),
                    parts.Groups[1].Value == "!" || parts.Groups[4].Value == "!")
                    { Source = sourceName });
            }
        }
        return rows.OrderBy(x => x.ScheduledAt).ThenByDescending(x => x.HardStart).ToArray();
    }

    private static IEnumerable<string> ReadStationLines(string source)
    {
        // Older Windows GRADE/MAPA editors sometimes save ANSI (Latin-1)
        // rather than UTF-8. Keep strict UTF-8 as the first choice, and only
        // fall back if the byte sequence is invalid. The 1 MB limit above
        // keeps the legacy decoding bounded.
        string content;
        try { content = File.ReadAllText(source, new UTF8Encoding(false, true)); }
        catch (DecoderFallbackException) { content = File.ReadAllText(source, Encoding.Latin1); }
        return content.Split('\n').Select(line => line.TrimEnd('\r'));
    }

    private static string? ResolveDayFile(string folder, DateTime day, string sourceName)
    {
        var files = Directory.EnumerateFiles(folder).Where(p =>
            Path.GetExtension(p).Equals(".txt", StringComparison.OrdinalIgnoreCase)).ToArray();
        var dated = files.FirstOrDefault(p => Path.GetFileNameWithoutExtension(p)
            .Equals(day.ToString("dd-MM-yyyy"), StringComparison.OrdinalIgnoreCase));
        if (dated is not null) return dated;
        var weekly = files.FirstOrDefault(p => NormalizeDayName(Path.GetFileNameWithoutExtension(p))
            .Equals(Weekdays[(int)day.DayOfWeek], StringComparison.Ordinal));
        if (weekly is not null) return weekly;
        // The station can keep a whole week in a single GRADE.txt or
        // MAPA.txt with [DOMINGO]...[SABADO] sections. Dated and weekday
        // files always take precedence, so an explicit daily change wins.
        if (sourceName.Equals("MAPA", StringComparison.OrdinalIgnoreCase) ||
            sourceName.Equals("GRADE", StringComparison.OrdinalIgnoreCase))
        {
            if ((int)day.DayOfWeek >= 1 && (int)day.DayOfWeek <= 5)
            {
                var businessWeek = files.FirstOrDefault(p => Path.GetFileName(p)
                    .Equals("SEMANA.txt", StringComparison.OrdinalIgnoreCase));
                if (businessWeek is not null) return businessWeek;
            }
            return files.FirstOrDefault(p => Path.GetFileName(p)
                .Equals(sourceName + ".txt", StringComparison.OrdinalIgnoreCase));
        }
        return null;
    }

    private static string NormalizeDayName(string raw)
    {
        var decomposed = raw.Trim().ToUpperInvariant().Normalize(NormalizationForm.FormD);
        var withoutMarks = new string(decomposed.Where(c =>
            CharUnicodeInfo.GetUnicodeCategory(c) != UnicodeCategory.NonSpacingMark).ToArray());
        return withoutMarks.EndsWith("-FEIRA", StringComparison.Ordinal) ? withoutMarks[..^6] : withoutMarks;
    }
}