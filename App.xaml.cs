using Microsoft.UI.Xaml.Navigation;
using SystemResourceMonitor.Services;
using Microsoft.Windows.ApplicationModel.DynamicDependency;
using SystemResourceMonitor.ViewModels;
using SystemResourceMonitor.Diagnostics;

namespace SystemResourceMonitor
{
    /// <summary>
    /// Provides application-specific behavior to supplement the default Application class.
    /// </summary>
    public partial class App : Application
    {
        public Window Window { get; private set; }

        /// <summary>
        /// Global monitoring service instance
        /// </summary>
        public static SystemMonitoringService? MonitoringService { get; private set; }

    /// <summary>
    /// Global settings instance
    /// </summary>
    public static SettingsViewModel Settings { get; } = new SettingsViewModel();

        /// <summary>
        /// Initializes the singleton application object.  This is the first line of authored code
        /// executed, and as such is the logical equivalent of main() or WinMain().
        /// </summary>
        public App()
        {
            // Hook global exception handlers early
            try
            {
                this.UnhandledException += (s, e) =>
                {
                    try { StartupLogger.Log($"Application.UnhandledException: {e.Exception?.Message}\n{e.Exception?.StackTrace}"); } catch { }
                };
                AppDomain.CurrentDomain.UnhandledException += (s, e) =>
                {
                    try { StartupLogger.Log($"AppDomain.UnhandledException: {e.ExceptionObject}"); } catch { }
                };
                TaskScheduler.UnobservedTaskException += (s, e) =>
                {
                    try { StartupLogger.Log($"TaskScheduler.UnobservedTaskException: {e.Exception?.Message}\n{e.Exception?.StackTrace}"); } catch { }
                };
            }
            catch { }

            this.InitializeComponent();
            // Initialize Windows App SDK for unpackaged apps (resolve runtime side-by-side)
            try
            {
                StartupLogger.Clear();
                StartupLogger.Log("App.ctor start");
                // Initialize for Windows App SDK 1.8 (major.minor = 0x00010008)
                Bootstrap.Initialize(0x00010008);
                StartupLogger.Log("Bootstrap.Initialize OK");
            }
            catch (Exception ex)
            {
                StartupLogger.Log($"Bootstrap.Initialize failed: {ex.Message}");
            }
        }

        /// <summary>
        /// Invoked when the application is launched normally by the end user.  Other entry points
        /// will be used such as when the application is launched to open a specific file.
        /// </summary>
        /// <param name="e">Details about the launch request and process.</param>
        protected override void OnLaunched(LaunchActivatedEventArgs e)
        {
            try
            {
                StartupLogger.Log("OnLaunched start");
                Window = new Window();

                if (Window.Content is not Frame rootFrame)
                {
                    rootFrame = new Frame();
                    rootFrame.NavigationFailed += OnNavigationFailed;
                    Window.Content = rootFrame;
                }

                // Initialize the monitoring service
                try
                {
                    MonitoringService = new SystemMonitoringService(Window.DispatcherQueue);
                    MonitoringService.Start();
                    StartupLogger.Log("MonitoringService started");
                }
                catch (Exception ex)
                {
                    StartupLogger.Log($"MonitoringService failed: {ex.Message}");
                }

                // Apply initial theme
                ApplyThemeFromSettings();

                // Apply initial update interval
                ApplyIntervalFromSettings();

                // React to settings changes
                Settings.PropertyChanged += (s, args) =>
                {
                    if (args.PropertyName == nameof(SettingsViewModel.Theme))
                        ApplyThemeFromSettings();
                    else if (args.PropertyName == nameof(SettingsViewModel.RefreshIntervalIndex))
                        ApplyIntervalFromSettings();
                };

                var navigated = rootFrame.Navigate(typeof(MainPage), e.Arguments);
                StartupLogger.Log($"Navigate MainPage: {navigated}");
                Window.Activate();
                StartupLogger.Log("Window activated");
            }
            catch (Exception ex)
            {
                StartupLogger.Log($"OnLaunched fatal: {ex.Message}\n{ex.StackTrace}");
                throw;
            }
        }

        private void ApplyThemeFromSettings()
        {
            if (Window is null) return;
            var desired = Settings.Theme switch
            {
                0 => Microsoft.UI.Xaml.ElementTheme.Light,
                1 => Microsoft.UI.Xaml.ElementTheme.Dark,
                _ => Microsoft.UI.Xaml.ElementTheme.Default
            };
            if (Window.Content is FrameworkElement fe)
            {
                fe.DispatcherQueue.TryEnqueue(() =>
                {
                    fe.RequestedTheme = desired;
                });
            }
        }

        private void ApplyIntervalFromSettings()
        {
            if (MonitoringService is null) return;
            // Map SelectedIndex to TimeSpan
            // 0: 500ms, 1: 1s, 2: 2s, 3: 5s, 4: 10s
            var idx = Settings.RefreshIntervalIndex;
            var interval = idx switch
            {
                0 => TimeSpan.FromMilliseconds(500),
                1 => TimeSpan.FromSeconds(1),
                2 => TimeSpan.FromSeconds(2),
                3 => TimeSpan.FromSeconds(5),
                4 => TimeSpan.FromSeconds(10),
                _ => TimeSpan.FromSeconds(1)
            };
            MonitoringService.UpdateInterval = interval;
        }


        /// <summary>
        /// Invoked when Navigation to a certain page fails
        /// </summary>
        /// <param name="sender">The Frame which failed navigation</param>
        /// <param name="e">Details about the navigation failure</param>
        void OnNavigationFailed(object sender, NavigationFailedEventArgs e)
        {
            StartupLogger.Log($"Navigation failed: {e.SourcePageType?.FullName} : {e.Exception?.Message}");
            throw new Exception("Failed to load Page " + e.SourcePageType.FullName);
        }
    }
}
