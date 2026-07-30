#include <Arduino.h>
#include <TFT_eSPI.h>
#include <SPI.h>
#include <XPT2046_Touchscreen.h>
#include <WiFi.h>

#include "config.h"
#include "flight_api.h"
#include "display.h"

TFT_eSPI tft = TFT_eSPI();
SPIClass touchscreenSPI = SPIClass(VSPI);
XPT2046_Touchscreen touchscreen(XPT2046_CS, XPT2046_IRQ);

#define LED_PIN 4

unsigned long lastFetch = 0;
unsigned long lastDeadReckon = 0;
unsigned long lastDisplayUpdate = 0;

void connectWiFi() {
  Serial.print("Connecting to: ");
  Serial.println(WIFI_SSID);

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(100);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  int attempts = 0;
  initBootGif(5, 120); // Initialize GIF at bottom-left corner (112x112)
  unsigned long bootStart = millis();
  
  while ((WiFi.status() != WL_CONNECTED && attempts < 60) || (millis() - bootStart < 4000)) {
    unsigned long startMs = millis();
    // Play GIF frames continuously for 200ms before checking connection again
    while (millis() - startMs < 200) {
      playBootGifFrame();
      delay(30); // Control playback frame rate (approx. 33fps max)
    }
    if (WiFi.status() != WL_CONNECTED) {
      attempts++;
      Serial.print(".");
    }
  }
  Serial.println();

  gif.close(); // Cleanly close GIF decoder when done

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Connected! IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.print("Failed. Status: ");
    Serial.println(WiFi.status());
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println("ESP32 CYD Flight Tracker");

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);
  delay(200);
  digitalWrite(LED_PIN, LOW);

  displayInit();
  tft.invertDisplay(true); // Fix white background issue (invert colors)
  tft.setTextColor(COLOR_STATUS, COLOR_BG);
  tft.setTextSize(2);
  tft.setTextDatum(MC_DATUM);
  tft.drawString("Flight Tracker", SCREEN_WIDTH / 2, 50);
  tft.setTextSize(1);
  tft.drawString("Connecting to WiFi...", SCREEN_WIDTH / 2, 80);

  connectWiFi();

  tft.fillScreen(COLOR_BG);

  if (WiFi.status() == WL_CONNECTED) {
    drawStatusBar(1);
    drawRadar();
    fetchFlights();
    drawAircraftLayer();
    lastFetch = millis();
  } else {
    drawStatusBar(0);
    drawRadar();
    tft.setTextColor(COLOR_TEXT, COLOR_BG);
    tft.setTextSize(1);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("WiFi Failed", SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2);
  }
}

void loop() {
  unsigned long now = millis();

  // Handle touch
  handleTouch();

  // Fetch new data
  if (now - lastFetch >= POLL_INTERVAL) {
    if (WiFi.status() != WL_CONNECTED) {
      connectWiFi();
    }
    // Save callsign before fetching new data to persist selection
    char savedCallsign[9] = "";
    if (selectedAircraft >= 0 && selectedAircraft < aircraftCount && aircraft[selectedAircraft].valid) {
      strncpy(savedCallsign, aircraft[selectedAircraft].callsign, 8);
      savedCallsign[8] = '\0';
    }

    fetchFlights();
    lastFetch = now;

    // Restore selected aircraft if still in range
    selectedAircraft = -1;
    if (strlen(savedCallsign) > 0) {
      for (int i = 0; i < aircraftCount; i++) {
        if (aircraft[i].valid && strcmp(aircraft[i].callsign, savedCallsign) == 0) {
          selectedAircraft = i;
          break;
        }
      }
    }
    drawStatusBar(WiFi.status() == WL_CONNECTED);
    drawAircraftLayer();
    drawDetailPanel();
  }

  // Dead reckoning between fetches
  if (now - lastDeadReckon >= DEAD_RECKON_MS) {
    deadReckon();
    lastDeadReckon = now;
  }

  // Update display (dead reckoned positions & flashing animations)
  if (now - lastDisplayUpdate >= 150) {
    drawAircraftLayer();
    lastDisplayUpdate = now;
  }

  delay(10);
}
