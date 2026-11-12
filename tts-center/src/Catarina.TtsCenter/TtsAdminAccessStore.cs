using System.Security.Cryptography;
using System.Text;
using System.Text.Json;

namespace Catarina.TtsCenter;

/// <summary>
/// Password gating for local editing of voice/prompt settings. The secret is
/// NEVER stored; hash is salted PBKDF2-SHA256. For shared Windows logins this
/// is an operator-level safeguard, not an OS security boundary.
/// </summary>
public sealed class TtsAdminAccessStore
{
    private sealed record Credential(int Schema, int Iterations,
        string Salt, string Hash, DateTimeOffset CreatedAt);
    private const int Iterations = 250_000;
    private readonly string _file;
    private readonly object _gate = new();
    private sealed record FailureState(int Failures, DateTimeOffset BlockedUntil);
    private static readonly object SignInGate = new();
    private static readonly Dictionary<string, FailureState> Attempts =
        new(StringComparer.OrdinalIgnoreCase);

    private sealed class Session : ITtsEditorAuthorization
    {
        public bool CanEditTtsConfiguration => true;
    }

    public TtsAdminAccessStore(string? root = null)
    {
        root ??= Path.Combine(Environment.GetFolderPath(
            Environment.SpecialFolder.LocalApplicationData), "CatarinaNative", "TtsCenter");
        _file = Path.Combine(root, "admin-access-v1.json");
    }
    public string FilePath => _file;
    public bool IsConfigured
    {
        get
        {
            // Corrupt credentials are never silently treated as unconfigured.
            if (!File.Exists(_file)) return false;
            _ = ReadValid();
            return true;
        }
    }

    public ITtsEditorAuthorization Enroll(string password, string confirmation)
    {
        if (password is null || confirmation is null ||
            !string.Equals(password,confirmation,StringComparison.Ordinal) ||
            password.Length < 12 || password.Length > 1024)
            throw new ArgumentException(
                "A senha de administração deve ter 12 a 1024 caracteres e ser confirmada.");
        lock(_gate)
        {
            Directory.CreateDirectory(Path.GetDirectoryName(_file)!);
            using var fileGuard = LockFile();
            if(File.Exists(_file))
                throw new InvalidOperationException(
                    "Senha de administrador já configurada. Não é permitido sobrescrever.");
            var salt=RandomNumberGenerator.GetBytes(32);
            var hash=Rfc2898DeriveBytes.Pbkdf2(
                Encoding.UTF8.GetBytes(password),salt,Iterations,
                HashAlgorithmName.SHA256,32);
            var credential=new Credential(1,Iterations,
                Convert.ToBase64String(salt),Convert.ToBase64String(hash),DateTimeOffset.UtcNow);
            WriteNewCredential(credential);
            return new Session();
        }
    }

    public ITtsEditorAuthorization SignIn(string password)
    {
        // Lockouts are shared across sign-in windows in the same station
        // process, so reopening a dialog cannot reset a string of failures.
        lock(SignInGate)
        {
            var attempts=Attempts.GetValueOrDefault(_file) ?? new(0,default);
            if(DateTimeOffset.UtcNow < attempts.BlockedUntil)
                throw new UnauthorizedAccessException(
                    "Tentativas de acesso bloqueadas temporariamente. Tente novamente depois.");
            var cred=ReadValid();
            byte[] provided=Rfc2898DeriveBytes.Pbkdf2(
                Encoding.UTF8.GetBytes(password ?? ""), Convert.FromBase64String(cred.Salt),
                cred.Iterations,HashAlgorithmName.SHA256,32);
            var correct=CryptographicOperations.FixedTimeEquals(
                provided,Convert.FromBase64String(cred.Hash));
            CryptographicOperations.ZeroMemory(provided);
            if(!correct)
            {
                var count=attempts.Failures+1;
                Attempts[_file]=count>=5
                    ? new(0,DateTimeOffset.UtcNow.AddMinutes(1))
                    : new(count,default);
                throw new UnauthorizedAccessException("Senha de administração incorreta.");
            }
            Attempts.Remove(_file);
            return new Session();
        }
    }

    private Credential ReadValid()
    {
        if(!File.Exists(_file))
            throw new InvalidOperationException("Configure primeiro uma senha de administrador.");
        Credential? value;
        try { value=JsonSerializer.Deserialize<Credential>(File.ReadAllBytes(_file)); }
        catch(JsonException ex)
        {
            throw new InvalidDataException("Cadastro de acesso TTS corrompido. Não foi redefinido.",ex);
        }
        try
        {
            if(value is null || value.Schema!=1 ||
                value.Iterations<100_000 || value.Iterations>2_000_000 ||
                Convert.FromBase64String(value.Salt).Length<16 ||
                Convert.FromBase64String(value.Hash).Length!=32)
                throw new InvalidDataException("Dados de acesso TTS inválidos.");
        }
        catch(FormatException ex)
        {
            throw new InvalidDataException("Dados de acesso TTS não reconhecidos.",ex);
        }
        return value;
    }

    private void WriteNewCredential(Credential credential)
    {
        var tmp=_file+"."+Guid.NewGuid().ToString("N")+".tmp";
        try
        {
            using(var stream=new FileStream(tmp,FileMode.CreateNew,FileAccess.Write,
                FileShare.None,4096,FileOptions.WriteThrough))
            {
                JsonSerializer.Serialize(stream,credential);
                stream.Flush(flushToDisk:true);
            }
            File.Move(tmp,_file); // Must not replace an existing credential.
        }
        finally { if(File.Exists(tmp))File.Delete(tmp); }
    }

    private FileStream LockFile()
    {
        var deadline=DateTime.UtcNow.AddSeconds(3);
        while(true)
        {
            try { return new FileStream(_file+".lock",FileMode.OpenOrCreate,
                FileAccess.ReadWrite,FileShare.None); }
            catch(IOException) when(DateTime.UtcNow<deadline) { Thread.Sleep(50); }
        }
    }
}
