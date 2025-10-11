using System;
using System.Collections.Generic;

namespace SystemResourceMonitor.Models
{
    /// <summary>
    /// Represents comprehensive system information
    /// </summary>
    public class SystemInfo
    {
        /// <summary>
        /// Computer name
        /// </summary>
        public string ComputerName { get; set; } = string.Empty;

        /// <summary>
        /// Operating system name and version
        /// </summary>
        public string OperatingSystem { get; set; } = string.Empty;

        /// <summary>
        /// Processor name and model
        /// </summary>
        public string ProcessorName { get; set; } = string.Empty;

        /// <summary>
        /// Number of processor cores
        /// </summary>
        public int ProcessorCores { get; set; }

        /// <summary>
        /// Number of logical processors
        /// </summary>
        public int LogicalProcessors { get; set; }

        /// <summary>
        /// Total physical memory in GB
        /// </summary>
        public double TotalMemoryGB { get; set; }

        /// <summary>
        /// System uptime
        /// </summary>
        public TimeSpan Uptime { get; set; }

        /// <summary>
        /// System boot time
        /// </summary>
        public DateTime BootTime { get; set; }

        /// <summary>
        /// Windows version build number
        /// </summary>
        public string BuildNumber { get; set; } = string.Empty;

        /// <summary>
        /// System architecture (x86, x64, ARM64)
        /// </summary>
        public string Architecture { get; set; } = string.Empty;

        /// <summary>
        /// Formatted uptime string
        /// </summary>
        public string UptimeFormatted
        {
            get
            {
                if (Uptime.TotalDays >= 1)
                    return $"{(int)Uptime.TotalDays}d {Uptime.Hours}h {Uptime.Minutes}m";
                else if (Uptime.TotalHours >= 1)
                    return $"{(int)Uptime.TotalHours}h {Uptime.Minutes}m";
                else
                    return $"{Uptime.Minutes}m {Uptime.Seconds}s";
            }
        }
    }

    /// <summary>
    /// Aggregates all system performance metrics
    /// </summary>
    public class SystemMetrics
    {
        /// <summary>
        /// System information
        /// </summary>
        public SystemInfo SystemInfo { get; set; } = new SystemInfo();

        /// <summary>
        /// CPU metrics
        /// </summary>
        public CpuMetrics Cpu { get; set; } = new CpuMetrics();

        /// <summary>
        /// Memory metrics
        /// </summary>
        public MemoryMetrics Memory { get; set; } = new MemoryMetrics();

        /// <summary>
        /// Disk metrics
        /// </summary>
        public DiskMetrics Disk { get; set; } = new DiskMetrics();

        /// <summary>
        /// Network metrics
        /// </summary>
        public NetworkMetrics Network { get; set; } = new NetworkMetrics();

        /// <summary>
    /// All running processes
    /// </summary>
    public List<ProcessInfo> Processes { get; set; } = new List<ProcessInfo>();

    /// <summary>
    /// All Windows services (running or stopped)
    /// </summary>
    public List<ServiceInfo> Services { get; set; } = new List<ServiceInfo>();

        /// <summary>
        /// Total number of processes
        /// </summary>
        public int TotalProcesses => Processes.Count;

        /// <summary>
        /// Total number of threads across all processes
        /// </summary>
        public int TotalThreads { get; set; }

        /// <summary>
        /// Total number of handles across all processes
        /// </summary>
        public int TotalHandles { get; set; }

        /// <summary>
        /// Timestamp of metrics collection
        /// </summary>
        public DateTime Timestamp { get; set; } = DateTime.Now;

        /// <summary>
        /// Historical CPU data for sparkline (last N samples)
        /// </summary>
        public List<double> CpuHistory { get; set; } = new List<double>();

        /// <summary>
        /// Historical memory data for sparkline (last N samples)
        /// </summary>
        public List<double> MemoryHistory { get; set; } = new List<double>();

        /// <summary>
        /// Historical disk data for sparkline (last N samples)
        /// </summary>
        public List<double> DiskHistory { get; set; } = new List<double>();

        /// <summary>
        /// Historical network data for sparkline (last N samples)
        /// </summary>
        public List<double> NetworkHistory { get; set; } = new List<double>();

        /// <summary>
        /// Maximum number of historical samples to keep
        /// </summary>
        public const int MaxHistorySamples = 50;

        /// <summary>
        /// Add a CPU sample to history
        /// </summary>
        public void AddCpuSample(double value)
        {
            CpuHistory.Add(value);
            if (CpuHistory.Count > MaxHistorySamples)
                CpuHistory.RemoveAt(0);
        }

        /// <summary>
        /// Add a memory sample to history
        /// </summary>
        public void AddMemorySample(double value)
        {
            MemoryHistory.Add(value);
            if (MemoryHistory.Count > MaxHistorySamples)
                MemoryHistory.RemoveAt(0);
        }

        /// <summary>
        /// Add a disk sample to history
        /// </summary>
        public void AddDiskSample(double value)
        {
            DiskHistory.Add(value);
            if (DiskHistory.Count > MaxHistorySamples)
                DiskHistory.RemoveAt(0);
        }

        /// <summary>
        /// Add a network sample to history
        /// </summary>
        public void AddNetworkSample(double value)
        {
            NetworkHistory.Add(value);
            if (NetworkHistory.Count > MaxHistorySamples)
                NetworkHistory.RemoveAt(0);
        }
    }
}
