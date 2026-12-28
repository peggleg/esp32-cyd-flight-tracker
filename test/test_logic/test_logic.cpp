#include <unity.h>

#include <cmath>
#include <cstring>
#include <string>

#include "aircraft.h"
#include "geo.h"
#include "settings.h"

using namespace radar;

namespace {

const float kHomeLat = 51.47f;
const float kHomeLon = -0.45f;

// Trimmed real adsb.fi v3 response (Heathrow, 10 nm), plus extra edge cases.
const char* const kFeed = R"JSON({
 "ac":[
  {"hex":"4ca294","type":"adsb_icao","flight":"EIN836  ","r":"EI-DEN","t":"A320","alt_baro":37000,"alt_geom":37925,"gs":485,"track":99.02,"baro_rate":64,"geom_rate":64,"squawk":"3405","category":"A3","desc":"AIRBUS A-320","ownOp":"Aer Lingus","lat":51.458471,"lon":-0.561905,"seen_pos":0.254,"dst":4.234,"dir":260.7},
  {"hex":"40838d","type":"adsb_icao","flight":"BAW676  ","r":"G-TTSK","t":"A20N","alt_baro":-175,"alt_geom":250,"gs":128,"track":269.55,"baro_rate":64,"squawk":"4726","category":"A3","lat":51.477651,"lon":-0.450363,"seen_pos":3.337},
  {"hex":"425957","type":"adsb_icao","flight":"SQUID32 ","r":"GND","t":"GND","alt_baro":"ground","gs":1.9,"lat":51.475952,"lon":-0.491161,"seen_pos":0.1},
  {"hex":"d00d01","flight":"TEST01","t":"B738","alt_baro":6000,"gs":250,"track":180,"squawk":"7000","category":"A3","lat":51.55,"lon":-0.45},
  {"hex":"a1b2c3","alt_geom":12500,"true_heading":45,"gs":210,"lat":51.40,"lon":-0.45},
  {"hex":"ffffff","flight":"FAR1","alt_baro":33000,"lat":55.0,"lon":0.0,"gs":450,"track":90},
  {"hex":"abc123","flight":"NOPOS","alt_baro":10000,"gs":200}
 ],
 "now":1798268664000,"total":7
})JSON";

void test_distance_and_bearing() {
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, geo::distanceKm(kHomeLat, kHomeLon, kHomeLat, kHomeLon));

  // 1 degree of latitude is ~111.2 km.
  const float north1 = geo::distanceKm(kHomeLat, kHomeLon, kHomeLat + 1.0f, kHomeLon);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 111.2f, north1);

  // Due north / due south bearings.
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, geo::bearingDeg(kHomeLat, kHomeLon, kHomeLat + 0.2f, kHomeLon));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 180.0f, geo::bearingDeg(kHomeLat, kHomeLon, kHomeLat - 0.2f, kHomeLon));

  // Due east along a parallel: initial bearing is close to 90 deg, never above it.
  const float east = geo::bearingDeg(kHomeLat, kHomeLon, kHomeLat, kHomeLon + 0.2f);
  TEST_ASSERT_TRUE(east > 89.0f && east <= 90.0f);
}

void test_projection() {
  const geo::Point home = geo::projectKm(kHomeLat, kHomeLon, kHomeLat, kHomeLon, 50.0f, 100.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, home.x);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, home.y);

  // 10 km north is 1/5 of a 50 km radius, and north is up (negative y).
  const float lat10km = kHomeLat + 10.0f / 110.574f;
  const geo::Point north = geo::projectKm(lat10km, kHomeLon, kHomeLat, kHomeLon, 50.0f, 100.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, north.x);
  TEST_ASSERT_FLOAT_WITHIN(0.05f, -20.0f, north.y);

  // A point 50 km due east lands on the +x edge of the ring.
  const float lonPerKm = 1.0f / (111.320f * cosf(kHomeLat * 0.0174532925f));
  const geo::Point east = geo::projectKm(kHomeLat, kHomeLon + 50.0f * lonPerKm, kHomeLat, kHomeLon, 50.0f, 100.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 100.0f, east.x);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, east.y);
}

void test_compass() {
  char out[3];
  struct Case { float deg; const char* want; };
  const Case cases[] = {{0, "N"}, {22, "N"}, {23, "NE"}, {45, "NE"}, {90, "E"}, {135, "SE"}, {180, "S"},
                        {225, "SW"}, {270, "W"}, {315, "NW"}, {337, "NW"}, {338, "N"}, {360, "N"}, {-10, "N"}};
  for (const Case& c : cases) {
    geo::compassPoint(c.deg, out);
    TEST_ASSERT_EQUAL_STRING(c.want, out);
  }
}

void test_valid_location() {
  TEST_ASSERT_TRUE(geo::validLocation(51.47f, -0.45f));
  TEST_ASSERT_TRUE(geo::validLocation(-33.9f, 151.2f));
  TEST_ASSERT_FALSE(geo::validLocation(0.0f, 0.0f));
  TEST_ASSERT_FALSE(geo::validLocation(90.1f, 0.0f));
  TEST_ASSERT_FALSE(geo::validLocation(0.0f, 180.1f));
  TEST_ASSERT_FALSE(geo::validLocation(NAN, 1.0f));
  TEST_ASSERT_FALSE(geo::validLocation(1.0f, INFINITY));
}

void test_url() {
  char url[160];
  buildAdsbUrl(url, sizeof(url), "https://opendata.adsb.fi/api/v3", 51.47f, -0.45f, 50.0f);
  TEST_ASSERT_EQUAL_STRING("https://opendata.adsb.fi/api/v3/lat/51.4700/lon/-0.4500/dist/27", url);

  buildAdsbUrl(url, sizeof(url), "https://x/v2", 1.0f, 2.0f, 0.1f);
  TEST_ASSERT_EQUAL_STRING("https://x/v2/lat/1.0000/lon/2.0000/dist/1", url);

  buildAdsbUrl(url, sizeof(url), "https://x/v2", 1.0f, 2.0f, 1000.0f);
  TEST_ASSERT_EQUAL_STRING("https://x/v2/lat/1.0000/lon/2.0000/dist/250", url);
}

void test_parse_feed() {
  std::vector<Aircraft> list;
  ParseStats stats;
  TEST_ASSERT_TRUE(parseAdsb(kFeed, strlen(kFeed), kHomeLat, kHomeLon, 50.0f, list, &stats));

  TEST_ASSERT_EQUAL_UINT(7, stats.inFeed);
  TEST_ASSERT_EQUAL_UINT(5, stats.kept);
  TEST_ASSERT_EQUAL_UINT(5, list.size());

  // Nearest-first order: 0.97, 2.93, 7.74, 7.86, 8.85 km.
  TEST_ASSERT_EQUAL_STRING("40838d", list[0].hex);
  TEST_ASSERT_EQUAL_STRING("425957", list[1].hex);
  TEST_ASSERT_EQUAL_STRING("a1b2c3", list[2].hex);
  TEST_ASSERT_EQUAL_STRING("4ca294", list[3].hex);
  TEST_ASSERT_EQUAL_STRING("d00d01", list[4].hex);
  for (size_t i = 1; i < list.size(); ++i) {
    TEST_ASSERT_TRUE(list[i - 1].distanceKm <= list[i].distanceKm);
  }

  // BAW676: full airborne record, padded callsign trimmed.
  const Aircraft& baw = list[0];
  TEST_ASSERT_EQUAL_STRING("BAW676", baw.callsign);
  TEST_ASSERT_EQUAL_STRING("G-TTSK", baw.reg);
  TEST_ASSERT_EQUAL_STRING("A20N", baw.type);
  TEST_ASSERT_EQUAL_STRING("4726", baw.squawk);
  TEST_ASSERT_EQUAL_STRING("A3", baw.category);
  TEST_ASSERT_TRUE(baw.hasAlt);
  TEST_ASSERT_FALSE(baw.onGround);
  TEST_ASSERT_EQUAL_FLOAT(-175.0f, baw.altFt);  // baro wins over geom
  TEST_ASSERT_EQUAL_FLOAT(128.0f, baw.gsKt);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 269.55f, baw.trackDeg);
  TEST_ASSERT_TRUE(baw.hasRate);
  TEST_ASSERT_EQUAL_INT(64, baw.baroRateFpm);
  TEST_ASSERT_FLOAT_WITHIN(0.2f, 0.97f, baw.distanceKm);
  // Almost due north, a hair west: bearing wraps just below 360.
  TEST_ASSERT_TRUE(baw.bearingDeg < 2.0f || baw.bearingDeg > 358.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.2f, 358.3f, baw.bearingDeg);

  // SQUID32: ground vehicle, alt_baro "ground", no track, type "GND" dropped.
  const Aircraft& squid = list[1];
  TEST_ASSERT_EQUAL_STRING("SQUID32", squid.callsign);
  TEST_ASSERT_TRUE(squid.onGround);
  TEST_ASSERT_FALSE(squid.hasAlt);
  TEST_ASSERT_EQUAL_STRING("", squid.type);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, squid.trackDeg);
  TEST_ASSERT_FLOAT_WITHIN(0.2f, 2.93f, squid.distanceKm);

  // a1b2c3: no callsign -> hex fallback, alt_geom + true_heading used, no rate.
  const Aircraft& odd = list[2];
  TEST_ASSERT_EQUAL_STRING("A1B2C3", odd.callsign);
  TEST_ASSERT_EQUAL_STRING("a1b2c3", odd.hex);
  TEST_ASSERT_TRUE(odd.hasAlt);
  TEST_ASSERT_EQUAL_FLOAT(12500.0f, odd.altFt);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 45.0f, odd.trackDeg);
  TEST_ASSERT_FALSE(odd.hasRate);
  TEST_ASSERT_FLOAT_WITHIN(2.0f, 180.0f, odd.bearingDeg);

  // EIN836: cruising aircraft well inside range, with type description + operator.
  const Aircraft& ein = list[3];
  TEST_ASSERT_EQUAL_STRING("EIN836", ein.callsign);
  TEST_ASSERT_EQUAL_STRING("A320", ein.type);
  TEST_ASSERT_EQUAL_STRING("AIRBUS A-320", ein.desc);
  TEST_ASSERT_EQUAL_STRING("Aer Lingus", ein.ownOp);
  TEST_ASSERT_EQUAL_FLOAT(37000.0f, ein.altFt);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 99.02f, ein.trackDeg);
  TEST_ASSERT_FLOAT_WITHIN(3.0f, 260.0f, ein.bearingDeg);

  // Aircraft without desc/ownOp keep empty strings.
  TEST_ASSERT_EQUAL_STRING("", list[0].desc);
  TEST_ASSERT_EQUAL_STRING("", list[0].ownOp);
}

void test_parse_rejects_junk() {
  std::vector<Aircraft> list;
  const char* junk = "not json";
  TEST_ASSERT_FALSE(parseAdsb(junk, strlen(junk), kHomeLat, kHomeLon, 50.0f, list));
  const char* noAc = R"({"now":1,"total":0})";
  TEST_ASSERT_FALSE(parseAdsb(noAc, strlen(noAc), kHomeLat, kHomeLon, 50.0f, list));

  const char* empty = R"({"ac":[]})";
  TEST_ASSERT_TRUE(parseAdsb(empty, strlen(empty), kHomeLat, kHomeLon, 50.0f, list));
  TEST_ASSERT_EQUAL_UINT(0, list.size());

  TEST_ASSERT_FALSE(parseAdsb(nullptr, 0, kHomeLat, kHomeLon, 50.0f, list));
}

void test_range_filter() {
  std::vector<Aircraft> list;
  // With a 5 km range only BAW676 (0.97 km) and SQUID32 (2.93 km) remain.
  TEST_ASSERT_TRUE(parseAdsb(kFeed, strlen(kFeed), kHomeLat, kHomeLon, 5.0f, list));
  TEST_ASSERT_EQUAL_UINT(2, list.size());
  TEST_ASSERT_EQUAL_STRING("40838d", list[0].hex);
  TEST_ASSERT_EQUAL_STRING("425957", list[1].hex);
}

void test_altitude_band() {
  TEST_ASSERT_EQUAL_INT(0, altitudeBand(true, false, 0.0f));
  TEST_ASSERT_EQUAL_INT(1, altitudeBand(false, false, 0.0f));
  TEST_ASSERT_EQUAL_INT(1, altitudeBand(false, true, 4999.0f));
  TEST_ASSERT_EQUAL_INT(2, altitudeBand(false, true, 5000.0f));
  TEST_ASSERT_EQUAL_INT(2, altitudeBand(false, true, 14999.0f));
  TEST_ASSERT_EQUAL_INT(3, altitudeBand(false, true, 15000.0f));
  TEST_ASSERT_EQUAL_INT(3, altitudeBand(false, true, 29999.0f));
  TEST_ASSERT_EQUAL_INT(4, altitudeBand(false, true, 30000.0f));
  TEST_ASSERT_EQUAL_INT(4, altitudeBand(false, true, 45000.0f));
}

void test_find_by_hex() {
  std::vector<Aircraft> list;
  TEST_ASSERT_TRUE(parseAdsb(kFeed, strlen(kFeed), kHomeLat, kHomeLon, 50.0f, list));
  TEST_ASSERT_NOT_NULL(findByHex(list, "a1b2c3"));
  TEST_ASSERT_EQUAL_STRING("A1B2C3", findByHex(list, "a1b2c3")->callsign);
  TEST_ASSERT_NULL(findByHex(list, "ffffff"));
}

void test_settings() {
  settings::Values v;
  // Defaults: km, 5 s refresh, 50 km full scope.
  TEST_ASSERT_FALSE(v.miles);
  TEST_ASSERT_EQUAL_INT(settings::kDefaultRefreshIdx, v.refreshIdx);
  TEST_ASSERT_EQUAL_INT(settings::kDefaultRangeIdx, v.rangeIdx);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 50.0f, settings::rangeKm(v));
  TEST_ASSERT_EQUAL_UINT32(5000, settings::refreshMs(v));

  // Same preset numbers in both units; miles convert to the km scope the feed/map use.
  v.rangeIdx = 1;  // 10
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 10.0f, settings::rangeKm(v));
  v.miles = true;
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 16.09344f, settings::rangeKm(v));
  v.rangeIdx = 3;  // 50 mi
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 80.4672f, settings::rangeKm(v));
  v.refreshIdx = 4;  // 1 min
  TEST_ASSERT_EQUAL_UINT32(60000, settings::refreshMs(v));

  // Out-of-range indices fall back to defaults (corrupt/older NVS).
  v.refreshIdx = 200;
  v.rangeIdx = 9;
  const settings::Values s = settings::sanitize(v);
  TEST_ASSERT_EQUAL_INT(settings::kDefaultRefreshIdx, s.refreshIdx);
  TEST_ASSERT_EQUAL_INT(settings::kDefaultRangeIdx, s.rangeIdx);
  TEST_ASSERT_TRUE(s.miles);

  // Staleness colours scale with the chosen refresh interval.
  TEST_ASSERT_EQUAL_INT(0, settings::ageLevel(10, 5));
  TEST_ASSERT_EQUAL_INT(1, settings::ageLevel(20, 5));
  TEST_ASSERT_EQUAL_INT(2, settings::ageLevel(40, 5));
  TEST_ASSERT_EQUAL_INT(0, settings::ageLevel(60, 60));
  TEST_ASSERT_EQUAL_INT(1, settings::ageLevel(200, 60));
  TEST_ASSERT_EQUAL_INT(2, settings::ageLevel(300, 60));
}

}  // namespace

void setUp(void) {}
void tearDown(void) {}

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_distance_and_bearing);
  RUN_TEST(test_projection);
  RUN_TEST(test_compass);
  RUN_TEST(test_valid_location);
  RUN_TEST(test_url);
  RUN_TEST(test_parse_feed);
  RUN_TEST(test_parse_rejects_junk);
  RUN_TEST(test_range_filter);
  RUN_TEST(test_altitude_band);
  RUN_TEST(test_find_by_hex);
  RUN_TEST(test_settings);
  return UNITY_END();
}
