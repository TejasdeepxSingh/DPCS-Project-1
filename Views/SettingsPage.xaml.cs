using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using System;
using System.Diagnostics;
using SystemResourceMonitor.ViewModels;

namespace SystemResourceMonitor.Views
{
    public sealed partial class SettingsPage : Page
    {
        private SettingsViewModel? VM => DataContext as SettingsViewModel;
        public SettingsPage()
        {
            this.InitializeComponent();
            // Use global settings instance
            this.DataContext = App.Settings;
            this.Loaded += SettingsPage_Loaded;
        }

        private void SettingsPage_Loaded(object sender, RoutedEventArgs e)
        {
            // No theme setting anymore
        }

        private void Reset_Click(object sender, RoutedEventArgs e)
        {
            try { VM?.ResetToDefaults(); } catch { }
        }
    }
}
