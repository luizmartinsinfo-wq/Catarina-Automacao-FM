"""Rev8.5.4: empty operator-edited blocks are scheduling holes, NOT pause markers.
Apply after hotfix 8.5.1-8.5.3, stale-card policy; no EXE generation.
"""
import sys
from pathlib import Path
root=Path(sys.argv[1]); main=root/'main'

def modify(path,old,new,reason):
 p=main/path; t=p.read_text(encoding='utf-8-sig'); n=t.count(old)
 if n !=1: raise RuntimeError(f'{reason}: expected 1 occurrence found {n}')
 p.write_text(t.replace(old,new,1),encoding='utf-8')
 print('UPDATED',path,reason)

# Scan can span a 24h source window if the operator has already armed the AR.
# The UI's 6h initial viewport is a different setting and remains untouched.
modify('MainWindow.xaml.cs',
  '''                if (block.ScheduledAt > from.AddHours(4)) break;''',
  '''                // The TXT time is the nominal label, not a deadline for
                // ordinary audio. If the operator removed several upcoming
                // blocks, find the next playable one without stopping AR at
                // the empty placeholder. Hard clock blocks remain separate.
                var lookAheadHours = _autoContinueArmed ? 24 : 4;
                if (block.ScheduledAt > from.AddHours(lookAheadHours)) break;''',
  'continuous lookahead over intentionally empty slots')

modify('MainWindow.xaml.cs',
  '''                if (inserted >= 2 || total >= 12)
                {
                    barrier = "Limite da fila atingido: 2 blocos ou 12 itens.";
                    break;
                }
                var allTokens = PlanDraftEditor.Tokens(block);''',
  '''                // A block edited down to ZERO codes is only a timeline
                // marker. It must NOT reserve slots, count as a loaded block,
                // create a PAUSA, or prevent filling from the next block.
                var allTokens = PlanDraftEditor.Tokens(block);
                if (EmptyBlockContinuityPolicy.IsEmpty(allTokens))
                {
                    Skip($"{block.Source} {block.Start}: bloco sem códigos ignorado; " +
                        "alimentador continua no próximo bloco válido.");
                    continue;
                }
                if (inserted >= 2 || total >= 12)
                {
                    barrier = "Limite da fila atingido: 2 blocos ou 12 itens.";
                    break;
                }''',
 'empty block must not create a chronological feeder barrier')

# Do not make a hard clock cut for an intentionally empty !HH:mm block.
modify('MainWindow.xaml.cs',
 '''            // A second clock tick can enter while the first is awaiting a
            // cached TTS lookup. Never execute or mark this block twice.
            if (_preparedKeys.Contains(key) || _hardStartInProgress.Contains(key)) continue;
            var deadline = HardDeadlinePolicy.Check(block.ScheduledAt, DateTime.Now);''',
 '''            // An empty exact-time slot is also a no-op. Never interrupt
            // current AR or arm a fake PAUSA for a hard block with no codes.
            if (EmptyBlockContinuityPolicy.IsEmpty(PlanDraftEditor.Tokens(block)))
            {
                if (block.ScheduledAt <= DateTime.Now && !_preparedKeys.Contains(key))
                {
                    _preparedKeys.Add(key);
                    StudioEventLog.Write("BLOCO_RIGIDO_VAZIO_IGNORADO", key);
                }
                continue;
            }
            // A second clock tick can enter while the first is awaiting a
            // cached TTS lookup. Never execute or mark this block twice.
            if (_preparedKeys.Contains(key) || _hardStartInProgress.Contains(key)) continue;
            var deadline = HardDeadlinePolicy.Check(block.ScheduledAt, DateTime.Now);''',
 'hard-empty blocks must not cut current AR')

# A completely blank block must not conflict with an active hard clock at same time.
modify('MainWindow.xaml.cs',
 '''            if (clockBlocks.Count(x => x.ScheduledAt == block.ScheduledAt) > 1)''',
 '''            if (clockBlocks.Count(x => x.ScheduledAt == block.ScheduledAt &&
                !EmptyBlockContinuityPolicy.IsEmpty(PlanDraftEditor.Tokens(x))) > 1)''',
 'exclude empty hard blocks from same-time conflict count')

# Distinguish empty placeholder from missing media: it is not eligible for AR.
modify('Services/OperationalScheduleProjection.cs',
 '''            var state = item.Block.OperatorConflict ? "CONFLITO TXT" : item.Status switch''',
 '''            var state = item.Block.OperatorConflict ? "CONFLITO TXT" :
                item.Position == 0 && EmptyBlockContinuityPolicy.IsEmpty(
                    PlanDraftEditor.Tokens(item.Block)) ? "BLOCO VAZIO" : item.Status switch''',
 'empty block is not an unavailable audio')

# The following switch includes states already displayed to the operator.
modify('Services/OperationalScheduleProjection.cs',
 '''        "ARQUIVO AUSENTE" => "⚠ ARQUIVO NÃO ENCONTRADO",''',
 '''        "ARQUIVO AUSENTE" => "⚠ ARQUIVO NÃO ENCONTRADO",
        "BLOCO VAZIO" => "SEM CÓDIGOS · IGNORADO NA EXECUÇÃO",''',
 'show empty blocks as skipped nonaudio markers')

(main/'Services'/'EmptyBlockContinuityPolicy.cs').write_text('''namespace Catarina.Native.Services;

// Distinct from PAUSA and from missing MP3. Only an explicitly empty
// sequence is bypassed; unresolved codes are NOT silently discarded.
public static class EmptyBlockContinuityPolicy
{
    public static bool IsEmpty(IReadOnlyList<string>? tokens) => tokens is null || tokens.Count == 0;

    public static IReadOnlyList<T> NextPlayable<T>(IEnumerable<T> ordered,
        Func<T, IReadOnlyList<string>> getTokens, int maxBlocks = 2)
    {
        if (maxBlocks < 1) throw new ArgumentOutOfRangeException(nameof(maxBlocks));
        var result = new List<T>();
        foreach (var block in ordered)
        {
            if (IsEmpty(getTokens(block))) continue;
            result.Add(block);
            if (result.Count == maxBlocks) break;
        }
        return result;
    }
}
''',encoding='utf-8')

test=main/'tests'/'EmptyBlockContinuitySmoke';test.mkdir(parents=True,exist_ok=True)
(test/'EmptyBlockContinuitySmoke.csproj').write_text('''<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup><OutputType>Exe</OutputType><TargetFramework>net10.0</TargetFramework>
    <ImplicitUsings>enable</ImplicitUsings><Nullable>enable</Nullable></PropertyGroup>
  <ItemGroup><Compile Include="../../Services/EmptyBlockContinuityPolicy.cs" Link="EmptyBlockContinuityPolicy.cs" /></ItemGroup>
</Project>
''',encoding='utf-8')
(test/'Program.cs').write_text('''using Catarina.Native.Services;

static void Check(bool ok, string why) { if (!ok) throw new InvalidOperationException(why); }
var slots = new[] {
    new Slot("00:00", "MAPA", []),
    new Slot("00:00", "GRADE", []),
    new Slot("00:15", "MAPA", []),
    new Slot("00:15", "GRADE", ["M007", "M021"]),
    new Slot("00:30", "MAPA", []),
    new Slot("00:30", "GRADE", ["M009"])
};
var playable = EmptyBlockContinuityPolicy.NextPlayable(slots, x=>x.Codes);
Check(playable.Count == 2 && playable[0].Time == "00:15" && playable[0].Source == "GRADE" &&
    playable[1].Time == "00:30" && playable[1].Source == "GRADE",
    "three blank MAPA/GRADE windows cannot block next playable music");
Check(EmptyBlockContinuityPolicy.IsEmpty(Array.Empty<string>()), "zero codes are empty");
Check(!EmptyBlockContinuityPolicy.IsEmpty(["@TTS_WEATHER"]), "TTS is not empty");
Check(!EmptyBlockContinuityPolicy.IsEmpty(["PAUSA"]), "explicit PAUSA command is not blank");
var hard = new Slot("01:00", "MAPA", [], true);
Check(EmptyBlockContinuityPolicy.NextPlayable([hard,slots[3]], x=>x.Codes).Single() == slots[3],
    "empty hard-clock slot cannot interrupt the AR");
Console.WriteLine("EMPTY_BLOCK_CONTINUITY_SMOKE_OK: MAPA/GRADE empty, across slots, TTS, PAUSA, hard clock");
record Slot(string Time, string Source, string[] Codes, bool Hard = false);
''',encoding='utf-8')
print('EMPTY_BLOCK_CONTINUITY_PATCH_OK')