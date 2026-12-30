// seeed_studio/shared/epaper_app/update.h
// Purpose:
//   One update: fetches everything the pages show into the snapshot.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <stdbool.h>

#include "board/board.h"
#include "model/snapshot.h"
#include "net/sensecap_client.h"

// Joins Wi-Fi and fetches the station, its history, air quality, alerts and
// forecast. Takes 10-60 s and leaves Wi-Fi on. Needs 12 KB of stack.
// board: the device. creds: must not be NULL.
// snapshot: updated in place; kept through deep sleep. If the readings can't be
// fetched only `failures` changes; if a lesser part fails, that part is kept
// while it's still true, else left out.
// Returns: true if the readings were fetched.
bool update_run(const board_t *board, const sensecap_credentials_t *creds, snapshot_t *snapshot);
