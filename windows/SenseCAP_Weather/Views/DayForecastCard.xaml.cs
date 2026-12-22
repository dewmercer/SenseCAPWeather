// windows/SenseCAP_Weather/Views/DayForecastCard.xaml.cs
//
// Purpose:
//   Code-behind for one day's card in the 7-Day Forecast grid.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

using System.Globalization;
using System.Windows;
using System.Windows.Controls;
using SenseCAP_Weather.Formatting;
using SenseCAP_Weather.Models;
using SenseCAP_Weather.Support;

namespace SenseCAP_Weather.Views;

/// <summary>One card in a 7-Day Forecast grid — see DayForecastCard.xaml's doc comment.</summary>
public partial class DayForecastCard : UserControl
{
    /// <summary>Raised when the card is clicked (opens its hourly-breakdown sheet — see ForecastView/LocalForecastView).</summary>
    public event EventHandler? Clicked;

    /// <summary>The day shown, or null before <see cref="Set"/>.</summary>
    private DailyForecastPeriod? _period;
    /// <summary>The day's maximum AQI, or null if unknown.</summary>
    private int? _aqi;

    /// <summary>Builds the card and subscribes to settings changes until unloaded.</summary>
    public DayForecastCard()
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

    /// <summary>Sets the period (and, when available, that date's max AQI) this card displays.</summary>
    /// <param name="period">The day's forecast.</param>
    /// <param name="aqi">That date's maximum AQI, or null.</param>
    public void Set(DailyForecastPeriod period, int? aqi)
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
        var today = DateTime.Today;
        var localDate = period.Date.ToLocalTime().Date;
        DayText.Text = localDate == today ? Loc.T("Today")
            : localDate == today.AddDays(1) ? Loc.T("Tomorrow")
            : period.Date.ToLocalTime().ToString("ddd", CultureInfo.CurrentCulture);

        IconText.Text = period.IconKey.Icon();

        var high = ForecastUnitConversion.ConvertTemperature(period.High, period.Unit, preferences.Temperature);
        HighText.Text = high is { } h ? $"{h}{preferences.Temperature.Symbol()}" : "—";
        var low = ForecastUnitConversion.ConvertTemperature(period.Low, period.Unit, preferences.Temperature);
        LowText.Text = low is { } l ? $"{l}°" : "";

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
            GustText.Text = Loc.F("Gusts {0}", windGust);
            GustText.Visibility = Visibility.Visible;
        }
        else
        {
            GustText.Visibility = Visibility.Collapsed;
        }

        if (_aqi is { } aqi)
        {
            AqiBadge.Set(Loc.F("AQI {0}", aqi), AQIRiskExtensions.Tier(aqi).SeverityFor());
            AqiBadge.Visibility = Visibility.Visible;
        }
        else
        {
            AqiBadge.Visibility = Visibility.Collapsed;
        }

        ConditionText.Text = period.ShortForecast;
    }

    /// <summary>Raises <see cref="Clicked"/>.</summary>
    /// <param name="sender">The card button.</param>
    /// <param name="e">Event data.</param>
    private void RootButton_Click(object sender, RoutedEventArgs e) => Clicked?.Invoke(this, EventArgs.Empty);
}
