[![PlatformIO Build](https://github.com/Prindl/WienerLinienMonitor/actions/workflows/main.yml/badge.svg)](https://github.com/Prindl/WienerLinienMonitor/actions/workflows/main.yml)
# Wiener Linien + ÖBB ESP32-S3 Public Transport Departure Monitor

This repository is a reworked version based on the [original one by coppermilk](https://github.com/coppermilk/wiener_linien_esp32_monitor) and fork of [Prindl](https://github.com/Prindl/WienerLinienMonitor).

**Brief description:** The ESP32-S3 Public Transport Departure Monitor project is a small device based on the ESP32-S3 platform. It allows you to track public transport departures in real time and receive a countdown to the next departures. The project is based on the use of open data from the City of Vienna provided by Wiener Linien. (Data source: City of Vienna - https://data.wien.gv.at)

## Key Features
- **Real-time Countdown**: Stay informed about the next public transport departure times.
- **Timely Updates**: Data is automatically refreshed every 20 seconds to ensure accuracy.
- **Easy Startup**: The device starts up automatically when the ESP32-S3 is booted.
- **User-Friendly Interface**: A thoughtfully designed, intuitive interface for ease of use.
- **Data Source**: Utilizes open data from the City of Vienna provided by Wiener Linien.

## Enhancements In This Repository:
- **Support for ÖBB Trainstations**
- **Screen Dimming**: The backlight of the Display can be dimmed to 4 different brightness levels (25%, 50%, 75% and 100%)
- **Power Saving Modes**: Different modes for power saving are enabled automatically when no data is received.
- **User Button Control**: Each Button now supports 3 different types of control - short, long and double press.
- **Two Layouts**: The default layout shows 6 departures, each on one line with line, destination and countdown. The detailed layout shows 3 departures with the stop (Wiener Linien) or platform (ÖBB, e.g. "Gleis 1") below the destination.
- **Show Umlaute instead of transliteration**:
- **Reconfiguration without SoftReset**: To reconfigure the device when a WiFi is connected press the reset button twice.
- **Improvements**: Buttons now work interrupt based, more information is displayed for each monitor and scrolling text has a short delay at start and finish.

## More Information
Each row shows the line, the destination and the countdown. The destination scrolls if it is too long, and a disruption message of the line is appended to it. Wheelchair and airport icons after the destination can be turned on in the config portal ("Show Icons", off by default because they make the destination scroll more often).

Enter an EVA number to track trainstation from the ÖBB!

To hide departures you cannot catch anymore, add a minimum countdown in minutes in brackets after an RBL or EVA, e.g. `1718(2),4202` for the RBL or `810027(5)` for the EVA. Departures from 1718 that are less than 2 minutes away are then not shown. Stops without brackets show all departures.

To only show some directions of an ÖBB line, add the accepted destinations in brackets after the line in the EVA filter, e.g. `S7(Flughafen,Wolfsthal),REX1` shows S7 departures towards Flughafen or Wolfsthal and all REX1 departures.

Each destination in the brackets is compared with the destination as it is shown on the screen (the text ÖBB sends for the departure board). It matches if it is a part of that text, case and spaces are ignored: `S2(mödling)` matches "Mödling", `REX1(neustadt)` matches "Wr.Neustadt Hbf". Some destinations are abbreviated on the screen, e.g. "Wr.Neustadt Hbf" or "Baden Josefspl.", so the full name does not match: `Wiener Neustadt` or `Josefsplatz` would hide those departures. Use a short part that appears on the screen, like `Neustadt` or `Baden`, and check the screen without a filter first if unsure.

Filtering by destination instead of the track keeps working when a train departs from another track, e.g. during construction work.

## Dimming Button
Short pressing on the Dimming Button (right of the USB port) will dim the screen.

Double pressing will switch between the default layout (6 departures) and the detailed layout (3 departures with stop or platform). The choice is kept after a restart.

Long Pressing will activate the power saving mode until it is deactivated in the same way.

## Reset Button
Short pressing on the Reset Button (left of the USB port) is currently unused.

Double pressing on the Reset Button opens the configuration portel.

Long pressing will perform a soft or factory rest depending on the amount of time the button is held pressed:
- **5 - 30s**: a soft reset will delete the wifi settings and the device can be configured again.
- **>30s**: a factory reset will delete all saved settings on the device.

## Power Saving Modes
Three modes were added and each mode progressively adds more power savings:
- *ECO Light*: This power saving mode will only turn the display off.
- *ECO Medium*: In addition to *ECO Light* this mode will reduce the CPU frequency to 80MHz and suspend the screen updates.
- *ECO Heavy*: In addition to *ECO Medium* this mode will turn the WiFi off.

## Feature to implement

- set a fixed time window to be active, eg Mo-Fr 6-10am, and go into power save mode outside of it
  - There's no time-of-day or weekday logic anywhere.
  - To build on:
    - Eco mode exists and is switched by activate_eco_mode() / deactivate_eco_mode() in main.cpp.
    - There's an ECO_AUTOMATIC_ON state in config.h:46 that's meant for exactly this, but nothing ever sets it.
    - The clock is synced over NTP at startup (main.cpp:269).
  - Catch: configTime(0, 0, …) sets no timezone, so the device clock runs in UTC. A time window would first need the Vienna timezone set (configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", …)), otherwise 6–10am would be 7–11 or 8–12 local time.
