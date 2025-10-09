using System;
using System.Diagnostics;
using System.Threading.Tasks;
using SystemResourceMonitor.Models;

namespace SystemResourceMonitor.Core
{
    /// <summary>
    /// Monitors CPU performance metrics using Windows Performance Counters
    /// </summary>
    public class CpuMonitor : IDisposable
    {
        private PerformanceCounter? _cpuCounter;
        private PerformanceCounter[]? _coreCounters;
        private bool _disposed = false;

        public CpuMonitor()
        {
            InitializeCounters();
        }

        private void InitializeCounters()
        {
            try
            {
                // Overall CPU counter
                _cpuCounter = new PerformanceCounter("Processor Information", "% Processor Time", "_Total");
                
                // Get number of cores
                int processorCount = Environment.ProcessorCount;
                _coreCounters = new PerformanceCounter[processorCount];

                // Create counters for each core
                for (int i = 0; i < processorCount; i++)
                {
                    try
                    {
                        _coreCounters[i] = new PerformanceCounter(
                            "Processor Information", 
                            "% Processor Time", 
                            $"0,{i}"
                        );
                    }
                    catch
                    {
                        // Fallback: try alternate naming scheme
                        try
                        {
                            _coreCounters[i] = new PerformanceCounter(
                                "Processor", 
                                "% Processor Time", 
                                i.ToString()
                            );
                        }
                        catch
                        {
                            // If this fails, leave it null
                        }
                    }
                }

                // Initialize counters (first call often returns 0)
                _cpuCounter?.NextValue();
                foreach (var counter in _coreCounters)
                {
                    counter?.NextValue();
                }
            }
            catch (Exception ex)
            {
                Debug.WriteLine($"Error initializing CPU counters: {ex.Message}");
            }
        }

        /// <summary>
        /// Get current CPU metrics
        /// </summary>
        public async Task<CpuMetrics> GetMetricsAsync()
        {
            var metrics = new CpuMetrics
            {
                CoreCount = Environment.ProcessorCount,
                LogicalProcessorCount = Environment.ProcessorCount,
                Timestamp = DateTime.Now
            };

            try
            {
                // Get overall CPU usage
                if (_cpuCounter != null)
                {
                    metrics.TotalUsage = Math.Round(_cpuCounter.NextValue(), 1);
                }

                // Get per-core usage
                if (_coreCounters != null)
                {
                    for (int i = 0; i < _coreCounters.Length; i++)
                    {
                        if (_coreCounters[i] != null)
                        {
                            double coreUsage = Math.Round(_coreCounters[i].NextValue(), 1);
                            metrics.CoreUsages.Add(coreUsage);
                        }
                        else
                        {
                            metrics.CoreUsages.Add(0);
                        }
                    }
                }

                // Get CPU frequency (approximate from registry or environment)
                // This is a simplified approach - actual frequency can be read from WMI
                metrics.FrequencyGHz = 2.4; // Default placeholder
            }
            catch (Exception ex)
            {
                Debug.WriteLine($"Error getting CPU metrics: {ex.Message}");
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

            _cpuCounter?.Dispose();
            
            if (_coreCounters != null)
            {
                foreach (var counter in _coreCounters)
                {
                    counter?.Dispose();
                }
            }

            _disposed = true;
            GC.SuppressFinalize(this);
        }
    }
}
