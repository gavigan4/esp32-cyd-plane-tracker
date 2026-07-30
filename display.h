#ifndef DISPLAY_H
#define DISPLAY_H

#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <AnimatedGIF.h>
#include "config.h"
#include "flight_api.h"
#include "cat_gif.h"

extern TFT_eSPI tft;
extern XPT2046_Touchscreen touchscreen;
extern SPIClass touchscreenSPI;

// Global GIF decoder and coordinates
AnimatedGIF gif;
int gif_x = 0;
int gif_y = 0;

// Helper to dim a 16-bit RGB565 color by a factor (0.0 to 1.0)
// The CYD uses BIG_ENDIAN pixels for the GIF, so we must swap the bytes 
// before doing the RGB math, and swap them back after!
uint16_t dimColor(uint16_t color, float factor) {
  // 1. Swap from big-endian to little-endian
  uint16_t leColor = (color >> 8) | (color << 8);

  // 2. Extract and scale R, G, B
  uint8_t r = (uint8_t)(((leColor >> 11) & 0x1F) * factor);
  uint8_t g = (uint8_t)(((leColor >> 5) & 0x3F) * factor);
  uint8_t b = (uint8_t)((leColor & 0x1F) * factor);

  // 3. Re-assemble standard little-endian RGB565
  uint16_t dimmedLe = (r << 11) | (g << 5) | b;
  
  // 4. Swap bytes back to big-endian for the TFT
  return (dimmedLe >> 8) | (dimmedLe << 8);
}

// Optimized GIF line drawer callback (draws transparency as black background directly)
void GIFDraw(GIFDRAW *pDraw) {
  uint8_t *s;
  uint16_t usPalette[256], usTemp[320];
  int x, y, iWidth;

  iWidth = pDraw->iWidth;
  if (iWidth + pDraw->iX + gif_x > SCREEN_WIDTH)
    iWidth = SCREEN_WIDTH - (pDraw->iX + gif_x);
  if (iWidth <= 0) return;

  // Copy and dim the palette by 70% (brightness = 0.3)
  for (int i = 0; i < 256; i++) {
    usPalette[i] = dimColor(pDraw->pPalette[i], 0.3);
  }

  y = pDraw->iY + pDraw->y + gif_y; // current absolute Y line on screen

  // Fix white splotches: Ensure transparent and background colors map to black
  if (pDraw->ucHasTransparency) {
    usPalette[pDraw->ucTransparent] = COLOR_BG;
  }
  usPalette[pDraw->ucBackground] = COLOR_BG;

  s = pDraw->pPixels;
  // Translate standard pixels using color palette
  for (x = 0; x < iWidth; x++) {
    usTemp[x] = usPalette[*s++];
  }
  tft.pushImage(pDraw->iX + gif_x, y, iWidth, 1, usTemp);
}

// Initialize boot GIF at position (x, y)
void initBootGif(int x, int y) {
  gif_x = x;
  gif_y = y;
  gif.begin(BIG_ENDIAN_PIXELS);
  gif.open((uint8_t *)cat_gif, sizeof(cat_gif), GIFDraw);
}

// Decode and draw one frame of the boot GIF (auto-loops on finish)
void playBootGifFrame() {
  int rc = gif.playFrame(true, NULL);
  if (rc <= 0) {
    gif.close();
    gif.open((uint8_t *)cat_gif, sizeof(cat_gif), GIFDraw);
  }
}

void displayInit() {
  touchscreenSPI.begin(25, 39, 32, XPT2046_CS);
  touchscreen.begin(touchscreenSPI);
  touchscreen.setRotation(2);

  tft.init();
  tft.setRotation(1);
  tft.fillScreen(COLOR_BG);
}

// Draw radar circle with range rings and compass
void drawRadar() {
  tft.fillCircle(RADAR_CX, RADAR_CY, RADAR_RADIUS + 5, COLOR_BG);

  // Range rings
  for (int i = 1; i <= RANGE_RINGS; i++) {
    int r = (RADAR_RADIUS * i) / RANGE_RINGS;
    tft.drawCircle(RADAR_CX, RADAR_CY, r, COLOR_RADAR);
  }

  // Compass markers
  tft.setTextColor(COLOR_STATUS, COLOR_BG);
  tft.setTextSize(1);
  tft.setTextDatum(MC_DATUM);
  tft.drawString("N", RADAR_CX, RADAR_CY - RADAR_RADIUS - 8);
  tft.drawString("S", RADAR_CX, RADAR_CY + RADAR_RADIUS + 8);
  tft.drawString("E", RADAR_CX + RADAR_RADIUS + 8, RADAR_CY);
  tft.drawString("W", RADAR_CX - RADAR_RADIUS - 8, RADAR_CY);

  // Home dot
  tft.fillCircle(RADAR_CX, RADAR_CY, 3, COLOR_TEXT);
}

// Helper for rotating points
void drawRotatedLine(int cx, int cy, float x1, float y1, float x2, float y2, float angleRad, uint16_t color) {
  float cosA = cos(angleRad);
  float sinA = sin(angleRad);
  
  int rx1 = cx + (int)(x1 * cosA - y1 * sinA);
  int ry1 = cy + (int)(x1 * sinA + y1 * cosA);
  int rx2 = cx + (int)(x2 * cosA - y2 * sinA);
  int ry2 = cy + (int)(x2 * sinA + y2 * cosA);
  
  tft.drawLine(rx1, ry1, rx2, ry2, color);
}

// Draw an aircraft or helicopter at position
void drawAircraft(float bearing, float distKm, uint16_t color, float heading, bool selected, int category) {
  // Convert distance to pixel radius
  float maxDistKm = currentSearchRadius * 111.0;
  float r = (distKm / maxDistKm) * RADAR_RADIUS;
  if (r > RADAR_RADIUS) r = RADAR_RADIUS;

  // Convert bearing and distance to x,y
  float brngRad = (bearing - 90) * DEG_TO_RAD; // -90 because 0=N is up
  int x = RADAR_CX + (int)(r * cos(brngRad));
  int y = RADAR_CY + (int)(r * sin(brngRad));

  float hRad = (heading - 90) * DEG_TO_RAD;
  float size = selected ? 8.0 : 5.0;

  // Flashing logic for selected aircraft
  if (selected) {
    if ((millis() / 300) % 2 == 0) {
      color = 0xFFFF; // Flash bright white
    }
  }

  if (category == 8) {
    // Draw Helicopter
    // Fuselage (circle/oval approximation)
    tft.fillCircle(x, y, (int)(size * 0.7), color);
    
    // Tail boom
    drawRotatedLine(x, y, 0, 0, -size * 1.8, 0, hRad, color);
    // Tail rotor
    drawRotatedLine(x, y, -size * 1.8, -size * 0.5, -size * 1.8, size * 0.5, hRad, color);
    
    // Main rotor (X shape)
    float rotOffset = (millis() % 1000) / 1000.0 * PI;
    drawRotatedLine(x, y, -size*1.2, -size*1.2, size*1.2, size*1.2, hRad + rotOffset, color);
    drawRotatedLine(x, y, -size*1.2, size*1.2, size*1.2, -size*1.2, hRad + rotOffset, color);

  } else {
    // Draw Airplane (Better than arrow)
    // Fuselage
    drawRotatedLine(x, y, -size, 0, size, 0, hRad, color);
    drawRotatedLine(x, y, -size, -1, size, -1, hRad, color); // thicken fuselage
    drawRotatedLine(x, y, -size, 1, size, 1, hRad, color); 

    // Main wings
    drawRotatedLine(x, y, size * 0.2, 0, -size * 0.3, -size * 1.2, hRad, color);
    drawRotatedLine(x, y, size * 0.2, 0, -size * 0.3, size * 1.2, hRad, color);
    
    // Thicken wings
    drawRotatedLine(x, y, size * 0.1, 0, -size * 0.4, -size * 1.2, hRad, color);
    drawRotatedLine(x, y, size * 0.1, 0, -size * 0.4, size * 1.2, hRad, color);

    // Tail wings
    drawRotatedLine(x, y, -size * 0.8, 0, -size, -size * 0.5, hRad, color);
    drawRotatedLine(x, y, -size * 0.8, 0, -size, size * 0.5, hRad, color);
  }
}

// Redraw all aircraft
void drawAircraftLayer() {
  // Clear radar area (redraw radar first)
  drawRadar();

  for (int i = 0; i < aircraftCount; i++) {
    if (!aircraft[i].valid) continue;
    uint16_t color = altColor(aircraft[i].altitude);
    bool sel = (i == selectedAircraft);
    drawAircraft(aircraft[i].bearing, aircraft[i].distKm, color, aircraft[i].heading, sel, aircraft[i].category);
  }
}

// Draw status bar
void drawStatusBar(int wifiStatus) {
  tft.fillRect(0, 0, SCREEN_WIDTH, 16, COLOR_BG);

  tft.setTextColor(COLOR_STATUS, COLOR_BG);
  tft.setTextSize(1);
  tft.setTextDatum(TL_DATUM);

  // WiFi
  tft.drawString(wifiStatus ? "WiFi:OK" : "WiFi:--", 2, 2);

  // Aircraft count
  // Using snprintf instead of String concatenation to avoid heap fragmentation
  char countBuf[16];
  snprintf(countBuf, sizeof(countBuf), "%d ac", aircraftCount);
  tft.setTextDatum(TR_DATUM);
  tft.drawString(countBuf, PANEL_X + PANEL_W - 2, 2);

  // Last update
  tft.setTextDatum(TC_DATUM);
  tft.drawString("Flight Tracker", SCREEN_WIDTH / 2, 2);
}

// Draw detail panel for selected aircraft
void drawDetailPanel() {
  tft.fillRect(PANEL_X, 16, PANEL_W, SCREEN_HEIGHT - 16, COLOR_BG);
  tft.drawLine(PANEL_X, 16, PANEL_X, SCREEN_HEIGHT, COLOR_DETAIL); // Separator

  // Draw Arrow Buttons at the bottom right
  tft.drawRect(225, 200, 40, 35, COLOR_STATUS);
  tft.drawRect(275, 200, 40, 35, COLOR_STATUS);
  tft.setTextSize(2);
  tft.setTextColor(COLOR_STATUS, COLOR_BG);
  tft.setTextDatum(MC_DATUM);
  tft.drawString("<", 245, 218);
  tft.drawString(">", 295, 218);

  // If no aircraft selected or invalid, show select prompt
  if (selectedAircraft < 0 || selectedAircraft >= aircraftCount || !aircraft[selectedAircraft].valid) {
    tft.setTextColor(COLOR_STATUS, COLOR_BG);
    tft.setTextSize(1);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("SELECT", PANEL_X + PANEL_W/2, 80);
    tft.drawString("AIRCRAFT", PANEL_X + PANEL_W/2, 95);
    tft.drawString("USE ARROWS", PANEL_X + PANEL_W/2, 115);
    return;
  }

  Aircraft &a = aircraft[selectedAircraft];

  tft.setTextColor(COLOR_TEXT, COLOR_BG);
  tft.setTextDatum(TL_DATUM);

  int y = 20;
  int px = PANEL_X + 4;
  
  // Callsign and type
  tft.setTextSize(2);
  tft.drawString(a.callsign, px, y);
  y += 20;

  // Details line 1: altitude, speed
  // Using C-style character buffers and snprintf replaces dynamic String allocations,
  // which prevents memory fragmentation when updating the screen rapidly.
  tft.setTextSize(1);
  tft.setTextColor(COLOR_STATUS, COLOR_BG);
  int fl = metersToFL(a.altitude);
  int spdKt = (int)(a.velocity * 1.944); // m/s to knots
  
  char flBuf[16];
  snprintf(flBuf, sizeof(flBuf), "FL%d", fl);
  tft.drawString(flBuf, px, y);
  y += 12;
  
  char spdBuf[16];
  snprintf(spdBuf, sizeof(spdBuf), "%d kt", spdKt);
  tft.drawString(spdBuf, px, y);
  y += 16;

  // Details line 2: heading, distance
  tft.setTextColor(COLOR_TEXT, COLOR_BG);
  int hdg = (int)a.heading;
  int distMi = (int)(a.distKm * 0.621371);
  
  char hdgBuf[16];
  snprintf(hdgBuf, sizeof(hdgBuf), "Hdg %d\xb0", hdg);
  tft.drawString(hdgBuf, px, y);
  y += 12;
  
  char distBuf[16];
  snprintf(distBuf, sizeof(distBuf), "%d mi", distMi);
  tft.drawString(distBuf, px, y);
  y += 16;

  // Details line 3: position
  char latBuf[16];
  snprintf(latBuf, sizeof(latBuf), "%.4f", a.lat);
  tft.drawString(latBuf, px, y);
  y += 12;
  
  char lonBuf[16];
  snprintf(lonBuf, sizeof(lonBuf), "%.4f", a.lon);
  tft.drawString(lonBuf, px, y);
  
  // Details line 4: category
  y += 16;
  tft.setTextColor(COLOR_DETAIL, COLOR_BG);
  if (a.category == 8) {
    tft.drawString("Helicopter", px, y);
  } else {
    tft.drawString("Airplane", px, y);
  }
}

// Helper to select the next valid aircraft
void selectNextAircraft() {
  if (aircraftCount == 0) return;
  int curr = selectedAircraft;
  for (int i = 1; i <= aircraftCount; i++) {
    int idx = (curr + i) % aircraftCount;
    if (idx >= 0 && aircraft[idx].valid) {
      selectedAircraft = idx;
      break;
    }
  }
}

// Helper to select the previous valid aircraft
void selectPrevAircraft() {
  if (aircraftCount == 0) return;
  int curr = (selectedAircraft == -1) ? 0 : selectedAircraft;
  for (int i = 1; i <= aircraftCount; i++) {
    int idx = (curr - i + aircraftCount) % aircraftCount;
    if (idx >= 0 && aircraft[idx].valid) {
      selectedAircraft = idx;
      break;
    }
  }
}

// Handle touch input - returns index of touched aircraft or -1
int handleTouch() {
  if (!touchscreen.touched()) return -1;

  TS_Point p = touchscreen.getPoint();

  // Map touch coordinates to screen
  int tx = map(p.x, 200, 3700, 0, SCREEN_WIDTH);
  int ty = map(p.y, 200, 3700, SCREEN_HEIGHT, 0); // Corrected Y-axis inversion

  Serial.printf("Touch: Raw(%d, %d) -> Mapped(%d, %d)\n", p.x, p.y, tx, ty);

  // Check if touch is on the Prev/Next buttons on the right panel
  if (ty >= 190 && ty <= 240) { // expanded vertical hit region for finger tap
    if (tx >= 215 && tx <= 265) {
      Serial.println("PREV button tapped!");
      // Prev button
      selectPrevAircraft();
      drawAircraftLayer();
      drawDetailPanel();
      delay(200); // debounce
      return selectedAircraft;
    } else if (tx >= 265 && tx <= 315) {
      Serial.println("NEXT button tapped!");
      // Next button
      selectNextAircraft();
      drawAircraftLayer();
      drawDetailPanel();
      delay(200); // debounce
      return selectedAircraft;
    }
  }

  return -1;
}

#endif