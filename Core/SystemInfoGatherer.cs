using System;
using System.Management;
using System.Threading.Tasks;
using SystemResourceMonitor.Models;

namespace SystemResourceMonitor.Core
{
    /// <summary>
    /// Gathers system information using WMI
    /// </summary>
    public class SystemInfoGatherer
    {
        /// <summary>
        /// Get comprehensive system information
        /// </summary>
        public async Task<SystemInfo> GetSystemInfoAsync()
        {
            var info = new SystemInfo
            {
                ComputerName = Environment.MachineName,
                OperatingSystem = Environment.OSVersion.ToString(),
                Architecture = Environment.Is64BitOperatingSystem ? "x64" : "x86"
            };

            await Task.Run(() =>
            {
                try
                {
                    // Get processor information
                    using (var searcher = new ManagementObjectSearcher("SELECT * FROM Win32_Processor"))
                    {
                        foreach (ManagementObject obj in searcher.Get())
                        {
                            info.ProcessorName = obj["Name"]?.ToString()?.Trim() ?? "Unknown";
                            info.ProcessorCores = Convert.ToInt32(obj["NumberOfCores"]);
                            info.LogicalProcessors = Convert.ToInt32(obj["NumberOfLogicalProcessors"]);
                            break; // Just get the first processor
                        }
                    }

                    // Get memory information
                    using (var searcher = new ManagementObjectSearcher("SELECT TotalPhysicalMemory FROM Win32_ComputerSystem"))
                    {
                        foreach (ManagementObject obj in searcher.Get())
                        {
                            ulong totalMemory = Convert.ToUInt64(obj["TotalPhysicalMemory"]);
                            info.TotalMemoryGB = Math.Round(totalMemory / (1024.0 * 1024.0 * 1024.0), 2);
                            break;
                        }
                    }

                    // Get OS information
                    using (var searcher = new ManagementObjectSearcher("SELECT * FROM Win32_OperatingSystem"))
                    {
                        foreach (ManagementObject obj in searcher.Get())
                        {
                            info.OperatingSystem = obj["Caption"]?.ToString() ?? Environment.OSVersion.ToString();
                            info.BuildNumber = obj["BuildNumber"]?.ToString() ?? string.Empty;
                            
                            // Get last boot time
                            try
                            {
                                string lastBootStr = obj["LastBootUpTime"]?.ToString() ?? string.Empty;
                                if (!string.IsNullOrEmpty(lastBootStr))
                                {
                                    info.BootTime = ManagementDateTimeConverter.ToDateTime(lastBootStr);
                                    info.Uptime = DateTime.Now - info.BootTime;
                                }
                            }
                            catch
                            {
                                info.BootTime = DateTime.Now.AddHours(-1); // Fallback
                                info.Uptime = TimeSpan.FromHours(1);
                            }
                            break;
                        }
                    }
                }
                catch (Exception ex)
                {
                    System.Diagnostics.Debug.WriteLine($"Error getting system info: {ex.Message}");
                    
                    // Provide fallback values
                    if (string.IsNullOrEmpty(info.ProcessorName))
                        info.ProcessorName = "Unknown Processor";
                    if (info.ProcessorCores == 0)
                        info.ProcessorCores = Environment.ProcessorCount;
                    if (info.LogicalProcessors == 0)
                        info.LogicalProcessors = Environment.ProcessorCount;
                    if (info.BootTime == default)
                    {
                        info.BootTime = DateTime.Now.AddDays(-1);
                        info.Uptime = TimeSpan.FromDays(1);
                    }
                }
            });

            return info;
        }
    }
}
