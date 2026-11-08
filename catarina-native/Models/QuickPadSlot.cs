using System.ComponentModel;
using System.Runtime.CompilerServices;

namespace Catarina.Native.Models;

// Button configuration belongs to the native Studio only. The legacy R4P47
// files and their keyboard mappings are never modified during migration.
public sealed class QuickPadSlot : INotifyPropertyChanged
{
    private string _name = "Novo disparo";
    private string _path = "";
    private bool _loop;
    private string _shortcut = "";
    private string _color = "#285A77";
    private string _waveform = "▁▂▁▃▂▁▂▁";
    private bool _playing;
    private string _duration = "00:00";

    public required string Id { get; init; }
    public string Name { get => _name; set => Update(ref _name, value); }
    public string Path { get => _path; set { if (Update(ref _path, value)) Notify(nameof(HasAudio)); } }
    public bool HasAudio => !string.IsNullOrWhiteSpace(Path);
    public bool Loop { get => _loop; set => Update(ref _loop, value); }
    public string Shortcut { get => _shortcut; set => Update(ref _shortcut, value); }
    public string Color { get => _color; set => Update(ref _color, value); }
    public string Waveform { get => _waveform; set => Update(ref _waveform, value); }
    public string Duration { get => _duration; set => Update(ref _duration, value); }
    public bool IsPlaying { get => _playing; set => Update(ref _playing, value); }

    public event PropertyChangedEventHandler? PropertyChanged;

    private bool Update<T>(ref T field, T value, [CallerMemberName] string? name = null)
    {
        if (EqualityComparer<T>.Default.Equals(field, value)) return false;
        field = value;
        Notify(name);
        return true;
    }

    private void Notify(string? name) => PropertyChanged?.Invoke(this,
        new PropertyChangedEventArgs(name));
}
