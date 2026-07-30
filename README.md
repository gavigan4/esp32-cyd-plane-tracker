# ESP32 CYD Flight Tracker

A real-time flight tracker running on an ESP32 "Cheap Yellow Display" (CYD) with a 320x240 TFT touchscreen. Fetches live ADS-B data from the [OpenSky Network](https://opensky-network.org) API and displays nearby aircraft on a radar screen.

## Features

- Live radar display with range rings and compass markers
- Aircraft color-coded by altitude (orange to magenta)
- Airplanes and helicopters drawn with distinct shapes
- Smooth animations using dead reckoning between API updates
- Touchscreen detail panel showing callsign, flight level, speed, heading, distance, and position
- Selection buttons to cycle through nearby aircraft
- Boot animation while connecting to WiFi

## Hardware

- ESP32 CYD (Cheap Yellow Display) — 320x240 TFT + XPT2046 touchscreen
- No additional wiring required

## Setup

### 1. Clone the repo

```bash
git clone https://github.com/gavigan4/esp32-cyd-plane-tracker.git
cd esp32-cyd-plane-tracker
```

### 2. Create `secrets.h`

Create a file called `secrets.h` in the project root with your WiFi credentials and location:

```c
#ifndef SECRETS_H
#define SECRETS_H

#define WIFI_SSID "your-wifi-name"
#define WIFI_PASS "your-wifi-password"

#define HOME_LAT  0.0000   // your latitude
#define HOME_LON  0.0000   // your longitude

#endif
```

Get your coordinates from Google Maps: right-click > "What's here?"

### 3. Configure TFT_eSPI

This project uses the [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI) library. You must configure it for the CYD board:

1. Open Arduino IDE
2. Go to `Sketch > Include Library > Manage Libraries`
3. Install **TFT_eSPI**, **XPT2046_Touchscreen**, **AnimatedGIF**, and **ArduinoJson**
4. Open the TFT_eSPI config file (typically in `Documents/Arduino/libraries/TFT_eSPI/User_Setup_Select.h`)
5. Comment out the default `#include <User_Setup.h>` and uncomment `#include <Setup24_ILI9341.h>` (or whichever setup matches your CYD model)
6. Alternatively, copy the TFT_eSPI setup from your CYD's vendor examples

### 4. Upload

1. Open `sketch_jul21c.ino` in Arduino IDE
2. Select your ESP32 board under `Tools > Board`
3. Upload

The display will show a boot animation while connecting to WiFi, then the radar will start populating with nearby flights.

## API Limits

The OpenSky Network anonymous API allows one request every 10 seconds. The tracker respects this limit and uses dead reckoning to smoothly animate aircraft positions between updates.

## License

MIT
