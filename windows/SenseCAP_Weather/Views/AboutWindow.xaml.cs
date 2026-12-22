// windows/SenseCAP_Weather/Views/AboutWindow.xaml.cs
//
// Purpose:
//   Code-behind for the About dialog: shows the app version, builds the
//   credited-data-sources list, and opens links in the default browser.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

using System.Diagnostics;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Documents;
using System.Windows.Navigation;
using SenseCAP_Weather.Support;

namespace SenseCAP_Weather.Views;

/// <summary>About dialog — see AboutWindow.xaml's header comment.</summary>
public partial class AboutWindow : Window
{
    /// <summary>
    /// A weather data service credited on this page: its name (a proper
    /// noun, never translated), what the app uses it for (an English key
    /// in Strings.resx) and its website.
    /// </summary>
    /// <param name="Name">Service name.</param>
    /// <param name="Usage">English key describing what the app uses it for.</param>
    /// <param name="Url">Absolute website URL.</param>
    private sealed record DataSource(string Name, string Usage, string Url);

    /// <summary>
    /// Every service the app pulls data from, in the order shown. Keep in
    /// step with the other platforms' About pages. Open-Meteo's CC BY 4.0
    /// licence requires this credit.
    /// </summary>
    private static readonly DataSource[] DataSources =
    {
        new("SenseCAP", "Station readings and history", "https://sensecap.seeed.cc"),
        new("National Weather Service", "Forecasts and weather alerts for the United States", "https://www.weather.gov"),
        new("Open-Meteo", "Air quality, and forecasts outside the US or from a chosen model (CC BY 4.0)", "https://open-meteo.com"),
        new("RainViewer", "Radar imagery", "https://www.rainviewer.com"),
    };

    /// <summary>
    /// Builds the dialog: translates its static text, shows the version
    /// (major.minor.patch of the running assembly) and adds one linked row
    /// per entry in <see cref="DataSources"/>.
    /// </summary>
    public AboutWindow()
    {
        InitializeComponent();
        Loc.TranslateTree(this);

        var version = typeof(AboutWindow).Assembly.GetName().Version;
        VersionText.Text = Loc.F("Version {0}", version is null ? "?" : $"{version.Major}.{version.Minor}.{version.Build}");

        foreach (var source in DataSources)
        {
            var link = new Hyperlink(new Run(source.Name)) { NavigateUri = new Uri(source.Url) };
            link.RequestNavigate += Link_RequestNavigate;
            var row = new StackPanel { Margin = new Thickness(0, 0, 0, 10) };
            row.Children.Add(new TextBlock(link));
            row.Children.Add(new TextBlock
            {
                Text = Loc.T(source.Usage),
                TextWrapping = TextWrapping.Wrap,
                FontSize = 12,
                Foreground = (System.Windows.Media.Brush)FindResource("Brush.TextSecondary"),
            });
            DataSourcesPanel.Children.Add(row);
        }
    }

    /// <summary>
    /// Opens a clicked link in the default browser.
    /// </summary>
    /// <param name="sender">The hyperlink.</param>
    /// <param name="e">Carries the link's URI.</param>
    /// <exception cref="System.ComponentModel.Win32Exception">If Windows cannot open the link.</exception>
    private void Link_RequestNavigate(object sender, RequestNavigateEventArgs e)
    {
        Process.Start(new ProcessStartInfo(e.Uri.AbsoluteUri) { UseShellExecute = true });
        e.Handled = true;
    }

    /// <summary>Closes the dialog.</summary>
    /// <param name="sender">The Done button.</param>
    /// <param name="e">Event data.</param>
    private void DoneButton_Click(object sender, RoutedEventArgs e) => Close();
}
