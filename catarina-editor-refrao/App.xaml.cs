using System.IO;
using System.Windows;

namespace Catarina.Editor.Refrao;

public partial class App : Application
{
    private void Application_Startup(object sender, StartupEventArgs e)
    {
        var initial = e.Args.FirstOrDefault(File.Exists);
        var window = new MainWindow(initial);
        MainWindow = window;
        window.Show();
    }
}
