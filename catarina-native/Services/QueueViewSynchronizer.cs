using System.Collections.ObjectModel;
using Catarina.Native.Models;

namespace Catarina.Native.Services;

// Reuse WPF row objects so scroll, selected audio and drop target do not jump
// when the engine publishes a new snapshot every few seconds.
public static class QueueViewSynchronizer
{
    public static void Apply(ObservableCollection<QueueEntry> visible,
        IReadOnlyList<QueueEntry> snapshot)
    {
        for (var index = 0; index < snapshot.Count; index++)
        {
            var next = snapshot[index];
            if (index < visible.Count && visible[index].Id == next.Id)
            {
                Update(visible[index], next);
                continue;
            }
            var existingIndex = -1;
            for (var lookahead = index + 1; lookahead < visible.Count; lookahead++)
                if (visible[lookahead].Id == next.Id) { existingIndex = lookahead; break; }
            if (existingIndex >= 0)
            {
                visible.Move(existingIndex, index);
                Update(visible[index], next);
            }
            else visible.Insert(index, next);
        }
        while (visible.Count > snapshot.Count) visible.RemoveAt(visible.Count - 1);
    }

    private static void Update(QueueEntry target, QueueEntry source)
    {
        target.Code = source.Code;
        target.Title = source.Title;
        target.Kind = source.Kind;
        target.Path = source.Path;
        target.Loop = source.Loop;
        target.Enabled = source.Enabled;
        target.BlockKey = source.BlockKey;
        target.BlockLabel = source.BlockLabel;
        target.ClockFolder = source.ClockFolder;
        target.IsHardSchedule = source.IsHardSchedule;
        target.IsPauseCommand = source.IsPauseCommand;
    }
}
