// windows/SenseCAP_Weather/Views/HomeView.xaml.cs
//
// Purpose:
//   Code-behind for the home view holding the Dashboard and two forecast tabs.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

using System.Windows.Controls;
using SenseCAP_Weather.Support;

namespace SenseCAP_Weather.Views;

/// <summary>The credentialed app's root — see HomeView.xaml's doc comment.</summary>
public partial class HomeView : UserControl
{
    /// <summary>Builds the view and translates its text.</summary>
    public HomeView()
    {
        InitializeComponent();
        Loc.TranslateTree(this);
    }
}
