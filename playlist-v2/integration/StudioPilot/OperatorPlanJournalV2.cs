using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Globalization;
using Catarina.PlaylistCoreV2;
using Catarina.Native.Services;

namespace Catarina.Native.Services;

/// <summary>
/// Compatibility adapter for the legacy WPF editor, feeder and hard-clock.
/// All NEW edits go to one V2 transactional store; official TXT is read-only.
/// The original v28 journal is read for migration ONLY and is never modified.
/// No transport, device, TTS or XAML is touched here.
/// </summary>
public sealed class OperatorPlanJournalV2
{
    private readonly object _gate = new();
    private readonly OperatorPlanJournal _legacy;
    private readonly PlaylistStore _store;
    private PlaylistState _cache = new();
    private DateTime _stampUtc = DateTime.MinValue;
    private long _stampSize = -1;
    private string _failure = "";
    private string _gradeFolder = "";
    private string _mapFolder = "";
    private readonly Dictionary<BlockId,PlannedTxtBlock> _verified = new();
    public string StateFile { get; }

    public OperatorPlanJournalV2(string? stateFile = null, string? legacyFile = null)
    {
        StateFile = stateFile ?? Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
            "CatarinaNative", "playlist-v2-pilot.json");
        _legacy = new OperatorPlanJournal(legacyFile);
        _store = new PlaylistStore(StateFile);
        try { _cache = _store.Read(); RememberStamp(); }
        catch (Exception ex) when (ex is IOException or InvalidDataException or UnauthorizedAccessException)
        {
            _failure = "Playlist V2 indisponível: " + ex.Message;
        }
    }

    public bool IsReadOnly => _legacy.IsReadOnly || _failure.Length > 0;
    public string LoadError => _legacy.IsReadOnly ? _legacy.LoadError : _failure;
    public int Count { get { lock (_gate) { if (IsReadOnly) return 0; RefreshCache();
        return _cache.Blocks.Count(x=>x.OperatorEdited); } } }

    private void RememberStamp()
    {
        var f = new FileInfo(StateFile);
        _stampUtc = f.Exists ? f.LastWriteTimeUtc : DateTime.MinValue;
        _stampSize = f.Exists ? f.Length : -1;
    }
    private void RefreshCache(bool force = false)
    {
        EnsureWritable();
        var f = new FileInfo(StateFile);
        var date = f.Exists ? f.LastWriteTimeUtc : DateTime.MinValue;
        var size = f.Exists ? f.Length : -1;
        if (!force && date == _stampUtc && size == _stampSize) return;
        try { _cache = _store.Read(); RememberStamp(); }
        catch (Exception ex) when (ex is IOException or InvalidDataException or UnauthorizedAccessException)
        {
            _failure = "Playlist V2 não pôde ser lida; edição e automação bloqueadas: " + ex.Message;
            throw new InvalidOperationException(_failure, ex);
        }
    }
    private void EnsureWritable()
    {
        if (IsReadOnly) throw new InvalidOperationException(LoadError);
    }

    private static BlockId Identity(PlannedTxtBlock block) => BlockId.Create(
        DateOnly.FromDateTime(block.ScheduledAt), TimeOnly.FromDateTime(block.ScheduledAt),
        block.Source.Equals("MAPA", StringComparison.OrdinalIgnoreCase)
            ? ScheduleSource.MAPA : ScheduleSource.GRADE, block.SourceFile);

    private static string[] Tokens(string codes) =>
        System.Text.RegularExpressions.Regex.Split(codes.Trim(), @"[\s,;|]+")
            .Where(x=>x.Length>0).ToArray();

    private static SourceItem[] SourceItems(string codes, IReadOnlyList<string>? paths = null)
    {
        var parts = Tokens(codes);
        if (paths is not null && paths.Count!=0 && paths.Count!=parts.Length)
            throw new InvalidOperationException("Arquivos fixados não correspondem aos códigos do bloco.");
        return parts.Select((c,i)=>new SourceItem(
            c.Equals("@PAUSA",StringComparison.OrdinalIgnoreCase) ? PlaylistKind.Pause :
            c.Equals("@LEITURA",StringComparison.OrdinalIgnoreCase) ? PlaylistKind.Reading :
            PlaylistKind.Audio, c,
            paths is not null && i<paths.Count && paths[i].Length>0 ? paths[i] : null)).ToArray();
    }

    private static TxtBlock Raw(PlannedTxtBlock raw) =>
        new(Identity(raw),raw.HardStart,SourceItems(raw.Codes));

    /// <summary>Import verified raw TXT as one transaction, preserving other days.
    /// This is called BEFORE per-row Apply during the 24h reader pass.</summary>
    public void ImportVerifiedPlan(IReadOnlyList<PlannedTxtBlock> verified,
        string gradeFolder, string mapFolder)
    {
        lock (_gate)
        {
            EnsureWritable();
            _gradeFolder = gradeFolder;
            _mapFolder = mapFolder;
            var blocks = verified.Where(b=>!b.IsOperatorEdited).Select(Raw).ToArray();
            // Do not treat an omitted partial day as an operator deletion.
            try
            {
                _cache = _store.ReconcileVerifiedBlocks(blocks);
                RememberStamp();
                foreach(var block in verified) _verified[Identity(block)] = block;
            }
            catch (Exception ex) when (ex is IOException or InvalidDataException or UnauthorizedAccessException)
            {
                _failure = "Falha ao reconciliar TXT com V2: " + ex.Message;
                throw new InvalidOperationException(_failure,ex);
            }
        }
    }

    public PlannedTxtBlock Apply(PlannedTxtBlock incoming, string gradeFolder, string mapFolder)
    {
        lock (_gate)
        {
            EnsureWritable();
            _gradeFolder=gradeFolder; _mapFolder=mapFolder;
            // Some callers reapply a view model already modified by this
            // adapter. Never reimport its edited codes as the official TXT.
            var raw = incoming.IsOperatorEdited && incoming.OriginalCodes.Length>0
                ? incoming with { Codes=incoming.OriginalCodes,IsOperatorEdited=false }
                : incoming;
            var id = Identity(raw);
            RefreshCache();
            var block = _cache.Blocks.SingleOrDefault(b=>b.Id==id);
            var expectedRaw = Raw(raw);
            var fingerprint = PlaylistRules.Fingerprint(expectedRaw.HardStart,expectedRaw.Items);
            if (block is null || block.SourceFingerprint != fingerprint && !block.OperatorEdited)
            {
                _cache = _store.ReconcileVerifiedBlocks([expectedRaw]);
                RememberStamp();
                block = _cache.Blocks.SingleOrDefault(b=>b.Id==id);
            }
            else if (block.OperatorEdited && block.SourceFingerprint!=fingerprint &&
                     block.PendingSourceFingerprint!=fingerprint)
            {
                _cache = _store.ReconcileVerifiedBlocks([expectedRaw]);
                RememberStamp();
                block = _cache.Blocks.SingleOrDefault(b=>b.Id==id);
            }
            if (block is null) throw new InvalidOperationException("Bloco não importado na V2");
            _verified[id]=raw;

            // Old operator edits are migrated exactly ONCE. The original v28
            // file remains a rollback artifact; a persistent migration marker
            // prevents it being replayed after an intentional V2 reset.
            if (!block.OperatorEdited && !block.LegacyMigrationProcessed && _legacy.HasChange(raw))
            {
                var old = _legacy.Apply(raw,gradeFolder,mapFolder);
                if (old.OperatorConflict)
                    return raw with { OperatorConflict=true,OriginalCodes=raw.Codes };
                var migrated = _store.ReplaceBlockCodes(id,block.Version,
                    SourceItems(old.Codes,old.PinnedAudioPaths),EditorOrigin.Studio,
                    legacyMigration:true);
                if (migrated.Outcome is EditOutcome.Conflict or EditOutcome.BlockMissing)
                    throw new InvalidOperationException("Migração de alteração v28 conflitante; nada sobrescrito.");
                _cache = migrated.Snapshot;
                RememberStamp();
                block = _cache.Blocks.Single(b=>b.Id==id);
            }

            // A divergent Grade/Mapa TXT is a CONFLICT, not the published
            // sequence. Returning raw.Codes here would visually resurrect
            // deliberately removed audio (including an empty tombstone).
            // Display the persisted operator sequence even while blocking
            // further writes until the source conflict is resolved.
            if (block.PendingSourceFingerprint is not null)
                return raw with {
                    Codes=string.Join(" ",block.Items.Select(i=>i.Code)),
                    OriginalCodes=raw.Codes,
                    IsOperatorEdited=block.OperatorEdited,
                    OperatorConflict=true,
                    PinnedAudioPaths=block.Items.Select(i=>i.PinnedPath ?? "").ToArray()
                };
            if (!block.OperatorEdited) return raw;
            return raw with {
                Codes=string.Join(" ",block.Items.Select(i=>i.Code)),
                OriginalCodes=raw.Codes,IsOperatorEdited=true,
                PinnedAudioPaths=block.Items.Select(i=>i.PinnedPath ?? "").ToArray()
            };
        }
    }

    /// <summary>Stable V2 UI click identity. If the WPF row is stale or
    /// a repeated code no longer matches this occurrence, fail closed.
    /// This is a lookup only; never use it to delete another position.</summary>
    public IReadOnlyDictionary<string,Guid> StableCardKeys(
        IReadOnlyList<OperationalScheduleRow> rows)
    {
        lock(_gate)
        {
            var result=new Dictionary<string,Guid>(StringComparer.OrdinalIgnoreCase);
            if (IsReadOnly) return result;
            RefreshCache();
            var blocks=_cache.Blocks.ToDictionary(b=>b.Id);
            foreach(var row in rows)
            {
                if (row.QueuedItem is not null || row.PlannedItem is not { } planned ||
                    planned.Position<1 || !blocks.TryGetValue(Identity(planned.Block),out var block) ||
                    planned.Position>block.Items.Count) continue;
                var item=block.Items[planned.Position-1];
                if (!string.Equals(item.Code,planned.Code,StringComparison.OrdinalIgnoreCase)) continue;
                if (!string.IsNullOrWhiteSpace(item.PinnedPath) &&
                    !string.Equals(item.PinnedPath,planned.AudioPath,StringComparison.OrdinalIgnoreCase)) continue;
                result[row.Key]=item.Id;
            }
            return result;
        }
    }

    public Guid? TryResolveExactItemId(PlannedAudioRow row)
    {
        lock(_gate)
        {
            if (IsReadOnly || row.Position < 1) return null;
            RefreshCache();
            var b = _cache.Blocks.SingleOrDefault(x=>x.Id==Identity(row.Block));
            if (b is null || row.Position>b.Items.Count ||
                row.Block.OperatorConflict || b.PendingSourceFingerprint is not null)
                return null;
            // An old positional card can still display the same code AFTER
            // another duplicate has shifted into its slot. Never bind such
            // a recycled card to the next UUID. The complete visible block
            // must match the current persisted revision before resolving.
            if (!Tokens(row.Block.Codes).SequenceEqual(
                    b.Items.Select(i=>i.Code),StringComparer.OrdinalIgnoreCase) ||
                row.Block.IsOperatorEdited != b.OperatorEdited)
                return null;
            if (row.Block.IsOperatorEdited)
            {
                if (row.Block.PinnedAudioPaths.Count != b.Items.Count ||
                    !row.Block.PinnedAudioPaths.SequenceEqual(
                        b.Items.Select(i=>i.PinnedPath ?? ""),
                        StringComparer.OrdinalIgnoreCase))
                    return null;
            }
            var item=b.Items[row.Position-1];
            if (!string.Equals(item.Code,row.Code,StringComparison.OrdinalIgnoreCase) ||
                !string.IsNullOrWhiteSpace(item.PinnedPath) &&
                !string.Equals(item.PinnedPath,row.AudioPath,StringComparison.OrdinalIgnoreCase))
                return null;
            return item.Id;
        }
    }

    public bool HasChange(PlannedTxtBlock block)
    {
        lock(_gate)
        {
            RefreshCache();
            return _cache.Blocks.Any(b=>b.Id==Identity(block) && b.OperatorEdited);
        }
    }

    public void Commit(PlannedTxtBlock visible, IReadOnlyList<string> codes,
        PlannedTxtBlock latestRaw, string gradeFolder, string mapFolder,
        IReadOnlyList<string>? pinnedAudioPaths = null)
    {
        lock(_gate)
        {
            EnsureWritable();
            if (Identity(visible)!=Identity(latestRaw))
                throw new InvalidOperationException("Bloco mudou de identidade; edição cancelada.");
            // Force import and get current persisted content. The caller's
            // FutureEditRebase has already merged successive WPF gestures.
            var effective = Apply(latestRaw,gradeFolder,mapFolder);
            if (effective.OperatorConflict)
                throw new InvalidOperationException("O Catarina Grade/Mapa alterou este bloco; conflito explícito.");
            var visibleTokens=Tokens(visible.Codes);
            var persisted=Tokens(effective.Codes);
            if (!visibleTokens.SequenceEqual(persisted,StringComparer.Ordinal) ||
                visible.IsOperatorEdited != effective.IsOperatorEdited ||
                !visible.PinnedAudioPaths.SequenceEqual(effective.PinnedAudioPaths,
                    StringComparer.OrdinalIgnoreCase))
                throw new InvalidOperationException("O cartão foi atualizado por outra edição; seleção antiga recusada.");
            var id=Identity(latestRaw);
            var b=_cache.Blocks.Single(x=>x.Id==id);
            var desired=SourceItems(string.Join(" ",codes),pinnedAudioPaths);
            var changed=_store.ReplaceBlockCodes(id,b.Version,desired,EditorOrigin.Studio,
                legacyMigration:_legacy.HasChange(latestRaw));
            if(changed.Outcome is EditOutcome.Conflict or EditOutcome.BlockMissing)
                throw new InvalidOperationException("Bloco atualizado em paralelo; a alteração não foi gravada.");
            _cache=changed.Snapshot; RememberStamp();
        }
    }

    public void Reset(PlannedTxtBlock block)
    {
        lock(_gate)
        {
            EnsureWritable();
            var id=Identity(block);
            if (!_verified.TryGetValue(id,out var raw))
                throw new InvalidOperationException("Origem verificada não localizada para restaurar.");
            // Revalidate the real TXT immediately before destructive reset.
            var source = ReadOnlyTxtPlanReader.ReadStationSources(_gradeFolder,_mapFolder,
                block.ScheduledAt.AddSeconds(-1));
            if(source.Errors.Any(e=>e.StartsWith(block.Source+":",StringComparison.OrdinalIgnoreCase)))
                throw new InvalidOperationException("TXT oficial não está acessível; restauração cancelada.");
            var latest = source.Blocks.FirstOrDefault(x=>Identity(x)==id);
            if(latest is null) throw new InvalidOperationException("Bloco não encontrado no TXT oficial.");
            RefreshCache();
            var current=_cache.Blocks.SingleOrDefault(x=>x.Id==id);
            if(current is null) return;
            var result=_store.ResetBlockToVerifiedSource(Raw(latest),current.Version);
            if(result.Outcome != EditOutcome.Applied)
                throw new InvalidOperationException("Não foi possível restaurar devido a conflito de versões.");
            _cache=result.Snapshot; RememberStamp();
            _verified[id]=latest;
        }
    }
}