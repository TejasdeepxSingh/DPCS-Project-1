using System;
using System.Collections.Generic;

namespace SystemResourceMonitor.Models
{
    /// <summary>
    /// Represents metrics for a single disk drive
    /// </summary>
    public class DiskDriveInfo
    {
        /// <summary>
        /// Drive letter (e.g., "C:")
        /// </summary>
        public string DriveLetter { get; set; } = string.Empty;

        /// <summary>
        /// Drive label/name
        /// </summary>
        public string Label { get; set; } = string.Empty;

        /// <summary>
        /// Total size in bytes
        /// </summary>
        public long TotalSizeBytes { get; set; }

        /// <summary>
        /// Available free space in bytes
        /// </summary>
        public long FreeSpaceBytes { get; set; }

        /// <summary>
        /// Used space in bytes
        /// </summary>
        public long UsedSpaceBytes => TotalSizeBytes - FreeSpaceBytes;

        /// <summary>
        /// Usage percentage (0-100)
        /// </summary>
        public double UsagePercentage => TotalSizeBytes > 0 
            ? (double)UsedSpaceBytes / TotalSizeBytes * 100 
            : 0;

        /// <summary>
        /// Total size in GB
        /// </summary>
        public double TotalSizeGB => TotalSizeBytes / (1024.0 * 1024.0 * 1024.0);

        /// <summary>
        /// Free space in GB
        /// </summary>
        public double FreeSpaceGB => FreeSpaceBytes / (1024.0 * 1024.0 * 1024.0);

        /// <summary>
        /// File system type (e.g., NTFS, FAT32)
        /// </summary>
        public string FileSystem { get; set; } = string.Empty;

        /// <summary>
        /// Drive type (Fixed, Removable, Network, etc.)
        /// </summary>
        public string DriveType { get; set; } = string.Empty;

        /// <summary>
        /// Is the drive ready for access
        /// </summary>
        public bool IsReady { get; set; }
    }

    /// <summary>
    /// Represents overall disk performance metrics
    /// </summary>
    public class DiskMetrics
    {
        /// <summary>
        /// All available disk drives
        /// </summary>
        public List<DiskDriveInfo> Drives { get; set; } = new List<DiskDriveInfo>();

        /// <summary>
        /// Overall disk activity percentage (0-100)
        /// </summary>
        public double ActivityPercentage { get; set; }

        /// <summary>
        /// Current read speed in bytes per second
        /// </summary>
        public long ReadBytesPerSecond { get; set; }

        /// <summary>
        /// Current write speed in bytes per second
        /// </summary>
        public long WriteBytesPerSecond { get; set; }

        /// <summary>
        /// Read speed in MB/s
        /// </summary>
        public double ReadMBPerSecond => ReadBytesPerSecond / (1024.0 * 1024.0);

        /// <summary>
        /// Write speed in MB/s
        /// </summary>
        public double WriteMBPerSecond => WriteBytesPerSecond / (1024.0 * 1024.0);

        /// <summary>
        /// Average disk queue length
        /// </summary>
        public double QueueLength { get; set; }

        /// <summary>
        /// Disk response time in milliseconds
        /// </summary>
        public double ResponseTimeMs { get; set; }

        /// <summary>
        /// Timestamp of measurement
        /// </summary>
        public DateTime Timestamp { get; set; } = DateTime.Now;

        /// <summary>
        /// Gets the disk activity status (Normal, High, Critical)
        /// </summary>
        public string Status
        {
            get
            {
                if (ActivityPercentage >= 85) return "Critical";
                if (ActivityPercentage >= 60) return "High";
                return "Normal";
            }
        }
    }
}
