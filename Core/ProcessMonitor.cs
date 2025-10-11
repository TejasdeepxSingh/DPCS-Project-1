using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using System.Management;
using System.Threading.Tasks;
using SystemResourceMonitor.Models;

namespace SystemResourceMonitor.Core
{
    /// <summary>
    /// Monitors running processes and their resource usage
    /// </summary>
    public class ProcessMonitor
    {
        private Dictionary<int, ProcessSample> _previousSamples = new Dictionary<int, ProcessSample>();
        private DateTime _lastSampleTime = DateTime.Now;
        private List<ServiceInfo> _lastServices = new List<ServiceInfo>();
        // Caches and cooldowns to reduce WMI pressure
        private readonly Dictionary<int, (string UserName, DateTime Ts)> _userCache = new();
        private DateTime _lastUserRefresh = DateTime.MinValue;
        private readonly TimeSpan _userRefreshInterval = TimeSpan.FromSeconds(15);

        private DateTime _lastServiceRefresh = DateTime.MinValue;
        private readonly TimeSpan _serviceRefreshInterval = TimeSpan.FromSeconds(10);

        private DateTime _lastTreeBuild = DateTime.MinValue;
        private readonly TimeSpan _treeRefreshInterval = TimeSpan.FromSeconds(3);
        private Dictionary<int, List<int>> _cachedParentChildMap = new Dictionary<int, List<int>>();

        public IReadOnlyList<ServiceInfo> LastServices => _lastServices;

        private class ProcessSample
        {
            public TimeSpan TotalProcessorTime { get; set; }
            public long WorkingSet { get; set; }
            public DateTime SampleTime { get; set; }
        }

        /// <summary>
        /// Get all running processes with their metrics
        /// </summary>
        public async Task<List<ProcessInfo>> GetProcessesAsync()
        {
            var processList = new List<ProcessInfo>();
            var currentTime = DateTime.Now;
            var timeSpan = (currentTime - _lastSampleTime).TotalSeconds;
            if (timeSpan == 0) timeSpan = 1; // Avoid division by zero

            try
            {
                var processes = Process.GetProcesses();
                var totalMemory = GetTotalPhysicalMemory();

                foreach (var process in processes)
                {
                    try
                    {
                        var processInfo = new ProcessInfo
                        {
                            ProcessId = process.Id,
                            Name = process.ProcessName,
                            ThreadCount = process.Threads.Count,
                            HandleCount = process.HandleCount,
                            MemoryBytes = process.WorkingSet64,
                            Status = process.Responding ? "Running" : "Not Responding",
                            Timestamp = currentTime
                        };

                        // Calculate memory percentage
                        if (totalMemory > 0)
                        {
                            processInfo.MemoryPercentage = Math.Round(
                                (double)processInfo.MemoryBytes / totalMemory * 100, 2);
                        }

                        // Try to get additional information
                        try
                        {
                            processInfo.ExecutablePath = process.MainModule?.FileName ?? string.Empty;
                            processInfo.StartTime = process.StartTime;
                            processInfo.TotalProcessorTime = process.TotalProcessorTime;
                            
                            // Get priority
                            processInfo.Priority = process.PriorityClass.ToString();
                        }
                        catch
                        {
                            // Access denied for system processes
                            processInfo.Priority = "Unknown";
                        }

                        // Calculate CPU percentage
                        if (_previousSamples.ContainsKey(process.Id))
                        {
                            var prevSample = _previousSamples[process.Id];
                            var cpuTimeDiff = process.TotalProcessorTime - prevSample.TotalProcessorTime;
                            var cpuPercent = (cpuTimeDiff.TotalSeconds / timeSpan / Environment.ProcessorCount) * 100;
                            processInfo.CpuPercentage = Math.Round(Math.Min(cpuPercent, 100), 1);
                        }

                        // Update sample
                        _previousSamples[process.Id] = new ProcessSample
                        {
                            TotalProcessorTime = process.TotalProcessorTime,
                            WorkingSet = process.WorkingSet64,
                            SampleTime = currentTime
                        };

                        // Determine if system process
                        processInfo.IsSystemProcess = process.SessionId == 0 || 
                            processInfo.Name.ToLower().Contains("system") ||
                            processInfo.Name.ToLower().Contains("svchost");

                        // Determine health (simplified logic)
                        if (!process.Responding)
                        {
                            processInfo.Health = "Unhealthy";
                            processInfo.HealthReason = "⚠️ Process is not responding";
                        }
                        else if (processInfo.CpuPercentage > 80)
                        {
                            processInfo.Health = "Unhealthy";
                            processInfo.HealthReason = $"⚠️ High CPU usage: {processInfo.CpuPercentage:F1}% (threshold: >80%)";
                        }
                        else if (processInfo.MemoryPercentage > 50)
                        {
                            processInfo.Health = "Unhealthy";
                            processInfo.HealthReason = $"⚠️ High memory usage: {processInfo.MemoryPercentage:F1}% (threshold: >50%)";
                        }
                        else
                        {
                            processInfo.Health = "Healthy";
                            processInfo.HealthReason = $"✓ Normal operation\nCPU: {processInfo.CpuPercentage:F1}% (threshold: ≤80%)\nMemory: {processInfo.MemoryPercentage:F1}% (threshold: ≤50%)\nResponding: Yes";
                        }

                        processList.Add(processInfo);
                    }
                    catch (Exception ex)
                    {
                        Debug.WriteLine($"Error reading process {process.Id}: {ex.Message}");
                    }
                }

                // Clean up old samples (processes that no longer exist)
                var currentPids = new HashSet<int>(processes.Select(p => p.Id));
                var oldPids = _previousSamples.Keys.Where(pid => !currentPids.Contains(pid)).ToList();
                foreach (var pid in oldPids)
                {
                    _previousSamples.Remove(pid);
                }

                _lastSampleTime = currentTime;

                // Apply usernames from cache and refresh periodically
                if ((currentTime - _lastUserRefresh) >= _userRefreshInterval)
                {
                    await EnrichWithUsernames(processList);
                    _lastUserRefresh = currentTime;
                }
                else
                {
                    // Use cached values when available
                    foreach (var p in processList)
                    {
                        if (_userCache.TryGetValue(p.ProcessId, out var entry))
                        {
                            p.UserName = entry.UserName;
                        }
                        else
                        {
                            p.UserName = p.IsSystemProcess ? "SYSTEM" : "Unknown";
                        }
                    }
                }

                // Build/refresh parent-child mapping less frequently
                if ((currentTime - _lastTreeBuild) >= _treeRefreshInterval)
                {
                    BuildProcessTree(processList);
                    _lastTreeBuild = currentTime;
                }
                else
                {
                    // Use cached parent-child map to populate children
                    try
                    {
                        var dict = processList.ToDictionary(p => p.ProcessId, p => p);
                        foreach (var p in processList)
                        {
                            if (_cachedParentChildMap.TryGetValue(p.ProcessId, out var childIds))
                            {
                                p.ChildProcesses = childIds.Where(id => dict.ContainsKey(id)).Select(id => dict[id]).ToList();
                            }
                            else
                            {
                                p.ChildProcesses = new List<ProcessInfo>();
                            }
                        }
                    }
                    catch { }
                }

                // Enrich services less frequently and reuse mapping
                if ((currentTime - _lastServiceRefresh) >= _serviceRefreshInterval)
                {
                    EnrichWithServiceInfo(processList);
                    _lastServiceRefresh = currentTime;
                }
                else
                {
                    // Map existing cached services to current processes
                    try
                    {
                        var servicesByPid = _lastServices
                            .GroupBy(s => s.ProcessId)
                            .ToDictionary(g => g.Key, g => g.ToList());
                        foreach (var p in processList)
                        {
                            if (servicesByPid.TryGetValue(p.ProcessId, out var hosted))
                            {
                                p.HostedServices = hosted;
                            }
                            else
                            {
                                p.HostedServices = new List<ServiceInfo>();
                            }
                        }
                    }
                    catch { }
                }
            }
            catch (Exception ex)
            {
                Debug.WriteLine($"Error getting processes: {ex.Message}");
            }

            return processList;
        }

        /// <summary>
        /// Build parent-child process tree relationships
        /// </summary>
    private void BuildProcessTree(List<ProcessInfo> processes)
        {
            try
            {
                // Create a dictionary for fast lookup
                var processDict = processes.ToDictionary(p => p.ProcessId, p => p);

                // Get parent-child relationships using WMI
        var parentChildMap = new Dictionary<int, List<int>>();

                using var searcher = new ManagementObjectSearcher("SELECT ProcessId, ParentProcessId FROM Win32_Process");
                foreach (ManagementObject obj in searcher.Get())
                {
                    try
                    {
                        int pid = Convert.ToInt32(obj["ProcessId"]);
                        int parentPid = Convert.ToInt32(obj["ParentProcessId"]);

                        if (!parentChildMap.ContainsKey(parentPid))
                        {
                            parentChildMap[parentPid] = new List<int>();
                        }
                        parentChildMap[parentPid].Add(pid);

                        // Set parent process ID
                        if (processDict.ContainsKey(pid))
                        {
                            processDict[pid].ParentProcessId = parentPid;
                        }
                    }
                    catch { }
                }

                // Cache map for reuse between calls
                _cachedParentChildMap = parentChildMap;

                // Now populate ChildProcesses for each process
                foreach (var process in processes)
                {
                    if (parentChildMap.ContainsKey(process.ProcessId))
                    {
                        var childPids = parentChildMap[process.ProcessId];
                        process.ChildProcesses = childPids
                            .Where(childPid => processDict.ContainsKey(childPid))
                            .Select(childPid => processDict[childPid])
                            .ToList();
                    }
                    else
                    {
                        process.ChildProcesses = new List<ProcessInfo>();
                    }
                }
            }
            catch (Exception ex)
            {
                Debug.WriteLine($"Error building process tree: {ex.Message}");
            }
        }

        /// <summary>
        /// Get total physical memory
        /// </summary>
        private ulong GetTotalPhysicalMemory()
        {
            try
            {
                using var searcher = new ManagementObjectSearcher("SELECT TotalPhysicalMemory FROM Win32_ComputerSystem");
                foreach (ManagementObject obj in searcher.Get())
                {
                    return Convert.ToUInt64(obj["TotalPhysicalMemory"]);
                }
            }
            catch
            {
                // Fallback: use a default value or return 0
            }
            return 0;
        }

        /// <summary>
        /// Enrich process info with usernames (expensive operation)
        /// </summary>
        private async Task EnrichWithUsernames(List<ProcessInfo> processes)
        {
            await Task.Run(() =>
            {
                try
                {
                    var query = "SELECT ProcessId FROM Win32_Process";
                    using var searcher = new ManagementObjectSearcher(query);
                    var processOwners = new Dictionary<int, string>();

                    foreach (ManagementObject obj in searcher.Get())
                    {
                        try
                        {
                            int pid = Convert.ToInt32(obj["ProcessId"]);
                            string[] owner = new string[2]; // [0] = User, [1] = Domain
                            var result = obj.InvokeMethod("GetOwner", owner);
                            
                            if (!string.IsNullOrEmpty(owner[0]))
                            {
                                // Include domain if available and not the local machine
                                if (!string.IsNullOrEmpty(owner[1]) && 
                                    owner[1] != Environment.MachineName &&
                                    !owner[1].Equals("NT AUTHORITY", StringComparison.OrdinalIgnoreCase))
                                {
                                    processOwners[pid] = $"{owner[1]}\\{owner[0]}";
                                }
                                else
                                {
                                    processOwners[pid] = owner[0];
                                }
                            }
                        }
                        catch { }
                    }

                    // Apply usernames to processes and cache
                    foreach (var process in processes)
                    {
                        if (processOwners.ContainsKey(process.ProcessId))
                        {
                            var name = processOwners[process.ProcessId];
                            process.UserName = name;
                            _userCache[process.ProcessId] = (name, DateTime.Now);
                        }
                        else
                        {
                            if (_userCache.TryGetValue(process.ProcessId, out var entry))
                            {
                                process.UserName = entry.UserName;
                            }
                            else
                            {
                                process.UserName = process.IsSystemProcess ? "SYSTEM" : "Unknown";
                            }
                        }
                    }
                }
                catch (Exception ex)
                {
                    Debug.WriteLine($"Error enriching process usernames: {ex.Message}");
                }
            });
        }

        /// <summary>
        /// Get a specific process by ID
        /// </summary>
        public async Task<ProcessInfo?> GetProcessByIdAsync(int processId)
        {
            var processes = await GetProcessesAsync();
            return processes.FirstOrDefault(p => p.ProcessId == processId);
        }

        /// <summary>
        /// Get top N processes by CPU usage
        /// </summary>
        public async Task<List<ProcessInfo>> GetTopProcessesByCpuAsync(int count = 10)
        {
            var processes = await GetProcessesAsync();
            return processes.OrderByDescending(p => p.CpuPercentage).Take(count).ToList();
        }

        /// <summary>
        /// Get top N processes by memory usage
        /// </summary>
        public async Task<List<ProcessInfo>> GetTopProcessesByMemoryAsync(int count = 10)
        {
            var processes = await GetProcessesAsync();
            return processes.OrderByDescending(p => p.MemoryBytes).Take(count).ToList();
        }

        /// <summary>
        /// Enrich processes with Windows Service information
        /// </summary>
        private void EnrichWithServiceInfo(List<ProcessInfo> processes)
        {
            try
            {
                var services = new List<ServiceInfo>();
                var servicesByPid = new Dictionary<int, List<ServiceInfo>>();

                using var searcher = new ManagementObjectSearcher("SELECT Name, DisplayName, ProcessId, State, StartMode, InstallDate, PathName FROM Win32_Service");
                foreach (ManagementObject obj in searcher.Get())
                {
                    try
                    {
                        var service = new ServiceInfo
                        {
                            Name = obj["Name"]?.ToString() ?? string.Empty,
                            DisplayName = obj["DisplayName"]?.ToString() ?? string.Empty,
                            Status = obj["State"]?.ToString() ?? "Unknown",
                            StartType = obj["StartMode"]?.ToString() ?? "Unknown",
                            ProcessId = obj["ProcessId"] != null ? Convert.ToInt32(obj["ProcessId"]) : 0,
                            InstallDate = obj["InstallDate"] != null ? ManagementDateTimeConverter.ToDateTime(obj["InstallDate"].ToString()) : null,
                            ExecutablePath = obj["PathName"]?.ToString() ?? string.Empty
                        };

                        services.Add(service);

                        if (service.ProcessId > 0)
                        {
                            if (!servicesByPid.TryGetValue(service.ProcessId, out var list))
                            {
                                list = new List<ServiceInfo>();
                                servicesByPid[service.ProcessId] = list;
                            }
                            list.Add(service);
                        }
                    }
                    catch (Exception innerEx)
                    {
                        Debug.WriteLine($"Error reading service info: {innerEx.Message}");
                    }
                }

                _lastServices = services;

                foreach (var process in processes)
                {
                    if (servicesByPid.TryGetValue(process.ProcessId, out var hosted))
                    {
                        process.HostedServices = hosted;
                    }
                    else
                    {
                        process.HostedServices = new List<ServiceInfo>();
                    }
                }
            }
            catch (Exception ex)
            {
                Debug.WriteLine($"Error enriching service info: {ex.Message}");
            }
        }
    }
}
