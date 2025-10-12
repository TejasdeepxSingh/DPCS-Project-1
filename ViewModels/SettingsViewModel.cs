using System;
using System.ComponentModel;
using System.Runtime.CompilerServices;
using Windows.Storage;

namespace SystemResourceMonitor.ViewModels
{
    public class SettingsViewModel : INotifyPropertyChanged
    {
    private readonly ApplicationDataContainer? _local;
    private readonly System.Collections.Generic.Dictionary<string, object> _memoryStore = new();

        public event PropertyChangedEventHandler? PropertyChanged;
        private void OnPropertyChanged([CallerMemberName] string? name = null) => PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(name));

        public SettingsViewModel()
        {
            try
            {
                _local = ApplicationData.Current.LocalSettings;
            }
            catch
            {
                _local = null; // fallback to in-memory store when environment not ready
            }
            // Load persisted values with sensible defaults
            _refreshIntervalIndex = Read("RefreshIntervalIndex", 1); // 1 second default
            _cpuAlertThreshold = Read("CpuAlertThreshold", 85);
            _memoryAlertThreshold = Read("MemoryAlertThreshold", 90);
        }

        private T Read<T>(string key, T @default)
        {
            try
            {
                if (_local != null && _local.Values.TryGetValue(key, out object? val) && val is T t)
                    return t;
                if (_memoryStore.TryGetValue(key, out var mv) && mv is T mt)
                    return mt;
            }
            catch { }
            return @default;
        }

        private void Write<T>(string key, T value)
        {
            try
            {
                if (_local != null) _local.Values[key] = value!;
                else _memoryStore[key] = value!;
            }
            catch
            {
                _memoryStore[key] = value!;
            }
        }

    private int _refreshIntervalIndex;
    public int RefreshIntervalIndex { get => _refreshIntervalIndex; set { if (_refreshIntervalIndex != value) { _refreshIntervalIndex = value; Write("RefreshIntervalIndex", value); OnPropertyChanged(); } } }

    // Theme removed from settings per requirements

    // Removed other toggles to keep only core settings (interval, theme, thresholds)

        private int _cpuAlertThreshold;
        public int CpuAlertThreshold { get => _cpuAlertThreshold; set { var v = Math.Clamp(value, 50, 100); if (_cpuAlertThreshold != v) { _cpuAlertThreshold = v; Write("CpuAlertThreshold", v); OnPropertyChanged(); } } }

        private int _memoryAlertThreshold;
        public int MemoryAlertThreshold { get => _memoryAlertThreshold; set { var v = Math.Clamp(value, 50, 100); if (_memoryAlertThreshold != v) { _memoryAlertThreshold = v; Write("MemoryAlertThreshold", v); OnPropertyChanged(); } } }

        public void ResetToDefaults()
        {
            RefreshIntervalIndex = 1; // 1 second
            CpuAlertThreshold = 85;
            MemoryAlertThreshold = 90;
        }
    }
}
