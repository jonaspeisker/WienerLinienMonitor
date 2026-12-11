# Wiener Linien + ÖBB Departure Monitor

This project allows you to monitor the departure countdown from one or more Wiener Linien and ÖBB stops using an ESP32-S3 with LCD screen.

## Required hardware

- Lilygo T-Display-S3 (~25€)
- Phone charger + USB C cable

## Setup

1. Install [PlatformIO](https://platformio.org/install), e.g. as the VS Code extension or the command line tool.
1. Connect the device by USB and upload the firmware from the repository folder.
1. On the first start the device opens a WiFi network `Wiener Linien Monitor`.
1. Connect to it with your phone or computer. The config portal opens by itself, otherwise open [http://192.168.4.1](http://192.168.4.1).
1. Select your WiFi and enter its password, then enter your stops, filters, active time and icon setting (see [Features](#features)) and save. To change the settings later, double press the left button and go to the shown IP address.

## Features

- Wiener Linien
  - data is fetched every 20 seconds from the [Wiener Linien realtime API](https://www.wienerlinien.at/ogd_realtime/doku/) (open data of the City of Vienna, [data.wien.gv.at](https://data.wien.gv.at)), including disruption messages which are appended to the destination
  - select one or more WL stops by stop id which can be found [here](https://till.mabe.at/rbl/)
  - filter departures by
    - line: optionally enter a comma-separated list of lines in the config portal, e.g. `U4,43`
    - direction: WL has separate stop ids for different directions so you can filter departures by destination through the stop id, e.g. `1354,4202`
    - minimum countdown: optionally add minimum countdown in minutes for each stop to show only departures you can still catch, e.g. `1354(2),4202`
- ÖBB
  - data is fetched every 20 seconds from the live departure board of [ÖBB Scotty](https://fahrplan.oebb.at), using the real-time departure when a train is delayed
  - select one ÖBB station by station id (EVA) which can be found [here](https://www.michaeldittrich.de/ibnr/online.php)
  - shows long-distance, regional and S-Bahn trains (incl. rail replacement buses), buses, U-Bahn, trams and WLB come from Wiener Linien
  - filter departures by
    - line: optionally enter a comma-separated list of lines in the config portal, e.g. `S45,S3`
    - direction: optionally add the train destination, e.g. `S2(Mödling),REX1(neustadt)`, see [ÖBB destination filtering](#öbb-destination-filtering)
    - minimum countdown: optionally add minimum countdown in minutes to show only departures you can still catch, e.g. `810027(5)`
- Wiener Linien and ÖBB departures are shown together in one list, sorted by countdown
- layouts
  - overview: 6 departures with line, destination and countdown
  - detailed: 3 departures with additional information on the stop and platform of departure
  - optionally enable wheelchair and airplane icons (cause horizontal scrolling of the destination)
- power save mode
  - optionally schedule active time and save power outside of it, e.g. `6-10`, `Mo-Fr 6-10, Sa-Su 8-12`, `Mo,We,Fr 16-19`
- buttons
  - right of USB port
    - short press: dim the screen in steps of 100%, 75%, 50% and 25%
    - double press: switch between the layouts
    - long press: manual override power save mode until schedule starts / stops again
  - left of USB port
    - short press: unused
    - double press: open the configuration portal
    - long press: reset the device
      - 5-30 seconds: delete the WiFi settings so the device can be configured again
      - \> 30 seconds: delete all saved settings on the device
- brightness and layout are kept after a restart
- other improvements
  - show Umlaute instead of transliteration

## ÖBB destination filtering

Each destination in the brackets is compared with the destination as it is shown on the screen (the text ÖBB sends for the departure board). It matches if it is a part of that text, case and spaces are ignored: `S2(mödling)` matches "Mödling", `REX1(neustadt)` matches "Wr.Neustadt Hbf". Some destinations are abbreviated on the screen, e.g. "Wr.Neustadt Hbf" or "Baden Josefspl.", so the full name does not match: `Wiener Neustadt` or `Josefsplatz` would hide those departures. Use a short part that appears on the screen, like `Neustadt` or `Baden`, and check the screen without a filter first if unsure.

Filtering by destination instead of the track keeps working when a train departs from another track, e.g. during construction work.

## Power Save Mode

The power save mode turns off the display and WiFi, suspends the screen updates and reduces the CPU frequency to 80MHz. When it is turned off again, WiFi reconnects (up to 5 seconds) and the departures are fetched right away, old departures from before are not shown.

To only use the monitor at certain times, enter them as "Active Time" in the config portal. Outside these times the power save mode is turned on, and it is turned off again when a time starts. Times are days (`Mo`, `Tu`, `We`, `Th`, `Fr`, `Sa`, `Su`, ranges like `Mo-Fr`) followed by full hours, and several times are separated by commas:
- `Mo-Fr 6-10`: active on weekdays from 6:00 to 10:00
- `Mo-Fr 6-10, Sa-Su 8-12`: different times on weekends
- `Mo,We,Fr 16-19`: active on single days
- `22-2`: active every day from 22:00 to 2:00, a time without days applies every day

If empty, the device is always active. The times are only checked at their start and end, so a long press on the dimming button overrides them until the next start or end. When the device is turned on outside an active time, it stays on until the next active time ends.

## Time

The clock is synchronised over the internet (NTP) at startup and every 3 hours after that, in Vienna time incl. summer time. Until the clock is synchronised, no ÖBB departures are shown since Scotty only sends departure times, so the countdown needs to be calculated from the device clock.

## Fonts

The fonts in `include/fonts/` contain Latin-1 characters (incl. umlauts) and are generated with [`tools/fontconvert.py`](tools/fontconvert.py), a Python port of Adafruit-GFX's [fontconvert](https://github.com/adafruit/Adafruit-GFX-Library/tree/master/fontconvert).

## Acknowledgements

- [Original project](https://github.com/coppermilk/wiener_linien_esp32_monitor) by coppermilk
- [Fork](https://github.com/Prindl/WienerLinienMonitor) by Prindl, which this repository is based on
- [Adafruit GFX Library](https://github.com/adafruit/Adafruit-GFX-Library)
