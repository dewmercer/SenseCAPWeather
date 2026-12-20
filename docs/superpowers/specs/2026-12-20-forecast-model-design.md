# Forecast model setting (1.2.0)

## Intent
Let the user choose which weather model their forecasts come from. Today forecasts come from NWS
first, with Open-Meteo only as a fallback for non-US locations or NWS failures, so there is no
model to choose. Presumed reason (confirmed by the user's reply): people want to pick a forecast
they trust more, for example ECMWF over NWS.

## Goals
- A **Forecast source** setting on iOS, macOS, Windows and Android.
- Default **Automatic**: today's behaviour (NWS, then Open-Meteo fallback), unchanged.
- Choosing a specific model skips NWS for forecasts and requests that model from Open-Meteo,
  even for US locations. The forecast screens show which model produced the forecast.
- **NWS alerts keep working regardless of the choice**: alert banners still come from NWS
  `/alerts/active` for US users, with the same filtering and ordering rules.

## Non-goals
- Apache (stays NWS-only), watchOS and the Indicator (no forecast screen) are unchanged.
- No per-screen model choice: one setting covers the station Forecast and Local Forecast screens.
- No model comparison view.
- The Air Quality tile and its forecast are not affected.

## Approaches considered
1. **A model replaces NWS (chosen).** Automatic keeps NWS-first; any named model goes to
   Open-Meteo only. Simple, predictable, matches the user's mental model.
2. Model only affects the fallback. Rejected: most US users would see no effect.
3. Show NWS and a model side by side. Rejected: larger UI, not asked for.

## Design
- Setting values: `automatic` plus Open-Meteo model ids (starting list, builder to verify
  against current Open-Meteo docs): `best_match`, `ecmwf_ifs025`, `gfs_seamless`,
  `icon_seamless`, `gem_seamless`, `meteofrance_seamless`, `ukmo_seamless`, `jma_seamless`.
- `OpenMeteoForecastClient` takes an optional model id and adds the `models` query parameter.
- `ForecastService` takes the setting: automatic keeps the NWS-then-Open-Meteo path; a model
  calls Open-Meteo directly with that model (no NWS attempt, no silent fallback to NWS).
- Alerts use `NWSAlertsClient`, which is separate from forecasts and is not touched by the setting.
- Persisted with each platform's existing settings mechanism (iOS/macOS `@AppStorage`, Windows
  settings file, Android SharedPreferences with the iOS key name). Not synced to the watch.
- UI: a picker in Settings; a small "Model: <name>" caption on the forecast screens.
- Translations in all seven languages for every new string; model names stay as proper names.
- Tests per platform for the service routing (automatic vs model) and the `models` parameter;
  Android's `TranslationsTest` must pass.
- Docs: `docs/DESIGN.md` Forecast section, each platform README, USING.md, and bullets in
  `scripts/release/notes/v1.2.0.md`.

## Left to the builder
Exact model list and display names, caption wording and placement, and the Windows and Android
control choices that match each app's existing settings screens.
