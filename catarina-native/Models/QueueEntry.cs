using System.ComponentModel;
using System.Runtime.CompilerServices;

namespace Catarina.Native.Models;

// IDs independentes do caminho: mover um MP3 não significa duplicar a entrada.
public sealed class QueueEntry : INotifyPropertyChanged
{
    public event PropertyChangedEventHandler? PropertyChanged;
    private string _code = "";
    private string _title = "";
    private string _kind = "Música";
    private string _path = "";
    private bool _loop;
    private bool _enabled = true;
    private string _estimatedAtLabel = "—";
    private string _durationLabel = "—";
    private string _blockLabel = "";

    private bool Set<T>(ref T field, T value, [CallerMemberName] string property = "")
    {
        if (EqualityComparer<T>.Default.Equals(field, value)) return false;
        field = value;
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(property));
        return true;
    }

    public string Id { get; set; } = Guid.NewGuid().ToString("N");
    public string Code { get => _code; set => Set(ref _code, value); }
    public string Title { get => _title; set => Set(ref _title, value); }
    public string Kind { get => _kind; set => Set(ref _kind, value); }
    public string Path { get => _path; set => Set(ref _path, value); }
    public bool Loop
    {
        get => _loop;
        set
        {
            if (Set(ref _loop, value))
                PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(LoopLabel)));
        }
    }
    public bool Enabled
    {
        get => _enabled;
        set
        {
            if (Set(ref _enabled, value))
                PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(EnabledLabel)));
        }
    }
    public string EnabledLabel => Enabled ? "ATIVO" : "DESATIVADO";
    [System.Text.Json.Serialization.JsonIgnore]
    public string EstimatedAtLabel { get => _estimatedAtLabel; set => Set(ref _estimatedAtLabel, value); }
    [System.Text.Json.Serialization.JsonIgnore]
    public string DurationLabel { get => _durationLabel; set => Set(ref _durationLabel, value); }
    public string LoopLabel => Loop ? "↻ LOOP" : "";
    public string BlockKey { get; set; } = "";
    // Fingerprint of effective TXT content at preparation time.
    public string PlanFingerprint { get; set; } = "";
    // Horario-limite da janela do TXT; nao alterar depois de colocar na fila.
    public DateTime? ValidUntil { get; set; }
    public string BlockLabel { get => _blockLabel; set => Set(ref _blockLabel, value); }
    public string ClockFolder { get; set; } = "";

    // An explicit operator command in the same queue as audio, not an MP3.
    // Persisting it prevents a station restart from silently skipping PAUSA.
    public bool IsPauseCommand { get; set; }

    // Persisted with the queue. Normal GRADE/MAPA items remain false; only
    // spots inserted by the exact-time scheduler carry this safety marker.
    public bool IsHardSchedule { get; set; }

    public static QueueEntry FromFile(string path) => new()
    {
        Title = System.IO.Path.GetFileNameWithoutExtension(path),
        Path = System.IO.Path.GetFullPath(path)
    };

    public static QueueEntry PauseMarker() => new()
    {
        Code = "@PAUSA", Title = "PAUSA · AGUARDANDO PLAY",
        Kind = "pause", IsPauseCommand = true
    };
}

public sealed record AudioDeviceOption(string Id, string Name);
