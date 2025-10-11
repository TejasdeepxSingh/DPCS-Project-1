using System;
using System.Collections.Generic;

namespace SystemResourceMonitor.Models
{
    /// <summary>
    /// Represents detailed information about a running process
    /// </summary>
    public class ProcessInfo
    {
        /// <summary>
        /// Process ID
        /// </summary>
        public int ProcessId { get; set; }

        /// <summary>
        /// Process name
        /// </summary>
        public string Name { get; set; } = string.Empty;

        /// <summary>
        /// Full path to the executable
        /// </summary>
        public string ExecutablePath { get; set; } = string.Empty;

        /// <summary>
        /// CPU usage percentage (0-100)
        /// </summary>
        public double CpuPercentage { get; set; }

        /// <summary>
        /// Memory usage in bytes
        /// </summary>
        public long MemoryBytes { get; set; }

        /// <summary>
        /// Memory usage percentage (0-100)
        /// </summary>
        public double MemoryPercentage { get; set; }

        /// <summary>
        /// Memory usage in MB
        /// </summary>
        public double MemoryMB => MemoryBytes / (1024.0 * 1024.0);

        /// <summary>
        /// Number of threads
        /// </summary>
        public int ThreadCount { get; set; }

        /// <summary>
        /// Number of handles
        /// </summary>
        public int HandleCount { get; set; }

        /// <summary>
        /// Process priority (Idle, Normal, High, RealTime, etc.)
        /// </summary>
        public string Priority { get; set; } = string.Empty;

        /// <summary>
        /// Process status (Running, Suspended, etc.)
        /// </summary>
        public string Status { get; set; } = "Running";

        /// <summary>
        /// Username that owns the process
        /// </summary>
        public string UserName { get; set; } = string.Empty;

        /// <summary>
        /// Process start time
        /// </summary>
        public DateTime StartTime { get; set; }

        /// <summary>
        /// Total processor time used
        /// </summary>
        public TimeSpan TotalProcessorTime { get; set; }

        /// <summary>
        /// Process health status (Healthy, Unhealthy, Unknown)
        /// </summary>
        public string Health { get; set; } = "Healthy";

        /// <summary>
        /// Reason for health status (alert details)
        /// </summary>
        public string HealthReason { get; set; } = "";

        /// <summary>
        /// Whether this is a system process
        /// </summary>
        public bool IsSystemProcess { get; set; }

        /// <summary>
        /// Windows Services hosted by this process
        /// </summary>
        public List<ServiceInfo> HostedServices { get; set; } = new();

        /// <summary>
        /// Friendly summary of hosted services
        /// </summary>
        public string ServiceSummary
        {
            get
            {
                if (HostedServices == null || HostedServices.Count == 0)
                    return string.Empty;

                if (HostedServices.Count == 1)
                {
                    var service = HostedServices[0];
                    return $"{service.DisplayName} ({service.StatusNormalized})";
                }

                return $"{HostedServices.Count} services running";
            }
        }

        /// <summary>
        /// Child processes (sub-processes)
        /// </summary>
        public List<ProcessInfo> ChildProcesses { get; set; } = new List<ProcessInfo>();

        /// <summary>
        /// Parent process ID (if available)
        /// </summary>
        public int? ParentProcessId { get; set; }

        /// <summary>
        /// Process description/title
        /// </summary>
        public string Description { get; set; } = string.Empty;

        /// <summary>
        /// Disk read operations per second
        /// </summary>
        public double DiskReadBytesPerSecond { get; set; }

        /// <summary>
        /// Disk write operations per second
        /// </summary>
        public double DiskWriteBytesPerSecond { get; set; }

        /// <summary>
        /// Network bytes sent per second
        /// </summary>
        public double NetworkBytesPerSecond { get; set; }

        /// <summary>
        /// Timestamp of measurement
        /// </summary>
        public DateTime Timestamp { get; set; } = DateTime.Now;

        /// <summary>
        /// Gets the health status color
        /// </summary>
        public string HealthColor
        {
            get
            {
                return Health switch
                {
                    "Healthy" => "#10B981",
                    "Unhealthy" => "#EF4444",
                    _ => "#718096"
                };
            }
        }

        /// <summary>
        /// Gets the priority color
        /// </summary>
        public string PriorityColor
        {
            get
            {
                return Priority switch
                {
                    "High" or "RealTime" => "#EF4444",
                    "AboveNormal" => "#F59E0B",
                    "Normal" => "#3B82F6",
                    "BelowNormal" or "Idle" => "#718096",
                    _ => "#718096"
                };
            }
        }
    }
}
