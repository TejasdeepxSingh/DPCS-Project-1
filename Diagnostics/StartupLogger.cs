using System;
using System.IO;
using Windows.Storage;

namespace SystemResourceMonitor.Diagnostics
{
    internal static class StartupLogger
    {
    private static string? _logPath;
    private static string? _exeLogPath;
        private static string LogPath
        {
            get
            {
                if (_logPath == null)
                {
                    try
                    {
                        _logPath = Path.Combine(ApplicationData.Current.LocalFolder.Path, "startup.log");
                    }
                    catch
                    {
                        // Fallback to temp if LocalFolder unavailable
                        _logPath = Path.Combine(Path.GetTempPath(), "SystemResourceMonitor.startup.log");
                    }
                }
                return _logPath;
            }
        }
        private static string ExeLogPath
        {
            get
            {
                if (_exeLogPath == null)
                {
                    try
                    {
                        _exeLogPath = Path.Combine(AppContext.BaseDirectory, "startup.log");
                    }
                    catch
                    {
                        _exeLogPath = LogPath;
                    }
                }
                return _exeLogPath;
            }
        }

        public static void Log(string message)
        {
            try
            {
                var line = $"{DateTime.Now:O} | {message}{Environment.NewLine}";
                File.AppendAllText(LogPath, line);
                // Also mirror to exe directory for easy discovery
                if (!string.Equals(LogPath, ExeLogPath, StringComparison.OrdinalIgnoreCase))
                {
                    File.AppendAllText(ExeLogPath, line);
                }
            }
            catch { }
        }

        public static void Clear()
        {
            try
            {
                if (File.Exists(LogPath)) File.Delete(LogPath);
                if (!string.Equals(LogPath, ExeLogPath, StringComparison.OrdinalIgnoreCase) && File.Exists(ExeLogPath)) File.Delete(ExeLogPath);
            }
            catch { }
        }
    }
}
