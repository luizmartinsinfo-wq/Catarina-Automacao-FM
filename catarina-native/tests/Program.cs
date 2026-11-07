using Catarina.Native.Services;

static void Check(bool condition, string message)
{
    if (!condition) throw new Exception("Falha: " + message);
}

var zero = new DateTime(2026, 11, 7, 23, 58, 0);
var timeline = new TimelineEstimator();
var before = timeline.Add(zero, false, TimeSpan.FromMinutes(3))!;
Check(before.End == new DateTime(2026, 11, 8, 0, 1, 0), "virada da meia-noite");
var hard = timeline.Add(new DateTime(2026, 11, 8, 0, 0, 0), true,
    TimeSpan.FromMinutes(2))!;
Check(hard.HardCut == TimeSpan.FromMinutes(1), "corte rigido");
Check(hard.End == new DateTime(2026, 11, 8, 0, 2, 0), "fim de bloco rigido");
var early = timeline.Add(new DateTime(2026, 11, 8, 0, 5, 0), false,
    TimeSpan.FromMinutes(1))!;
Check(early.EarlyBy == TimeSpan.FromMinutes(3), "bloco normal nao espera horario nominal");
var delayed = timeline.Add(new DateTime(2026, 11, 8, 0, 5, 30), false,
    TimeSpan.FromMinutes(1))!;
Check(delayed.Start == new DateTime(2026, 11, 8, 0, 3, 0), "bloco normal em sequencia");
var gap = timeline.Add(new DateTime(2026, 11, 8, 0, 10, 0), true,
    TimeSpan.FromMinutes(1))!;
Check(gap.GapBefore == TimeSpan.FromMinutes(6), "lacuna antes de horario rigido");
Check(timeline.Add(new DateTime(2026, 11, 8, 0, 7, 0), false, null) is null,
    "duracao desconhecida");
var uncertain = timeline.Add(new DateTime(2026, 11, 8, 0, 20, 0), false,
    TimeSpan.FromMinutes(3))!;
Check(!uncertain.Reliable, "incerteza após arquivo ausente");
var recovery = timeline.Add(new DateTime(2026, 11, 8, 1, 0, 0), true,
    TimeSpan.FromMinutes(5))!;
Check(recovery.HardCut == TimeSpan.Zero && recovery.End.Hour == 1 && recovery.End.Minute == 5,
    "nova ancora apos duracao desconhecida");
Console.WriteLine("SIMULACAO OK: meia-noite, corte, lacuna, atraso e recuperação.");
