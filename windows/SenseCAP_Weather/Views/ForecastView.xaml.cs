// windows/SenseCAP_Weather/Views/ForecastView.xaml.cs
//
// Purpose:
//   Code-behind for the station Forecast tab: loads and shows the 7-day forecast for
//   the station's SenseCAP position.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

using System.ComponentModel;
using System.Windows;
using System.Windows.Controls;
using SenseCAP_Weather.Models;
using SenseCAP_Weather.Networking;
using SenseCAP_Weather.Support;

namespace SenseCAP_Weather.Views;

/// <summary>7-day station forecast tab — see ForecastView.xaml's doc comment.</summary>
public partial class ForecastView : UserControl
{
    /// <summary>Fetches the NWS (or Open-Meteo fallback) forecast.</summary>
    private readonly ForecastService _forecastService = new();
    /// <summary>Fetches Open-Meteo air-quality data.</summary>
    private readonly AirQualityClient _airQualityClient = new();
    /// <summary>Hourly forecast periods, widened to a full week so any day's card can show its own hourly breakdown.</summary>
    private IReadOnlyList<HourlyForecastPeriod> _hourly = [];
    /// <summary>AQI figures from the last load; empty if that fetch failed.</summary>
    private AQIForecast _aqiForecast = AQIForecast.Empty;
    /// <summary>Cancels the in-flight load when a newer one starts.</summary>
    private CancellationTokenSource? _loadCts;

    /// <summary>Builds the view; loads on Loaded and cancels on Unloaded.</summary>
    public ForecastView()
    {
        InitializeComponent();
        Loc.TranslateTree(this);
        Loaded += async (_, _) =>
        {
            // Unsubscribe first: Loaded can fire more than once without an Unloaded in between.
            AppSettings.Instance.PropertyChanged -= OnSettingsChanged;
            AppSettings.Instance.PropertyChanged += OnSettingsChanged;
            await LoadAsync();
        };
        Unloaded += (_, _) =>
        {
            AppSettings.Instance.PropertyChanged -= OnSettingsChanged;
            _loadCts?.Cancel();
        };
    }

    /// <summary>Reloads the forecast when the user picks a different forecast source in Settings, so the screen never shows one model's data under another's caption.</summary>
    /// <param name="sender">The settings singleton.</param>
    /// <param name="e">Names the changed property; only <c>ForecastModel</c> triggers a reload.</param>
    private async void OnSettingsChanged(object? sender, PropertyChangedEventArgs e)
    {
        if (e.PropertyName == nameof(AppSettings.ForecastModel))
        {
            // Drop the previous model's cards at once so they never sit under the new caption while the reload runs.
            DaysPanel.Children.Clear();
            _hourly = [];
            await Dispatcher.InvokeAsync(LoadAsync).Task.Unwrap();
        }
    }

    /// <summary>Shows "Model: &lt;name&gt;" under the 7-Day Forecast heading when a specific model is chosen; hides it for Automatic.</summary>
    private void UpdateModelCaption()
    {
        var model = AppSettings.Instance.ForecastModel;
        ModelCaptionText.Text = Loc.F("Model: {0}", model.DisplayName());
        ModelCaptionText.Visibility = model == ForecastModel.Automatic ? Visibility.Collapsed : Visibility.Visible;
    }

    /// <summary>Loads the station position, forecast and AQI and renders the days; failures are shown in the error text.</summary>
    /// <returns>A task that completes when this load ends.</returns>
    private async Task LoadAsync()
    {
        _loadCts?.Cancel();
        var cts = new CancellationTokenSource();
        _loadCts = cts;
        UpdateModelCaption();
        var model = AppSettings.Instance.ForecastModel;

        if (App.CredentialsStore.Current is not { } credentials)
        {
            return;
        }
        LoadingSpinner.Visibility = Visibility.Visible;
        ErrorText.Visibility = Visibility.Collapsed;
        try
        {
            var client = new SenseCAPClient(credentials);
            var info = await client.FetchDeviceInfoAsync(cts.Token);
            // Set as soon as we have it — a later NWS/AQI failure shouldn't
            // blank out a subtitle this screen already has.
            SubtitleText.Text = info.Name != null ? Loc.F("at {0}", info.Name) : "";
            SubtitleText.Visibility = info.Name != null ? Visibility.Visible : Visibility.Collapsed;

            // Widened to a full week — NWS's own hourly horizon is usually
            // shorter than that, but asking for more than it has just
            // returns whatever's available. This lets any of the 7-Day
            // Forecast's cards show its own hourly breakdown without a
            // second network round trip.
            var hourlyTask = _forecastService.FetchHourlyAsync(info.Position.Latitude, info.Position.Longitude, 24 * 7, cts.Token, model);
            var dailyTask = _forecastService.FetchDailyAsync(info.Position.Latitude, info.Position.Longitude, cancellationToken: cts.Token, model: model);
            await Task.WhenAll(hourlyTask, dailyTask);
            if (cts.Token.IsCancellationRequested)
            {
                return;
            }
            _hourly = await hourlyTask;
            var daily = await dailyTask;

            // AQI has its own, separate failure mode — never let that take
            // down the NWS forecast; just omit the AQI figures that
            // couldn't be resolved.
            try
            {
                _aqiForecast = await _airQualityClient.FetchForecastAsync(info.Position.Latitude, info.Position.Longitude, cancellationToken: cts.Token);
            }
            catch
            {
                _aqiForecast = AQIForecast.Empty;
            }

            RenderDays(daily);
            ErrorText.Visibility = Visibility.Collapsed;
        }
        catch (OperationCanceledException)
        {
            // A newer refresh superseded this one.
        }
        catch (Exception ex)
        {
            // Drop the previous cards so they never sit under a new model's caption beside the error.
            DaysPanel.Children.Clear();
            _hourly = [];
            ErrorText.Text = Loc.F("Forecast unavailable: {0}", ex.Message);
            ErrorText.Visibility = Visibility.Visible;
        }
        finally
        {
            if (!cts.Token.IsCancellationRequested)
            {
                LoadingSpinner.Visibility = Visibility.Collapsed;
            }
        }
    }

    /// <summary>Replaces the day cards.</summary>
    /// <param name="daily">The days to show, in order.</param>
    private void RenderDays(IReadOnlyList<DailyForecastPeriod> daily)
    {
        DaysPanel.Children.Clear();
        foreach (var day in daily)
        {
            var card = new DayForecastCard { Margin = new Thickness(6) };
            card.Set(day, _aqiForecast.DailyAqi(day.Date));
            card.Clicked += (_, _) => OpenDay(day);
            DaysPanel.Children.Add(card);
        }
    }

    /// <summary>Opens the hourly sheet for a day, or says there is none.</summary>
    /// <param name="day">The clicked day.</param>
    private void OpenDay(DailyForecastPeriod day)
    {
        var hours = _hourly.Where(h => h.Time.ToLocalTime().Date == day.Date.ToLocalTime().Date).ToList();
        if (hours.Count == 0)
        {
            MessageBox.Show(Window.GetWindow(this), Loc.T("No hourly forecast is available for this day."), Loc.T("No Forecast Available"), MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }
        var window = new DayHourlyForecastWindow(day, hours, _aqiForecast) { Owner = Window.GetWindow(this) };
        window.ShowDialog();
    }
}
