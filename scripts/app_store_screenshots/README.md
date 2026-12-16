# App Store screenshots

`take_screenshots.sh` takes the App Store screenshots for the iPhone, iPad,
Apple Watch and Mac apps, and records App Store preview videos for the iPhone
and iPad, at sizes App Store Connect accepts, into `screenshots/` at the repo
root, which is checked in. Each device's earlier screenshots and preview are
deleted first:

| Folder | Device | Size (pixels) | Shots |
|---|---|---|---|
| `iphone-6.3/` | iPhone 17 Pro simulator (6.3", Dynamic Island; created if missing) | 1206 × 2622 | dashboard, station cards, temperature chart, forecast, local forecast |
| `ipad-13/` | iPad Pro 13-inch (M5) simulator | 2064 × 2752 | the same five |
| `watch-44mm/` | Apple Watch Series 4 (44mm) simulator | 368 × 448 | dashboard, Derived, Sun & Moon |
| `mac/` | this Mac | 2880 × 1800 | dashboard, station cards, temperature chart, forecast |

And the previews:

| File | Device | Size (pixels) |
|---|---|---|
| `app-previews/iphone-6.3.mp4` | iPhone 17 Pro simulator | 886 × 1920 |
| `app-previews/ipad-13.mp4` | iPad Pro 13-inch (M5) simulator | 1200 × 1600 |

```
bash scripts/app_store_screenshots/take_screenshots.sh            # all four
bash scripts/app_store_screenshots/take_screenshots.sh iphone mac # some
```

Each run also writes **captioned copies** to `screenshots/captioned/`,
at the same sizes, so either set can be uploaded to the same slots: the shot
shrunk onto a blue gradient under a one-line English headline. The captions
are in `caption.py` (`CAPTIONS`, and the shorter `WATCH_CAPTIONS`); edit them
there and rerun just the captioning, without retaking anything:

```
python3 scripts/app_store_screenshots/caption.py screenshots
```

The Mac captions are made from the bare window captures the script keeps
in `build/screenshot-mac-windows/` (gitignored: they're only an
intermediate step).

## How it works

Each app is built in Debug and launched with the environment variables of
`ScreenshotMode` (`ios/SenseCAP_Weather/Models/ScreenshotMode.swift`, copied
into the Mac and watch apps). They are ignored in Release, TestFlight and App
Store builds. They:

- hand the app credentials in memory, so a fresh simulator skips onboarding
  (the script reads them from the Mac app's widget config, or from
  `SCREENSHOT_EUI` / `SCREENSHOT_API_ID` / `SCREENSHOT_API_KEY` if set);
- **place the station in Seattle**, so the forecasts, weather alerts, air
  quality, Sun & Moon and radar show Seattle rather than where the station
  really is. The readings are still the station's own. Change `LATITUDE`,
  `LONGITUDE` and `STATION_NAME` at the top of the script to use another
  place;
- pick the page, scroll to the station cards, or open a chart, one shot
  each.

Units (°F, inHg, mph), US English and 12-hour times are passed as launch
arguments, so nothing is saved: not on the simulators, and not in the Mac
app's real settings. Screenshot runs also skip updating the widgets, so the
real Mac widget keeps your station's position. The simulators get a full
battery and signal status bar showing the current time, and are switched
to 12-hour time.

The Mac app is launched directly, its window resized to 1260 × 732 points
and captured, then centred on a blue gradient (`mac_canvas.py`), since the
Mac App Store only accepts exact 16:10 sizes. Your installed copy of the Mac
app is quit first (they share a bundle ID); reopen it afterwards. The window
capture needs Screen Recording permission for your terminal.

Data loads live, so each shot waits `LOAD_WAIT` seconds (12) after launch;
raise it on a slow connection if a shot shows a spinner.

## Preview videos

Each preview is 15–30 seconds of the app's first run and typical use,
played by `ScreenshotMode`'s scripted tour (`SCREENSHOT_DEMO=1`, Debug builds
only):

1. a fresh install, opening on the setup guide;
2. the sign-in form, filled in character by character with **stand-in
   values** (`ScreenshotMode.demoDeviceEUI`, `demoAPIID`, `demoAPIKey`), so
   no real station ID or key appears. The app then signs in with the real
   credentials, held in memory only; nothing is saved or shared;
3. the dashboard, a scroll down to the station cards, and the temperature
   chart;
4. the station forecast, then the local forecast.

`simctl io recordVideo` records it from launch, and ffmpeg cuts off the
launch animation (`PREVIEW_LEAD_IN`), keeps at most `PREVIEW_MAX_SECONDS`
(29.5), and encodes H.264 at 30 fps with a silent stereo AAC track at the
preview size. The recorder writes no frames while the screen is still, so the
last frame is repeated to fill the length. The raw recordings stay in the
gitignored `build/app-preview-recordings/` for re-cutting. The tour's timing
is in `OnboardingView.runDemo()`, `DashboardView.runDemoTour()` and
`HomeView`; data loads live, so check each preview ends on the local
forecast.

## Product page header

`screenshots/header/` holds the product-page header image at both sizes App
Store Connect accepts (3840 × 1646 and 5244 × 2950). It's an original
flat illustration, drawn by `header.py` as SVG and rendered with
`rsvg-convert` (`brew install librsvg`): a person reading the app on a
phone, linked through the cloud to a LoRaWAN gateway on a house roof,
which hears the weather station over LoRa. The phone shows the real
`screenshots/iphone-6.3/1-dashboard.png`, so rerun it after retaking the
screenshots:

```
python3 scripts/app_store_screenshots/header.py screenshots
```

The taller size shows more sky and ground around the same scene rather
than cropping it. It deliberately carries no text, so nothing in it needs
translating and no words get cut off if the store crops it.
