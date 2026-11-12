using Catarina.Native.Services;

static void Assert(bool condition, string message)
{
    if (!condition) throw new Exception(message);
}
static FutureEditRebase.Result Apply(string[] old, string[] want, string[] current)
{
    Assert(FutureEditRebase.TryApply(old, null, want, null, current, null, out var r),
        $"Must rebase [{string.Join(' ', old)}] to [{string.Join(' ', want)}] over [{string.Join(' ', current)}]");
    return r;
}
// The studio keeps a stale WPF card after a deletion; a subsequent insertion
// must NOT resurrect the removed code and must not be rejected indefinitely.
Assert(Apply(["M001", "M002", "M003"], ["M001", "M002", "M003", "M004"],
    ["M001", "M003"]).Codes.SequenceEqual(["M001", "M003", "M004"]),
    "Stale insert resurrected removed M002");
Assert(Apply(["M001", "M002", "M003"], ["M001", "M003"],
    ["M001", "M002", "M003", "M004"]).Codes.SequenceEqual(["M001", "M003", "M004"]),
    "Stale deletion removed the wrong code or destroyed later insert");
Assert(Apply(["M001", "M002", "M003"], ["M003", "M001", "M002"],
    ["M001", "M002", "M003", "M004"]).Codes.SequenceEqual(["M003", "M001", "M002", "M004"]),
    "Stale move did not preserve later insert");
Assert(Apply(["C001", "C006", "C010"], ["C001", "C010"],
    ["C001", "C006", "C008", "C010"]).Codes.SequenceEqual(["C001", "C008", "C010"]),
    "MAPA deletion clobbered other commercial edits");
Assert(!FutureEditRebase.TryApply(["M001","M001","M003"],null,
    ["M001","M003"],null,["M001","M001","M003","M004"],null,out _),
    "Ambiguous duplicate code deletion was silently accepted");
Assert(!FutureEditRebase.TryApply(["M001","M002","M003"],null,
    [],null,["M001","M003"],null,out _),
    "Bulk removal over stale revisions must be rejected");
Assert(Apply(["M001", "M002"], ["M001", "M002", "M004"],
    ["M001", "M002"]).Codes.SequenceEqual(["M001", "M002", "M004"]),
    "Fresh append broken");
Console.WriteLine("FUTURE_EDIT_REBASE_SMOKE_OK: insert, delete, move, MAPA, duplicate, stale bulk");