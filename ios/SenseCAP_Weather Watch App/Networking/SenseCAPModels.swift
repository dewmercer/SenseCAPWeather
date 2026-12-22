// ios/SenseCAP_Weather Watch App/Networking/SenseCAPModels.swift
//
// Purpose:
//   Decodable types for the view_latest_telemetry_data response.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT

import Foundation

/// Raw decoding shape for GET view_latest_telemetry_data — identical to
/// ios/'s SenseCAPModels.swift. This one has a regular, consistent object
/// shape, so plain Codable is the right tool (contrast with
/// fetchDeviceInfo() in SenseCAPClient.swift, whose view_devices response is
/// a heterogeneous shape parsed with JSONSerialization instead, mirroring
/// how the Python backend treats it as dynamic JSON too).
struct LatestTelemetryResponse: Decodable {
    /// SenseCAP's application-level status code; "0" means success.
    let code: String
    /// Human-readable error message from SenseCAP, present when `code` != "0".
    let msg: String?
    /// One entry per sensor channel, each carrying its own latest points.
    let data: [ChannelData]?
}

/// One sensor channel's worth of latest telemetry points.
struct ChannelData: Decodable {
    /// Which channel on the device this data came from.
    let channelIndex: Int?
    /// The latest data point(s) reported for this channel.
    let points: [TelemetryPoint]?

    /// JSON key names for `ChannelData`.
    enum CodingKeys: String, CodingKey {
        /// `channelIndex` is "channel_index" in the JSON.
        case channelIndex = "channel_index"
        /// `points` uses its own name.
        case points
    }
}

/// One raw measurement reading as SenseCAP reports it.
struct TelemetryPoint: Decodable {
    /// The raw sensor value, in SenseCAP's own unit for this measurement.
    let measurementValue: Double?
    /// SenseCAP measurement_id string identifying which sensor this is.
    let measurementId: String
    /// ISO-8601 timestamp the reading was taken at.
    let time: String

    /// JSON key names for `TelemetryPoint`.
    enum CodingKeys: String, CodingKey {
        /// `measurementValue` is "measurement_value" in the JSON.
        case measurementValue = "measurement_value"
        /// `measurementId` is "measurement_id" in the JSON.
        case measurementId = "measurement_id"
        /// `time` uses its own name.
        case time
    }
}
