using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using SystemResourceMonitor.Models;

namespace SystemResourceMonitor.Core
{
    /// <summary>
    /// Monitors disk performance metrics
    /// </summary>
    public class DiskMonitor : IDisposable
    {
        private PerformanceCounter? _diskTimeCounter;
        private PerformanceCounter? _diskReadCounter;
        private PerformanceCounter? _diskWriteCounter;
        private PerformanceCounter? _diskQueueCounter;
        private bool _disposed = false;

        public DiskMonitor()
        {
            InitializeCounters();
        }

        private void InitializeCounters()
        {
            try
            {
                // Disk activity percentage
                _diskTimeCounter = new PerformanceCounter("PhysicalDisk", "% Disk Time", "_Total");
                
                // Disk read/write speeds
                _diskReadCounter = new PerformanceCounter("PhysicalDisk", "Disk Read Bytes/sec", "_Total");
                _diskWriteCounter = new PerformanceCounter("PhysicalDisk", "Disk Write Bytes/sec", "_Total");
                
                // Disk queue length
                _diskQueueCounter = new PerformanceCounter("PhysicalDisk", "Current Disk Queue Length", "_Total");

                // Initialize counters
                _diskTimeCounter?.NextValue();
                _diskReadCounter?.NextValue();
                _diskWriteCounter?.NextValue();
                _diskQueueCounter?.NextValue();
            }
            catch (Exception ex)
            {
                Debug.WriteLine($"Error initializing disk counters: {ex.Message}");
            }
        }

        /// <summary>
        /// Get current disk metrics
        /// </summary>
        public async Task<DiskMetrics> GetMetricsAsync()
        {
            var metrics = new DiskMetrics
            {
                Timestamp = DateTime.Now
            };

            try
            {
                // Get all drives
                var drives = DriveInfo.GetDrives();
                foreach (var drive in drives.Where(d => d.IsReady))
                {
                    var driveInfo = new DiskDriveInfo
                    {
                        DriveLetter = drive.Name,
                        Label = string.IsNullOrEmpty(drive.VolumeLabel) ? "Local Disk" : drive.VolumeLabel,
                        TotalSizeBytes = drive.TotalSize,
                        FreeSpaceBytes = drive.AvailableFreeSpace,
                        FileSystem = drive.DriveFormat,
                        DriveType = drive.DriveType.ToString(),
                        IsReady = drive.IsReady
                    };
                    metrics.Drives.Add(driveInfo);
                }

                // Get disk activity
                if (_diskTimeCounter != null)
                {
                    metrics.ActivityPercentage = Math.Round(_diskTimeCounter.NextValue(), 1);
                }

                // Get disk read/write speeds
                if (_diskReadCounter != null)
                {
                    metrics.ReadBytesPerSecond = (long)_diskReadCounter.NextValue();
                }

                if (_diskWriteCounter != null)
                {
                    metrics.WriteBytesPerSecond = (long)_diskWriteCounter.NextValue();
                }

                // Get disk queue length
                if (_diskQueueCounter != null)
                {
                    metrics.QueueLength = Math.Round(_diskQueueCounter.NextValue(), 2);
                }
            }
            catch (Exception ex)
            {
                Debug.WriteLine($"Error getting disk metrics: {ex.Message}");
            }

            return await Task.FromResult(metrics);
        }

        /// <summary>
        /// Dispose of performance counters
        /// </summary>
        public void Dispose()
        {
            if (_disposed)
                return;

            _diskTimeCounter?.Dispose();
            _diskReadCounter?.Dispose();
            _diskWriteCounter?.Dispose();
            _diskQueueCounter?.Dispose();

            _disposed = true;
            GC.SuppressFinalize(this);
        }
    }
}
