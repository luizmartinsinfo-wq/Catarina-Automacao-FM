using System.IO;
using Catarina.Native.Services;
using Catarina.PlaylistCoreV2;

static void Check(bool condition, string name)
{
    if (!condition) throw new Exception("STUDIO_JOURNAL_V2_FAILED: " + name);
}

var root = Path.Combine(Path.GetTempPath(), "catarina-studio-v2-journal-" + Guid.NewGuid().ToString("N"));
var grade = Path.Combine(root, "Grade");
var mapa = Path.Combine(root, "Mapa");
Directory.CreateDirectory(grade);
Directory.CreateDirectory(mapa);
var statePath = Path.Combine(root, "playlist-v2.json");
var legacyPath = Path.Combine(root, "v28-original.json");
var gradeTxt = Path.Combine(grade, "GRADE.txt");
var date = new DateTime(2026, 11, 12, 14, 0, 0); // quinta-feira
File.WriteAllText(gradeTxt, "[QUINTA]\n14:00 M101 M102 M103\n14:15 M201 M202\n");
try
{
    var verified = ReadOnlyTxtPlanReader.ReadStationSources(grade, mapa, date.AddHours(-1));
    Check(verified.Errors.Count == 0, "Não foi possível ler o TXT real");
    Check(verified.Blocks.Count == 2, "TXT de quinta-feira não gerou dois blocos");
    var original = verified.Blocks.Single(x => x.ScheduledAt == date);
    var other = verified.Blocks.Single(x => x.ScheduledAt == date.AddMinutes(15));
    var adapter = new OperatorPlanJournalV2(statePath, legacyPath);
    Check(!adapter.IsReadOnly, "Adaptador iniciou em modo somente leitura");
    adapter.ImportVerifiedPlan(verified.Blocks, grade, mapa);
    Check(adapter.Apply(original, grade, mapa).Codes == "M101 M102 M103", "Import inicial incorreto");
    // Reused WPF positional card with IDENTICAL code must not bind to the
    // next occurrence's GUID when another editor removes an earlier item.
    var duplicate = new PlannedTxtBlock(date.AddMinutes(30), "14:30",
        "D001 D001 D001", "", "GRADE.txt", false) { Source = "GRADE" };
    adapter.ImportVerifiedPlan(new[] { duplicate }, grade, mapa);
    var staleDuplicateCard = PlannedAudioProjection.Create(new[] { duplicate })
        .Single(row => row.Position == 2);
    var uniqueId = BlockId.Create(DateOnly.FromDateTime(duplicate.ScheduledAt),
        TimeOnly.FromDateTime(duplicate.ScheduledAt), ScheduleSource.GRADE, duplicate.SourceFile);
    var directStore = new PlaylistStore(statePath);
    var firstDuplicate = directStore.Read().Blocks.Single(x=>x.Id==uniqueId).Items[0].Id;
    Check(directStore.Apply(new EditCommand(EditorOrigin.CatarinaGrade,
        EditKind.Remove, uniqueId, ItemId:firstDuplicate)).Outcome == EditOutcome.Applied,
        "Falhou remoção paralela de código repetido");
    Check(adapter.TryResolveExactItemId(staleDuplicateCard) is null,
        "Cartão antigo apontou para outro GUID com código igual após exclusão");
    adapter.Commit(original, new[] { "M101", "M103" }, original, grade, mapa,
        new[] { "", "" });
    var edited = adapter.Apply(original, grade, mapa);
    Check(edited.IsOperatorEdited && edited.Codes == "M101 M103", "Exclusão não persistiu");
    Check(adapter.Apply(other, grade, mapa).Codes == "M201 M202",
        "Editar um bloco afetou outro horário");

    // Um cartão WPF antigo não pode sobrescrever a edição já confirmada.
    var staleRejected = false;
    try
    {
        adapter.Commit(original, new[] { "M101", "M102", "M103", "M999" },
            original, grade, mapa, new[] { "", "", "", "" });
    }
    catch (InvalidOperationException) { staleRejected = true; }
    Check(staleRejected, "Cartão obsoleto conseguiu ressuscitar áudio excluído");
    Check(adapter.Apply(original, grade, mapa).Codes == "M101 M103",
        "Tentativa obsoleta modificou a playlist");

    adapter.Commit(edited, new[] { "M101", "M104", "M103" }, original, grade, mapa,
        new[] { "", "", "" });
    Check(adapter.Apply(original, grade, mapa).Codes == "M101 M104 M103",
        "Inserção depois de exclusão não preservou sequência");

    // Repete a importação e reinicia o adaptador: nenhuma releitura do TXT
    // nem reconstrução visual deve ressuscitar M102.
    adapter.ImportVerifiedPlan(verified.Blocks, grade, mapa);
    adapter = new OperatorPlanJournalV2(statePath, legacyPath);
    adapter.ImportVerifiedPlan(verified.Blocks, grade, mapa);
    var restarted = adapter.Apply(original, grade, mapa);
    Check(restarted.Codes == "M101 M104 M103", "Reinicialização ressuscitou M102");
    adapter.Commit(restarted, Array.Empty<string>(), original, grade, mapa,
        Array.Empty<string>());
    var tombstone = adapter.Apply(original, grade, mapa);
    Check(tombstone.IsOperatorEdited && tombstone.Codes.Length == 0,
        "Excluir último áudio não persistiu bloco vazio");

    adapter = new OperatorPlanJournalV2(statePath, legacyPath);
    adapter.ImportVerifiedPlan(verified.Blocks, grade, mapa);
    Check(adapter.Apply(original, grade, mapa).Codes.Length == 0,
        "Bloco vazio ressuscitou depois de reabrir");
    Check(adapter.Apply(other, grade, mapa).Codes == "M201 M202",
        "Bloco subsequente perdeu áudios");

    // Divergência externa: NUNCA substituir tombstone local por TXT.
    File.WriteAllText(gradeTxt, "[QUINTA]\n14:00 M101 M999\n14:15 M201 M202\n");
    var incoming = ReadOnlyTxtPlanReader.ReadStationSources(grade, mapa, date.AddHours(-1));
    adapter.ImportVerifiedPlan(incoming.Blocks, grade, mapa);
    var conflict = adapter.Apply(incoming.Blocks.Single(x => x.ScheduledAt == date), grade, mapa);
    Check(conflict.OperatorConflict, "Grade/Mapa alterado não sinalizou conflito");
    Check(conflict.IsOperatorEdited && conflict.Codes.Length == 0,
        "A tela exibiu os códigos do TXT sobre o bloco excluído (ressurreição visual)");
    var core = new PlaylistStore(statePath);
    var actual = core.Read().Blocks.Single(b => b.Id.Clock == TimeOnly.FromDateTime(date));
    Check(actual.OperatorEdited && actual.Items.Count == 0 &&
          actual.PendingSourceFingerprint is not null,
          "Importação externa sobrescreveu exclusão intencional");
    Console.WriteLine("STUDIO_JOURNAL_V2_ACCEPTANCE_OK: edit, insert, stale reject, " +
        "TXT reload, restart, empty tombstone, external conflict, next block preserved");
}
finally { Directory.Delete(root, recursive: true); }
