using Microsoft.UI.Xaml.Media.Imaging;
using System;
using System.Drawing;
using System.IO;
using System.Runtime.InteropServices;

namespace SystemResourceMonitor.Utils
{
    public static class IconHelper
    {
        private static readonly System.Collections.Concurrent.ConcurrentDictionary<string, BitmapImage> _cache = new();
        [DllImport("Shell32.dll", CharSet = CharSet.Unicode)]
        private static extern IntPtr ExtractAssociatedIcon(IntPtr hInst, string lpIconPath, out ushort lpiIcon);

        public static BitmapImage? GetIconFromExecutable(string? path)
        {
            try
            {
                if (string.IsNullOrWhiteSpace(path)) return null;

                // Service PathName can contain quotes and arguments; extract actual exe path
                var exePath = ExtractExePath(path);
                if (string.IsNullOrEmpty(exePath) || !File.Exists(exePath)) return null;

                if (_cache.TryGetValue(exePath, out var cached))
                {
                    return cached;
                }

                using var icon = Icon.ExtractAssociatedIcon(exePath);
                if (icon == null) return null;

                using var bmp = icon.ToBitmap();
                using var ms = new MemoryStream();
                bmp.Save(ms, System.Drawing.Imaging.ImageFormat.Png);
                ms.Position = 0;

                var image = new BitmapImage();
                image.SetSource(ms.AsRandomAccessStream());
                _cache[exePath] = image;
                return image;
            }
            catch
            {
                return null;
            }
        }

        private static string ExtractExePath(string raw)
        {
            raw = raw.Trim();
            if (raw.StartsWith("\""))
            {
                var end = raw.IndexOf('"', 1);
                if (end > 1)
                {
                    return raw.Substring(1, end - 1);
                }
            }
            else
            {
                var parts = raw.Split(' ');
                if (parts.Length > 0) return parts[0];
            }
            return raw;
        }
    }
}
