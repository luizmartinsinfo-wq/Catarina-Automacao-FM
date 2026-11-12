using Catarina.TtsCenter;

internal static class TtsAdminAccessAcceptance
{
    internal static void Run()
    {
        static void Check(bool condition,string label)
        {
            if(!condition) throw new InvalidOperationException("TTS_ACCESS_TEST_FAILED: "+label);
            Console.WriteLine("OK "+label);
        }
        static bool Rejects<T>(Action action) where T:Exception
        {
            try { action(); return false; }
            catch(T) {return true;}
        }
        var root=Path.Combine(Path.GetTempPath(),"tts-admin-"+Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try
        {
            var store=new TtsAdminAccessStore(root);
            Check(!store.IsConfigured,"first run requires password enrollment");
            Check(Rejects<ArgumentException>(()=>store.Enroll("short","short")),
                "short password is blocked");
            Check(Rejects<ArgumentException>(()=>store.Enroll(
                "long_enough_password","not_the_same_password")),
                "admin password confirmation must match");
            var auth=store.Enroll("Catarina_Acesso_Forte_2026",
                "Catarina_Acesso_Forte_2026");
            Check(auth.CanEditTtsConfiguration && store.IsConfigured,
                "owner can enroll first administration password");
            Check(File.Exists(store.FilePath) &&
                  !File.ReadAllText(store.FilePath).Contains("Catarina_Acesso_Forte_2026"),
                "admin password is not saved in plaintext");
            Check(Rejects<InvalidOperationException>(()=>store.Enroll(
                "Outra_Senha_De_14_Caracteres","Outra_Senha_De_14_Caracteres")),
                "new signup cannot overwrite existing owner credentials");
            Check(Rejects<UnauthorizedAccessException>(()=>store.SignIn("invalid")),
                "incorrect password denies edit permissions");
            Check(new TtsAdminAccessStore(root).SignIn("Catarina_Acesso_Forte_2026")
                  .CanEditTtsConfiguration,
                "owner can sign in again in separate window instance");
            File.WriteAllText(store.FilePath,"{BROKEN");
            Check(Rejects<InvalidDataException>(()=>new TtsAdminAccessStore(root).SignIn("anything")),
                "corrupt access file does not silently permit enrollment");
            Check(Rejects<InvalidDataException>(()=>_ = new TtsAdminAccessStore(root).IsConfigured),
                "corrupt credential is not misreported as first-run setup");
        }
        finally {Directory.Delete(root,recursive:true);}
        Console.WriteLine("TTS_ADMIN_ACCESS_ACCEPTANCE_OK");
    }
}
