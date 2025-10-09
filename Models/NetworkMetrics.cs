using System;
using System.Collections.Generic;

namespace SystemResourceMonitor.Models
{
    /// <summary>
    /// Represents metrics for a single network interface
    /// </summary>
    public class NetworkInterfaceInfo
    {
        /// <summary>
        /// Network interface name
        /// </summary>
        public string Name { get; set; } = string.Empty;

        /// <summary>
        /// Interface description
        /// </summary>
        public string Description { get; set; } = string.Empty;

        /// <summary>
        /// Operational status (Up, Down, etc.)
        /// </summary>
        public string Status { get; set; } = string.Empty;

        /// <summary>
        /// Network interface type (Ethernet, Wireless, etc.)
        /// </summary>
        public string InterfaceType { get; set; } = string.Empty;

        /// <summary>
        /// Link speed in bits per second
        /// </summary>
        public long SpeedBps { get; set; }

        /// <summary>
        /// Current bytes sent per second
        /// </summary>
        public long BytesSentPerSecond { get; set; }

        /// <summary>
        /// Current bytes received per second
        /// </summary>
        public long BytesReceivedPerSecond { get; set; }

        /// <summary>
        /// Total bytes sent since interface started
        /// </summary>
        public long TotalBytesSent { get; set; }

        /// <summary>
        /// Total bytes received since interface started
        /// </summary>
        public long TotalBytesReceived { get; set; }

        /// <summary>
        /// Sent speed in Mbps
        /// </summary>
        public double SentMbps => BytesSentPerSecond * 8 / (1024.0 * 1024.0);

        /// <summary>
        /// Received speed in Mbps
        /// </summary>
        public double ReceivedMbps => BytesReceivedPerSecond * 8 / (1024.0 * 1024.0);

        /// <summary>
        /// IPv4 addresses
        /// </summary>
        public List<string> IPv4Addresses { get; set; } = new List<string>();

        /// <summary>
        /// IPv6 addresses
        /// </summary>
        public List<string> IPv6Addresses { get; set; } = new List<string>();
    }

    /// <summary>
    /// Represents overall network performance metrics
    /// </summary>
    public class NetworkMetrics
    {
        /// <summary>
        /// All network interfaces
        /// </summary>
        public List<NetworkInterfaceInfo> Interfaces { get; set; } = new List<NetworkInterfaceInfo>();

        /// <summary>
        /// Total bytes sent per second across all interfaces
        /// </summary>
        public long TotalBytesSentPerSecond { get; set; }

        /// <summary>
        /// Total bytes received per second across all interfaces
        /// </summary>
        public long TotalBytesReceivedPerSecond { get; set; }

        /// <summary>
        /// Total bandwidth usage percentage (0-100)
        /// </summary>
        public double BandwidthUsagePercentage { get; set; }

        /// <summary>
        /// Total sent speed in Mbps
        /// </summary>
        public double TotalSentMbps => TotalBytesSentPerSecond * 8 / (1024.0 * 1024.0);

        /// <summary>
        /// Total received speed in Mbps
        /// </summary>
        public double TotalReceivedMbps => TotalBytesReceivedPerSecond * 8 / (1024.0 * 1024.0);

        /// <summary>
        /// Combined upload + download speed in Mbps
        /// </summary>
        public double TotalMbps => TotalSentMbps + TotalReceivedMbps;

        /// <summary>
        /// Number of active connections
        /// </summary>
        public int ActiveConnections { get; set; }

        /// <summary>
        /// Timestamp of measurement
        /// </summary>
        public DateTime Timestamp { get; set; } = DateTime.Now;

        /// <summary>
        /// Gets the network activity status (Normal, High, Critical)
        /// </summary>
        public string Status
        {
            get
            {
                if (BandwidthUsagePercentage >= 85) return "Critical";
                if (BandwidthUsagePercentage >= 60) return "High";
                return "Normal";
            }
        }
    }
}
