using System.IO;
using System.Text;
using System.Windows;
using System.Windows.Threading;

namespace Catarina.Editor.Refrao;

public partial class App : Application
{
    public App()
    {
        DispatcherUnhandledException += App_DispatcherUnhandledException;
        AppDomain.CurrentDomain.UnhandledException += CurrentDomain_UnhandledException;
        TaskScheduler.UnobservedTaskException += TaskScheduler_UnobservedTaskException;
    }

    private void Application_Startup(object sender, StartupEventArgs e)
    {
        try
        {
            var initial = e.Args.FirstOrDefault(File.Exists);
            var window = new MainWindow(initial);
            MainWindow = window;
            window.Show();
        }
        catch (Exception ex)
        {
            ReportFatal("Falha ao iniciar o Catarina Editor de Refrão.", ex);
            Shutdown(-1);
        }
    }

    private void App_DispatcherUnhandledException(object sender, DispatcherUnhandledExceptionEventArgs e)
    {
        ReportFatal("Erro inesperado na interface.", e.Exception);
        e.Handled = true;
    }

    private static void CurrentDomain_UnhandledException(object sender, UnhandledExceptionEventArgs e)
    {
        if (e.ExceptionObject is Exception ex)
            WriteCrashLog("Erro não tratado no domínio.", ex);
    }

    private static void TaskScheduler_UnobservedTaskException(object? sender, UnobservedTaskExceptionEventArgs e)
    {
        WriteCrashLog("Erro em tarefa assíncrona.", e.Exception);
        e.SetObserved();
    }

    private static void ReportFatal(string title, Exception ex)
    {
        var log = WriteCrashLog(title, ex);
        try
        {
            MessageBox.Show(
                title + "\n\n" + ex.Message + "\n\nDiagnóstico salvo em:\n" + log,
                "Catarina · Editor de Refrão",
                MessageBoxButton.OK,
                MessageBoxImage.Error);
        }
        catch { }
    }

    private static string WriteCrashLog(string title, Exception ex)
    {
        try
        {
            var dir = Path.Combine(
                Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                "Catarina.Editor.Refrao");
            Directory.CreateDirectory(dir);
            var path = Path.Combine(dir, "startup-error.txt");

            var text = new StringBuilder()
                .AppendLine(DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss"))
                .AppendLine(title)
                .AppendLine(ex.ToString())
                .AppendLine(new string('-', 80))
                .ToString();

            File.AppendAllText(path, text);
            return path;
        }
        catch
        {
            return "não foi possível gravar o arquivo de diagnóstico";
        }
    }
}
