using System.Security.Cryptography;
using System.Text;
using System.Text.Json;

namespace Catarina.TtsCenter;

/// <summary>
/// Editor rights come from the host application. Never authenticate TTS
/// administrators by hiding a button or storing a plain-text password.
/// </summary>
public interface ITtsEditorAuthorization
{
    bool CanEditTtsConfiguration { get; }
}

public sealed record TtsCatalogueSnapshot(
    TtsProductionCatalogue Catalogue, string Revision, bool IsNew);

/// <summary>
/// Isolated persistent store. Expected SHA-256 revision protects editors
/// from overwriting each other. Failed/corrupt records are NOT silently reset.
/// The existing playlist, V41 settings, TXT and audio are never modified.
/// </summary>
public sealed class TtsCatalogueRepository
{
    private const int FormatVersion = 1;
    private const string NewRevision = "NEW";
    private readonly string _file;
    private readonly JsonSerializerOptions _json = new() { WriteIndented = true };

    private sealed record Envelope(int Schema, DateTimeOffset SavedAt,
        TtsProductionCatalogue Catalogue);

    public TtsCatalogueRepository(string? root = null)
    {
        root ??= Path.Combine(Environment.GetFolderPath(
            Environment.SpecialFolder.LocalApplicationData), "CatarinaNative", "TtsCenter");
        _file = Path.Combine(root, "catalogue-v1.json");
    }

    public string FilePath => _file;

    public TtsCatalogueSnapshot Read()
    {
        if (!File.Exists(_file))
            return new(TtsProductionCatalogue.CreateTopTenStarter(), NewRevision, true);
        var bytes = File.ReadAllBytes(_file);
        if (bytes.Length == 0)
            throw new InvalidDataException("Cadastro TTS vazio; restauração deve ser explícita.");
        var envelope = JsonSerializer.Deserialize<Envelope>(bytes, _json);
        if (envelope is null || envelope.Schema != FormatVersion || envelope.Catalogue is null)
            throw new InvalidDataException("Formato de cadastro TTS desconhecido.");
        var errors = envelope.Catalogue.Validate();
        if (errors.Count > 0)
            throw new InvalidDataException("Cadastro TTS inconsistente: " + string.Join("; ", errors));
        return new(envelope.Catalogue, Revision(bytes), false);
    }

    /// <summary>
    /// Returns the new checksum after atomic save, retaining .bak.
    /// Saving requires actual host authorization AND the revision read by
    /// the operator, not merely a password field in a WPF form.
    /// </summary>
    public TtsCatalogueSnapshot Save(TtsProductionCatalogue catalogue,
        string expectedRevision, ITtsEditorAuthorization authorization)
    {
        if (authorization is null || !authorization.CanEditTtsConfiguration)
            throw new UnauthorizedAccessException("Sem permissão para alterar locutores/prompts.");
        if (string.IsNullOrWhiteSpace(expectedRevision))
            throw new ArgumentException("A revisão do catálogo é obrigatória.", nameof(expectedRevision));
        var errors = catalogue?.Validate() ??
                     throw new ArgumentNullException(nameof(catalogue));
        if (errors.Count > 0)
            throw new InvalidDataException("Cadastro inválido: " + string.Join("; ", errors));

        Directory.CreateDirectory(Path.GetDirectoryName(_file)!);
        var guardPath = _file + ".lock";
        using var guard = AcquireExclusiveGuard(guardPath);

        // Read inside the interprocess lock. It must be the same revision
        // seen in the admin form, otherwise show a conflict instead of
        // losing another editor's changes.
        var current = Read();
        if (!string.Equals(current.Revision, expectedRevision, StringComparison.Ordinal))
            throw new InvalidOperationException(
                "Cadastro TTS alterado por outra janela/processo. Recarregue antes de salvar.");

        var bytes = Encoding.UTF8.GetBytes(JsonSerializer.Serialize(new Envelope(
            FormatVersion, DateTimeOffset.UtcNow, catalogue), _json));
        var temp = _file + "." + Guid.NewGuid().ToString("N") + ".tmp";
        try
        {
            using (var stream = new FileStream(temp, FileMode.CreateNew, FileAccess.Write,
                       FileShare.None, 65536, FileOptions.WriteThrough))
            {
                stream.Write(bytes);
                stream.Flush(flushToDisk: true);
            }
            if (File.Exists(_file))
            {
                // Atomic replace on Windows keeps the last known good JSON.
                File.Replace(temp, _file, _file + ".bak", ignoreMetadataErrors: true);
            }
            else
            {
                File.Move(temp, _file);
            }
        }
        finally { if (File.Exists(temp)) File.Delete(temp); }

        return new(catalogue, Revision(bytes), false);
    }

    private static FileStream AcquireExclusiveGuard(string path)
    {
        var deadline = DateTime.UtcNow.AddSeconds(3);
        while (true)
        {
            try { return new FileStream(path, FileMode.OpenOrCreate, FileAccess.ReadWrite,
                         FileShare.None); }
            catch (IOException) when (DateTime.UtcNow < deadline)
            {
                Thread.Sleep(50);
            }
        }
    }

    private static string Revision(byte[] bytes) =>
        Convert.ToHexString(SHA256.HashData(bytes));
}
