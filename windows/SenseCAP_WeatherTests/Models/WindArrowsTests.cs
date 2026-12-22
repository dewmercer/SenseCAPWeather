// windows/SenseCAP_WeatherTests/Models/WindArrowsTests.cs
// Purpose:
//   Tests for Models/WindArrows.cs: the arrow-direction setting, circular
//   averaging, speed bands, and bucketing a series into arrows.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

using Microsoft.VisualStudio.TestTools.UnitTesting;
using SenseCAP_Weather.Models;

namespace SenseCAP_WeatherTests.Models;

/// <summary>Tests for the Wind Direction chart's pure logic.</summary>
[TestClass]
public sealed class WindArrowsTests
{
    /// <summary>A fixed start so bucket maths is deterministic.</summary>
    private static readonly DateTimeOffset Start = DateTimeOffset.FromUnixTimeSeconds(1_800_000_000);

    /// <summary>Builds a history point <paramref name="minutes"/> after <see cref="Start"/>.</summary>
    /// <param name="minutes">Offset from Start, minutes.</param>
    /// <param name="value">The reading value.</param>
    /// <returns>The point.</returns>
    private static HistoryPoint Point(double minutes, double value) => new(Start.AddMinutes(minutes), value);

    /// <summary>Distance of a bearing from north, in degrees.</summary>
    /// <param name="degrees">A bearing in [0, 360).</param>
    /// <returns>Degrees from north, 0 to 180.</returns>
    private static double FromNorth(double degrees) => Math.Min(degrees, 360 - degrees);

    /// <summary>Unknown stored values read as "from" (the default).</summary>
    [TestMethod]
    public void UnknownStoredValueIsFrom()
    {
        Assert.AreEqual(WindArrowConvention.From, WindArrowConventionExtensions.FromStorage(null));
        Assert.AreEqual(WindArrowConvention.From, WindArrowConventionExtensions.FromStorage("sideways"));
        Assert.AreEqual(WindArrowConvention.To, WindArrowConventionExtensions.FromStorage("to"));
        Assert.AreEqual("from", WindArrowConvention.From.ToStorage());
    }

    /// <summary>"From" points at the reported bearing; "to" points the opposite way, wrapping past 360.</summary>
    [TestMethod]
    public void Rotation()
    {
        Assert.AreEqual(90, WindArrowConvention.From.Rotation(90), 1e-9);
        Assert.AreEqual(270, WindArrowConvention.To.Rotation(90), 1e-9);
        Assert.AreEqual(90, WindArrowConvention.To.Rotation(270), 1e-9);
        Assert.AreEqual(0, WindArrowConvention.From.Rotation(360), 1e-9);
        Assert.AreEqual(350, WindArrowConvention.From.Rotation(-10), 1e-9);
    }

    /// <summary>Bearings either side of north average to north, not south.</summary>
    [TestMethod]
    public void CircularMeanAcrossNorth()
    {
        Assert.AreEqual(0, FromNorth(WindArrows.CircularMean([350, 10])!.Value), 1e-6);
        Assert.AreEqual(90, WindArrows.CircularMean([80, 100])!.Value, 1e-6);
    }

    /// <summary>No bearings, or exactly opposite ones, have no mean.</summary>
    [TestMethod]
    public void CircularMeanUndefined()
    {
        Assert.IsNull(WindArrows.CircularMean([]));
        Assert.IsNull(WindArrows.CircularMean([0, 180]));
    }

    /// <summary>The needle grows with speed, is clamped at both ends, and has a mid-size fallback for unknown speed.</summary>
    [TestMethod]
    public void NeedleScaleGrowsWithSpeed()
    {
        Assert.AreEqual(0.6, WindArrows.NeedleScale(0), 1e-9);
        Assert.AreEqual(0.6, WindArrows.NeedleScale(-4), 1e-9);
        Assert.AreEqual(0.8, WindArrows.NeedleScale(4), 1e-9);
        Assert.AreEqual(1, WindArrows.NeedleScale(8), 1e-9);
        Assert.AreEqual(1, WindArrows.NeedleScale(40), 1e-9);
        Assert.AreEqual(0.8, WindArrows.NeedleScale(null), 1e-9);
    }

    /// <summary>Speeds land in the band their edges define.</summary>
    [TestMethod]
    public void SpeedBands()
    {
        Assert.AreEqual(0, WindArrows.SpeedBand(0));
        Assert.AreEqual(1, WindArrows.SpeedBand(1.5));
        Assert.AreEqual(1, WindArrows.SpeedBand(5.4));
        Assert.AreEqual(2, WindArrows.SpeedBand(5.5));
        Assert.AreEqual(3, WindArrows.SpeedBand(30));
    }

    /// <summary>Readings collapse into one arrow per occupied bucket, with the bucket's mean speed.</summary>
    [TestMethod]
    public void ArrowsBucketing()
    {
        var arrows = WindArrows.Arrows(
            [Point(5, 350), Point(10, 10), Point(40, 180)],
            [Point(5, 2), Point(10, 4), Point(40, 8)],
            Start, Start.AddMinutes(60), 2);
        Assert.AreEqual(2, arrows.Count);
        Assert.AreEqual(0, FromNorth(arrows[0].Degrees), 1e-6);
        Assert.AreEqual(3, arrows[0].SpeedMPS!.Value, 1e-9);
        Assert.AreEqual(180, arrows[1].Degrees, 1e-6);
        Assert.AreEqual(Start.AddMinutes(15), arrows[0].Date);
    }

    /// <summary>Empty buckets make no arrow, readings outside the window are ignored, and missing speeds give null.</summary>
    [TestMethod]
    public void ArrowsSkipEmptyAndOutOfWindow()
    {
        var arrows = WindArrows.Arrows([Point(5, 90), Point(-30, 270), Point(120, 270)], [], Start, Start.AddMinutes(60), 4);
        Assert.AreEqual(1, arrows.Count);
        Assert.IsNull(arrows[0].SpeedMPS);
        Assert.AreEqual(0, WindArrows.Arrows([], [], Start, Start.AddMinutes(60), 4).Count);
    }

    /// <summary>A reading exactly at the window's end belongs to the last bucket, not past it.</summary>
    [TestMethod]
    public void ArrowsIncludeWindowEnd()
    {
        var arrows = WindArrows.Arrows([Point(60, 45)], [], Start, Start.AddMinutes(60), 4);
        CollectionAssert.AreEqual(new[] { 3 }, arrows.Select(a => a.Id).ToArray());
    }

    /// <summary>Nearest-in-time lookup picks the closer neighbour and tolerates an empty list.</summary>
    [TestMethod]
    public void Nearest()
    {
        var points = new[] { Point(0, 1), Point(10, 2), Point(20, 3) };
        Assert.AreEqual(2, WindArrows.Nearest(points, Start.AddMinutes(9))!.Value);
        Assert.IsNull(WindArrows.Nearest([], Start));
    }
}
