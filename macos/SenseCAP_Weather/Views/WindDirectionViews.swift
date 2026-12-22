// macos/SenseCAP_Weather/Views/WindDirectionViews.swift
// Purpose:
//   The drawing pieces of the Wind Direction history chart: an arrow shape,
//   the speed colour ramp, and the compass dial that follows the chart's cursor.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import SwiftUI

/// A solid arrow pointing straight up, with a notched tail so its direction reads at small sizes.
struct WindArrowShape: Shape {
    /// Draws the arrow inside `rect`: tip at top centre, tail notch at the bottom.
    ///
    /// - Parameter rect: The frame to fill.
    /// - Returns: The arrow outline.
    func path(in rect: CGRect) -> Path {
        var path = Path()
        path.move(to: CGPoint(x: rect.midX, y: rect.minY))
        path.addLine(to: CGPoint(x: rect.maxX, y: rect.maxY))
        path.addLine(to: CGPoint(x: rect.midX, y: rect.maxY - rect.height * 0.25))
        path.addLine(to: CGPoint(x: rect.minX, y: rect.maxY))
        path.closeSubpath()
        return path
    }
}

/// Colours and labels for the arrows' wind-speed bands.
enum WindSpeedPalette {
    /// One colour per `WindArrows.speedBandEdgesMPS` band (calm to strong), plus gray for "no speed known".
    private static let colors: [Color] = [.teal, .blue, .orange, .red]

    /// The colour for a wind speed.
    ///
    /// - Parameter mps: Wind speed in m/s, or nil if unknown.
    /// - Returns: The band's colour, or gray when `mps` is nil.
    static func color(forMPS mps: Double?) -> Color {
        guard let mps else { return .gray }
        return colors[WindArrows.speedBand(forMPS: mps)]
    }

    /// The colour of one band.
    ///
    /// - Parameter band: 0 ... `WindArrows.speedBandEdgesMPS.count`; clamped.
    /// - Returns: That band's colour.
    static func color(forBand band: Int) -> Color {
        colors[min(max(band, 0), colors.count - 1)]
    }
}

/// A compass dial showing one wind direction (needle) and the few readings before it (fading dots on the rim).
struct WindCompassView: View {
    /// The needle's bearing in degrees (the direction the wind blows FROM), or nil for an empty dial.
    let degrees: Double?
    /// Earlier bearings (oldest first) to dot around the rim, newest the strongest; may be empty.
    let trail: [Double]
    /// The needle's colour (the wind-speed band colour).
    let color: Color
    /// The needle's size as a fraction of the full size, in (0, 1] (see `WindArrows.needleScale(forMPS:)`).
    var needleScale: Double = 1
    /// Which way the needle points relative to `degrees`.
    let convention: WindArrowConvention
    /// True when the system's Reduce Motion setting is on; the needle then jumps instead of swinging.
    @Environment(\.accessibilityReduceMotion) private var reduceMotion

    /// The 16-point label ("N" ... "NNW") for a bearing, translated.
    ///
    /// - Parameter degrees: Any bearing.
    /// - Returns: The localised compass point.
    static func pointLabel(_ degrees: Double) -> String {
        MeasurementInfo.localizedCompassPoint(MeasurementInfo.compassLabel(forDegrees: degrees))
    }

    /// The dial: ticks, cardinal letters, trail dots and needle.
    var body: some View {
        GeometryReader { geometry in
            let size = min(geometry.size.width, geometry.size.height)
            let radius = size / 2
            ZStack {
                Circle().strokeBorder(.secondary.opacity(0.5), lineWidth: 1)
                // Ticks every 22.5°, longer at the four cardinal points.
                ForEach(0..<16, id: \.self) { tick in
                    Rectangle()
                        .fill(.secondary.opacity(0.6))
                        .frame(width: 1, height: tick % 4 == 0 ? radius * 0.14 : radius * 0.07)
                        .offset(y: -radius + (tick % 4 == 0 ? radius * 0.07 : radius * 0.035) + 1)
                        .rotationEffect(.degrees(Double(tick) * 22.5))
                }
                // North/East/South/West letters stay upright, nudged inside the ticks.
                ForEach([("N", 0.0), ("E", 90.0), ("S", 180.0), ("W", 270.0)], id: \.0) { letter, bearing in
                    Text(MeasurementInfo.localizedCompassPoint(letter))
                        .font(.system(size: max(radius * 0.2, 8), weight: .semibold))
                        .foregroundStyle(letter == "N" ? Color.primary : Color.secondary)
                        .offset(x: sin(bearing * .pi / 180) * radius * 0.66, y: -cos(bearing * .pi / 180) * radius * 0.66)
                }
                // The trail: earlier readings as dots on the rim, fading with age.
                ForEach(Array(trail.enumerated()), id: \.offset) { index, bearing in
                    let rotation = convention.rotation(forWindDirection: bearing) * .pi / 180
                    Circle()
                        .fill(color)
                        .opacity(0.15 + 0.5 * Double(index + 1) / Double(max(trail.count, 1)))
                        .frame(width: radius * 0.1, height: radius * 0.1)
                        .offset(x: sin(rotation) * radius * 0.86, y: -cos(rotation) * radius * 0.86)
                }
                if let degrees {
                    WindArrowShape()
                        .fill(color)
                        .frame(width: radius * 0.22 * needleScale, height: radius * 0.8 * needleScale)
                        .offset(y: -radius * 0.2 * needleScale)
                        .rotationEffect(.degrees(convention.rotation(forWindDirection: degrees)))
                        .animation(reduceMotion ? nil : .easeOut(duration: 0.15), value: degrees)
                        .animation(reduceMotion ? nil : .easeOut(duration: 0.15), value: needleScale)
                }
            }
            .frame(width: size, height: size)
            .position(x: geometry.size.width / 2, y: geometry.size.height / 2)
        }
        .aspectRatio(1, contentMode: .fit)
        .accessibilityElement()
        .accessibilityLabel(degrees.map { "\(Self.pointLabel($0)), \(Int($0.rounded()))°" } ?? "")
    }
}
