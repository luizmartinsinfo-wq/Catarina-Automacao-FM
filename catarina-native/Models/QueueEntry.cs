namespace Catarina.Native.Models;

// IDs independentes do caminho: mover um MP3 não significa duplicar a entrada.
public sealed class QueueEntry
{
    public string Id { get; set; } = Guid.NewGuid().ToString("N");
    public string Code { get; set; } = "";
    public string Title { get; set; } = "";
    public string Kind { get; set; } = "Música";
    public string Path { get; set; } = "";
    public bool Loop { get; set; }
    public bool Enabled { get; set; } = true;
    public string EnabledLabel => Enabled ? "ATIVO" : "DESATIVADO";
    [System.Text.Json.Serialization.JsonIgnore]
    public string EstimatedAtLabel { get; set; } = "—";
    [System.Text.Json.Serialization.JsonIgnore]
    public string DurationLabel { get; set; } = "—";
    public string LoopLabel => Loop ? "↻ LOOP" : "";
    public string BlockKey { get; set; } = "";
    public string BlockLabel { get; set; } = "";
    public string ClockFolder { get; set; } = "";

    public static QueueEntry FromFile(string path) => new()
    {
        Title = System.IO.Path.GetFileNameWithoutExtension(path),
        Path = System.IO.Path.GetFullPath(path)
    };
}

public sealed record AudioDeviceOption(string Id, string Name);
