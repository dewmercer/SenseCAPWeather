// windows/SenseCAP_Weather/Models/AppTheme.cs
//
// Purpose:
//   The display theme choices (follow Windows, light, dark) with their labels and
//   icons.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

using SenseCAP_Weather.Support;

namespace SenseCAP_Weather.Models;

/// <summary>
/// The user's chosen display theme, persisted via <see cref="AppSettings.Theme"/>
/// (read both in App.xaml.cs, where it's applied, and Views/SettingsWindow.xaml.cs,
/// where it's picked — both go through the same <see cref="AppSettings"/>
/// singleton, mirroring how SwiftUI's <c>@AppStorage("appTheme")</c> keeps
/// every reader/writer of one key in sync). <see cref="System"/> means
/// "don't override" — follow Windows' own light/dark setting, same as if no
/// theme had ever been chosen.
/// </summary>
public enum AppTheme
{
    /// <summary>Defer to Windows' own current theme setting.</summary>
    System,
    /// <summary>Force the light theme regardless of the Windows setting.</summary>
    Light,
    /// <summary>Force the dark theme regardless of the Windows setting.</summary>
    Dark,
}

/// <summary>Extension helpers for <see cref="AppTheme"/>.</summary>
public static class AppThemeExtensions
{
    /// <summary>Human-readable name shown in the theme picker.</summary>
    /// <param name="theme">The theme to name.</param>
    /// <returns>The localized name.</returns>
    /// <exception cref="ArgumentOutOfRangeException">When <paramref name="theme"/> is not a defined <see cref="AppTheme"/> value.</exception>
    public static string Label(this AppTheme theme) => theme switch
    {
        AppTheme.System => Loc.T("System"),
        AppTheme.Light => Loc.T("Light"),
        AppTheme.Dark => Loc.T("Dark"),
        _ => throw new ArgumentOutOfRangeException(nameof(theme)),
    };

    /// <summary>Emoji glyph shown alongside <see cref="Label"/> in the theme picker.</summary>
    /// <param name="theme">The theme to illustrate.</param>
    /// <returns>The emoji glyph.</returns>
    /// <exception cref="ArgumentOutOfRangeException">When <paramref name="theme"/> is not a defined <see cref="AppTheme"/> value.</exception>
    public static string Icon(this AppTheme theme) => theme switch
    {
        AppTheme.System => "🌗",
        AppTheme.Light => "☀️",
        AppTheme.Dark => "🌙",
        _ => throw new ArgumentOutOfRangeException(nameof(theme)),
    };

    /// <summary>Every theme choice, in display order — the Windows equivalent of Swift's <c>CaseIterable</c>.</summary>
    public static readonly IReadOnlyList<AppTheme> All = [AppTheme.System, AppTheme.Light, AppTheme.Dark];
}
