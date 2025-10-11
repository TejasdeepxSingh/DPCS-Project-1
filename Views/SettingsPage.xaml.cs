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
            // Apply initial effects (theme) safely
            TryApplyTheme();

            if (VM != null)
            {
                VM.PropertyChanged += (s, args) =>
                {
                    if (args.PropertyName == nameof(SettingsViewModel.Theme))
                        TryApplyTheme();
                };
            }
        }

        private void TryApplyTheme()
        {
            try
            {
                if (VM == null) return;
                ElementTheme desired = VM.Theme switch
                {
                    0 => ElementTheme.Light,
                    1 => ElementTheme.Dark,
                    _ => ElementTheme.Default
                };
                if (this.ActualTheme != desired)
                {
                    this.RequestedTheme = desired;
                }
            }
            catch { }
        }

        private void Reset_Click(object sender, RoutedEventArgs e)
        {
            try { VM?.ResetToDefaults(); } catch { }
        }
    }
}
