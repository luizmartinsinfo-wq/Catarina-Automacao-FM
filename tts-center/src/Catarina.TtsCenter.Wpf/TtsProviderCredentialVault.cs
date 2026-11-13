using System;
using System.IO;
using System.Collections.Generic;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using System.ComponentModel;
using System.Runtime.InteropServices;
using System.Text;

namespace Catarina.TtsCenter.Wpf;

/// <summary>
/// Windows Credential Manager: per-user, persistent, not stored in catalogue
/// JSON, playlist, TXT or application settings. Do not log / expose secrets.
/// The password entered is discarded by the UI after saving.
/// </summary>
public static class TtsProviderCredentialVault
{
    private const uint CredTypeGeneric=1;
    private const uint CredPersistLocalMachine=2;
    private const string Prefix="CatarinaAutomacaoFM/TtsCenter/";

    [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)]
    private struct Credential
    {
        public uint Flags;
        public uint Type;
        [MarshalAs(UnmanagedType.LPWStr)] public string TargetName;
        [MarshalAs(UnmanagedType.LPWStr)] public string? Comment;
        public long LastWritten;
        public uint CredentialBlobSize;
        public IntPtr CredentialBlob;
        public uint Persist;
        public uint AttributeCount;
        public IntPtr Attributes;
        [MarshalAs(UnmanagedType.LPWStr)] public string? TargetAlias;
        [MarshalAs(UnmanagedType.LPWStr)] public string? UserName;
    }

    [DllImport("advapi32.dll", EntryPoint="CredWriteW",
        CharSet=CharSet.Unicode, SetLastError=true)]
    [return:MarshalAs(UnmanagedType.Bool)]
    private static extern bool CredWrite(ref Credential credential,uint flags);

    [DllImport("advapi32.dll", EntryPoint="CredReadW",
        CharSet=CharSet.Unicode, SetLastError=true)]
    [return:MarshalAs(UnmanagedType.Bool)]
    private static extern bool CredRead(string target,uint type,uint flags,out IntPtr credential);

    [DllImport("advapi32.dll", EntryPoint="CredDeleteW",
        CharSet=CharSet.Unicode, SetLastError=true)]
    [return:MarshalAs(UnmanagedType.Bool)]
    private static extern bool CredDelete(string target,uint type,uint flags);

    [DllImport("advapi32.dll", EntryPoint="CredFree")]
    private static extern void CredFree(IntPtr credential);

    private static string Target(string provider) => provider switch
    {
        "OpenAI" => Prefix+"OpenAI",
        "Google" => Prefix+"GoogleAiStudio",
        _ => throw new ArgumentException("Provedor desconhecido.",nameof(provider))
    };

    public static bool HasKey(string provider)
    {
        if(CredRead(Target(provider),CredTypeGeneric,0,out var handle))
        {
            CredFree(handle);
            return true;
        }
        var code=Marshal.GetLastWin32Error();
        if(code==1168) return false; // ERROR_NOT_FOUND
        throw new InvalidOperationException(
            "Não foi possível consultar a credencial protegida no Windows.");
    }

    public static void Save(string provider,string secret)
    {
        if(string.IsNullOrWhiteSpace(secret) ||
           secret.Length is < 8 or > 1800 ||
           secret.Any(char.IsControl))
            throw new ArgumentException("A chave informada está vazia ou inválida.");
        byte[] raw=Encoding.Unicode.GetBytes(secret.Trim());
        IntPtr ptr=IntPtr.Zero;
        try
        {
            ptr=Marshal.AllocHGlobal(raw.Length);
            Marshal.Copy(raw,0,ptr,raw.Length);
            var credential=new Credential
            {
                Type=CredTypeGeneric,
                TargetName=Target(provider),
                CredentialBlobSize=(uint)raw.Length,
                CredentialBlob=ptr,
                Persist=CredPersistLocalMachine,
                UserName=Environment.UserName
            };
            if(!CredWrite(ref credential,0))
                throw new InvalidOperationException(
                    "Não foi possível salvar a chave no Gerenciador de Credenciais do Windows.");
        }
        finally
        {
            Array.Clear(raw);
            if(ptr!=IntPtr.Zero)
            {
                // Clear native memory before releasing it.
                var zero=new byte[Math.Min(3600,raw.Length)];
                Marshal.Copy(zero,0,ptr,zero.Length);
                Marshal.FreeHGlobal(ptr);
            }
        }
    }

    /// <summary>
    /// Reads only during a provider request. Never bind output to a textbox,
    /// JSON property, command line, console or exception message.
    /// </summary>
    public static string ReadForRequest(string provider)
    {
        if(!CredRead(Target(provider),CredTypeGeneric,0,out var handle))
            throw new InvalidOperationException(
                "Chave "+provider+" não cadastrada. Abra CONFIGURAR CHAVES IA na Central TTS.");
        try
        {
            var credential=Marshal.PtrToStructure<Credential>(handle);
            if(credential.CredentialBlob==IntPtr.Zero ||
               credential.CredentialBlobSize is < 16 or > 4096 ||
               (credential.CredentialBlobSize&1)!=0)
                throw new InvalidOperationException(
                    "A credencial protegida é inválida; cadastre novamente.");
            var raw=new byte[(int)credential.CredentialBlobSize];
            try
            {
                Marshal.Copy(credential.CredentialBlob,raw,0,raw.Length);
                return Encoding.Unicode.GetString(raw);
            }
            finally { Array.Clear(raw); }
        }
        finally { CredFree(handle); }
    }

    public static void Delete(string provider)
    {
        if(!CredDelete(Target(provider),CredTypeGeneric,0))
        {
            if(Marshal.GetLastWin32Error()==1168) return;
            throw new InvalidOperationException(
                "Não foi possível remover a credencial protegida.");
        }
    }
}
