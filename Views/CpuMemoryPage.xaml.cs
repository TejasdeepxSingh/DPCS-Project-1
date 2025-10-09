using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml;
using System;

namespace SystemResourceMonitor.Views
{
    public sealed partial class CpuMemoryPage : Page
    {
        public CpuMemoryPage()
        {
            this.InitializeComponent();
            this.Loaded += CpuMemoryPage_Loaded;
        }

        private void CpuMemoryPage_Loaded(object sender, RoutedEventArgs e)
        {
            // Charts will be drawn here in the future
        }
    }
}
