// windows/SenseCAP_Weather/Models/WindArrows.cs
// Purpose:
//   The Wind Direction history chart's arrow strip and compass: the user's
//   choice of which way the arrows point, and the maths that turns a long
//   series of direction readings into a few arrows (circular averaging).
//   Port of ios/SenseCAP_Weather/Models/WindArrows.swift.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

namespace SenseCAP_Weather.Models;

/// <summary>
/// Which way a wind arrow points: toward where the wind is coming FROM (the
/// meteorological convention — a north wind points up) or where it is going TO.
/// </summary>
public enum WindArrowConvention
{
    /// <summary>The arrow points at the wind's source. The default.</summary>
    From,
    /// <summary>The arrow points the way the wind is blowing.</summary>
    To,
}

/// <summary>Storage and rotation helpers for <see cref="WindArrowConvention"/>.</summary>
public static class WindArrowConventionExtensions
{
    /// <summary>The cross-platform storage string for each convention (the same values every platform stores under <c>windArrowConvention</c>).</summary>
    private static readonly Dictionary<WindArrowConvention, string> StorageValues = new()
    {
        [WindArrowConvention.From] = "from",
        [WindArrowConvention.To] = "to",
    };

    /// <summary>The string persisted for a convention.</summary>
    /// <param name="convention">The convention to persist.</param>
    /// <returns>"from" or "to".</returns>
    /// <exception cref="KeyNotFoundException">When <paramref name="convention"/> is not a defined <see cref="WindArrowConvention"/> value.</exception>
    public static string ToStorage(this WindArrowConvention convention) => StorageValues[convention];

    /// <summary>Parses a persisted string.</summary>
    /// <param name="raw">The stored string; may be null, empty or garbage.</param>
    /// <returns>The matching convention, or <see cref="WindArrowConvention.From"/> if <paramref name="raw"/> isn't recognised.</returns>
    public static WindArrowConvention FromStorage(string? raw) =>
        StorageValues.FirstOrDefault(kv => kv.Value == raw, new(WindArrowConvention.From, "")).Key;

    /// <summary>The clockwise rotation, from straight up, for an arrow drawn pointing up at 0°.</summary>
    /// <param name="convention">Which way arrows point.</param>
    /// <param name="windDirectionDegrees">The reported wind direction, the bearing the wind blows FROM; any finite value.</param>
    /// <returns>Degrees in [0, 360): the direction itself for From, the opposite bearing for To.</returns>
    public static double Rotation(this WindArrowConvention convention, double windDirectionDegrees) =>
        WindArrows.Normalized(convention == WindArrowConvention.From ? windDirectionDegrees : windDirectionDegrees + 180);
}

/// <summary>One arrow on the strip: a stretch of the history boiled down to a single direction.</summary>
/// <param name="Id">The arrow's position in the strip.</param>
/// <param name="Date">The middle of the stretch of time this arrow summarises.</param>
/// <param name="Degrees">The circular mean of the stretch's directions, in [0, 360) — the bearing the wind blew FROM.</param>
/// <param name="SpeedMPS">The mean wind speed over the stretch in m/s, or null when no speed readings fell in it.</param>
public sealed record WindArrow(int Id, DateTimeOffset Date, double Degrees, double? SpeedMPS);

/// <summary>Pure helpers behind the Wind Direction chart (no UI, so they're unit-tested).</summary>
public static class WindArrows
{
    /// <summary>Wind Direction's SenseCAP measurement ID.</summary>
    public const string DirectionID = "4104";

    /// <summary>Wind Speed's SenseCAP measurement ID (colours the arrows).</summary>
    public const string SpeedID = "4105";

    /// <summary>Speed band edges in m/s used to colour arrows: below the first is calm, then light, moderate, strong. Ascending.</summary>
    public static readonly IReadOnlyList<double> SpeedBandEdgesMPS = [1.5, 5.5, 10.8];

    /// <summary>Wraps any bearing into [0, 360).</summary>
    /// <param name="degrees">Any finite angle in degrees, negative included.</param>
    /// <returns>The equivalent bearing in [0, 360).</returns>
    public static double Normalized(double degrees)
    {
        var wrapped = degrees % 360;
        return wrapped < 0 ? wrapped + 360 : wrapped;
    }

    /// <summary>The average of several bearings, treating them as angles (so 350° and 10° average to 0°, not 180°).</summary>
    /// <param name="degrees">Bearings in degrees; any finite values.</param>
    /// <returns>The mean bearing in [0, 360), or null if <paramref name="degrees"/> is empty or the bearings cancel out exactly (e.g. 0° and 180°).</returns>
    public static double? CircularMean(IReadOnlyList<double> degrees)
    {
        if (degrees.Count == 0)
        {
            return null;
        }
        var x = degrees.Sum(d => Math.Cos(d * Math.PI / 180));
        var y = degrees.Sum(d => Math.Sin(d * Math.PI / 180));
        if (Math.Sqrt(x * x + y * y) <= 1e-9)
        {
            return null;
        }
        return Normalized(Math.Atan2(y, x) * 180 / Math.PI);
    }

    /// <summary>The wind speed in m/s at which the compass needle reaches full size; faster winds stay full size. Must be &gt; 0.</summary>
    public const double NeedleFullSizeMPS = 8.0;

    /// <summary>The needle's size, as a fraction of full size, when no wind speed is known. In (0, 1].</summary>
    public const double NeedleUnknownSpeedScale = 0.8;

    /// <summary>The needle's size, as a fraction of full size, when the wind is calm. In (0, 1).</summary>
    public const double NeedleMinimumScale = 0.6;

    /// <summary>How big the compass needle is drawn for a wind speed: linear from <see cref="NeedleMinimumScale"/> (calm) to 1 at <see cref="NeedleFullSizeMPS"/>.</summary>
    /// <param name="mps">Wind speed in m/s, or null if unknown; negatives count as calm.</param>
    /// <returns>A scale in [<see cref="NeedleMinimumScale"/>, 1], or <see cref="NeedleUnknownSpeedScale"/> when <paramref name="mps"/> is null.</returns>
    public static double NeedleScale(double? mps) =>
        mps is null
            ? NeedleUnknownSpeedScale
            : NeedleMinimumScale + (1 - NeedleMinimumScale) * Math.Clamp(mps.Value / NeedleFullSizeMPS, 0, 1);

    /// <summary>Which speed band a wind speed falls in.</summary>
    /// <param name="mps">Wind speed in m/s; any value (negatives count as calm).</param>
    /// <returns>0 (calm) up to <c>SpeedBandEdgesMPS.Count</c> (strong).</returns>
    public static int SpeedBand(double mps) => SpeedBandEdgesMPS.Count(edge => mps >= edge);

    /// <summary>
    /// Boils a direction series (and, optionally, its wind-speed series) down to about
    /// <paramref name="targetCount"/> arrows. The window is cut into equal time buckets; each non-empty
    /// bucket becomes one arrow at the bucket's middle, pointing along the circular mean of its
    /// directions, carrying the mean speed of the speed readings in the same bucket.
    /// </summary>
    /// <param name="directions">Direction readings (degrees); any order.</param>
    /// <param name="speeds">Wind-speed readings in m/s; any order, may be empty.</param>
    /// <param name="start">Window start; readings outside [start, end] are ignored.</param>
    /// <param name="end">Window end.</param>
    /// <param name="targetCount">How many buckets to cut the window into; values below 1 are treated as 1.</param>
    /// <returns>Arrows in time order; empty if no direction falls in the window.</returns>
    public static IReadOnlyList<WindArrow> Arrows(
        IEnumerable<HistoryPoint> directions, IEnumerable<HistoryPoint> speeds,
        DateTimeOffset start, DateTimeOffset end, int targetCount)
    {
        var buckets = Math.Max(targetCount, 1);
        var span = Math.Max((end - start).TotalSeconds, 1);
        var width = span / buckets;

        // Index of the bucket holding a date; the window's end falls in the last bucket.
        int IndexOf(DateTimeOffset date) => Math.Min((int)((date - start).TotalSeconds / width), buckets - 1);

        var directionBuckets = Enumerable.Range(0, buckets).Select(_ => new List<double>()).ToArray();
        var speedBuckets = Enumerable.Range(0, buckets).Select(_ => new List<double>()).ToArray();
        foreach (var point in directions.Where(p => p.Date >= start && p.Date <= end))
        {
            directionBuckets[IndexOf(point.Date)].Add(point.Value);
        }
        foreach (var point in speeds.Where(p => p.Date >= start && p.Date <= end))
        {
            speedBuckets[IndexOf(point.Date)].Add(point.Value);
        }

        var arrows = new List<WindArrow>();
        for (var offset = 0; offset < buckets; offset++)
        {
            var values = directionBuckets[offset];
            var mean = CircularMean(values) ?? (values.Count > 0 ? Normalized(values[0]) : (double?)null);
            if (mean is null)
            {
                continue;
            }
            double? speed = speedBuckets[offset].Count == 0 ? null : speedBuckets[offset].Average();
            arrows.Add(new WindArrow(offset, start.AddSeconds((offset + 0.5) * width), mean.Value, speed));
        }
        return arrows;
    }

    /// <summary>The reading closest in time to a date.</summary>
    /// <param name="points">Readings to search; any order.</param>
    /// <param name="date">The target time.</param>
    /// <returns>The nearest point, or null if <paramref name="points"/> is empty.</returns>
    public static HistoryPoint? Nearest(IEnumerable<HistoryPoint> points, DateTimeOffset date) =>
        points.OrderBy(p => Math.Abs((p.Date - date).TotalSeconds)).FirstOrDefault();
}
