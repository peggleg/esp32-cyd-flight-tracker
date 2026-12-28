# ESP32 CYD Flight Tracker

Firmware for the ESP32-024 2.4" "Cheap Yellow Display" (CYD). It shows live aircraft around
a home location on a north-up radar with a vector map underneath, and opens a photo and
details for any aircraft you tap. Flight data comes from the free adsb.fi API, photos from
Airport-Data.com and map roads from OpenStreetMap; no accounts or API keys are needed.

| Radar | List | Detail |
| --- | --- | --- |
| ![radar](tools/preview/out_radar.png) | ![list](tools/preview/out_list.png) | ![detail](tools/preview/out_detail_photo.png) |

The screenshots are rendered from the firmware's own UI code by `tools/preview` on a PC
using a stub display driver. The preview font is a blocky 5x7 stand-in, so text is sharper
on the real screen.

## Features

- North-up radar with crosshair, range rings at 20 / 50 / 100 % of the range, compass
  letters, 30 degree ticks outside the ring, and a home marker.
- Vector map layer under the scope: coastlines, country borders, rivers, lakes and town
  labels worldwide, airports with codes and runways drawn to scale. OSM roads for the home
  area are downloaded from Overpass when a location is set up (see [Map data](#map-data)).
- Local time zone from the home coordinates, looked up offline (zone map embedded in the
  firmware), so the clock and its DST changes are right anywhere without an extra service.
- Aircraft icons point along their ground track, with leader lines scaled by ground speed and
  coloured by altitude band: grey on ground, cyan below 5,000 ft, green below 15,000 ft,
  amber below 30,000 ft, pink 30,000 ft and above. A legend sits in the bottom-left corner.
- Up to 28 two-line tags per frame (callsign, then altitude and trend: `2400ft+`, `FL370`,
  `GND`), placed nearest-first with collision avoidance so they do not overlap map labels,
  other tags or the bars.
- Tap a plane icon or its tag to open the detail screen. Tags are tappable across their
  whole box, including when pushed against a screen edge.
- Detail screen: callsign, registration and type; type description and operator when the
  feed provides them; distance and bearing; altitude and vertical rate; hex, ground speed,
  heading and squawk. A photo from Airport-Data.com is shown with the photographer credit,
  or a silhouette when no photo exists.
- Nearest-traffic bar at the bottom of the radar (callsign, distance, bearing, altitude,
  rate), with the same aircraft bracketed on the scope.
- Nearest-first list view, five aircraft per page.
- On-device **SETTINGS** screen: feed refresh (5/10/15/30/60 s), radar distance (5/10/25/50
  in km or miles), units (km or miles), roads (download or update) and WiFi setup.
  Everything is saved in NVS.
- A `km`/`mi` button in the radar top bar switches units in one tap.
- WiFi and home location are set from a phone through the CYD's own access point.
- Touch calibration on first boot; hold a finger on the glass at power-on to redo it.

Distances follow the selected unit. Altitudes stay in feet and speeds and vertical rates in
knots, as is standard in aviation.

## Hardware

- ESP32-024 2.4" CYD: ESP32-WROOM-32, 240x320 SPI panel, XPT2046 resistive touch, 4 MB
  flash, no PSRAM, USB-C, 2.4 GHz WiFi only.
- Most units have an ST7789 panel; some batches use ILI9341. The build defaults to ST7789.
  If the screen stays white after flashing, switch the driver (see
  [Troubleshooting](#troubleshooting)).
- Pin map, set in `platformio.ini`: SCK 14, MOSI 13, MISO 12, CS 15, DC 2, RST none,
  backlight 27, touch CS 33 on the shared SPI bus. Landscape rotation 1.

## Flash a prebuilt image

`dist/cyd-flight-radar-esp32-024.bin` is a merged 4 MB image (bootloader, partition table
and app) for flashing at offset `0x0`. `dist/FLASHING.txt` is a short guide you can send to
someone else with the file.

```bash
esptool.py --chip esp32 --port COM4 write_flash 0x0 dist/cyd-flight-radar-esp32-024.bin
```

The image contains no WiFi credentials or home location. On first boot the display asks for
touch calibration and then opens the setup access point.

## First boot

1. **Touch calibration.** Tap the arrow in each corner as it appears (top-left, bottom-left,
   top-right, bottom-right) and release each one. The calibration is stored in NVS.
2. **WiFi and home location.** The CYD raises an open access point named `CYD-Radar`. Join
   it from a phone and open `http://192.168.4.1` if the captive portal does not appear by
   itself. Choose your 2.4 GHz network, enter the password and your home latitude and
   longitude in decimal degrees (for example `51.4700`, `-0.4500`), then save.
3. The display joins the network as `cyd-radar`, detects the time zone from the coordinates,
   sets the clock over NTP and starts polling. If it cannot connect to the saved network
   within about 15 seconds at boot, it opens the setup access point again.
4. **OSM roads.** With no road cache for the new location, the device downloads motorway,
   trunk and primary roads from Overpass for the selected radar distance (capped at 50 km)
   and shows a progress screen. This usually takes under a minute; dense cities can take
   several minutes. When it finishes (or fails) the radar starts. If the download failed the
   radar runs with the global map layers only and SETTINGS → ROADS retries it.

To change WiFi or home location later, open LIST, tap SETUP, then tap WiFi SETUP twice
(first tap arms it, button turns red and reads `SURE? TAP AGAIN`). The portal and its
instruction screen work the same way as on first boot. If the location changed, the road
cache is downloaded again for the new coordinates.

## Using it

The radar is the start screen. Its top bar shows the clock, WiFi signal bars, aircraft count,
data age, the adsb.fi credit, the unit button and LIST. Data age turns amber and then red
when refreshes are missed; the thresholds scale with the selected refresh interval so a
60 s setting does not sit red all the time.

**LIST** opens the nearest-first list. `< PREV` and `NEXT >` page through it, `SETUP` opens
the settings screen, `< RADAR` returns to the scope. Tapping a row opens that aircraft.

On the detail screen, `< RADAR` returns to the scope and `LIST >` returns to the list page
containing that aircraft. Details update on each feed refresh while the screen is open.

| Setting | Options | Notes |
| --- | --- | --- |
| REFRESH | `5s` `10s` `15s` `30s` `1m` | Feed poll interval. Minimum 5 s (adsb.fi asks for at most 1 request per second) |
| RADAR DISTANCE | `5` `10` `25` `50` | In the active unit, so the same numbers in km or miles. The scope always fills the circle, so a smaller distance zooms in; the feed is only queried inside that radius. `50` is the full default scope |
| UNITS | `Kilometres` `Miles` | Statute miles (1 mi = 1.609 km). Applies to the nearest bar, list, detail and ring labels |
| ROADS | Download / update | Downloads OSM roads for the home coordinates out to the current radar distance, capped at 50 km. The line under the buttons shows the road cache state (radius, way count, size) in amber when an update is recommended |
| WiFi SETUP | CYD-Radar portal | First tap arms, second tap opens the portal to change network and home location |

Every change is written to NVS immediately and survives a reboot. Changing refresh interval,
radar distance or units fetches the feed again straight away. The detected time zone is
shown at the top right of the settings screen.

The road cache is tied to the home location and a radius. Selecting a larger radar distance
later (or a radius in miles that maps beyond the cached km) leaves roads missing beyond the
cached radius; the status line notes this and ROADS fetches the larger extract. Tapping
ROADS always re-downloads for the current location and distance.

| Settings (km) | Settings (miles) |
| --- | --- |
| ![settings](tools/preview/out_settings.png) | ![settings miles](tools/preview/out_settings_miles.png) |

| OSM road download | Radar at 10 mi |
| --- | --- |
| ![roads progress](tools/preview/out_roads_progress.png) | ![radar miles](tools/preview/out_radar_miles.png) |

## Configuration

Compile-time options live in `src/config.h`:

| Define | Default | Purpose |
| --- | --- | --- |
| `ADSB_API_BASE` | adsb.fi v3 | Feed base URL (readsb-style JSON with an `ac` array) |
| `PHOTO_API_BASE` | airport-data.com | Photo lookup base URL (`ac_thumb.json?m=`) |
| `PHOTO_CACHE_MAX` | `20` | Photos kept in the 384 KB LittleFS partition before the cache is cleared |
| `SETUP_AP_NAME` / `SETUP_AP_PASS` | `CYD-Radar` / open | Setup access point name and optional WPA2 password (8+ characters) |
| `DISPLAY_ROTATION` | `1` | 1 or 3; touch calibration is redone after a change |
| `TOUCH_HOLD_Z` | `400` | Raw touch reading that counts as a finger held at power-on (forces recalibration) |

Radar distance, refresh presets and unit conversion are in `src/settings.h`. The time zone
is not configured: it comes from `src/tz_data.bin` for the stored home coordinates (UTC is
the fallback when no zone contains the point, for example mid-ocean).

## Build from source

You need PlatformIO Core and a USB-C data cable. From the repository root:

```bash
pio run -t upload      # build and flash the esp32dev environment
pio device monitor     # serial log at 115200 baud
```

- Platform `espressif32@6.13.0` (Arduino core 2.0.17) is pinned because TFT_eSPI 2.5.43
  does not build against Arduino core 4.x.
- Libraries fetched by PlatformIO: TFT_eSPI, TJpg_Decoder, WiFiManager and ArduinoJson.
- Partition table `partitions.csv` (4 MB flash): 3 MB app, 384 KB LittleFS for the photo
  cache, 512 KB raw `roads` partition for the downloaded road cache, 64 KB coredump.
- `src/map_data.bin` and `src/tz_data.bin` are embedded in the app through
  `board_build.embed_files`. The app uses about 2.85 MB of the 3 MB app partition.
- Upgrading a device from the older 896 KB LittleFS layout is handled in firmware: the photo
  cache is erased once (a LittleFS partition cannot shrink its old superblock) and refills
  on demand. WiFi credentials, location and settings in NVS are kept.
- On Windows, install the CH340 USB-serial driver if no COM port appears. If an upload
  fails, hold BOOT while plugging the board in and try again.

To rebuild the merged image after code changes:

```powershell
pio run -e esp32dev
pio pkg exec -p platformio/tool-esptoolpy -- esptool.py --chip esp32 merge_bin -o dist/cyd-flight-radar-esp32-024.bin --fill-flash-size 4MB `
  0x1000 .pio/build/esp32dev/bootloader.bin `
  0x8000 .pio/build/esp32dev/partitions.bin `
  0xe000 "$env:USERPROFILE/.platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin" `
  0x10000 .pio/build/esp32dev/firmware.bin
```

## Tests and desktop preview

```bash
pio test -e native
```

Fourteen host tests run against the pure logic: haversine distance and bearing, screen
projection, compass points, location validation, feed URL building, parsing a recorded
adsb.fi response (ground vehicles, missing fields, out-of-range and no-position aircraft,
nearest-first ordering), range filtering, altitude bands, hex lookup, the settings presets,
unit conversion and staleness thresholds, the offline time zone lookup (city checks on the
generated blob), the road blob codec/writer (including 4-byte chunk alignment and truncated
stores) and the streaming Overpass parser (fed one byte at a time). The drawing code is not
covered by these tests.

`tools/preview` renders the same `src/ui.cpp` screens to PNGs in `tools/preview/` using a
stub TFT layer, and checks radar tag hit boxes, distance formatting and the time zone lookup
on each run:

```bash
g++ -std=gnu++17 -O1 -I tools/preview -I src -I .pio/libdeps/esp32dev/ArduinoJson/src ^
    tools/preview/preview_main.cpp src/ui.cpp src/mapview.cpp src/geo.cpp src/aircraft.cpp ^
    src/timezone.cpp src/roadcodec.cpp -o tools/preview/preview.exe
tools/preview/preview.exe
```

Run it from the repository root; it reads `src/map_data.bin`, `src/tz_data.bin` and
`tools/preview/sample_photo.jpg`. If `tools/preview/roads_demo.bin` exists (a CYDR road
cache) the preview draws it as the downloaded road layer instead of the embedded sample
roads, which is how the runtime road renderer was checked; the file is not committed.

## Map data

`src/map_data.bin` (1.27 MB) is built by `tools/mapgen/build_map_data.py` (Python 3 standard
library only) and embedded in the firmware:

| Layer | Source | Licence |
| --- | --- | --- |
| Coastlines, country borders, rivers, lakes | Natural Earth 1:50m | Public domain |
| Towns and cities (50,000+ population, plus GB places of 2,000+) | GeoNames | CC BY 4.0 |
| Airports and runways (large/medium with scheduled service, plus small GB/IE fields; runways 1,200 ft+) | OurAirports | Public domain |
| Built-in road sample (`motorway`, `trunk`, `primary` within 56 km of `LOCAL_ROADS_CENTER`) | OpenStreetMap via Overpass | ODbL, (c) OpenStreetMap contributors |

The embedded road sample is a fallback used only when no downloaded road cache exists; it
covers one area in England. For every location the normal road layer comes from the
download described below. The blob is read straight from flash on each radar redraw; each
polyline carries a 0.01 degree bounding box so out-of-range features are skipped, and
segments are clipped to the scope circle.

### OSM road download

Once a location is set up (or from SETTINGS → ROADS), the device queries Overpass:

```
[out:json][timeout:120];
way["highway"~"^(motorway|trunk|primary)$"](around:R,lat,lon);
convert way ::geom=geom(),highway=t["highway"];
out geom qt;
```

`R` is the current radar distance in metres, capped at 50 km. `qt` orders ways spatially so
consecutive ways form small chunks. The response is parsed while it streams (no full
buffer), each way is simplified with Douglas-Peucker (0.28 km) and stored as a compact CYDR
blob (`src/roadcodec.h`) in the 512 KB `roads` partition:

- 48-byte header (magic `CYDR`, centre, radius, counts, total size) and a chunk table of
  16-byte entries (bounding box, offset, length) in the first 8 KB.
- Up to 509 chunks of up to 256 way records: `[class][point count][lat/lon deltas as
  zigzag varints]`. Class 0 is motorway/trunk, class 1 primary.
- The map layer memory-maps the partition and only decodes chunks whose bounding box
  intersects the scope.

Measured sizes with the tag-stripped query: roughly 8 MB of JSON for 50 km around Aylesbury
(207 KB stored for 22k ways) and 17.6 MB for 50 km around London (466 KB stored for 55k
ways); a 40 km fetch from the device read 4.1 MB in 77 s over WiFi. A very dense area that exceeds the partition stops early and is
marked partial. Overpass rate-limits (HTTP 429) when busy; the device shows the error and
you can retry from SETTINGS.

### Time zone data

`src/tz_data.bin` (344 KB) is built by `tools/tzgen/build_tz_data.py`:

- zone boundaries: timezone-boundary-builder, "same since 1970" release (301 zones,
  ODbL, (c) OpenStreetMap contributors), simplified with Douglas-Peucker (1 km) and stored
  as quantized polygon rings with bounding boxes;
- POSIX TZ rules: the trailing TZif footer of each zone in the IANA tz database (from the
  PyPI `tzdata` wheel; public domain).

The firmware finds the zone containing the home coordinates (even-odd point in polygon) and
returns the POSIX rule for `configTzTime`; DST transitions come from that rule. The
downloads are cached in `%TEMP%/tzdata`; rebuild with:

```bash
python tools/tzgen/build_tz_data.py
```

To rebuild the map blob (for another embedded road sample):

```bash
python tools/mapgen/build_map_data.py
```

Edit `LOCAL_ROADS_CENTER` in the script to move the sample; downloads are cached in
`%TEMP%/mapdata`. `--preview <dir>` writes standalone map PNGs for checking the result.

## Repository layout

```
partitions.csv         flash layout: app, LittleFS, roads cache, coredump
src/config.h           compile-time settings
src/settings.h         distance/refresh presets, unit conversion
src/geo.*              distance, bearing, projection (host-tested)
src/aircraft.*         aircraft model and adsb.fi parser (host-tested)
src/source.*           HTTPS GET for the feed
src/photo.*            airport-data.com lookup, thumbnail download, LittleFS cache
src/map.h              embedded map blob accessor
src/map_data.bin       embedded vector map blob (global layers + fallback road sample)
src/mapview.*          map layer and runtime road cache drawing
src/map_blob_esp32.cpp links the map blob into the firmware
src/timezone.*         offline time zone lookup (host-tested)
src/tz_data.bin        embedded time zone lookup blob
src/tz_blob_esp32.cpp  links the time zone blob into the firmware
src/overpass.*         streaming Overpass JSON parser (host-tested)
src/roadcodec.*        CYDR road blob writer/reader and simplification (host-tested)
src/roads.*            Overpass fetch, flash partition storage and mmap
src/provisioning.*     WiFiManager portal, NVS location and settings
src/ui.*               screen drawing
src/main.cpp           state machine, polling, touch, views
test/test_logic/       host tests
tools/mapgen/          map blob builder
tools/tzgen/           time zone blob builder
tools/preview/         desktop renderer for screenshots
dist/                  merged flash image and flashing notes
```

## How it works

- **Feed:** `https://opendata.adsb.fi/api/v3/lat/{lat}/lon/{lon}/dist/{nm}`, polled at the
  selected refresh interval with the scope radius rounded up to whole nautical miles. HTTPS
  uses `setInsecure()` (public read-only data, so no CA bundle is shipped). A filtered
  ArduinoJson document is parsed into at most 120 aircraft inside the range, sorted nearest
  first. HTTP 429 backs off for 60 s; other failures back off 10, 20, 30 s and so on, capped
  at 60 s and never faster than the refresh setting.
- **Photos:** lookup at `https://www.airport-data.com/api/ac_thumb.json?m={hex}` returns a
  JSON document with an image URL and photographer. The thumbnail (about 150x100 baseline
  JPEG) is validated, cached as `/<hex>.jpg` and `/<hex>.txt` in LittleFS, and drawn 1:1
  above the credit strip with half-scale decoding for oversized images. When the cache
  reaches 20 photos or runs low on space it is cleared and refilled. A missing photo (404)
  shows the silhouette placeholder.
- **Time zone:** `src/tz_data.bin` holds 301 zones as bounding-boxed polygon rings
  (0.001 degree integer coordinates, delta varints). Lookup filters by zone and ring
  bounding boxes, runs even-odd ray casting on the candidate rings and returns the zone's
  IANA name and POSIX rule; the settings header shows the zone name.
- **Roads:** the road cache is a 512 KB raw partition. Downloading unmaps it, erases it and
  streams the Overpass response through `OverpassParser` into a `roads::Writer` (way
  simplification and encoding in `roadcodec.cpp`, flash writes aligned to 4 bytes). The
  header is written last, so an interrupted download leaves no valid cache. At boot (or
  after a WiFi/location change) a cache that does not cover the stored location is fetched
  automatically; the radar starts afterwards either way.
- **Memory:** classic ESP32 with no PSRAM. Static RAM is about 52 KB of 320 KB; the rest of
  the work is heap: feed parse, TLS sessions, photo decode, the road parser and writer
  during a download, and the photo cache which lives in flash. The app uses about 2.85 MB of
  the 3 MB app partition, including the 1.27 MB map blob and 344 KB time zone blob.

## Troubleshooting

| Symptom | Fix |
| --- | --- |
| White or blank screen | Your batch is likely ILI9341. In `platformio.ini`, replace `-DST7789_DRIVER=1` with `-DILI9341_2_DRIVER=1` and rebuild |
| Colours inverted (white looks black) | In `platformio.ini`, replace `-DTFT_INVERSION_OFF=1` with `-DTFT_INVERSION_ON=1` |
| Red and blue swapped | Add `-DTFT_RGB_ORDER=1` to `build_flags` |
| Picture upside down | Set `DISPLAY_ROTATION` to `3` in `src/config.h`; the next boot asks for touch calibration |
| Taps ignored, or the calibration screen never advances | Your batch may wire the XPT2046 to separate pins (some ESP32-024 reports use 25/32/39) instead of the shared display bus. Stock TFT_eSPI only supports touch on the display bus; that wiring needs a custom touch reader, which this firmware does not include |
| Setup access point does not pop up | Open `http://192.168.4.1` manually; some phones suppress the captive portal prompt |
| WiFi network not listed | It is 5 GHz only; ESP32 needs a 2.4 GHz SSID |
| `age` turns amber or red | Feed unreachable or rate limited; the firmware backs off and keeps the last positions on screen |
| Photo shows the silhouette | No Airport-Data.com photo for that hex (common for ground vehicles and some new airframes), or the device is offline |
| Roads download fails (`HTTP 429`, timeout, could not reach Overpass) | The radar still starts without downloaded roads. Try SETTINGS → ROADS again later; the device needs internet access to overpass-api.de |
| No roads after changing the radar distance or home | Tap SETTINGS → ROADS to fetch the cache for the new location or larger radius |
| Clock shows UTC | The coordinates did not match any zone in the embedded map (mid-ocean) or the blob is missing; rebuild `src/tz_data.bin` with `tools/tzgen/build_tz_data.py` |

## Known limits

- The map is vector only: no satellite imagery or terrain contours. Coastlines, borders,
  rivers, lakes, towns, airports and runways are global; roads are downloaded per home
  location (motorway, trunk and primary only) and kept in flash.
- Road download size and time depend on the area: dense cities can take a few minutes and
  the response is not compressed by Overpass (17.6 MB for 50 km around London). Overpass is
  a shared public service and may reject a request (HTTP 429) or time out.
- The road cache partition holds 512 KB (about 50 km around London). Extremely dense areas
  or a very large radius may stop early; the settings status then shows `(partial)`.
  Changing to a distance whose radius in km is larger than the cached one needs a manual
  ROADS update. A 50 mi scope always gets roads only out to 50 km.
- Time zone lookup uses polygons simplified to about 1 km; a point within roughly 1 km of a
  zone boundary may resolve to the neighbouring zone. Ocean points fall back to UTC.
- Photo cache holds 20 photos in the 384 KB LittleFS partition.
- The feed poll is a synchronous HTTPS request and takes 1-2 s. Touch is not sampled during
  that time, so a tap landing inside a poll is ignored. The first tap on an uncached aircraft
  also pauses 1-2 s while the photo downloads. Road downloads show a progress screen and
  block the radar until they finish.
- At most 120 aircraft are kept per feed update, sorted nearest first.
- One saved WiFi network at a time; change it through the settings screen.
- Touch is read over the shared display SPI bus (see the troubleshooting row above).

## Credits and licence

The firmware code is released under the MIT License; see [`LICENSE`](LICENSE).

Map data keeps its source licences: OpenStreetMap road data under ODbL 1.0, GeoNames under
CC BY 4.0, Natural Earth and OurAirports public domain. Flight positions come from adsb.fi
open data (visible credit shown on screen; personal, non-commercial use at up to 1 request
per second). Photos come from Airport-Data.com and remain the property of their
photographers. The time zone map comes from timezone-boundary-builder (ODbL; (c) OpenStreetMap
contributors) and IANA tzdata (public domain). Build-time libraries keep their own licences.
See [`NOTICE.md`](NOTICE.md) for the full details and credits.
