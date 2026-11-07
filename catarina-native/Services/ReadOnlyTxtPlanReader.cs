using System.IO;
using System.Text;
using System.Text.RegularExpressions;

namespace Catarina.Native.Services;

public sealed record PlannedTxtBlock(DateTime ScheduledAt, string Start, string Codes,
    string Program, string SourceFile, bool HardStart)
{
    public string Source { get; init; } = "GRADE";
    public string Resolution { get; init; } = "Cadastro ainda não selecionado";
    public string ResolutionDetails { get; init; } = "";
}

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
            var activeWeekday = (int)day.DayOfWeek;
            var sectionWeekday = activeWeekday;
            var anyDay = false;
            var lineNo = 0;
            foreach (var original in File.ReadLines(source, Encoding.UTF8))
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
                }
                if (line.Length == 0) continue;
                var section = line.Trim('[', ']', ' ').ToUpperInvariant();
                if (section == "TODOS") { anyDay = true; continue; }
                var namedDay = Array.FindIndex(Weekdays, x => x == section);
                if (namedDay >= 0) { sectionWeekday = namedDay; anyDay = false; continue; }
                var parts = TimeLine.Match(line);
                if (!parts.Success)
                    throw new FormatException($"{Path.GetFileName(source)}, linha {lineNo}: horário ou códigos inválidos.");
                var hour = int.Parse(parts.Groups[2].Value);
                var minute = int.Parse(parts.Groups[3].Value);
                if (hour > 23 || minute > 59)
                    throw new FormatException($"{Path.GetFileName(source)}, linha {lineNo}: horário inválido.");
                if (!anyDay && sectionWeekday != activeWeekday) continue;
                var at = day.AddHours(hour).AddMinutes(minute);
                if (at < from || at >= end) continue;
                rows.Add(new PlannedTxtBlock(at, at.ToString("HH:mm"),
                    parts.Groups[5].Value.Trim(), program, Path.GetFileName(source),
                    parts.Groups[1].Value == "!" || parts.Groups[4].Value == "!")
                    { Source = sourceName });
            }
        }
        return rows.OrderBy(x => x.ScheduledAt).ThenByDescending(x => x.HardStart).ToArray();
    }

    private static string? ResolveDayFile(string folder, DateTime day, string sourceName)
    {
        var names = new List<string>
        {
            day.ToString("dd-MM-yyyy") + ".txt", Weekdays[(int)day.DayOfWeek] + ".txt"
        };
        if (sourceName == "MAPA") names.Add("MAPA.txt");
        var files = Directory.EnumerateFiles(folder, "*.txt").ToArray();
        foreach (var name in names)
        {
            var found = files.FirstOrDefault(p =>
                Path.GetFileName(p).Equals(name, StringComparison.OrdinalIgnoreCase));
            if (found is not null) return found;
        }
        return null;
    }
}
