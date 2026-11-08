using System.Windows;
using Catarina.Native.Services;

namespace Catarina.Native;

public partial class App : Application
{
    protected override void OnStartup(StartupEventArgs e)
    {
        // Um erro na interface nao pode desaparecer sem diagnostico. Nao
        // mascarar falhas desconhecidas do motor de AR como se fossem seguras.
        DispatcherUnhandledException += (_, args) =>
            StudioEventLog.WriteCrash("EXCECAO_INTERFACE", args.Exception);
        AppDomain.CurrentDomain.UnhandledException += (_, args) =>
        {
            if (args.ExceptionObject is Exception error)
                StudioEventLog.WriteCrash("EXCECAO_NAO_TRATADA", error);
        };
        base.OnStartup(e);
    }
}
