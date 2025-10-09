using System;
using System.Collections.Generic;

namespace SystemResourceMonitor.Models
{
    /// <summary>
    /// Represents CPU performance metrics
    /// </summary>
    public class CpuMetrics
    {
        /// <summary>
        /// Overall CPU usage percentage (0-100)
        /// </summary>
        public double TotalUsage { get; set; }

        /// <summary>
        /// CPU usage per core (0-100 for each core)
        /// </summary>
        public List<double> CoreUsages { get; set; } = new List<double>();

        /// <summary>
        /// Current CPU frequency in GHz
        /// </summary>
        public double FrequencyGHz { get; set; }

        /// <summary>
        /// CPU temperature in Celsius (if available)
        /// </summary>
        public double? Temperature { get; set; }

        /// <summary>
        /// Number of processor cores
        /// </summary>
        public int CoreCount { get; set; }

        /// <summary>
        /// Number of logical processors (threads)
        /// </summary>
        public int LogicalProcessorCount { get; set; }

        /// <summary>
        /// Timestamp of measurement
        /// </summary>
        public DateTime Timestamp { get; set; } = DateTime.Now;

        /// <summary>
        /// Gets the CPU usage status (Normal, High, Critical)
        /// </summary>
        public string Status
        {
            get
            {
                if (TotalUsage >= 85) return "Critical";
                if (TotalUsage >= 60) return "High";
                return "Normal";
            }
        }
    }
}
