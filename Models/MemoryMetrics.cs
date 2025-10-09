using System;

namespace SystemResourceMonitor.Models
{
    /// <summary>
    /// Represents memory performance metrics
    /// </summary>
    public class MemoryMetrics
    {
        /// <summary>
        /// Total physical memory in bytes
        /// </summary>
        public ulong TotalPhysicalBytes { get; set; }

        /// <summary>
        /// Available physical memory in bytes
        /// </summary>
        public ulong AvailablePhysicalBytes { get; set; }

        /// <summary>
        /// Used physical memory in bytes
        /// </summary>
        public ulong UsedPhysicalBytes => TotalPhysicalBytes - AvailablePhysicalBytes;

        /// <summary>
        /// Memory usage percentage (0-100)
        /// </summary>
        public double UsagePercentage => TotalPhysicalBytes > 0 
            ? (double)UsedPhysicalBytes / TotalPhysicalBytes * 100 
            : 0;

        /// <summary>
        /// Total virtual memory in bytes
        /// </summary>
        public ulong TotalVirtualBytes { get; set; }

        /// <summary>
        /// Available virtual memory in bytes
        /// </summary>
        public ulong AvailableVirtualBytes { get; set; }

        /// <summary>
        /// Cached memory in bytes
        /// </summary>
        public ulong CachedBytes { get; set; }

        /// <summary>
        /// Committed memory in bytes
        /// </summary>
        public ulong CommittedBytes { get; set; }

        /// <summary>
        /// Commit limit in bytes
        /// </summary>
        public ulong CommitLimitBytes { get; set; }

        /// <summary>
        /// Paged pool memory in bytes
        /// </summary>
        public ulong PagedPoolBytes { get; set; }

        /// <summary>
        /// Non-paged pool memory in bytes
        /// </summary>
        public ulong NonPagedPoolBytes { get; set; }

        /// <summary>
        /// Timestamp of measurement
        /// </summary>
        public DateTime Timestamp { get; set; } = DateTime.Now;

        /// <summary>
        /// Gets the memory usage status (Normal, High, Critical)
        /// </summary>
        public string Status
        {
            get
            {
                if (UsagePercentage >= 90) return "Critical";
                if (UsagePercentage >= 75) return "High";
                return "Normal";
            }
        }

        /// <summary>
        /// Total physical memory in GB
        /// </summary>
        public double TotalPhysicalGB => TotalPhysicalBytes / (1024.0 * 1024.0 * 1024.0);

        /// <summary>
        /// Used physical memory in GB
        /// </summary>
        public double UsedPhysicalGB => UsedPhysicalBytes / (1024.0 * 1024.0 * 1024.0);

        /// <summary>
        /// Available physical memory in GB
        /// </summary>
        public double AvailablePhysicalGB => AvailablePhysicalBytes / (1024.0 * 1024.0 * 1024.0);
    }
}
