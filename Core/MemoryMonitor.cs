using System;
using System.Runtime.InteropServices;
using System.Threading.Tasks;
using SystemResourceMonitor.Models;

namespace SystemResourceMonitor.Core
{
    /// <summary>
    /// Monitors memory performance metrics using Windows API
    /// </summary>
    public class MemoryMonitor
    {
        // Import Windows API for memory status
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Auto)]
        private class MEMORYSTATUSEX
        {
            public uint dwLength;
            public uint dwMemoryLoad;
            public ulong ullTotalPhys;
            public ulong ullAvailPhys;
            public ulong ullTotalPageFile;
            public ulong ullAvailPageFile;
            public ulong ullTotalVirtual;
            public ulong ullAvailVirtual;
            public ulong ullAvailExtendedVirtual;

            public MEMORYSTATUSEX()
            {
                this.dwLength = (uint)Marshal.SizeOf(typeof(MEMORYSTATUSEX));
            }
        }

        [return: MarshalAs(UnmanagedType.Bool)]
        [DllImport("kernel32.dll", CharSet = CharSet.Auto, SetLastError = true)]
        private static extern bool GlobalMemoryStatusEx([In, Out] MEMORYSTATUSEX lpBuffer);

        /// <summary>
        /// Get current memory metrics
        /// </summary>
        public async Task<MemoryMetrics> GetMetricsAsync()
        {
            var metrics = new MemoryMetrics
            {
                Timestamp = DateTime.Now
            };

            try
            {
                MEMORYSTATUSEX memStatus = new MEMORYSTATUSEX();
                if (GlobalMemoryStatusEx(memStatus))
                {
                    metrics.TotalPhysicalBytes = memStatus.ullTotalPhys;
                    metrics.AvailablePhysicalBytes = memStatus.ullAvailPhys;
                    metrics.TotalVirtualBytes = memStatus.ullTotalVirtual;
                    metrics.AvailableVirtualBytes = memStatus.ullAvailVirtual;
                    metrics.CommitLimitBytes = memStatus.ullTotalPageFile;
                    metrics.CommittedBytes = memStatus.ullTotalPageFile - memStatus.ullAvailPageFile;
                }

                // Try to get additional memory info from Performance Counters
                try
                {
                    using var cachedCounter = new System.Diagnostics.PerformanceCounter("Memory", "Cache Bytes");
                    metrics.CachedBytes = (ulong)cachedCounter.NextValue();
                }
                catch
                {
                    // If performance counter fails, use a reasonable estimate
                    metrics.CachedBytes = 0;
                }

                try
                {
                    using var pagedPoolCounter = new System.Diagnostics.PerformanceCounter("Memory", "Pool Paged Bytes");
                    metrics.PagedPoolBytes = (ulong)pagedPoolCounter.NextValue();
                }
                catch
                {
                    metrics.PagedPoolBytes = 0;
                }

                try
                {
                    using var nonPagedPoolCounter = new System.Diagnostics.PerformanceCounter("Memory", "Pool Nonpaged Bytes");
                    metrics.NonPagedPoolBytes = (ulong)nonPagedPoolCounter.NextValue();
                }
                catch
                {
                    metrics.NonPagedPoolBytes = 0;
                }
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"Error getting memory metrics: {ex.Message}");
            }

            return await Task.FromResult(metrics);
        }
    }
}
