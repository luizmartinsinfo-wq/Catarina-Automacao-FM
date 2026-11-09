import re

# AJUSTES OPERACIONAIS R3
# - excluir item pelo botão direito
# - remover bloco inteiro futuro
# - X e PRÓXIMO com mais destaque
# - cartões e comandos redimensionam conteúdo proporcionalmente
# - memória diária de rotação musical + separação simples de artista

xaml_file = root / "MainWindow.xaml"
xaml = xaml_file.read_text(encoding="utf-8")

def must_replace(text, old, new, label):
    if old not in text:
        raise SystemExit(label + " não encontrado")
    return text.replace(old, new, 1)

xaml = must_replace(xaml,
'''                          <ContextMenu>
                            <MenuItem Header="▶/■ CUE / STOP" Click="OperationalCueToggle_Click" />
                            <Separator />
                            <MenuItem Header="Criar / editar refrão e transição..." Click="AudioCueEditorForSelectedSchedule_Click" />
                          </ContextMenu>''',
'''                          <ContextMenu>
                            <MenuItem Header="▶/■ CUE / STOP" Click="OperationalCueToggle_Click" />
                            <Separator />
                            <MenuItem Header="✕ Excluir item da grade" Click="OperationalRemoveButton_Click" />
                            <MenuItem Header="▣ Remover bloco inteiro..." Click="OperationalRemoveBlockButton_Click" />
                            <Separator />
                            <MenuItem Header="Criar / editar refrão e transição..." Click="AudioCueEditorForSelectedSchedule_Click" />
                          </ContextMenu>''',
"contexto da playlist")

xaml = must_replace(xaml,
'''                <Button Content="✕" Padding="7,2" Click="OperationalRemoveButton_Click"
                        ToolTip="Excluir áudio selecionado" />''',
'''                <Button Content="✕" Padding="8,2" Click="OperationalRemoveButton_Click"
                        Background="#A93D45" BorderBrush="#FF8B92" BorderThickness="1.2"
                        Foreground="White" FontWeight="Bold" FontSize="13"
                        ToolTip="Excluir item selecionado da grade" />''',
"botão X")

xaml = must_replace(xaml,
'''              <Button Background="#78552E" FontWeight="Bold" Padding="4" Click="NextButton_Click">
                <StackPanel><TextBlock Text="⏭" FontSize="24" HorizontalAlignment="Center"/>
                  <TextBlock x:Name="LegacyNextName" Text="PRÓXIMO" FontSize="9" Margin="0,2,0,0" HorizontalAlignment="Center"/></StackPanel>
              </Button>''',
'''              <Button Background="#B96A24" BorderBrush="#FFC36A" BorderThickness="1.4"
                      Foreground="White" FontWeight="Bold" Padding="4" Click="NextButton_Click">
                <Viewbox Stretch="Uniform" StretchDirection="Both" Margin="2">
                  <StackPanel Width="88"><TextBlock Text="⏭" FontSize="24" HorizontalAlignment="Center"/>
                    <TextBlock x:Name="LegacyNextName" Text="PRÓXIMO" FontSize="9" Margin="0,2,0,0" HorizontalAlignment="Center"/></StackPanel>
                </Viewbox>
              </Button>''',
"botão PRÓXIMO")

xaml = must_replace(xaml,
'''                            <Button Content="▣ Bloco ON/OFF" Click="OperationalToggleBlockButton_Click" />
                            <Button Content="Excluir selecionado" Click="OperationalRemoveButton_Click" />''',
'''                            <Button Content="▣ Bloco ON/OFF" Click="OperationalToggleBlockButton_Click" />
                            <Button Content="Excluir selecionado" Click="OperationalRemoveButton_Click" />
                            <Button Content="Remover bloco inteiro" Click="OperationalRemoveBlockButton_Click" />''',
"botão remover bloco")

# Viewbox nos quatro cartões do topo.
for old, new in [
('''              <StackPanel>
                <TextBlock Foreground="#8CE1CA" FontSize="9" FontWeight="Bold">EM EXECUÇÃO</TextBlock>
                <TextBlock x:Name="LegacyElapsedText" FontSize="20" FontWeight="Bold" Foreground="#6FF4CD" Margin="0,5,0,0">00:00</TextBlock>
                <TextBlock x:Name="LegacyPlaybackModeText" Foreground="#99C7B9" FontSize="9">PARADO</TextBlock>
              </StackPanel>''',
'''              <Viewbox Stretch="Uniform" StretchDirection="Both"><StackPanel Width="118">
                <TextBlock Foreground="#8CE1CA" FontSize="9" FontWeight="Bold">EM EXECUÇÃO</TextBlock>
                <TextBlock x:Name="LegacyElapsedText" FontSize="20" FontWeight="Bold" Foreground="#6FF4CD" Margin="0,5,0,0">00:00</TextBlock>
                <TextBlock x:Name="LegacyPlaybackModeText" Foreground="#99C7B9" FontSize="9">PARADO</TextBlock>
              </StackPanel></Viewbox>'''),
('''              <StackPanel>
                <TextBlock Foreground="#9BC7E8" FontSize="9" FontWeight="Bold">PRÓXIMO ÁUDIO</TextBlock>
                <TextBlock x:Name="LegacyNextAudioText" FontSize="18" FontWeight="Bold" Foreground="#C5E9FF" Margin="0,6,0,0">--:--</TextBlock>
                <TextBlock Foreground="#769CB6" FontSize="9">tempo restante</TextBlock>
              </StackPanel>''',
'''              <Viewbox Stretch="Uniform" StretchDirection="Both"><StackPanel Width="118">
                <TextBlock Foreground="#9BC7E8" FontSize="9" FontWeight="Bold">PRÓXIMO ÁUDIO</TextBlock>
                <TextBlock x:Name="LegacyNextAudioText" FontSize="18" FontWeight="Bold" Foreground="#C5E9FF" Margin="0,6,0,0">--:--</TextBlock>
                <TextBlock Foreground="#769CB6" FontSize="9">tempo restante</TextBlock>
              </StackPanel></Viewbox>'''),
('''              <StackPanel>
                <TextBlock Foreground="#E7C78D" FontSize="9" FontWeight="Bold">PRÓXIMA PAUSA</TextBlock>
                <TextBlock x:Name="LegacyNextPauseText" FontSize="18" FontWeight="Bold" Foreground="#FFE4A0" Margin="0,6,0,0">--:--</TextBlock>
                <TextBlock Foreground="#B59A66" FontSize="9">até a pausa</TextBlock>
              </StackPanel>''',
'''              <Viewbox Stretch="Uniform" StretchDirection="Both"><StackPanel Width="118">
                <TextBlock Foreground="#E7C78D" FontSize="9" FontWeight="Bold">PRÓXIMA PAUSA</TextBlock>
                <TextBlock x:Name="LegacyNextPauseText" FontSize="18" FontWeight="Bold" Foreground="#FFE4A0" Margin="0,6,0,0">--:--</TextBlock>
                <TextBlock Foreground="#B59A66" FontSize="9">até a pausa</TextBlock>
              </StackPanel></Viewbox>'''),
('''              <StackPanel>
                <TextBlock Foreground="#9BC7E8" FontSize="9" FontWeight="Bold">PRÓXIMO BLOCO</TextBlock>
                <TextBlock x:Name="LegacyGradeStatusText" FontSize="18" FontWeight="Bold" Foreground="#C5E9FF" Margin="0,6,0,0">--:--</TextBlock>
                <TextBlock Foreground="#769CB6" FontSize="9">GRADE / MAPA</TextBlock>
              </StackPanel>''',
'''              <Viewbox Stretch="Uniform" StretchDirection="Both"><StackPanel Width="118">
                <TextBlock Foreground="#9BC7E8" FontSize="9" FontWeight="Bold">PRÓXIMO BLOCO</TextBlock>
                <TextBlock x:Name="LegacyGradeStatusText" FontSize="18" FontWeight="Bold" Foreground="#C5E9FF" Margin="0,6,0,0">--:--</TextBlock>
                <TextBlock Foreground="#769CB6" FontSize="9">GRADE / MAPA</TextBlock>
              </StackPanel></Viewbox>''')
]:
    xaml = must_replace(xaml, old, new, "cartão superior")

# Viewbox nos três cards Última / No Ar / Próxima.
for old, new in [
('''              <StackPanel><TextBlock Foreground="#91ABC2" FontSize="9" FontWeight="Bold">ÚLTIMA MÚSICA</TextBlock>
                <TextBlock x:Name="LegacyLastAudioText" FontSize="12" FontWeight="SemiBold" TextTrimming="CharacterEllipsis">Aguardando</TextBlock></StackPanel>''',
'''              <Viewbox Stretch="Uniform" StretchDirection="Both"><StackPanel Width="180"><TextBlock Foreground="#91ABC2" FontSize="9" FontWeight="Bold">ÚLTIMA MÚSICA</TextBlock>
                <TextBlock x:Name="LegacyLastAudioText" FontSize="12" FontWeight="SemiBold" TextTrimming="CharacterEllipsis">Aguardando</TextBlock></StackPanel></Viewbox>'''),
('''              <StackPanel><TextBlock Foreground="#FFE1A7" FontSize="10" FontWeight="Bold">● NO AR</TextBlock>
                <TextBlock Text="{Binding Text, ElementName=NowPlayingText}" FontSize="15" TextTrimming="CharacterEllipsis" FontWeight="Bold" />
                <TextBlock Text="Reprodução automática no ar" Foreground="#DAB98B" FontSize="9" /></StackPanel>''',
'''              <Viewbox Stretch="Uniform" StretchDirection="Both"><StackPanel Width="270"><TextBlock Foreground="#FFE1A7" FontSize="10" FontWeight="Bold">● NO AR</TextBlock>
                <TextBlock Text="{Binding Text, ElementName=NowPlayingText}" FontSize="15" TextTrimming="CharacterEllipsis" FontWeight="Bold" />
                <TextBlock Text="Reprodução automática no ar" Foreground="#DAB98B" FontSize="9" /></StackPanel></Viewbox>'''),
('''              <StackPanel><TextBlock Foreground="#9DC8E7" FontSize="9" FontWeight="Bold">PRÓXIMA MÚSICA</TextBlock>
                <TextBlock x:Name="LegacyNextAudioNameText" Text="Aguardando" FontSize="12" TextTrimming="CharacterEllipsis" FontWeight="SemiBold" /></StackPanel>''',
'''              <Viewbox Stretch="Uniform" StretchDirection="Both"><StackPanel Width="180"><TextBlock Foreground="#9DC8E7" FontSize="9" FontWeight="Bold">PRÓXIMA MÚSICA</TextBlock>
                <TextBlock x:Name="LegacyNextAudioNameText" Text="Aguardando" FontSize="12" TextTrimming="CharacterEllipsis" FontWeight="SemiBold" /></StackPanel></Viewbox>''')
]:
    xaml = must_replace(xaml, old, new, "card do deck")

# Os demais comandos do transporte também escalam dentro do próprio botão.
for old, new in [
('''                <StackPanel><TextBlock x:Name="LegacyPlayIcon" Text="▶" FontSize="25" HorizontalAlignment="Center"/>
                  <TextBlock x:Name="LegacyPlayName" Text="PLAY" FontSize="9" Margin="0,2,0,0" HorizontalAlignment="Center"/></StackPanel>''',
'''                <Viewbox Stretch="Uniform" StretchDirection="Both" Margin="2"><StackPanel Width="88"><TextBlock x:Name="LegacyPlayIcon" Text="▶" FontSize="25" HorizontalAlignment="Center"/>
                  <TextBlock x:Name="LegacyPlayName" Text="PLAY" FontSize="9" Margin="0,2,0,0" HorizontalAlignment="Center"/></StackPanel></Viewbox>'''),
('''                <StackPanel><TextBlock Text="✋Ⅱ" FontSize="22" HorizontalAlignment="Center"/>
                  <TextBlock x:Name="LegacyPauseName" Text="PAUSA" FontSize="9" Margin="0,2,0,0" HorizontalAlignment="Center"/></StackPanel>''',
'''                <Viewbox Stretch="Uniform" StretchDirection="Both" Margin="2"><StackPanel Width="88"><TextBlock Text="✋Ⅱ" FontSize="22" HorizontalAlignment="Center"/>
                  <TextBlock x:Name="LegacyPauseName" Text="PAUSA" FontSize="9" Margin="0,2,0,0" HorizontalAlignment="Center"/></StackPanel></Viewbox>'''),
('''                <StackPanel><TextBlock Text="⌖" FontSize="25" HorizontalAlignment="Center"/>
                  <TextBlock x:Name="LegacyCenterName" Text="CENTRALIZAR" FontSize="9" Margin="0,2,0,0" HorizontalAlignment="Center"/></StackPanel>''',
'''                <Viewbox Stretch="Uniform" StretchDirection="Both" Margin="2"><StackPanel Width="88"><TextBlock Text="⌖" FontSize="25" HorizontalAlignment="Center"/>
                  <TextBlock x:Name="LegacyCenterName" Text="CENTRALIZAR" FontSize="9" Margin="0,2,0,0" HorizontalAlignment="Center"/></StackPanel></Viewbox>'''),
('''                <StackPanel><TextBlock Text="■" FontSize="24" HorizontalAlignment="Center"/>
                  <TextBlock x:Name="LegacyStopName" Text="PARAR TUDO" FontSize="9" Margin="0,2,0,0" HorizontalAlignment="Center"/></StackPanel>''',
'''                <Viewbox Stretch="Uniform" StretchDirection="Both" Margin="2"><StackPanel Width="88"><TextBlock Text="■" FontSize="24" HorizontalAlignment="Center"/>
                  <TextBlock x:Name="LegacyStopName" Text="PARAR TUDO" FontSize="9" Margin="0,2,0,0" HorizontalAlignment="Center"/></StackPanel></Viewbox>''')
]:
    xaml = must_replace(xaml, old, new, "comando de transporte")

xaml_file.write_text(xaml, encoding="utf-8")

engine_file = root / "Services" / "StudioPlaybackEngine.cs"
engine = engine_file.read_text(encoding="utf-8")
old = '''    public void Remove(string id)
    {
        lock (_sync) _queue.RemoveAll(q => q.Id == id);
        QueueChanged?.Invoke();
    }
'''
new = old + '''
    public int RemoveBlock(string blockKey)
    {
        if (string.IsNullOrWhiteSpace(blockKey)) return 0;
        int removed;
        lock (_sync)
            removed = _queue.RemoveAll(q => string.Equals(q.BlockKey, blockKey,
                StringComparison.OrdinalIgnoreCase));
        if (removed > 0) QueueChanged?.Invoke();
        return removed;
    }
'''
engine = must_replace(engine, old, new, "Remove do motor")
engine_file.write_text(engine, encoding="utf-8")

main_file = root / "MainWindow.xaml.cs"
main = main_file.read_text(encoding="utf-8")
main = must_replace(main,
'''            if (_lastStarted is not null)
                _playedHistory = RecentPlaybackHistory.Append(_playedHistory,
                    _lastStarted, DateTime.Now);''',
'''            if (_lastStarted is not null)
            {
                _playedHistory = RecentPlaybackHistory.Append(_playedHistory,
                    _lastStarted, DateTime.Now);
                PlaybackRotationMemory.Replace(_playedHistory);
            }''',
"append do histórico")
main = must_replace(main,
'''            _playedHistory = RecentPlaybackHistory.Normalize(state.PlaybackHistory);''',
'''            _playedHistory = RecentPlaybackHistory.Normalize(state.PlaybackHistory);
            PlaybackRotationMemory.Replace(_playedHistory);''',
"carga do histórico")

anchor = '''    private void OperationalScheduleGrid_PreviewKeyDown(object sender, KeyEventArgs e)
    {'''
handler = '''    private void OperationalRemoveBlockButton_Click(object sender, RoutedEventArgs e)
    {
        _lastOperationalInteraction = DateTime.Now;
        var selected = SelectedOperationalRow();
        if (selected is null)
        {
            SetStatus("Selecione um item do bloco que deseja remover.", true);
            return;
        }
        if (!CanDeleteOperationalRow(selected)) return;

        var blockKey = selected.QueuedItem?.BlockKey;
        if (string.IsNullOrWhiteSpace(blockKey) && selected.PlannedItem is { } plannedKey)
            blockKey = ManualBatchPreparationPlanner.Key(plannedKey.Block);
        if (string.IsNullOrWhiteSpace(blockKey) ||
            !(blockKey.StartsWith("GRADE|", StringComparison.OrdinalIgnoreCase) ||
              blockKey.StartsWith("MAPA|", StringComparison.OrdinalIgnoreCase)))
        {
            SetStatus("Este item não pertence a um bloco GRADE/MAPA removível.", true);
            return;
        }

        var current = _engine.CurrentEntrySnapshot();
        if (current is not null && string.Equals(current.BlockKey, blockKey,
                StringComparison.OrdinalIgnoreCase))
        {
            SetStatus("O bloco que está NO AR não pode ser removido inteiro. Remova apenas blocos seguintes.", true);
            return;
        }

        var source = blockKey.StartsWith("MAPA|", StringComparison.OrdinalIgnoreCase)
            ? "COMERCIAL" : "MUSICAL";
        if (MessageBox.Show(this,
                $"Remover o bloco {source} inteiro da programação atual?\\n\\n" +
                "O bloco em execução não será afetado. Esta ação vale para o bloco selecionado e seus itens restantes.",
                "Remover bloco inteiro", MessageBoxButton.YesNo, MessageBoxImage.Warning,
                MessageBoxResult.No) != MessageBoxResult.Yes) return;

        var queued = _engine.QueueSnapshot().Where(item =>
            string.Equals(item.BlockKey, blockKey, StringComparison.OrdinalIgnoreCase)).ToArray();
        if (queued.Length > 0)
        {
            foreach (var row in _mainAllRows.Where(row => string.Equals(
                         ManualBatchPreparationPlanner.Key(row.Block), blockKey,
                         StringComparison.OrdinalIgnoreCase)))
                _operatorSuppressedPlanKeys.Add(TimelineExecutionProjection.RowKey(row));

            _preparedKeys.Add(blockKey);
            _selectedOperationalKey = null;
            _operationalScheduleSignature = "";
            var removed = _engine.RemoveBlock(blockKey);
            RefreshOperationalSchedule(_engine.CurrentEntrySnapshot(), _engine.QueueSnapshot());
            SaveSession(silent: true);
            SetStatus($"Bloco {source.ToLowerInvariant()} removido · {removed} item(ns).");
            return;
        }

        if (selected.PlannedItem is not { } planned)
        {
            SetStatus("O bloco selecionado não está mais disponível para remoção.", true);
            return;
        }

        if (TryCommitFutureCodes(planned.Block, Array.Empty<string>(),
                "Bloco inteiro removido", Array.Empty<string>()))
        {
            foreach (var row in _mainAllRows.Where(row => string.Equals(
                         ManualBatchPreparationPlanner.Key(row.Block), blockKey,
                         StringComparison.OrdinalIgnoreCase)))
                _operatorSuppressedPlanKeys.Add(TimelineExecutionProjection.RowKey(row));
            SaveSession(silent: true);
        }
    }

'''
if anchor not in main:
    raise SystemExit("âncora do Delete não encontrada")
main = main.replace(anchor, handler + anchor, 1)
main_file.write_text(main, encoding="utf-8")

history_file = root / "Services" / "RecentPlaybackHistory.cs"
history = history_file.read_text(encoding="utf-8")
history = history.replace("public const int MaximumItems = 50;",
                          "public const int MaximumItems = 500;", 1)
history_file.write_text(history, encoding="utf-8")

projection_file = root / "Services" / "OperationalScheduleProjection.cs"
projection = projection_file.read_text(encoding="utf-8")
projection = must_replace(projection,
    "        var history = RecentPlaybackHistory.Normalize(recentHistory);",
    "        var history = RecentPlaybackHistory.Normalize(recentHistory, 50);",
    "histórico visual")
projection_file.write_text(projection, encoding="utf-8")

rotation_file = root / "Services" / "PlaybackRotationMemory.cs"
rotation_file.write_text(r'''using System.IO;
using Catarina.Native.Models;

namespace Catarina.Native.Services;

public static class PlaybackRotationMemory
{
    private static readonly object Sync = new();
    private static PlayedAudioHistoryItem[] _history = [];

    public static void Replace(IEnumerable<PlayedAudioHistoryItem>? history)
    {
        lock (Sync) _history = RecentPlaybackHistory.Normalize(history).ToArray();
    }

    public static PlaybackRotationSnapshot Snapshot(DateTime? now = null)
    {
        PlayedAudioHistoryItem[] copy;
        lock (Sync) copy = _history.ToArray();
        var at = now ?? DateTime.Now;
        var today = copy.Where(item => item.PassedAt.Date == at.Date &&
                IsMusic(item.Audio)).ToArray();
        var recentArtists = today.Reverse()
            .Select(item => ArtistKey(item.Audio.Title, item.Audio.Path))
            .Where(key => key.Length > 0)
            .Distinct(StringComparer.OrdinalIgnoreCase).Take(4)
            .ToHashSet(StringComparer.OrdinalIgnoreCase);
        var playedToday = today.Select(item => NormalizePath(item.Audio.Path))
            .Where(path => path.Length > 0)
            .ToHashSet(StringComparer.OrdinalIgnoreCase);
        var lastPlayed = today.Where(item => NormalizePath(item.Audio.Path).Length > 0)
            .GroupBy(item => NormalizePath(item.Audio.Path), StringComparer.OrdinalIgnoreCase)
            .ToDictionary(group => group.Key, group => group.Max(item => item.PassedAt),
                StringComparer.OrdinalIgnoreCase);
        return new PlaybackRotationSnapshot(playedToday, recentArtists, lastPlayed);
    }

    public static string ArtistKey(string? title, string? path)
    {
        var text = (title ?? "").Trim();
        if (text.Length == 0 && !string.IsNullOrWhiteSpace(path))
            text = Path.GetFileNameWithoutExtension(path);
        text = text.Replace('_', ' ').Trim();
        foreach (var separator in new[] { " - ", " – ", " — ", " | " })
        {
            var index = text.IndexOf(separator, StringComparison.Ordinal);
            if (index > 1) return string.Join(' ', text[..index]
                .Split(' ', StringSplitOptions.RemoveEmptyEntries))
                .Trim().ToUpperInvariant();
        }
        return "";
    }

    public static string NormalizePath(string? path)
    {
        if (string.IsNullOrWhiteSpace(path)) return "";
        try { return Path.GetFullPath(path); } catch { return path; }
    }

    private static bool IsMusic(QueueEntry item)
    {
        var kind = item.Kind ?? "";
        return kind.Contains("music", StringComparison.OrdinalIgnoreCase) ||
               kind.Contains("música", StringComparison.OrdinalIgnoreCase) ||
               kind.Contains("musica", StringComparison.OrdinalIgnoreCase);
    }
}

public sealed record PlaybackRotationSnapshot(
    ISet<string> PlayedTodayPaths, ISet<string> RecentArtists,
    IReadOnlyDictionary<string, DateTime> LastPlayedByPath);
''', encoding="utf-8")

picker_file = root / "Services" / "StableCatalogPicker.cs"
picker = picker_file.read_text(encoding="utf-8")
old = '''        if (pool.Length == 0) return null;
        var seed = $"{block.Source}|{block.ScheduledAt:yyyy-MM-ddTHH:mm}|" +
            $"{block.SourceFile}|{code.ToUpperInvariant()}|{occurrence}";
        var digest = SHA256.HashData(Encoding.UTF8.GetBytes(seed));
        var start = (int)(BinaryPrimitives.ReadUInt32BigEndian(digest) % (uint)pool.Length);
        for (var offset = 0; offset < pool.Length; offset++)
        {
            var candidate = pool[(start + offset) % pool.Length];
            if (!alreadyUsed.Contains(candidate.Path))
            {
                alreadyUsed.Add(candidate.Path);
                return candidate;
            }
        }
        var repeated = pool[start];
        alreadyUsed.Add(repeated.Path);
        return repeated;'''
new = '''        if (pool.Length == 0) return null;
        var seed = $"{block.Source}|{block.ScheduledAt:yyyy-MM-ddTHH:mm}|" +
            $"{block.SourceFile}|{code.ToUpperInvariant()}|{occurrence}";
        var digest = SHA256.HashData(Encoding.UTF8.GetBytes(seed));
        var start = (int)(BinaryPrimitives.ReadUInt32BigEndian(digest) % (uint)pool.Length);

        var rotation = PlaybackRotationMemory.Snapshot(block.ScheduledAt);
        CatalogCode? Pick(Func<CatalogCode, bool> allowed)
        {
            for (var offset = 0; offset < pool.Length; offset++)
            {
                var candidate = pool[(start + offset) % pool.Length];
                if (alreadyUsed.Contains(candidate.Path) || !allowed(candidate)) continue;
                alreadyUsed.Add(candidate.Path);
                return candidate;
            }
            return null;
        }

        var selected = Pick(candidate =>
            !rotation.PlayedTodayPaths.Contains(PlaybackRotationMemory.NormalizePath(candidate.Path)) &&
            !rotation.RecentArtists.Contains(PlaybackRotationMemory.ArtistKey(
                candidate.Title, candidate.Path)));
        selected ??= Pick(candidate => !rotation.PlayedTodayPaths.Contains(
            PlaybackRotationMemory.NormalizePath(candidate.Path)));
        if (selected is not null) return selected;

        var oldest = pool.Where(candidate => !alreadyUsed.Contains(candidate.Path))
            .OrderBy(candidate => rotation.LastPlayedByPath.TryGetValue(
                PlaybackRotationMemory.NormalizePath(candidate.Path), out var at)
                    ? at : DateTime.MinValue)
            .ThenBy(candidate => candidate.Path, StringComparer.OrdinalIgnoreCase)
            .FirstOrDefault();
        if (oldest is not null)
        {
            alreadyUsed.Add(oldest.Path);
            return oldest;
        }

        var repeated = pool[start];
        alreadyUsed.Add(repeated.Path);
        return repeated;'''
picker = must_replace(picker, old, new, "sorteio estável")
picker_file.write_text(picker, encoding="utf-8")
