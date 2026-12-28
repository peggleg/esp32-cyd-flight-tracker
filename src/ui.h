// Screen drawing for the 320x240 landscape CYD.
#pragma once

#include <Arduino.h>
#include <TFT_eSPI.h>

#include <vector>

#include "aircraft.h"
#include "settings.h"

namespace ui {

constexpr int W = 320;
constexpr int H = 240;
constexpr int TOP_H = 20;

// Radar scope geometry.
constexpr int RADAR_CX = 160;
constexpr int RADAR_CY = 122;
constexpr int RADAR_R = 95;

// Touch hit boxes shared with main.cpp.
constexpr int UNIT_BTN_X = 232, UNIT_BTN_Y = 0, UNIT_BTN_W = 34, UNIT_BTN_H = 21;
constexpr int LIST_BTN_X = 270, LIST_BTN_Y = 0, LIST_BTN_W = 50, LIST_BTN_H = 21;
constexpr int LIST_BACK_X = 4, LIST_BACK_Y = 2, LIST_BACK_W = 68, LIST_BACK_H = 20;
constexpr int LIST_SETUP_X = 248, LIST_SETUP_Y = 2, LIST_SETUP_W = 68, LIST_SETUP_H = 20;
constexpr int ROW_Y0 = 26, ROW_H = 36, ROWS_PER_PAGE = 5;
constexpr int PAGE_PREV_X = 6, PAGE_BTN_Y = 210, PAGE_BTN_W = 64, PAGE_BTN_H = 24;
constexpr int PAGE_NEXT_X = 250;
constexpr int PHOTO_X = 60, PHOTO_Y = 0, PHOTO_W = 200, PHOTO_H = 133;
constexpr int DETAIL_BACK_X = 6, DETAIL_BACK_Y = 206, DETAIL_BACK_W = 100, DETAIL_BACK_H = 24;
constexpr int DETAIL_LIST_X = 214, DETAIL_LIST_Y = 206, DETAIL_LIST_W = 100, DETAIL_LIST_H = 24;

// Settings screen geometry: chip rows share one left margin and step; main.cpp hit-tests
// the same rectangles.
constexpr int SET_BACK_X = 4, SET_BACK_Y = 2, SET_BACK_W = 68, SET_BACK_H = 20;
constexpr int SET_CHIP_X0 = 8, SET_CHIP_H = 24;
constexpr int SET_REFRESH_Y = 42, SET_REFRESH_W = 58, SET_REFRESH_STEP = 62;
constexpr int SET_RANGE_Y = 84, SET_RANGE_W = 75, SET_RANGE_STEP = 77;
constexpr int SET_UNITS_Y = 126, SET_UNIT_W = 151, SET_UNIT_STEP = 154;
constexpr int SET_ROADS_X = 8, SET_ROADS_Y = 160, SET_ROADS_W = 148, SET_ROADS_H = 28;
constexpr int SET_WIFI_X = 164, SET_WIFI_Y = 160, SET_WIFI_W = 148, SET_WIFI_H = 28;

inline bool hit(int x, int y, int rx, int ry, int rw, int rh) {
  constexpr int kPad = 2;  // fingertip slop around the drawn button outline
  return x >= rx - kPad && x < rx + rw + kPad && y >= ry - kPad && y < ry + rh + kPad;
}

// Radar taps: drawRadar() records where each aircraft tag was drawn, so tapping a callsign /
// altitude tag (which can sit far from the icon, e.g. pushed to the screen edge) opens that
// flight. Returns true and writes the ICAO hex when (x, y) is inside a drawn tag.
bool radarTagAt(int x, int y, char hexOut[8]);

void begin(TFT_eSPI* display);

// Units used by every distance readout (nearest bar, list, detail, ring labels, top-bar
// button). main.cpp keeps the persisted setting and calls this on boot and on change.
void setMiles(bool miles);

// Formats a distance given in km in the active unit: "12.3 km" or "7.6 mi".
void formatDistance(float km, char* out, size_t outLen);

// Setup / status screens.
void drawPortalScreen(const char* apName, const char* ip);
void drawMessage(const char* title, const char* line1 = nullptr, const char* line2 = nullptr);
void drawCalibrationIntro();

// Main views. rssi is the WiFi RSSI in dBm (-127 when not connected). rangeKm is the scope
// radius (aircraft beyond it are skipped); pollSec is the feed refresh interval (staleness
// colours scale with it).
void drawRadar(const std::vector<radar::Aircraft>& list, float homeLat, float homeLon, float rangeKm,
               const char* clock, bool haveData, long ageSec, int rssi, uint16_t pollSec);
void drawList(const std::vector<radar::Aircraft>& list, int page);
void drawDetail(const radar::Aircraft& a, bool photoCached);
void drawDetailText(const radar::Aircraft& a);
// Settings screen. roadsLine is the one-line OSM road cache status (warn colours it amber).
void drawSettings(const settings::Values& values, bool wifiArmed, const char* tzName, const char* roadsLine,
                  bool roadsWarn);

// Progress screen shown while OSM roads are downloaded from Overpass.
void drawRoadsProgress(float homeLat, float homeLon, float rangeKm, uint32_t bytesRead, uint32_t ways,
                       uint32_t elapsedSec);

// Photo window helpers. drawPhoto decodes the JPEG into the photo window and adds the
// photographer credit; it returns false when the JPEG cannot be decoded.
void drawPhotoPlaceholder(const radar::Aircraft& a, const char* note);
bool drawPhoto(const std::vector<uint8_t>& jpg, const char* photographer);
void drawPhotoCredit(const char* photographer);

}  // namespace ui
