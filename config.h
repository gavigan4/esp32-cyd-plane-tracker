#ifndef CONFIG_H
#define CONFIG_H

#include "secrets.h"

// Touch pins
#define XPT2046_CS   33
#define XPT2046_IRQ  36


// Radar settings
#define MAX_AIRCRAFT    10
#define POLL_INTERVAL 10000  // ms between API calls (OpenSky limit: 10s anon)
#define DEAD_RECKON_MS 1000  // ms between position updates

// Display
#define SCREEN_WIDTH  320
#define SCREEN_HEIGHT 240
#define RADAR_CX      110
#define RADAR_CY      128
#define RADAR_RADIUS  95
#define RANGE_RINGS   3     // number of range rings
#define PANEL_X       220
#define PANEL_W       100

// Colors (RGB565)
#define COLOR_BG       0x0000  // Black
#define COLOR_RADAR    0x07E0  // Bright radar green
#define COLOR_TEXT      0xFFFF  // White
#define COLOR_STATUS   0x07FF  // Cyan
#define COLOR_AIRCRAFT 0xFFE0  // Yellow
#define COLOR_DETAIL   0x4208  // Dark gray

// Altitude color coding (feet)
#define COLOR_ALT_LOW    0xFD20  // Orange  < 10000
#define COLOR_ALT_MED    0xFFE0  // Yellow  10000-25000
#define COLOR_ALT_HIGH   0x07E0  // Green   25000-35000
#define COLOR_ALT_VHIGH  0x07FF  // Cyan    35000-45000
#define COLOR_ALT_MAX    0xF81F  // Magenta > 45000

#endif
