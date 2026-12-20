// windows/SenseCAP_WeatherTests/Models/ForecastModelTests.cs
// Purpose:
//   Tests for ForecastModel (Models/ForecastModel.cs): storage round trips,
//   the fall-back-to-Automatic rule for unknown values, and Open-Meteo ids.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

using Microsoft.VisualStudio.TestTools.UnitTesting;
using SenseCAP_Weather.Models;

namespace SenseCAP_WeatherTests.Models;

/// <summary>Tests for the persisted forecast-source setting.</summary>
[TestClass]
public sealed class ForecastModelTests
{
    /// <summary>A missing, empty or removed-model stored value must read as Automatic.</summary>
    [TestMethod]
    public void UnknownStoredValueIsAutomatic()
    {
        Assert.AreEqual(ForecastModel.Automatic, ForecastModelExtensions.FromStorage(null));
        Assert.AreEqual(ForecastModel.Automatic, ForecastModelExtensions.FromStorage(""));
        Assert.AreEqual(ForecastModel.Automatic, ForecastModelExtensions.FromStorage("not_a_model"));
    }

    /// <summary>Every case must survive being written to and read back from storage.</summary>
    [TestMethod]
    public void RoundTripEveryCase()
    {
        foreach (var model in Enum.GetValues<ForecastModel>())
        {
            Assert.AreEqual(model, ForecastModelExtensions.FromStorage(model.ToStorage()));
        }
    }

    /// <summary>Automatic has no Open-Meteo id; every other case has one.</summary>
    [TestMethod]
    public void AutomaticHasNoOpenMeteoId()
    {
        Assert.IsNull(ForecastModel.Automatic.OpenMeteoId());
        foreach (var model in Enum.GetValues<ForecastModel>().Where(m => m != ForecastModel.Automatic))
        {
            Assert.IsNotNull(model.OpenMeteoId());
        }
    }

    /// <summary>The cross-platform storage values pinned by the spec.</summary>
    [TestMethod]
    public void SpecPinnedValues()
    {
        Assert.AreEqual("ecmwf_ifs025", ForecastModel.Ecmwf.OpenMeteoId());
        Assert.AreEqual("automatic", ForecastModel.Automatic.ToStorage());
    }
}
