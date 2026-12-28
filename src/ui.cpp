#include "ui.h"

#include <TJpg_Decoder.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "config.h"
#include "geo.h"
#include "mapview.h"
#include "roads.h"

namespace ui {

namespace {

TFT_eSPI* tft = nullptr;
bool g_miles = false;

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

constexpr uint16_t COL_BG = rgb565(4, 8, 14);
constexpr uint16_t COL_PANEL = rgb565(10, 20, 28);
constexpr uint16_t COL_BAR = rgb565(7, 14, 20);
constexpr uint16_t COL_RING = rgb565(20, 62, 54);
constexpr uint16_t COL_RING_OUT = rgb565(44, 120, 98);
constexpr uint16_t COL_GRID = rgb565(9, 28, 30);
constexpr uint16_t COL_TEXT = rgb565(214, 230, 234);
constexpr uint16_t COL_DIM = rgb565(112, 142, 150);
constexpr uint16_t COL_FAINT = rgb565(76, 106, 114);
constexpr uint16_t COL_ACCENT = rgb565(255, 214, 92);
constexpr uint16_t COL_GOOD = rgb565(96, 220, 140);
constexpr uint16_t COL_WARN = rgb565(255, 176, 64);
constexpr uint16_t COL_BAD = rgb565(255, 96, 96);
constexpr uint16_t COL_LABEL = rgb565(168, 196, 204);
constexpr uint16_t COL_BTN = rgb565(16, 38, 46);
constexpr uint16_t COL_BTN_LINE = rgb565(40, 96, 100);
constexpr uint16_t COL_BTN_DIS = rgb565(10, 22, 28);
constexpr uint16_t COL_BTN_DIS_TXT = rgb565(66, 88, 96);
constexpr uint16_t COL_DANGER = rgb565(130, 42, 32);
constexpr uint16_t COL_DANGER_LINE = rgb565(220, 90, 70);
constexpr uint16_t COL_SILHOUETTE = rgb565(34, 78, 72);
constexpr uint16_t COL_STRIP = rgb565(2, 6, 12);

const uint16_t kBandColors[5] = {
    rgb565(158, 170, 180),  // 0: on ground
    rgb565(86, 204, 255),   // 1: below 5k ft / unknown
    rgb565(96, 232, 128),   // 2: below 15k ft
    rgb565(255, 202, 74),   // 3: below 30k ft
    rgb565(255, 120, 168),  // 4: 30k ft and above
};

constexpr int BAR_Y = 220;

// On-screen boxes of the aircraft tags drawn by drawRadar(), used for tap hit-testing.
struct TagHit {
  int16_t x0, y0, x1, y1;
  char hex[8];
};
std::vector<TagHit> g_tagHits;

// --- text helpers -----------------------------------------------------------

void setFont(uint8_t font) {
  tft->setTextSize(1);
  tft->setTextFont(font);
}

void textTL(const char* s, int x, int y, uint8_t font, uint16_t fg, uint16_t bg = COL_BG) {
  setFont(font);
  tft->setTextDatum(TL_DATUM);
  tft->setTextColor(fg, bg);
  tft->drawString(s, x, y);
}

void textTC(const char* s, int x, int y, uint8_t font, uint16_t fg, uint16_t bg = COL_BG) {
  setFont(font);
  tft->setTextDatum(TC_DATUM);
  tft->setTextColor(fg, bg);
  tft->drawString(s, x, y);
}

void textTR(const char* s, int x, int y, uint8_t font, uint16_t fg, uint16_t bg = COL_BG) {
  setFont(font);
  tft->setTextDatum(TR_DATUM);
  tft->setTextColor(fg, bg);
  tft->drawString(s, x, y);
}

void textMC(const char* s, int x, int y, uint8_t font, uint16_t fg, uint16_t bg = COL_BG) {
  setFont(font);
  tft->setTextDatum(MC_DATUM);
  tft->setTextColor(fg, bg);
  tft->drawString(s, x, y);
}

int textW(const char* s, uint8_t font) {
  setFont(font);
  return tft->textWidth(s);
}

// Draws a single line, truncating characters until it fits maxW pixels.
void drawFitTL(const char* s, int x, int y, uint8_t font, uint16_t fg, uint16_t bg, int maxW) {
  char buf[96];
  snprintf(buf, sizeof(buf), "%s", s);
  setFont(font);
  while (strlen(buf) > 1 && tft->textWidth(buf) > maxW) buf[strlen(buf) - 1] = 0;
  textTL(buf, x, y, font, fg, bg);
}

void drawButton(int x, int y, int w, int h, const char* label, bool enabled = true, bool danger = false) {
  const uint16_t bg = danger ? COL_DANGER : (enabled ? COL_BTN : COL_BTN_DIS);
  const uint16_t fg = enabled ? COL_TEXT : COL_BTN_DIS_TXT;
  tft->fillRoundRect(x, y, w, h, 4, bg);
  if (enabled) tft->drawRoundRect(x, y, w, h, 4, danger ? COL_DANGER_LINE : COL_BTN_LINE);
  textMC(label, x + w / 2, y + h / 2, 2, fg, bg);
}

// Settings chip: the selected option is filled with the accent colour.
void drawChip(int x, int y, int w, int h, const char* label, bool selected) {
  if (selected) {
    tft->fillRoundRect(x, y, w, h, 4, COL_ACCENT);
    textMC(label, x + w / 2, y + h / 2, 2, COL_BG, COL_ACCENT);
  } else {
    drawButton(x, y, w, h, label);
  }
}

void groupDigits(long v, char* out, size_t outLen) {
  char raw[16];
  snprintf(raw, sizeof(raw), "%ld", labs(v));
  const int len = static_cast<int>(strlen(raw));
  size_t j = 0;
  if (v < 0 && outLen > 1) out[j++] = '-';
  for (int i = 0; i < len && j + 1 < outLen; ++i) {
    if (i > 0 && (len - i) % 3 == 0 && j + 1 < outLen) out[j++] = ',';
    out[j++] = raw[i];
  }
  out[j] = 0;
}

// --- flight data formatting ---------------------------------------------------

// Short tag for radar labels: "GND", "2400ft", "FL370" (+ climb / - descent).
void altitudeTag(const radar::Aircraft& a, char* out, size_t outLen) {
  char base[16];
  if (a.onGround) {
    snprintf(base, sizeof(base), "GND");
  } else if (!a.hasAlt) {
    snprintf(base, sizeof(base), "--");
  } else if (a.altFt >= 18000.0f) {
    snprintf(base, sizeof(base), "FL%03d", static_cast<int>(lroundf(a.altFt / 100.0f)));
  } else {
    snprintf(base, sizeof(base), "%dft", static_cast<int>(lroundf(a.altFt / 100.0f) * 100));
  }
  char trend = 0;
  if (!a.onGround && a.hasAlt && a.hasRate) {
    if (a.baroRateFpm >= 300) trend = '+';
    else if (a.baroRateFpm <= -300) trend = '-';
  }
  if (trend) snprintf(out, outLen, "%s%c", base, trend);
  else snprintf(out, outLen, "%s", base);
}

// "24,000 ft", "on ground" or "alt n/a".
void altitudeText(const radar::Aircraft& a, char* out, size_t outLen) {
  if (a.onGround) {
    snprintf(out, outLen, "on ground");
  } else if (!a.hasAlt) {
    snprintf(out, outLen, "alt n/a");
  } else {
    char num[16];
    groupDigits(lroundf(a.altFt), num, sizeof(num));
    snprintf(out, outLen, "%s ft", num);
  }
}

// " +1400" / " -800" when a meaningful vertical rate exists, else "".
void rateText(const radar::Aircraft& a, char* out, size_t outLen) {
  if (!a.onGround && a.hasAlt && a.hasRate && abs(a.baroRateFpm) >= 100) {
    snprintf(out, outLen, " %+d", a.baroRateFpm);
  } else {
    out[0] = 0;
  }
}

// Single-line summary for the bottom "NEAREST" bar: "0.9 km N  2,400 ft +1400".
void nearestDetail(const radar::Aircraft& a, char* out, size_t outLen) {
  char comp[3];
  geo::compassPoint(a.bearingDeg, comp);
  char alt[24];
  altitudeText(a, alt, sizeof(alt));
  char rate[12];
  rateText(a, rate, sizeof(rate));
  char dist[16];
  formatDistance(a.distanceKm, dist, sizeof(dist));
  snprintf(out, outLen, "%s %s  %s%s", dist, comp, alt, rate);
}

// --- small drawings -----------------------------------------------------------

void drawWifiBars(int x, int bottomY, int rssi) {
  int lit = 0;
  if (rssi >= -55) lit = 4;
  else if (rssi >= -67) lit = 3;
  else if (rssi >= -78) lit = 2;
  else if (rssi >= -90) lit = 1;
  const uint16_t col = lit >= 3 ? COL_GOOD : (lit == 2 ? COL_WARN : COL_BAD);
  static const int kBarH[4] = {3, 5, 7, 9};
  for (int i = 0; i < 4; ++i) {
    tft->fillRect(x + i * 3, bottomY - kBarH[i], 2, kBarH[i], i < lit ? col : COL_FAINT);
  }
}

void drawPlaneIcon(int cx, int cy, float trackDeg, uint16_t color) {
  const float rad = trackDeg * 0.0174532925f;
  const float s = sinf(rad);
  const float c = cosf(rad);
  // Local coords: f = forward along track, r = right of track.
  auto px = [&](float f, float r) { return cx + static_cast<int>(lroundf(f * s + r * c)); };
  auto py = [&](float f, float r) { return cy + static_cast<int>(lroundf(-f * c + r * s)); };

  const int noseX = px(6.0f, 0.0f), noseY = py(6.0f, 0.0f);
  const int leftX = px(-4.0f, -4.5f), leftY = py(-4.0f, -4.5f);
  const int rightX = px(-4.0f, 4.5f), rightY = py(-4.0f, 4.5f);
  const int notchX = px(-1.5f, 0.0f), notchY = py(-1.5f, 0.0f);
  tft->fillTriangle(noseX, noseY, leftX, leftY, notchX, notchY, color);
  tft->fillTriangle(noseX, noseY, notchX, notchY, rightX, rightY, color);
}

void drawSilhouette(int cx, int cy, uint16_t col) {
  // Generic airliner, top view, nose up.
  tft->fillRect(cx - 4, cy - 34, 8, 68, col);
  tft->fillTriangle(cx - 4, cy - 33, cx + 4, cy - 33, cx, cy - 46, col);
  tft->fillTriangle(cx - 4, cy + 34, cx + 4, cy + 34, cx, cy + 44, col);
  // Main wings.
  tft->fillTriangle(cx - 4, cy - 10, cx - 72, cy + 14, cx - 64, cy + 23, col);
  tft->fillTriangle(cx - 4, cy - 10, cx - 64, cy + 23, cx - 4, cy + 11, col);
  tft->fillTriangle(cx + 4, cy - 10, cx + 72, cy + 14, cx + 64, cy + 23, col);
  tft->fillTriangle(cx + 4, cy - 10, cx + 64, cy + 23, cx + 4, cy + 11, col);
  // Tailplane.
  tft->fillTriangle(cx - 3, cy + 29, cx - 27, cy + 41, cx - 24, cy + 48, col);
  tft->fillTriangle(cx - 3, cy + 29, cx - 24, cy + 48, cx - 3, cy + 35, col);
  tft->fillTriangle(cx + 3, cy + 29, cx + 27, cy + 41, cx + 24, cy + 48, col);
  tft->fillTriangle(cx + 3, cy + 29, cx + 24, cy + 48, cx + 3, cy + 35, col);
  // Engine nacelles hint.
  tft->fillRect(cx - 30, cy + 6, 5, 12, col);
  tft->fillRect(cx + 25, cy + 6, 5, 12, col);
}

// --- JPEG photo window ------------------------------------------------------

int16_t g_clipX = 0, g_clipY = 0, g_clipW = 0, g_clipH = 0;

bool jpegBlock(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t* bitmap) {
  // Skip any block that would spill outside the photo window.
  if (x >= g_clipX && y >= g_clipY && x + static_cast<int>(w) <= g_clipX + g_clipW &&
      y + static_cast<int>(h) <= g_clipY + g_clipH) {
    tft->pushImage(x, y, w, h, bitmap);
  }
  return true;
}

void drawStatusBar(const char* clock, size_t count, bool haveData, long ageSec, int rssi, uint16_t pollSec) {
  tft->fillRect(0, 0, W, TOP_H, COL_BG);

  char ageTxt[24];
  uint16_t ageCol = COL_DIM;
  if (!haveData) {
    snprintf(ageTxt, sizeof(ageTxt), "age --");
    ageCol = COL_WARN;
  } else {
    const long age = ageSec < 0 ? 0 : ageSec;
    snprintf(ageTxt, sizeof(ageTxt), "age %lds", age);
    const int level = settings::ageLevel(age, pollSec);
    ageCol = level == 0 ? COL_DIM : (level == 1 ? COL_WARN : COL_BAD);
  }

  char cnt[16];
  snprintf(cnt, sizeof(cnt), "%u ac", static_cast<unsigned>(count));

  textTL(clock, 4, 6, 1, COL_TEXT);
  drawWifiBars(40, 13, rssi);
  textTL(cnt, 58, 6, 1, COL_TEXT);
  textTL(ageTxt, 104, 6, 1, ageCol);
  textTL("adsb.fi", 160, 6, 1, COL_FAINT);
  drawButton(UNIT_BTN_X, UNIT_BTN_Y, UNIT_BTN_W, UNIT_BTN_H, g_miles ? "mi" : "km");
  drawButton(LIST_BTN_X, LIST_BTN_Y, LIST_BTN_W, LIST_BTN_H, "LIST");
}

}  // namespace

void begin(TFT_eSPI* display) { tft = display; }

void setMiles(bool miles) { g_miles = miles; }

void formatDistance(float km, char* out, size_t outLen) {
  if (g_miles) snprintf(out, outLen, "%.1f mi", km * settings::kMilesPerKm);
  else snprintf(out, outLen, "%.1f km", km);
}

void drawPortalScreen(const char* apName, const char* ip) {
  tft->fillScreen(COL_BG);
  textTL("WiFi setup", 10, 10, 2, COL_ACCENT);
  tft->drawFastHLine(10, 30, W - 20, COL_RING);
  char line[64];

  textTL("1. On your phone, join Wi-Fi:", 10, 40, 2, COL_TEXT);
  textTL(apName, 22, 60, 2, COL_ACCENT);
  snprintf(line, sizeof(line), "2. Open http://%s", ip);
  textTL(line, 10, 88, 2, COL_TEXT);
  textTL("   (no popup? type it in browser)", 10, 108, 2, COL_DIM);
  textTL("3. Pick your network, enter its", 10, 134, 2, COL_TEXT);
  textTL("   password and home latitude +", 10, 154, 2, COL_TEXT);
  textTL("   longitude, then tap Save.", 10, 174, 2, COL_TEXT);
  textTL("2.4 GHz WiFi only. This screen closes when saved.", 10, 224, 1, COL_FAINT);
}

void drawMessage(const char* title, const char* line1, const char* line2) {
  tft->fillScreen(COL_BG);
  textMC(title, W / 2, 78, 2, COL_ACCENT);
  if (line1) textMC(line1, W / 2, 118, 2, COL_TEXT);
  if (line2) textMC(line2, W / 2, 142, 2, COL_DIM);
}

void drawCalibrationIntro() {
  tft->fillScreen(COL_BG);
  textTC("Touch calibration", W / 2, 36, 2, COL_ACCENT);
  textTC("Tap the arrow in each corner as it", W / 2, 82, 2, COL_TEXT);
  textTC("appears (4 corners, top-left first).", W / 2, 102, 2, COL_TEXT);
  textTC("Touch and release each one.", W / 2, 122, 2, COL_DIM);
  textTC("Hold finger on screen at power-on to redo this.", W / 2, 222, 1, COL_FAINT);
}

void drawRadar(const std::vector<radar::Aircraft>& list, float homeLat, float homeLon, float rangeKm,
               const char* clock, bool haveData, long ageSec, int rssi, uint16_t pollSec) {
  g_tagHits.clear();
  // Only aircraft inside the chosen scope: right after the range setting shrinks, the feed
  // list can still hold aircraft from the previous larger range until the next poll.
  std::vector<const radar::Aircraft*> vis;
  vis.reserve(list.size());
  for (const radar::Aircraft& a : list) {
    if (a.distanceKm <= rangeKm) vis.push_back(&a);
  }
  tft->fillScreen(COL_BG);
  drawStatusBar(clock, vis.size(), haveData, ageSec, rssi, pollSec);

  // Vector map layer inside the scope: coast, borders, rivers, lakes, roads, runways,
  // airports and town labels. Labels placed by the map are reserved for aircraft tags.
  // The altitude legend corner is reserved up front so map labels stay out of it.
  std::vector<mapview::Box> mapBoxes;
  mapBoxes.push_back(mapview::Box{0, 165, 58, static_cast<int16_t>(BAR_Y)});
  const uint8_t* roadBlob = roads::blob();
  mapview::drawRadarMap(*tft, homeLat, homeLon, rangeKm, RADAR_CX, RADAR_CY, RADAR_R, mapBoxes, roadBlob,
                        roadBlob ? roads::blobSize() : 0);

  // Crosshair and range rings (20 %, 50 %, 100 % of the chosen radar distance).
  tft->drawFastVLine(RADAR_CX, RADAR_CY - RADAR_R + 2, 2 * RADAR_R - 4, COL_GRID);
  tft->drawFastHLine(RADAR_CX - RADAR_R + 2, RADAR_CY, 2 * RADAR_R - 4, COL_GRID);
  tft->drawCircle(RADAR_CX, RADAR_CY, RADAR_R, COL_RING_OUT);
  tft->drawCircle(RADAR_CX, RADAR_CY, static_cast<int>(lroundf(RADAR_R * 0.2f)), COL_RING);
  tft->drawCircle(RADAR_CX, RADAR_CY, static_cast<int>(lroundf(RADAR_R * 0.5f)), COL_RING);

  // 30-degree ticks outside the outer ring (cardinals carry letters instead).
  for (int deg = 30; deg < 360; deg += 30) {
    if (deg % 90 == 0) continue;
    const float a = deg * 0.0174532925f;
    const float dx = sinf(a), dy = -cosf(a);
    tft->drawLine(RADAR_CX + static_cast<int>(lroundf(dx * (RADAR_R + 1.5f))),
                  RADAR_CY + static_cast<int>(lroundf(dy * (RADAR_R + 1.5f))),
                  RADAR_CX + static_cast<int>(lroundf(dx * (RADAR_R + 4.5f))),
                  RADAR_CY + static_cast<int>(lroundf(dy * (RADAR_R + 4.5f))), COL_RING_OUT);
  }

  // Ring distance labels along the north-east diagonal, in the active unit (the outer one
  // carries the unit suffix). Values like 2.5 / 12.5 keep one decimal.
  const float rangeUnit = g_miles ? rangeKm * settings::kMilesPerKm : rangeKm;
  const char* unitSuffix = g_miles ? " mi" : " km";
  const float kRingFracs[3] = {0.5f, 0.2f, 1.0f};
  for (int i = 0; i < 3; ++i) {
    const float rr = RADAR_R * kRingFracs[i];
    const int lx = RADAR_CX + static_cast<int>(lroundf(rr * 0.7071f)) + 3;
    const int ly = RADAR_CY - static_cast<int>(lroundf(rr * 0.7071f)) - 9;
    const float d = rangeUnit * kRingFracs[i];
    const char* suffix = (i == 2) ? unitSuffix : "";
    char txt[16];
    if (fabsf(d - lroundf(d)) < 0.05f) snprintf(txt, sizeof(txt), "%ld%s", lroundf(d), suffix);
    else snprintf(txt, sizeof(txt), "%.1f%s", d, suffix);
    textTL(txt, lx, ly, 1, COL_DIM, COL_BG);
  }

  // Compass letters just inside the outer ring.
  textMC("N", RADAR_CX, RADAR_CY - RADAR_R + 9, 1, COL_DIM, COL_BG);
  textMC("E", RADAR_CX + RADAR_R - 8, RADAR_CY, 1, COL_DIM, COL_BG);
  textMC("S", RADAR_CX, RADAR_CY + RADAR_R - 9, 1, COL_DIM, COL_BG);
  textMC("W", RADAR_CX - RADAR_R + 8, RADAR_CY, 1, COL_DIM, COL_BG);

  // Home marker.
  tft->drawCircle(RADAR_CX, RADAR_CY, 4, COL_TEXT);
  tft->fillCircle(RADAR_CX, RADAR_CY, 1, COL_TEXT);

  // Altitude colour legend in the free bottom-left corner.
  static const char* const kLegend[5] = {"GND", "<5k", "5-15k", "15-30k", "30k+"};
  for (int i = 0; i < 5; ++i) {
    const int y = 168 + i * 9;
    tft->fillRect(4, y + 1, 5, 5, kBandColors[i]);
    textTL(kLegend[i], 12, y, 1, COL_DIM, COL_BG);
  }

  // Screen positions for every aircraft in range.
  struct Box { int x0, y0, x1, y1; };
  auto overlaps = [](const Box& a, const Box& b) {
    return a.x0 <= b.x1 && b.x0 <= a.x1 && a.y0 <= b.y1 && b.y0 <= a.y1;
  };
  std::vector<Box> taken;
  for (const mapview::Box& mb : mapBoxes) taken.push_back(Box{mb.x0, mb.y0, mb.x1, mb.y1});
  std::vector<int> sx(vis.size()), sy(vis.size());
  for (size_t i = 0; i < vis.size(); ++i) {
    const geo::Point p = geo::projectKm(vis[i]->lat, vis[i]->lon, homeLat, homeLon, rangeKm, RADAR_R);
    sx[i] = RADAR_CX + static_cast<int>(lroundf(p.x));
    sy[i] = RADAR_CY + static_cast<int>(lroundf(p.y));
    taken.push_back(Box{sx[i] - 6, sy[i] - 6, sx[i] + 6, sy[i] + 6});
  }

  // Velocity leader lines (length grows with ground speed), then the plane icons.
  for (size_t i = 0; i < vis.size(); ++i) {
    const radar::Aircraft& a = *vis[i];
    if (a.onGround || a.gsKt <= 20.0f) continue;
    const uint16_t col = kBandColors[radar::altitudeBand(a.onGround, a.hasAlt, a.altFt)];
    const float rad = a.trackDeg * 0.0174532925f;
    const float fx = sinf(rad), fy = -cosf(rad);
    float len = 3.0f + a.gsKt * 0.014f;
    if (len > 12.0f) len = 12.0f;
    // Keep the leader inside the outer ring (never draw over the status/bottom bars).
    const float dx = static_cast<float>(sx[i] - RADAR_CX), dy = static_cast<float>(sy[i] - RADAR_CY);
    const float avail = RADAR_R - 1.5f - sqrtf(dx * dx + dy * dy) - 6.5f;
    if (avail < 2.0f) continue;
    if (len > avail) len = avail;
    tft->drawLine(sx[i] + static_cast<int>(lroundf(fx * 6.5f)), sy[i] + static_cast<int>(lroundf(fy * 6.5f)),
                  sx[i] + static_cast<int>(lroundf(fx * (6.5f + len))),
                  sy[i] + static_cast<int>(lroundf(fy * (6.5f + len))), col);
  }
  for (size_t i = 0; i < vis.size(); ++i) {
    const radar::Aircraft& a = *vis[i];
    const uint16_t col = kBandColors[radar::altitudeBand(a.onGround, a.hasAlt, a.altFt)];
    if (a.onGround) tft->fillRect(sx[i] - 2, sy[i] - 2, 5, 5, col);
    else drawPlaneIcon(sx[i], sy[i], a.trackDeg, col);
  }

  // Highlight the nearest aircraft (the one named in the bottom bar).
  if (!vis.empty()) {
    const int hx = sx[0], hy = sy[0], half = 9, leg = 5;
    for (int ix = -1; ix <= 1; ix += 2) {
      for (int iy = -1; iy <= 1; iy += 2) {
        const int cx = hx + ix * half, cy = hy + iy * half;
        tft->drawFastHLine(ix > 0 ? cx - leg + 1 : cx, cy, leg, COL_ACCENT);
        tft->drawFastVLine(cx, iy > 0 ? cy - leg + 1 : cy, leg, COL_ACCENT);
      }
    }
  }

  // Two-line tags (callsign + altitude/trend) with collision avoidance, nearest first.
  int placed = 0;
  for (size_t i = 0; i < vis.size() && placed < 28; ++i) {
    const radar::Aircraft& a = *vis[i];
    char alt[16];
    altitudeTag(a, alt, sizeof(alt));
    const int w1 = textW(a.callsign, 1), w2 = textW(alt, 1);
    const int w = (w1 > w2 ? w1 : w2) + 2;
    const int h = 17;
    const int candX[10] = {sx[i] + 8,     sx[i] - 8 - w, sx[i] + 4,     sx[i] + 4,     sx[i] - 4 - w,
                           sx[i] - 4 - w, sx[i] + 8,     sx[i] - 8 - w, sx[i] + 8,     sx[i] - 8 - w};
    const int candY[10] = {sy[i] - 9,     sy[i] - 9,     sy[i] - 8 - h, sy[i] + 8,     sy[i] - 8 - h,
                           sy[i] + 8,     sy[i] - 8 - h, sy[i] - 8 - h, sy[i] + 8,     sy[i] + 8};
    bool ok = false;
    Box chosen{};
    for (int c = 0; c < 10 && !ok; ++c) {
      int x = candX[c], y = candY[c];
      if (x < 2) x = 2;
      if (x + w > W - 2) x = W - 2 - w;
      if (y < TOP_H + 2) y = TOP_H + 2;
      if (y + h > BAR_Y - 3) y = BAR_Y - 3 - h;
      const Box b{x - 1, y - 1, x + w, y + h};
      bool clash = false;
      for (const Box& t : taken) {
        if (overlaps(b, t)) {
          clash = true;
          break;
        }
      }
      if (!clash) {
        chosen = b;
        ok = true;
      }
    }
    if (!ok) continue;
    taken.push_back(chosen);
    placed++;
    TagHit tagHit{};
    tagHit.x0 = static_cast<int16_t>(chosen.x0);
    tagHit.y0 = static_cast<int16_t>(chosen.y0);
    tagHit.x1 = static_cast<int16_t>(chosen.x1);
    tagHit.y1 = static_cast<int16_t>(chosen.y1);
    std::strncpy(tagHit.hex, a.hex, sizeof(tagHit.hex) - 1);
    g_tagHits.push_back(tagHit);
    const int tx = chosen.x0 + 1, ty = chosen.y0 + 1;
    const uint16_t band = kBandColors[radar::altitudeBand(a.onGround, a.hasAlt, a.altFt)];
    textTL(a.callsign, tx, ty, 1, i == 0 ? COL_ACCENT : COL_LABEL, COL_BG);
    textTL(alt, tx, ty + 8, 1, band, COL_BG);
  }

  if (vis.empty() && haveData) {
    textMC("No aircraft in range", RADAR_CX, RADAR_CY + 40, 2, COL_DIM, COL_BG);
  }

  // Bottom bar: nearest traffic summary.
  tft->fillRect(0, BAR_Y, W, H - BAR_Y, COL_BAR);
  tft->drawFastHLine(0, BAR_Y, W, COL_RING);
  if (!haveData) {
    textTL("WAITING FOR FEED", 8, BAR_Y + 6, 2, COL_WARN, COL_BAR);
  } else if (vis.empty()) {
    textTL("NO AIRCRAFT IN RANGE", 8, BAR_Y + 6, 2, COL_DIM, COL_BAR);
  } else {
    const radar::Aircraft& n = *vis[0];
    const uint16_t band = kBandColors[radar::altitudeBand(n.onGround, n.hasAlt, n.altFt)];
    tft->fillRect(5, BAR_Y + 7, 6, 6, band);
    textTL("NEAREST", 15, BAR_Y + 6, 1, COL_DIM, COL_BAR);
    textTL(n.callsign, 64, BAR_Y + 2, 2, COL_ACCENT, COL_BAR);
    char info[64];
    nearestDetail(n, info, sizeof(info));
    const int ix = 64 + textW(n.callsign, 2) + 8;
    drawFitTL(info, ix, BAR_Y + 6, 1, COL_TEXT, COL_BAR, W - 48 - ix);
    textTR("(c)OSM", W - 4, BAR_Y + 6, 1, COL_FAINT, COL_BAR);
  }
}

void drawList(const std::vector<radar::Aircraft>& list, int page) {
  tft->fillScreen(COL_BG);
  drawButton(LIST_BACK_X, LIST_BACK_Y, LIST_BACK_W, LIST_BACK_H, "< RADAR");
  drawButton(LIST_SETUP_X, LIST_SETUP_Y, LIST_SETUP_W, LIST_SETUP_H, "SETUP");
  textTC("NEAREST | adsb.fi", W / 2, 4, 2, COL_ACCENT);

  const int total = static_cast<int>(list.size());
  const int start = page * ROWS_PER_PAGE;

  if (total == 0) {
    textMC("No aircraft in range", W / 2, 104, 2, COL_DIM);
  }

  for (int i = 0; i < ROWS_PER_PAGE && start + i < total; ++i) {
    const radar::Aircraft& a = list[start + i];
    const int y = ROW_Y0 + i * ROW_H;
    const uint16_t band = kBandColors[radar::altitudeBand(a.onGround, a.hasAlt, a.altFt)];

    // Heading dart coloured by altitude band on the left of each row.
    if (a.onGround) {
      tft->fillRect(13, y + 9, 5, 5, band);
    } else {
      drawPlaneIcon(15, y + 11, a.trackDeg, band);
    }

    textTL(a.callsign, 26, y + 2, 2, COL_TEXT);

    char sub[24];
    if (a.type[0] && a.reg[0]) {
      snprintf(sub, sizeof(sub), "%s %s", a.type, a.reg);
    } else if (a.type[0]) {
      snprintf(sub, sizeof(sub), "%s", a.type);
    } else {
      snprintf(sub, sizeof(sub), "%s", a.reg);
    }
    textTL(sub, 26, y + 21, 1, COL_DIM);

    char dist[16];
    formatDistance(a.distanceKm, dist, sizeof(dist));
    textTR(dist, W - 8, y + 2, 2, COL_TEXT);

    char alt[24], rate[12];
    altitudeText(a, alt, sizeof(alt));
    rateText(a, rate, sizeof(rate));
    char altLine[40];
    snprintf(altLine, sizeof(altLine), "%s%s", alt, rate);
    textTR(altLine, W - 8, y + 21, 1, COL_DIM);

    tft->drawFastHLine(8, y + ROW_H - 1, W - 16, COL_PANEL);
  }

  const int pages = total == 0 ? 1 : (total + ROWS_PER_PAGE - 1) / ROWS_PER_PAGE;
  drawButton(PAGE_PREV_X, PAGE_BTN_Y, PAGE_BTN_W, PAGE_BTN_H, "< PREV", page > 0);
  drawButton(PAGE_NEXT_X, PAGE_BTN_Y, PAGE_BTN_W, PAGE_BTN_H, "NEXT >", page + 1 < pages);
  char pg[16];
  snprintf(pg, sizeof(pg), "%d/%d", page + 1, pages);
  textMC(pg, W / 2, PAGE_BTN_Y + PAGE_BTN_H / 2, 2, COL_DIM);
}

void drawSettings(const settings::Values& values, bool wifiArmed, const char* tzName, const char* roadsLine,
                  bool roadsWarn) {
  tft->fillScreen(COL_BG);
  drawButton(SET_BACK_X, SET_BACK_Y, SET_BACK_W, SET_BACK_H, "< LIST");
  textTC("SETTINGS", W / 2, 4, 2, COL_ACCENT);
  if (tzName && *tzName) {
    // Detected time zone, top right, trimmed to fit between the title and the edge.
    char tz[40];
    snprintf(tz, sizeof(tz), "%s", tzName);
    setFont(1);
    while (strlen(tz) > 1 && tft->textWidth(tz) > 112) tz[strlen(tz) - 1] = 0;
    textTR(tz, W - 4, 6, 1, COL_FAINT);
  }

  // Feed refresh interval.
  textTL("REFRESH", SET_CHIP_X0, 31, 1, COL_DIM);
  static const char* const kRefreshLabels[settings::kRefreshPresetCount] = {"5s", "10s", "15s", "30s", "1m"};
  for (int i = 0; i < settings::kRefreshPresetCount; ++i) {
    drawChip(SET_CHIP_X0 + i * SET_REFRESH_STEP, SET_REFRESH_Y, SET_REFRESH_W, SET_CHIP_H, kRefreshLabels[i],
             i == values.refreshIdx);
  }

  // Radar distance presets, in the active unit (the feed query, map and scope follow it).
  char hdr[28];
  snprintf(hdr, sizeof(hdr), "RADAR DISTANCE (%s)", g_miles ? "mi" : "km");
  textTL(hdr, SET_CHIP_X0, 73, 1, COL_DIM);
  for (int i = 0; i < settings::kRangePresetCount; ++i) {
    char label[8];
    snprintf(label, sizeof(label), "%d", settings::kRangePresets[i]);
    drawChip(SET_CHIP_X0 + i * SET_RANGE_STEP, SET_RANGE_Y, SET_RANGE_W, SET_CHIP_H, label, i == values.rangeIdx);
  }

  // Units used by every distance readout on the radar, list and detail screens.
  textTL("UNITS", SET_CHIP_X0, 115, 1, COL_DIM);
  drawChip(SET_CHIP_X0, SET_UNITS_Y, SET_UNIT_W, SET_CHIP_H, "Kilometres", !g_miles);
  drawChip(SET_CHIP_X0 + SET_UNIT_STEP, SET_UNITS_Y, SET_UNIT_W, SET_CHIP_H, "Miles", g_miles);

  // OSM road cache (download from Overpass) and WiFi + home location (CYD-Radar portal).
  drawButton(SET_ROADS_X, SET_ROADS_Y, SET_ROADS_W, SET_ROADS_H, "ROADS");
  drawButton(SET_WIFI_X, SET_WIFI_Y, SET_WIFI_W, SET_WIFI_H, wifiArmed ? "SURE? TAP AGAIN" : "WiFi SETUP", true,
             wifiArmed);
  textTL(roadsLine ? roadsLine : "", SET_CHIP_X0, 196, 1, roadsWarn ? COL_WARN : COL_DIM);
  textTL("ROADS fetches OSM roads for the home area.", SET_CHIP_X0, 210, 1, COL_FAINT);
  textTL("WiFi opens the CYD-Radar setup portal.", SET_CHIP_X0, 222, 1, COL_FAINT);
}

void drawRoadsProgress(float homeLat, float homeLon, float rangeKm, uint32_t bytesRead, uint32_t ways,
                       uint32_t elapsedSec) {
  tft->fillScreen(COL_BG);
  textTL("OSM ROADS", 10, 12, 2, COL_ACCENT);
  textTL("Downloading from Overpass", 10, 38, 2, COL_TEXT);
  char line[64];
  snprintf(line, sizeof(line), "Home %.3f, %.3f  |  up to %g km", static_cast<double>(homeLat),
           static_cast<double>(homeLon), static_cast<double>(rangeKm));
  textTL(line, 10, 62, 1, COL_DIM);

  // Indeterminate bar: Overpass streams the response without a total size.
  const int bx = 10, by = 82, bw = W - 20, bh = 12;
  tft->drawRoundRect(bx, by, bw, bh, 4, COL_BTN_LINE);
  const int segW = 72;
  const int span = bw - segW - 4;
  const int cyc = static_cast<int>(((ways * 3u + bytesRead / 256u + elapsedSec * 29u) % static_cast<uint32_t>(2 * span)));
  const int phase = cyc > span ? 2 * span - cyc : cyc;
  tft->fillRoundRect(bx + 2 + phase, by + 2, segW, bh - 4, 2, COL_ACCENT);

  char waysTxt[16];
  groupDigits(static_cast<long>(ways), waysTxt, sizeof(waysTxt));
  char stats[72];
  if (bytesRead >= 1024u * 1024u) {
    snprintf(stats, sizeof(stats), "%.1f MB  |  %s ways  |  %lu s", bytesRead / 1048576.0, waysTxt,
             static_cast<unsigned long>(elapsedSec));
  } else {
    snprintf(stats, sizeof(stats), "%lu KB  |  %s ways  |  %lu s", static_cast<unsigned long>(bytesRead / 1024u),
             waysTxt, static_cast<unsigned long>(elapsedSec));
  }
  textTC(stats, W / 2, 108, 2, COL_TEXT);

  textTL("motorway, trunk and primary roads", 10, 142, 1, COL_DIM);
  textTL("(c) OpenStreetMap contributors, ODbL", 10, 154, 1, COL_FAINT);
  textTL("Stored on the device for this home location.", 10, 180, 1, COL_FAINT);
  textTL("The radar starts when the download finishes.", 10, 192, 1, COL_FAINT);
  textTL("Dense cities can take a few minutes.", 10, 216, 1, COL_WARN);
}

void drawDetail(const radar::Aircraft& a, bool photoCached) {
  tft->fillScreen(COL_BG);
  drawPhotoPlaceholder(a, photoCached ? nullptr : "loading photo...");
  drawDetailText(a);
  drawButton(DETAIL_BACK_X, DETAIL_BACK_Y, DETAIL_BACK_W, DETAIL_BACK_H, "< RADAR");
  drawButton(DETAIL_LIST_X, DETAIL_LIST_Y, DETAIL_LIST_W, DETAIL_LIST_H, "LIST >");
  textTC("adsb.fi | (c) OpenStreetMap contributors, GeoNames", W / 2, 231, 1, COL_FAINT);
}

void drawDetailText(const radar::Aircraft& a) {
  const int clearY = PHOTO_Y + PHOTO_H + 1;
  tft->fillRect(0, clearY, W, DETAIL_BACK_Y - clearY, COL_BG);

  char l1[48];
  int n = snprintf(l1, sizeof(l1), "%s", a.callsign);
  if (a.reg[0] && n < static_cast<int>(sizeof(l1))) n += snprintf(l1 + n, sizeof(l1) - n, " | %s", a.reg);
  if (a.type[0] && n < static_cast<int>(sizeof(l1))) n += snprintf(l1 + n, sizeof(l1) - n, " | %s", a.type);
  drawFitTL(l1, 6, 135, 2, COL_ACCENT, COL_BG, W - 12);

  // Subtitle: aircraft type description + operator when the feed carries them.
  char sub[64] = "";
  if (a.desc[0] && a.ownOp[0]) snprintf(sub, sizeof(sub), "%s | %s", a.desc, a.ownOp);
  else if (a.desc[0]) snprintf(sub, sizeof(sub), "%s", a.desc);
  else if (a.ownOp[0]) snprintf(sub, sizeof(sub), "%s", a.ownOp);
  if (sub[0]) drawFitTL(sub, 6, 152, 1, COL_DIM, COL_BG, W - 12);

  char comp[3];
  geo::compassPoint(a.bearingDeg, comp);
  char dist[16];
  formatDistance(a.distanceKm, dist, sizeof(dist));
  char l2[64];
  if (a.onGround) {
    snprintf(l2, sizeof(l2), "%s %s | on ground", dist, comp);
  } else if (!a.hasAlt) {
    snprintf(l2, sizeof(l2), "%s %s | alt n/a", dist, comp);
  } else {
    char num[16];
    groupDigits(lroundf(a.altFt), num, sizeof(num));
    char rate[20] = "";
    if (a.hasRate && abs(a.baroRateFpm) >= 100) snprintf(rate, sizeof(rate), " %+d fpm", a.baroRateFpm);
    snprintf(l2, sizeof(l2), "%s %s | %s ft%s", dist, comp, num, rate);
  }
  drawFitTL(l2, 6, 162, 2, COL_TEXT, COL_BG, W - 12);

  char hexUp[12];
  snprintf(hexUp, sizeof(hexUp), "%s", a.hex);
  for (char* p = hexUp; *p; ++p) {
    if (*p >= 'a' && *p <= 'z') *p = static_cast<char>(*p - 'a' + 'A');
  }
  const int hdg = ((static_cast<int>(lroundf(a.trackDeg)) % 360) + 360) % 360;
  char l3[64];
  n = snprintf(l3, sizeof(l3), "%s | GS %d kt | HDG %03d", hexUp, static_cast<int>(lroundf(a.gsKt)), hdg);
  if (a.squawk[0] && n < static_cast<int>(sizeof(l3))) {
    snprintf(l3 + n, sizeof(l3) - n, " | SQ %s", a.squawk);
  }
  drawFitTL(l3, 6, 180, 2, COL_TEXT, COL_BG, W - 12);
}

void drawPhotoPlaceholder(const radar::Aircraft& a, const char* note) {
  (void)a;
  tft->fillRect(PHOTO_X, PHOTO_Y, PHOTO_W, PHOTO_H, COL_PANEL);
  drawSilhouette(160, 62, COL_SILHOUETTE);
  if (note) {
    const int y0 = PHOTO_Y + PHOTO_H - 17;
    tft->fillRect(PHOTO_X, y0, PHOTO_W, 17, COL_STRIP);
    textTC(note, PHOTO_X + PHOTO_W / 2, y0 + 3, 1, COL_DIM, COL_STRIP);
  }
}

void drawPhotoCredit(const char* photographer) {
  const int y0 = PHOTO_Y + PHOTO_H - 17;
  tft->fillRect(PHOTO_X, y0, PHOTO_W, 17, COL_STRIP);
  char line1[48];
  snprintf(line1, sizeof(line1), "(c) %s", (photographer && *photographer) ? photographer : "unknown");
  drawFitTL(line1, PHOTO_X + 3, y0 + 1, 1, COL_TEXT, COL_STRIP, PHOTO_W - 6);
  textTL("airport-data.com", PHOTO_X + 3, y0 + 9, 1, COL_DIM, COL_STRIP);
}

bool drawPhoto(const std::vector<uint8_t>& jpg, const char* photographer) {
  if (jpg.empty() || !tft) return false;

  uint16_t iw = 0, ih = 0;
  TJpgDec.setSwapBytes(false);
  TJpgDec.setJpgScale(1);
  if (TJpgDec.getJpgSize(&iw, &ih, jpg.data(), static_cast<uint32_t>(jpg.size())) != JDR_OK || iw == 0 || ih == 0) {
    return false;
  }

  // Keep the photo above the 17 px credit strip. Thumbnails vary in size (airport-data
  // returns about 150x100; some are a little taller), so centre them in the free area and
  // fall back to half-scale decoding for anything too big.
  const int areaH = PHOTO_H - 17;
  uint16_t dw = iw, dh = ih;
  if (iw > PHOTO_W || ih > areaH) {
    TJpgDec.setJpgScale(2);
    dw = static_cast<uint16_t>((iw + 1) / 2);
    dh = static_cast<uint16_t>((ih + 1) / 2);
  }

  tft->fillRect(PHOTO_X, PHOTO_Y, PHOTO_W, PHOTO_H, COL_PANEL);
  const int px = PHOTO_X + (PHOTO_W - static_cast<int>(dw)) / 2;
  const int py = PHOTO_Y + (areaH - static_cast<int>(dh)) / 2;
  g_clipX = PHOTO_X;
  g_clipY = PHOTO_Y;
  g_clipW = PHOTO_W;
  g_clipH = PHOTO_H;

  TJpgDec.setCallback(jpegBlock);
  tft->setSwapBytes(true);  // JPEG blocks are big-endian RGB565
  const JRESULT res = TJpgDec.drawJpg(px, py, jpg.data(), static_cast<uint32_t>(jpg.size()));
  tft->setSwapBytes(false);
  if (res != JDR_OK) return false;

  drawPhotoCredit(photographer);
  return true;
}

bool radarTagAt(int x, int y, char hexOut[8]) {
  for (const TagHit& t : g_tagHits) {
    if (x >= t.x0 && x <= t.x1 && y >= t.y0 && y <= t.y1) {
      std::strncpy(hexOut, t.hex, 7);
      hexOut[7] = 0;
      return true;
    }
  }
  return false;
}

}  // namespace ui
