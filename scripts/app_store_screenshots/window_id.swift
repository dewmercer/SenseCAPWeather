// scripts/app_store_screenshots/window_id.swift
//
// Purpose:
//   Prints the window number of a process's largest on-screen window, for
//   screencapture -l.
//
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: MIT
//
// Prints the window number of the largest on-screen window owned by the
// process whose ID is the first argument, for `screencapture -l`. Exits 1
// if that process has no visible window.
import CoreGraphics
import Foundation

guard CommandLine.arguments.count > 1, let pid = Int(CommandLine.arguments[1]) else {
    FileHandle.standardError.write("usage: window_id.swift <pid>\n".data(using: .utf8)!)
    exit(2)
}
// Every on-screen window's info dictionary; empty if the list can't be read.
let windows = (CGWindowListCopyWindowInfo([.optionOnScreenOnly, .excludeDesktopElements], kCGNullWindowID)
    as? [[String: Any]]) ?? []
/// The window's area in points, used to pick the main window over small panels.
///
/// - Parameter window: A CGWindowList info dictionary.
/// - Returns: The area, 0 or more; 0 if the bounds are missing.
func area(_ window: [String: Any]) -> Double {
    let bounds = window[kCGWindowBounds as String] as? [String: Double] ?? [:]
    return (bounds["Width"] ?? 0) * (bounds["Height"] ?? 0)
}
// The process's ordinary (layer 0) windows.
let owned = windows.filter { ($0[kCGWindowOwnerPID as String] as? Int) == pid && ($0[kCGWindowLayer as String] as? Int) == 0 }
guard let main = owned.max(by: { area($0) < area($1) }), let number = main[kCGWindowNumber as String] as? Int else {
    FileHandle.standardError.write("no window for pid \(pid)\n".data(using: .utf8)!)
    exit(1)
}
print(number)
