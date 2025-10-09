using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using System.Net.NetworkInformation;
using System.Threading.Tasks;
using SystemResourceMonitor.Models;

namespace SystemResourceMonitor.Core
{
    /// <summary>
    /// Monitors network performance metrics
    /// </summary>
    public class NetworkMonitor
    {
        private Dictionary<string, IPv4InterfaceStatistics> _previousStats = new Dictionary<string, IPv4InterfaceStatistics>();
        private DateTime _lastSampleTime = DateTime.Now;

        /// <summary>
        /// Get current network metrics
        /// </summary>
        public async Task<NetworkMetrics> GetMetricsAsync()
        {
            var metrics = new NetworkMetrics
            {
                Timestamp = DateTime.Now
            };

            try
            {
                var currentTime = DateTime.Now;
                var timeSpan = (currentTime - _lastSampleTime).TotalSeconds;
                if (timeSpan == 0) timeSpan = 1; // Avoid division by zero

                // Get all network interfaces
                var interfaces = NetworkInterface.GetAllNetworkInterfaces()
                    .Where(i => i.OperationalStatus == OperationalStatus.Up &&
                               i.NetworkInterfaceType != NetworkInterfaceType.Loopback &&
                               i.NetworkInterfaceType != NetworkInterfaceType.Tunnel);

                long totalBytesSent = 0;
                long totalBytesReceived = 0;

                foreach (var iface in interfaces)
                {
                    try
                    {
                        var stats = iface.GetIPv4Statistics();
                        var interfaceInfo = new NetworkInterfaceInfo
                        {
                            Name = iface.Name,
                            Description = iface.Description,
                            Status = iface.OperationalStatus.ToString(),
                            InterfaceType = iface.NetworkInterfaceType.ToString(),
                            SpeedBps = iface.Speed,
                            TotalBytesSent = stats.BytesSent,
                            TotalBytesReceived = stats.BytesReceived
                        };

                        // Calculate bytes per second since last sample
                        if (_previousStats.ContainsKey(iface.Id))
                        {
                            var prevStats = _previousStats[iface.Id];
                            long bytesSentDiff = stats.BytesSent - prevStats.BytesSent;
                            long bytesReceivedDiff = stats.BytesReceived - prevStats.BytesReceived;

                            interfaceInfo.BytesSentPerSecond = (long)(bytesSentDiff / timeSpan);
                            interfaceInfo.BytesReceivedPerSecond = (long)(bytesReceivedDiff / timeSpan);

                            totalBytesSent += interfaceInfo.BytesSentPerSecond;
                            totalBytesReceived += interfaceInfo.BytesReceivedPerSecond;
                        }

                        // Update previous stats
                        _previousStats[iface.Id] = stats;

                        // Get IP addresses
                        var ipProperties = iface.GetIPProperties();
                        foreach (var unicast in ipProperties.UnicastAddresses)
                        {
                            if (unicast.Address.AddressFamily == System.Net.Sockets.AddressFamily.InterNetwork)
                            {
                                interfaceInfo.IPv4Addresses.Add(unicast.Address.ToString());
                            }
                            else if (unicast.Address.AddressFamily == System.Net.Sockets.AddressFamily.InterNetworkV6)
                            {
                                interfaceInfo.IPv6Addresses.Add(unicast.Address.ToString());
                            }
                        }

                        metrics.Interfaces.Add(interfaceInfo);
                    }
                    catch (Exception ex)
                    {
                        Debug.WriteLine($"Error reading interface {iface.Name}: {ex.Message}");
                    }
                }

                metrics.TotalBytesSentPerSecond = totalBytesSent;
                metrics.TotalBytesReceivedPerSecond = totalBytesReceived;

                // Calculate bandwidth usage percentage (simplified)
                // Using 1 Gbps as reference for percentage calculation
                long referenceSpeed = 125_000_000; // 1 Gbps in bytes per second
                long totalTraffic = totalBytesSent + totalBytesReceived;
                metrics.BandwidthUsagePercentage = Math.Round(
                    Math.Min((double)totalTraffic / referenceSpeed * 100, 100), 1);

                // Get active connections count
                try
                {
                    var activeTcpConnections = IPGlobalProperties.GetIPGlobalProperties()
                        .GetActiveTcpConnections()
                        .Where(c => c.State == TcpState.Established)
                        .Count();
                    metrics.ActiveConnections = activeTcpConnections;
                }
                catch
                {
                    metrics.ActiveConnections = 0;
                }

                _lastSampleTime = currentTime;
            }
            catch (Exception ex)
            {
                Debug.WriteLine($"Error getting network metrics: {ex.Message}");
            }

            return await Task.FromResult(metrics);
        }
    }
}
