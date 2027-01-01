# Using SenseCAP Weather

SenseCAP Weather shows the readings from your own
[SenseCAP](https://www.seeedstudio.com/sensecap) weather station, such as
the SenseCAP S2120 8-in-1, alongside forecasts, weather alerts, air quality
and radar. It runs on iPhone and iPad, Apple Watch, Mac, Windows, Android, a
SenseCAP Indicator display, a reTerminal E1002 or 7.5-inch e-paper display, and as a web page on your own server.

This guide covers what you need, how to set each one up, and what the app
can do. For building the apps from source, see each platform's README
(linked from the [main README](README.md)). For what happens to your data,
see the [privacy policy](PRIVACY.md).

- [What you need](#what-you-need)
- [Finding your credentials](#finding-your-credentials)
- [Setting up](#setting-up)
- [The dashboard](#the-dashboard)
- [Forecasts](#forecasts)
- [Station cards](#station-cards)
- [Widgets and complications](#widgets-and-complications)
- [Settings](#settings)
- [The SenseCAP Indicator](#the-sensecap-indicator)
- [The reTerminal E1002](#the-reterminal-e1002)
- [The 7.5-inch black-and-white kit](#the-75-inch-black-and-white-kit)
- [Languages](#languages)
- [Good to know](#good-to-know)
- [Troubleshooting](#troubleshooting)

## What you need

- **A SenseCAP weather station** that's already reporting to your SenseCAP
  account. You add a station to your account with Seeed's **SenseCAP Mate**
  app; if its readings show in the
  [SenseCAP Portal](https://sensecap.seeed.cc/portal/), you're ready.
- **Three credentials** from your SenseCAP account: the station's **Device
  EUI**, and an **Application ID** and **API Key**. The next section shows
  where to find them.

That's all. There's no separate account to create for SenseCAP Weather,
and nothing to pay for: the forecasts, alerts, air quality and radar come
from free public services.

## Finding your credentials

The iPhone, iPad, Mac and Android apps walk you through this on first launch, and
the credentials screen has a **How do I find these?** link that brings the
guide back.

1. **Device EUI.** Your station's 16-character ID, such as
   `2CF7F1C0XXXXXXXX`. It's printed on the label on the station, and listed
   with your device in the SenseCAP Portal and the SenseCAP Mate app.
2. **Application ID and API Key.** Sign in to the
   [SenseCAP Portal](https://sensecap.seeed.cc/portal/) and open
   **Security → Access API keys**. Choose **Create Access Key**, then copy
   its **API ID** (that's the Application ID) and its **Access API key**
   (that's the API Key).

When you enter them, the app checks them by fetching your station's
latest reading, and only saves them if that works. If it fails, check for
a stray space or a missing character, and that the key belongs to the same
SenseCAP account as the station.

## Setting up

### iPhone and iPad

Open the app, read the welcome guide, tap **Continue**, and enter your
three credentials. Tap **Get Started**, and the dashboard appears. You
won't be asked again unless you reset the app.

### Apple Watch

There's nothing to enter on the watch. Install the iPhone app, set it up,
and the watch app installs alongside it and receives your credentials and
units from the iPhone automatically. Until it does, the watch shows "Open
SenseCAP Weather on your iPhone to connect this watch". Once connected, the
watch fetches its own data and keeps working away from the phone.

### Mac

Same as iPhone: a welcome guide, then the credentials form. The Mac app
also has desktop and Notification Center widgets.

### Windows

The first launch asks for the same three credentials, checks them, and
saves them in Windows Credential Manager.

### Android

You need Android 10 or later. Download `SenseCAP-Weather-<version>-Android.apk`
from the project's [GitHub releases](https://github.com/dewmercer/SenseCAPWeather/releases)
on your phone and open it. Android asks you to allow installing apps from
your browser or file manager the first time. (The app isn't on Google Play
yet.) Then it's the same as iPhone: a welcome guide, then the credentials
form. The credentials are encrypted with a key kept in the phone's secure
hardware.

### SenseCAP Indicator

The Indicator has no keyboard, so your iPhone or Android phone sets it up
over Bluetooth.
See [The SenseCAP Indicator](#the-sensecap-indicator) below.

### Web page

The web version runs on your own Apache server (a Mac or a Raspberry Pi):
you put the credentials in a config file on the server. Setup is in
[apache/README.md](apache/README.md).

## The dashboard

The main screen shows one tile per reading from your station: temperature,
humidity, wind speed and direction, gusts, rainfall, barometric pressure,
light, UV index and so on, depending on your station, plus an **Air
Quality** tile. The time of the latest reading is shown at the top. The
station reports about every five minutes, and the app picks up each new
reading.

- **Tap a tile** to open its history chart. Choose 24 hours, 7 days or 30
  days, pinch or use the zoom buttons to look closer, and drag along the
  line to read exact values. The chart shows the lowest and highest values
  in view.
- **Highs and lows.** Each tile shows the last 24 hours' low and high.
- **Trends.** Temperature, humidity and pressure show how much they've changed over
  the last 3 hours, with an arrow. A falling barometer is the classic sign
  of worsening weather.
- **Feels like.** When it's cold and windy, or hot and humid, the
  temperature tile adds a "Feels like" figure, using the National Weather
  Service's wind chill and heat index formulas.
- **Rain** is shown as the total for the last 24 hours, worked out from
  your station's history. The rain chart's points are each a 24-hour total
  too, and it also shows the total for the period on screen.
- **Station warnings.** An orange banner appears if your station stops
  reporting (no new reading for 30 minutes), goes offline, or its battery
  runs low.
- **Weather alerts.** In the US, any National Weather Service watch,
  warning or advisory in force at your station's location appears as a
  banner, coloured by severity. Tap it for the full alert text and what to
  do.

## Forecasts

- **Station forecast.** A 7-day forecast for your station's location. Tap a
  day for its hour-by-hour breakdown. On iPhone and Android, swipe left
  from the dashboard to reach it; on Mac it's a tab.
- **Local forecast.** The same, but for wherever you are right now, using
  your device's location. Swipe left again on iPhone or Android, or use its
  tab on Mac. It asks for location permission the first time you open it
  (Android asks for approximate location only); everything else works
  without it.

In the US, forecasts come from the National Weather Service. Elsewhere,
the app uses Open-Meteo, so forecasts work worldwide.

## Station cards

Below the tiles are cards that make more of your station's data:

- **Sun & Moon:** sunrise, sunset, day length, moonrise, moonset and the
  moon's phase, worked out for your station's location.
- **Derived:** values calculated from your readings: heat index, wind
  chill, heating and cooling degree days (today and this month), and
  evapotranspiration (how much water evaporates from soil and plants, in
  millimetres per day; useful for watering).
- **Records:** your station's highest and lowest temperatures, wettest
  day and strongest gust. The app keeps a daily summary on your device, so
  records reach back further than the roughly 3 months of history SenseCAP
  itself keeps.
- **Wind Rose:** which directions the wind has come from, and how strongly,
  over 24 hours, 7 days or 30 days.
- **Radar:** an animated rain radar map centred on your station, from
  RainViewer. RainViewer limits how often its maps can be fetched, shared
  by every device on your network, so zooming around a lot can briefly use
  that up. While the map is waiting for radar data, a "Waiting for radar
  data from RainViewer…" banner shows over it.

## Widgets and complications

- **iPhone and iPad:** Home Screen widgets (small and medium) and Lock
  Screen widgets, showing temperature, humidity, wind, rain, pressure, UV
  and today's sunrise and sunset.
- **Apple Watch:** complications for your watch face.
- **Mac:** desktop and Notification Center widgets (small and medium).
  Right-click the desktop, choose **Edit Widgets**, and search for
  SenseCAP Weather.
- **Android:** a resizable home-screen widget. At its smallest it shows
  temperature, humidity and wind; widen it to add rain, pressure, UV and
  sunrise and sunset. Touch and hold the home screen, choose **Widgets**,
  and search for SenseCAP Weather.

Widgets refresh about every 15 minutes, which is as often as the system
allows. Open the app for the very latest reading.

## Settings

On iPhone and iPad, tap the **⋯** button on the dashboard. On Android, tap
the gear button.

- **Appearance:** light, dark, or follow the system.
- **Units:** temperature (°C or °F), pressure (hPa, inHg or mmHg) and wind
  speed (m/s, km/h, mph or knots), each chosen separately. Until you change
  them, the apps use your region's usual units. For fun, wind
  speed can also be shown in smoots per fortnight, the smoot being the
  height of an MIT student whose classmates used him to measure a bridge
  in 1958. The watch and widgets follow the iPhone's choices.
- **Rainfall:** millimeters (the default), inches or
  [smoots](https://en.wiktionary.org/wiki/smoot) (1 smoot = 1.7018 m).
- **Forecast Source** (iPhone, iPad, Mac, Windows and Android): where the
  forecasts come from. *Automatic* uses the US National Weather Service, and
  Open-Meteo outside the US. Or pick one weather model (ECMWF IFS, NOAA GFS,
  DWD ICON, Environment Canada GEM, Météo-France, UK Met Office, JMA or
  Open-Meteo's Best Match) to get every forecast from it, even in the US. The
  forecast screens then show which model they used. Weather alerts always
  come from the National Weather Service.
- **Tile Order:** drag tiles into the order you want (on Android, move them
  with the up and down arrows), and switch off any you don't need. **Reset
  to Default** brings them all back.
- **Add SenseCAP Indicator or ePaper Display:** pair one of those displays
  (iPhone and Android).
- **Change Device / Credentials:** clears the saved credentials so you can
  enter new ones, for example to switch to a different station. It also
  resets the widgets.
- **About:** the app's version and build number, and a link to its source
  code on GitHub. The app is open source, under the MIT License. The
  Indicator and reTerminal firmware is free for noncommercial use only,
  under the PolyForm Noncommercial License.
  On Android, About also lists the open-source libraries the app is built
  with and the map, radar and forecast services it uses, with their
  licences.

The Mac app has the same Settings, from the **⋯** button in its toolbar
(apart from the one that pairs a display).

## The SenseCAP Indicator

The [SenseCAP Indicator](https://www.seeedstudio.com/sensecap-indicator) is
Seeed's 4-inch touchscreen. With this project's firmware it shows your
station's dashboard, history charts and station cards, with no phone
needed once it's set up. To install the firmware, see
[Flashing the Seeed Studio displays](seeed_studio/FLASHING.md).

To set it up:

1. On first start, the Indicator offers a choice of setup methods. Choose
   **Pair with Phone**.
2. On your iPhone, open SenseCAP Weather, tap **⋯**, then **Add SenseCAP
   Indicator or ePaper Display**. On Android, tap the gear button, then **Add
   SenseCAP Indicator or ePaper Display**, and allow **Nearby devices** when asked.
3. Pick **SenseCAP Indicator** from the list. The six characters after its name
   tell two Indicators apart.
4. Choose the Wi-Fi network it should use, and enter its password. The list shows
   the networks the Indicator itself can see, and it can only use 2.4 GHz ones. Tap
   **Rescan** to look again, or choose **Other Network…** to type a name, for
   example of a hidden network.

The phone sends the Wi-Fi details, your SenseCAP credentials and your
language to the Indicator over an encrypted Bluetooth connection. The
Indicator then joins Wi-Fi and fetches your station's data itself.

**With just a browser:** choose **Scan QR Codes** instead. Scan the first code
with your phone's camera to join the Indicator's own Wi-Fi network, then the
second to open its setup page. Sign in with the PIN on the screen, choose your
Wi-Fi network (it must be a 2.4 GHz network), and enter your SenseCAP Device EUI,
Application ID and API Key. They're saved only if they work. If your phone says
the network has no internet, stay connected.

No phone? Choose **Enter Manually**, and type the details on the
screen. If the Indicator can't join the network, it says so and lets you
correct them.

If your Wi-Fi network or password changes, or you want to show another
station, tap the gear button on the Indicator, then **Set Up Again** at the
bottom. That erases the saved Wi-Fi and SenseCAP details and starts setup
again.

The Indicator has its own settings for units, light or dark appearance,
brightness, night-time dimming, tile order, and a clock screen that
appears after a period of inactivity. It also shows readings from its own
built-in sensors.

You can change the same settings, apart from the tile order, in a web browser on the same network. Tap
the gear button, then **About**, and scan the QR code or open the address beside
it. Sign in with the PIN shown there; you can then set your own. The page can also
change the Indicator's language, and, at its `https` address, its Wi-Fi
network and SenseCAP station. Your browser will warn that it doesn't know that
address's certificate, because the Indicator made it itself.

## The reTerminal E1002

The [reTerminal E1002](https://wiki.seeedstudio.com/getting_started_with_reterminal_e1002/)
is Seeed's 7.3-inch colour e-paper display. With this project's firmware it
shows your station on four pages, plus an About page, on its battery or on USB power. Running it
on the battery hasn't been tested yet.

This is a summary. [Using the reTerminal E1002](seeed_studio/reterminal/USING.md) has the full guide, with pictures
and troubleshooting.

To set it up, wait for the setup screen, then choose either way:

- **With the phone app:** follow steps 2 to 4 above and pick **reTerminal
  E1002** from the list. It uses the units, tile order, forecast source and
  wind-arrow setting of the phone that paired it.
- **With just a browser:** scan the first QR code on the screen to join the
  device's own Wi-Fi network, then the second to open its setup page in your browser. You can switch to
  another app to copy values and come back. Sign in with the PIN on the screen, choose your Wi-Fi network from the list or type its
  name (it must be a 2.4 GHz network), and enter your
  SenseCAP Device EUI, Application ID and API Key. They're saved only if they work.
  If your phone says the network has no internet, stay connected.

- The left and right buttons change page.
- The green button fetches new readings. Hold it for 5 seconds to set it up again.

To change its language, units, forecast source, charts, page order, refresh rate, Wi-Fi network or SenseCAP station later, go to its
About page and scan the QR code, or open the address shown there in a web browser, on the same
network. On battery, press the green button on that page first, which turns the
address on for 10 minutes. Sign in with the PIN on the page; you can then set your own
4-digit PIN. Prefer the `https` address: your browser will warn that it doesn't
know the certificate, because the device made it itself. Wi-Fi and the station's
EUI, Application ID and API key can only be changed there, and those three are saved only if
SenseCAP accepts them. If you forget your PIN, set the device up again to get a new one.

The screen takes about half a minute to change. The green light shows that
your button press was noticed. It updates about every 30 minutes
on battery and every 10 on USB power, and at most hourly at night. You can choose how often in the web page, separately for
battery and USB power; more often drains the battery faster. On USB power, a new weather alert appears on the
dashboard within a few minutes.

## The 7.5-inch black-and-white kit

Seeed's [TRMNL 7.5" (OG) DIY Kit](https://www.seeedstudio.com/TRMNL-7-5-Inch-OG-DIY-Kit-p-6481.html)
can run the reTerminal's firmware in black and white. **It hasn't been run on
the kit yet.** Setting up and using it is as for the reTerminal above, except:

- Buttons 1 and 2 change page, and button 3 does what the green button does.
- The screen changes in a few seconds, and there are no indoor readings.
- The phone app lists it as "reTerminal E1002".
- It can't tell that it's on a wall charger. If it stays plugged in, turn on
  **Always On (Wall Charger)** on its web page.

To install the firmware, see [Flashing the Seeed Studio displays](seeed_studio/FLASHING.md).
[The kit's page](seeed_studio/xiao75/README.md) has more about it.

## The 2.9-inch four-colour display

A small e-paper display you put together from three Seeed parts. It shows the
readings, a five-day forecast and weather alerts, and runs on USB power. **It
hasn't been run on the device yet.** [Its page](seeed_studio/xiao29/README.md)
lists the parts and explains setting it up and using it.

## Languages

The apps are available in English, French, German, Spanish, Italian,
Dutch, Brazilian Portuguese and European Portuguese. They follow your
device's language, with no setting to change. The web page follows your
browser's language, and the Indicator uses the language of the phone or browser that
set it up, which you can change on its web page. On Android 13 and later you can also pick a language for just
this app, in the system Settings → Apps → SenseCAP Weather → Language. On a
reTerminal or the 7.5-inch kit, choose the language on its web page, which also offers Simplified
Chinese. Forecast and alert text from the National Weather Service stays
in English.

## Good to know

- **Your data stays yours.** The apps talk directly to SenseCAP and to
  public weather services. There's no server of ours in between, and
  nothing is collected. See [PRIVACY.md](PRIVACY.md).
- **Locations.** Forecasts, alerts, air quality and radar use the location
  registered for your station in SenseCAP, so they're right even when
  you're away from home. Only the Local forecast uses your own location.
- **Outside the US**, there are no National Weather Service alerts, and
  forecasts come from Open-Meteo instead. Everything else works the same.
- **Several devices.** Each app is set up independently (apart from the
  watch, which gets its settings from the iPhone, and the Indicator, which
  gets them from the phone that paired it), so
  you can use the same credentials on every device you own.
- **Sharing your weather.** This project also includes background services
  for a Linux machine that send your station's readings to Weather
  Underground, CWOP, PWSWeather, Windy, Weathercloud, OpenWeatherMap,
  AWEKAS, or Home Assistant (over MQTT), and that send phone notifications
  through ntfy if the station stops reporting. See
  [daemons/README.md](daemons/README.md).

## Troubleshooting

**"Get Started" fails with an error.** The app couldn't fetch a reading
with the credentials entered. Check each one for typos or extra spaces,
check that the API key hasn't been deleted in the SenseCAP Portal, and
check that the station appears in the same account.

**The orange "No new readings" banner appears.** SenseCAP hasn't received
anything from your station recently. Check the station's power and its
connection (its LoRaWAN gateway, or its 4G or Wi-Fi link), and whether the
SenseCAP Portal shows recent data.

**A tile or card is missing.** It may be switched off in Tile Order, or your
station may not measure that value.

**No weather alerts appear.** Alerts are for the US only. A grey "Couldn't
check National Weather Service alerts" line means the check itself failed,
not that there are no alerts.

**The watch says to open the iPhone app.** Open SenseCAP Weather on the
iPhone once, with the watch nearby, so it can send the credentials across.

**Widgets look out of date or say to open the app.** Open the app once so
it can hand its settings to the widgets. If a widget still doesn't update,
remove it and add it again.
