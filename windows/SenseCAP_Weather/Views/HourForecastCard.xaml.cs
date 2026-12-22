// windows/SenseCAP_Weather/Views/HourForecastCard.xaml.cs
//
// Purpose:
//   Code-behind for one hour's card in the hourly forecast sheet.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

using System.Globalization;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using SenseCAP_Weather.Formatting;
using SenseCAP_Weather.Models;
using SenseCAP_Weather.Support;

namespace SenseCAP_Weather.Views;

/// <summary>One card in a day's 24-Hour Forecast sheet — see HourForecastCard.xaml's doc comment.</summary>
public partial class HourForecastCard : UserControl
{
    /// <summary>The hour shown, or null before <see cref="Set"/>.</summary>
    private HourlyForecastPeriod? _period;
    /// <summary>The nearest AQI, or null if unknown.</summary>
    private int? _aqi;

    /// <summary>Builds the card and subscribes to settings changes until unloaded.</summary>
    public HourForecastCard()
    {
        InitializeComponent();
        Loc.TranslateTree(this);
        AppSettings.Instance.PropertyChanged += OnSettingsChanged;
        Unloaded += (_, _) => AppSettings.Instance.PropertyChanged -= OnSettingsChanged;
    }

    /// <summary>Re-renders after any setting changes.</summary>
    /// <param name="sender">The settings singleton.</param>
    /// <param name="e">The changed property.</param>
    private void OnSettingsChanged(object? sender, System.ComponentModel.PropertyChangedEventArgs e) => Render();

    /// <summary>Sets the period (and, when available, the nearest AQI figure) this card displays.</summary>
    /// <param name="period">The hour's forecast.</param>
    /// <param name="aqi">The nearest AQI, or null.</param>
    public void Set(HourlyForecastPeriod period, int? aqi)
    {
        _period = period;
        _aqi = aqi;
        Render();
    }

    /// <summary>Fills the card from the stored period and AQI in the current units; does nothing before <see cref="Set"/>.</summary>
    private void Render()
    {
        if (_period is not { } period)
        {
            return;
        }
        var preferences = AppSettings.Instance.UnitPreferences;
        TimeText.Text = period.Time.ToLocalTime().ToString("h:mm tt", CultureInfo.CurrentCulture);
        IconText.Text = period.IconKey.Icon();

        var temperature = ForecastUnitConversion.ConvertTemperature(period.Temperature, period.Unit, preferences.Temperature);
        TemperatureText.Text = temperature is { } t ? $"{t}{preferences.Temperature.Symbol()}" : "—";

        if (period.Pop is { } pop && pop > 0)
        {
            PopText.Text = $"{pop}%";
            PopText.Visibility = Visibility.Visible;
        }
        else
        {
            PopText.Visibility = Visibility.Collapsed;
        }

        var windSpeed = ForecastUnitConversion.ConvertWindText(period.WindSpeed, preferences.Speed);
        if (windSpeed != null)
        {
            WindText.Text = string.Join(" ", new[] { MeasurementInfo.LocalizedCompassPoint(period.WindDirection), windSpeed }.Where(s => s != null));
            WindText.Visibility = Visibility.Visible;
        }
        else
        {
            WindText.Visibility = Visibility.Collapsed;
        }

        var windGust = ForecastUnitConversion.ConvertWindText(period.WindGust, preferences.Speed);
        if (windGust != null)
        {
            GustText.Text = Loc.F("G {0}", windGust);
            GustText.Visibility = Visibility.Visible;
        }
        else
        {
            GustText.Visibility = Visibility.Collapsed;
        }

        if (_aqi is { } aqi)
        {
            AqiText.Text = Loc.F("AQI {0}", aqi);
            AqiText.Foreground = new SolidColorBrush(SeverityColor(AQIRiskExtensions.Tier(aqi).SeverityFor()));
            AqiText.Visibility = Visibility.Visible;
        }
        else
        {
            AqiText.Visibility = Visibility.Collapsed;
        }
    }

    /// <summary>The theme's colour for a severity.</summary>
    /// <param name="severity">The severity; undefined values use Critical.</param>
    /// <returns>The colour.</returns>
    /// <exception cref="ResourceReferenceKeyNotFoundException">If the theme brush is missing.</exception>
    private Color SeverityColor(Severity severity) => severity switch
    {
        Severity.Good => ((SolidColorBrush)FindResource("Brush.Severity.Good")).Color,
        Severity.Warning => ((SolidColorBrush)FindResource("Brush.Severity.Warning")).Color,
        Severity.Serious => ((SolidColorBrush)FindResource("Brush.Severity.Serious")).Color,
        _ => ((SolidColorBrush)FindResource("Brush.Severity.Critical")).Color,
    };
}
