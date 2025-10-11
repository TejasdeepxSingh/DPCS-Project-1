using Microsoft.UI.Xaml.Navigation;
using SystemResourceMonitor.Services;
using Microsoft.Windows.ApplicationModel.DynamicDependency;

namespace SystemResourceMonitor
{
    /// <summary>
    /// Provides application-specific behavior to supplement the default Application class.
    /// </summary>
    public partial class App : Application
    {
        private Window window = Window.Current;

        /// <summary>
        /// Global monitoring service instance
        /// </summary>
        public static SystemMonitoringService? MonitoringService { get; private set; }

        /// <summary>
        /// Initializes the singleton application object.  This is the first line of authored code
        /// executed, and as such is the logical equivalent of main() or WinMain().
        /// </summary>
        public App()
        {
            this.InitializeComponent();
            // Initialize Windows App SDK for unpackaged apps (resolve runtime side-by-side)
            try
            {
                // Initialize for Windows App SDK 1.8 (major.minor = 0x00010008)
                Bootstrap.Initialize(0x00010008);
            }
            catch { }
        }

        /// <summary>
        /// Invoked when the application is launched normally by the end user.  Other entry points
        /// will be used such as when the application is launched to open a specific file.
        /// </summary>
        /// <param name="e">Details about the launch request and process.</param>
        protected override void OnLaunched(LaunchActivatedEventArgs e)
        {
            window ??= new Window();

            if (window.Content is not Frame rootFrame)
            {
                rootFrame = new Frame();
                rootFrame.NavigationFailed += OnNavigationFailed;
                window.Content = rootFrame;
            }

            // Initialize the monitoring service
            MonitoringService = new SystemMonitoringService(window.DispatcherQueue);
            MonitoringService.Start();

            _ = rootFrame.Navigate(typeof(MainPage), e.Arguments);
            window.Activate();
        }


        /// <summary>
        /// Invoked when Navigation to a certain page fails
        /// </summary>
        /// <param name="sender">The Frame which failed navigation</param>
        /// <param name="e">Details about the navigation failure</param>
        void OnNavigationFailed(object sender, NavigationFailedEventArgs e)
        {
            throw new Exception("Failed to load Page " + e.SourcePageType.FullName);
        }
    }
}
