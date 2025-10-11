using System;

namespace SystemResourceMonitor.Models
{
    /// <summary>
    /// Represents a Windows service instance
    /// </summary>
    public class ServiceInfo
    {
        public string Name { get; set; } = string.Empty;
        public string DisplayName { get; set; } = string.Empty;
        public string Status { get; set; } = "Unknown";
        public string StartType { get; set; } = "Unknown";
        public int ProcessId { get; set; }
        public DateTime? InstallDate { get; set; }
        public string ExecutablePath { get; set; } = string.Empty;

        /// <summary>
        /// Returns a normalized status string (e.g., Running, Stopped)
        /// </summary>
        public string StatusNormalized => string.IsNullOrWhiteSpace(Status) ? "Unknown" : Status;
    }
}
