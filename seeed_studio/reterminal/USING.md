# Using the reTerminal E1002

How to set up and use SenseCAP Weather on Seeed's
[reTerminal E1002](https://wiki.seeedstudio.com/getting_started_with_reterminal_e1002/),
a 7.3-inch colour e-paper display. For the phone, computer and web versions, see the
[main guide](../../USING.md). For building the firmware and how it works, see the
[README](README.md).

The pictures here show made-up readings, addresses and passwords.

- [Before you start](#before-you-start)
- [Setting it up](#setting-it-up)
- [The buttons](#the-buttons)
- [The pages](#the-pages)
- [Changing settings](#changing-settings)
- [When it updates](#when-it-updates)
- [Battery and USB power](#battery-and-usb-power)
- [Setting it up again](#setting-it-up-again)
- [Troubleshooting](#troubleshooting)
- [Privacy and security](#privacy-and-security)

## Before you start

You need:

- **The reTerminal E1002 with this firmware on it.** It doesn't come with it: see
  [the flashing guide](../FLASHING.md) for how to install it, and back up the original firmware
  first if you may want to go back to Seeed's own app.
- **A SenseCAP weather station** that already reports to your SenseCAP account.
- **A 2.4 GHz Wi-Fi network** with internet access. The device can't see 5 GHz networks.
- **Three details from SenseCAP**, unless you set it up from the phone app, which already
  has them:
  - the station's **Device EUI**: 16 digits and letters, printed on the station's label
  - an **Application ID** and an **API Key**, from the
    [SenseCAP Portal](https://sensecap.seeed.cc/portal/) under **Security → Access API keys**

  [Finding your credentials](../../USING.md#finding-your-credentials) in the main guide has
  the steps.

**Expect the screen to flash.** Every time the picture changes, the whole screen flashes
several times and takes about 30 seconds. That's normal for this kind of e-paper. The green
light shows that a button press was noticed, so there's no need to press again.

## Setting it up

Connect the device to USB power. The first time it starts, it shows this screen:

![The setup screen, with two QR codes, the device's Wi-Fi name and password, and a PIN](docs/images/setup.png)

There are two ways to set it up, and either works while this screen is showing.

| | From a browser | From the phone app |
|---|---|---|
| You need | Any phone, tablet or computer with Wi-Fi | An iPhone, iPad or Android phone with SenseCAP Weather already set up |
| You enter | Your Wi-Fi network and the three SenseCAP details | Only your Wi-Fi network |
| Language | Your browser's | Your phone's |
| Units, tile order, forecast source and wind arrows | Start at the defaults | Copied from the app |

### From a browser

1. **Join the device's own Wi-Fi network.** Scan the first QR code with your phone's camera,
   or pick the network by name (`reTerminal-` and six characters) and type the password shown
   under the code. If your phone says that the network has no internet, stay connected.
2. **Open the setup page.** Scan the second QR code, or type the address under it,
   `http://192.168.71.1/`, into a browser.
3. **Sign in** with the four-digit PIN on the screen.
4. **Choose your Wi-Fi network** from the list of nearby ones, and enter its password. If it isn't
   listed, tap **Scan Again**, or type its name in the box below, which is used instead of the
   list. Leave the password empty for an open network.
5. **Enter the Device EUI, Application ID and API Key.** You can switch to another app to
   copy them and come back; what you've typed stays on the page.
6. **Put the pages in the order you like,** if you want to. You can do this later too.
7. Tap **Connect and Save**.

The device joins your network and asks SenseCAP for your station's readings, which takes up to a
minute. If both work, it saves everything and restarts, and your station appears in about two
minutes. You can then go back to your usual Wi-Fi network. If something is wrong, nothing is saved:
the page says what failed, and you can correct it and try again.

If your phone drops the connection while the device is checking, join its network again and reload
the page.

### From the phone app

1. Make sure the reTerminal is showing its setup screen, and that Bluetooth is on.
2. In SenseCAP Weather, tap **⋯** (iPhone and iPad) or the gear button (Android), then **Add
   SenseCAP Indicator or ePaper Display**. On Android, allow **Nearby devices** when asked.
3. Pick **reTerminal E1002**. The six characters after its name match the ones on its screen.
4. Enter the Wi-Fi network and password the reTerminal should use, then tap **Pair**.

The app sends your Wi-Fi and SenseCAP details to the device, along with your units, tile order,
hidden tiles, forecast source, wind-arrow setting and language. The device then restarts and
shows your station.

## The buttons

| Button | What it does |
|---|---|
| **Left / right** | Goes to the previous or next page, and round again after the last |
| **Green** | Gets new readings now, and redraws the screen |
| **Green**, on the About page, on battery | Turns on the web settings page for 10 minutes |
| **Green, held for 5 seconds** | Starts [setup again](#setting-it-up-again) |

To move several pages at once, press several times in quick succession. The presses then share one
redraw.

## The pages

There are five pages. The dots at the top show which one you're on. The top right corner shows
the time of the station's latest reading ("As of") and, on battery, the charge that's left. Times
are in the station's own time zone.

### Dashboard

![The Dashboard page, with a large temperature and twelve smaller readings](docs/images/dashboard.png)

- **On the left:** the temperature, what it feels like when wind or humidity makes a difference,
  the lowest and highest of the last 24 hours, and the change over 3 hours.
- **On the right:** your station's other readings and the air quality, in your tile order.
  The small figures are the 24-hour range, or the 3-hour change for humidity and pressure.
- **Indoor Temperature** and **Indoor Humidity** come from the device's own sensor, not from your
  station.

Bars across the top tell you about:

- **Weather alerts** from the US National Weather Service: red for severe and extreme, yellow for
  others, with the time they end. If there are more than fit, a number such as (+2) says how many.
- **Your station:** no new readings, offline, or a low battery.
- **No connection:** the device hasn't been able to update since the time shown.

### Forecast

![The Forecast page, with the next 24 hours above and seven days below](docs/images/forecast.png)

The next 24 hours in 3-hour steps, with the temperature, chance of rain or snow, and wind. Below
that, seven days with the high, the low (in blue) and the wind. The bottom line says where the forecast came from.
It's for your station's position as registered in SenseCAP.

### Charts

![The Charts page, with temperature, pressure, rain and wind speed](docs/images/charts.png)

The last 24 hours of one to four measurements. You can choose from temperature, humidity,
barometric pressure, rain, wind speed, peak wind gust, light intensity and UV index.

- The figure at the top right of each chart is the latest reading.
- Each point on the rain chart is the rain that fell in the 24 hours up to then.
- The arrows under the wind chart show the wind's direction. Whether they point where it comes
  from or where it's going follows the app's setting; without the app, it's where it comes from.

### Station

![The Station page, with sun and moon times, derived figures, records and a wind rose](docs/images/station.png)

- **Sun & Moon:** rise and set times, day length, the moon's phase, and the next full and new moon.
- **Derived:** wind chill or heat index, when the weather is cold and windy or hot and humid; heating
  and cooling degree days; and ET0, about how much water a lawn loses in a day.
- **Records:** the highest and lowest temperature, strongest gust and wettest day. The device
  collects past days one at a time, at each update, so this fills in over the first days.
- **Wind Rose 24h:** how often and how strongly the wind blew from each direction.

### About

![The About page, with the settings addresses, PIN and QR code](docs/images/about.png)

The firmware's version, the address and PIN of the web settings page, and credits for the data and
software. It's always the last page.

## Changing settings

The device has no settings on its own screen. You change them in a web browser, on a phone or
computer that's **on the same Wi-Fi network** as the device.

1. Go to the **About** page: from the first page, press left once.
2. **On battery, press the green button.** This turns the settings page on for 10 minutes, and the
   screen then shows its address. On USB power it's always on.
3. Scan the QR code, or type one of the addresses into a browser.
4. Sign in with the PIN shown there.

**Which address?** The two open the same page.

- **`http://`** is simplest, and is what the QR code opens. It's fine for most settings, but isn't
  encrypted.
- **`https://`** is encrypted, and is the only one that can change the Wi-Fi network and the
  SenseCAP station. Your browser will warn you about it, because the device made the certificate
  itself. That's expected: choose the option to continue, often under **Advanced** or
  **Show Details**.

You're signed out after 10 minutes without using the page.

### What you can change

Units, forecast source, charts, page order and screen refresh share one **Save** button, under
Screen Refresh. Language, Wi-Fi, SenseCAP Station and PIN each have their own, so save one before
changing another. The screen updates within a minute or two, and only if the page it's showing looks
different.

| Setting | Choices |
|---|---|
| **Language** | English, French, German, Spanish, Italian, Dutch, Portuguese (Brazil or Portugal) or Simplified Chinese. Changes the web page and the screen |
| **Units** | Temperature: °C or °F. Pressure: inHg, mmHg or hPa. Wind: m/s, knots, mph, km/h or smoots per fortnight. Rain: mm, inches or smoots |
| **Forecast Source** | Automatic uses the National Weather Service in the US and Open-Meteo elsewhere. Or pick one weather model |
| **Charts** | One to four. Choose **None** for fewer; the rest get larger |
| **Page Order** | The order of the first four pages. The first one is also shown after a restart |
| **Screen Refresh** | 5, 10, 15 or 30 minutes, or 1, 2 or 4 hours, separately for battery and USB power |
| **Wi-Fi** (`https` only) | Another network. If the device can't join it, it goes back to the old one |
| **SenseCAP Station** (`https` only) | Another station or API key. Saved only if SenseCAP accepts it. Leave the API key empty to keep the one you have |
| **PIN** | Four digits of your own |

Until you change them, the units are °C, mmHg, knots and mm, and the screen refreshes every 30
minutes on battery and every 10 on USB power. If you paired with the app, the units and forecast source are the app's.

- **Tile order, hidden tiles and wind arrows** can only be set by pairing with the phone app.
- **After changing the Wi-Fi network,** the device's address may be different. Look at its About page.
- **After changing the station,** the device restarts.
- **Show what's on the device's screen** opens a picture of the current page.
- **If you set your own PIN,** the About page stops showing it. If you forget it,
  [set the device up again](#setting-it-up-again), which gives it a new one.

## When it updates

| | On USB power | On battery |
|---|---|---|
| Gets new readings | Every 5 minutes | Every 30 minutes, or as often as you choose |
| Redraws the screen | About every 10 minutes, or as often as you choose | After each update |
| From 22:00 to 06:00 | Redraws at most once an hour | Updates at most once an hour |

- The screen is redrawn only if something on it has changed, and at least once a day
  to keep the e-paper in good condition.
- On USB power, a new weather alert is shown within a few minutes if the Dashboard is
  showing.
- For the latest readings at any time, press the green button.

## Battery and USB power

> Running on battery hasn't been tested yet, and battery life hasn't been measured.

**On battery,** the device sleeps between updates with Wi-Fi off. The picture stays up, because
e-paper needs no power to hold it. You can still change page, which uses the readings it already has.
More frequent refreshes drain the battery faster.

**On USB power,** it stays awake and connected, and the web settings page is always on.

After plugging it in, press the green button to switch to USB behaviour straight away. Otherwise it
switches the next time it wakes.

**Below 5%** it shows **Battery Empty** and stops updating. Charge it, then press the green button.

## Setting it up again

Do this if your Wi-Fi network has changed and the device can't connect, if you've forgotten your
PIN, or to copy changed settings from the phone app.

1. Hold the green button for 5 seconds. The setup screen appears after about 30 seconds.
2. Follow [Setting it up](#setting-it-up) again.

To cancel, press any button. The device restarts with the network and station it already had. If you'd set
your own PIN, though, it's been replaced by a random one, shown on the About page.

Setting it up again keeps your charts and refresh times. Pairing with the app replaces the units,
tile order, forecast source, wind arrows and language with the app's. Setting up from a browser
replaces the language with the browser's.

On battery, setup closes after 30 minutes, although the picture of it stays on the screen. Press a button to
wake the device. If it was already set up, it goes back to its pages; if not, setup starts again.

## Troubleshooting

**The screen flashes, or seems slow.**
That's how colour e-paper works: each change takes about 30 seconds. There are faster ways to redraw it, but
they may damage the screen, so this firmware doesn't use them.

**I pressed a button and nothing happened.**
If the green light came on, the press was noticed and the screen will change shortly. On battery, green has to
connect to Wi-Fi and fetch first, so it takes longer than changing page.

**My Wi-Fi network isn't in the list.**
It may be a 5 GHz network, too far away, or hidden. Tap **Scan Again**, move the device closer to the
router, or type the name yourself.

**"Could not join …"**
Check the password, and that the network is 2.4 GHz.

**"SenseCAP did not accept these details"**
Look for a missing character or an extra space. The Application ID and API Key must belong to the
same SenseCAP account as the station.

**"Could not reach SenseCAP to check these details"**
The device joined your Wi-Fi network but couldn't get an answer. Check that the network has internet
access, then try again.

**The phone app doesn't find the device.**
It must be showing the setup screen, with your phone nearby and Bluetooth on. Allow the app to
use Bluetooth in your phone's settings (**Nearby devices** on Android). If it still doesn't
appear, set the device up from a browser.

**The settings page doesn't open.**
- Use the address on the About page now, as it can change.
- Check that your phone or computer is on the same Wi-Fi network as the device. Guest networks often block
  devices from reaching each other.
- On battery, press green on the About page first. The page is on for only 10 minutes.
- The `https` address can take a little longer to be ready after a restart.

**"Too many wrong PINs"**
After five wrong PINs in a row, the page refuses more for a minute, then for twice as long after each
further one, up to an hour.

**"No connection since …"**
Three updates in a row have failed. Check your Wi-Fi and internet connection, then press the green
button. If your Wi-Fi name or password has changed,
[set the device up again](#setting-it-up-again).

**There's no forecast or air quality.**
Both need your station's position. Check that it's set for the station in SenseCAP.

**There are no weather alerts.**
Alerts come from the US National Weather Service, so there are none outside its area.

**The language on the web page looks wrong.**
Your browser may be translating it. Turn translation off for this page.

## Privacy and security

- The device talks directly to SenseCAP, the National Weather Service and Open-Meteo. There's no
  server of ours in between.
- Anyone on your Wi-Fi network can open the sign-in page, so keep the PIN to yourself, and choose
  your own if other people can see the screen.
- What you send over `http://`, including the PIN, can be read by others on your network. Use
  `https://` if that matters to you.
- The device stores your Wi-Fi password and SenseCAP details without encryption. Someone who has the
  device and the right tools could read them. Before giving it away, erase it by connecting it to a
  computer (this removes the firmware too): `esptool.py --chip esp32s3 -p <PORT> erase_flash`.
- Bluetooth pairing is on only while the setup screen is showing, and uses the same code on every
  device. Set it up somewhere you trust the people nearby.
