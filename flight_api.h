#ifndef FLIGHT_API_H
#define FLIGHT_API_H

#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "config.h"

struct Aircraft {
  char callsign[9];
  int   icao24;       // stored as int for comparison
  float lat;
  float lon;
  float altitude;     // meters
  float heading;      // degrees
  float velocity;     // m/s
  float verticalRate; // m/s
  int   onGround;
  int   category;     // 8 is helicopter
  float distKm;       // calculated distance from home
  float bearing;      // calculated bearing from home
  bool  valid;
  // Dead reckoning
  float drLat;
  float drLon;
  unsigned long lastUpdate;
};

Aircraft aircraft[MAX_AIRCRAFT];
int aircraftCount = 0;
int selectedAircraft = -1;
float currentSearchRadius = 0.225; // Default 25km

// Haversine distance in km
float haversineKm(float lat1, float lon1, float lat2, float lon2) {
  const float R = 6371.0;
  float dLat = (lat2 - lat1) * DEG_TO_RAD;
  float dLon = (lon2 - lon1) * DEG_TO_RAD;
  float a = sin(dLat/2) * sin(dLat/2) +
            cos(lat1 * DEG_TO_RAD) * cos(lat2 * DEG_TO_RAD) *
            sin(dLon/2) * sin(dLon/2);
  return R * 2.0 * atan2(sqrt(a), sqrt(1-a));
}

// Bearing from home to aircraft (degrees)
float bearingTo(float lat1, float lon1, float lat2, float lon2) {
  float dLon = (lon2 - lon1) * DEG_TO_RAD;
  float y = sin(dLon) * cos(lat2 * DEG_TO_RAD);
  float x = cos(lat1 * DEG_TO_RAD) * sin(lat2 * DEG_TO_RAD) -
            sin(lat1 * DEG_TO_RAD) * cos(lat2 * DEG_TO_RAD) * cos(dLon);
  float brng = atan2(y, x) * RAD_TO_DEG;
  return fmod((brng + 360.0), 360.0);
}

// Convert meters to flight level (feet / 100)
int metersToFL(float meters) {
  return (int)(meters * 3.28084 / 100.0);
}

// Get altitude color
uint16_t altColor(float meters) {
  float feet = meters * 3.28084;
  if (feet < 10000) return COLOR_ALT_LOW;
  if (feet < 25000) return COLOR_ALT_MED;
  if (feet < 35000) return COLOR_ALT_HIGH;
  if (feet < 45000) return COLOR_ALT_VHIGH;
  return COLOR_ALT_MAX;
}

void fetchFlights() {
  if (WiFi.status() != WL_CONNECTED) return;

  HTTPClient http;
  float lamin = HOME_LAT - currentSearchRadius;
  float lamax = HOME_LAT + currentSearchRadius;
  float lomin = HOME_LON - currentSearchRadius;
  float lomax = HOME_LON + currentSearchRadius;

  String url = "https://opensky-network.org/api/states/all?lamin=" +
               String(lamin, 4) + "&lamax=" + String(lamax, 4) +
               "&lomin=" + String(lomin, 4) + "&lomax=" + String(lomax, 4);

  http.begin(url);
  http.setTimeout(8000);
  int code = http.GET();

  if (code != 200) {
    http.end();
    return;
  }

  // Parse JSON directly from the HTTP stream to avoid large String allocations.
  // This optimizes memory usage and prevents heap fragmentation or crashes.
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, http.getStream());
  
  // Close the HTTP connection after reading the stream
  http.end();

  // Parse JSON - response is {"states":[ [...], [...] ]}
  // Each state vector: [icao24, callsign, origin_country, time_position,
  // last_contact, longitude, latitude, baro_alt, on_ground, velocity,
  // true_track, vertical_rate, sensors, geo_alt, squawk, spi,
  // position_source, category]
  if (err) return;

  JsonArray states = doc["states"];
  if (states.isNull()) return;

  // Clear old data
  for (int i = 0; i < MAX_AIRCRAFT; i++) {
    aircraft[i].valid = false;
  }

  int count = 0;
  for (JsonVariant stateVar : states) {
    if (count >= MAX_AIRCRAFT) break;

    JsonArray state = stateVar.as<JsonArray>();
    if (state.size() < 12) continue;

    if (state[5].isNull() || state[6].isNull()) continue;

    float lat = state[6].as<float>();
    float lon = state[5].as<float>();
    if (lat == 0 && lon == 0) continue;

    float dist = haversineKm(HOME_LAT, HOME_LON, lat, lon);
    if (dist > currentSearchRadius * 111.0) continue;

    const char* icaoStr = state[0].as<const char*>();
    aircraft[count].icao24 = icaoStr ? atoi(icaoStr) : 0;

    const char* cs = state[1].as<const char*>();
    strncpy(aircraft[count].callsign, cs ? cs : "--------", 8);
    aircraft[count].callsign[8] = '\0';
    for (int j = 7; j >= 0; j--) {
      if (aircraft[count].callsign[j] == ' ' || aircraft[count].callsign[j] == '\0')
        aircraft[count].callsign[j] = '\0';
      else break;
    }

    aircraft[count].lat = lat;
    aircraft[count].lon = lon;
    aircraft[count].altitude = state[7].as<float>();
    aircraft[count].onGround = state[8].as<int>();
    aircraft[count].velocity = state[9].as<float>();
    aircraft[count].heading = state[10].as<float>();
    aircraft[count].verticalRate = state[11].as<float>();
    
    if (state.size() > 17 && !state[17].isNull()) {
      aircraft[count].category = state[17].as<int>();
    } else {
      aircraft[count].category = 0;
    }
    
    aircraft[count].distKm = dist;
    aircraft[count].bearing = bearingTo(HOME_LAT, HOME_LON, lat, lon);
    aircraft[count].valid = true;
    aircraft[count].drLat = lat;
    aircraft[count].drLon = lon;
    aircraft[count].lastUpdate = millis();

    count++;
  }

  aircraftCount = count;
}

// Dead reckoning - update positions between API calls
void deadReckon() {
  unsigned long now = millis();
  for (int i = 0; i < aircraftCount; i++) {
    if (!aircraft[i].valid) continue;
    if (aircraft[i].onGround) continue;
    if (aircraft[i].velocity < 1.0) continue;

    float elapsed = (now - aircraft[i].lastUpdate) / 1000.0;
    if (elapsed < 1.0) continue;

    // Calculate new position
    float distM = aircraft[i].velocity * elapsed;
    float distDeg = distM / 111320.0;
    float brngRad = aircraft[i].heading * DEG_TO_RAD;

    float newLat = aircraft[i].drLat + distDeg * cos(brngRad);
    float newLon = aircraft[i].drLon + distDeg * sin(brngRad) / cos(aircraft[i].drLat * DEG_TO_RAD);

    aircraft[i].drLat = newLat;
    aircraft[i].drLon = newLon;
    aircraft[i].lastUpdate = now;

    // Update distance and bearing
    aircraft[i].distKm = haversineKm(HOME_LAT, HOME_LON, newLat, newLon);
    aircraft[i].bearing = bearingTo(HOME_LAT, HOME_LON, newLat, newLon);
  }
}

#endif
