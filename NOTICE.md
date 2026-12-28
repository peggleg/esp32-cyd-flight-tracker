# Notices, licences and credits

## Project code
The firmware source in this repository is released under the MIT License (see `LICENSE`).
The MIT License does not replace the terms of the map data or third-party code below.

## Embedded map data (`src/map_data.bin`)
`src/map_data.bin` is built by `tools/mapgen/build_map_data.py` from several public datasets;
each layer keeps its own source terms.

| Layer | Source | Licence |
| --- | --- | --- |
| Coastlines, country borders, rivers, lakes | Natural Earth 1:50m | Public domain |
| Airports and runways | OurAirports | Public domain |
| Roads (motorway/trunk/primary extract around one local centre) | (c) OpenStreetMap contributors | Open Database Licence (ODbL) 1.0 |
| Towns and cities | GeoNames (cities15000, plus GB places) | Creative Commons Attribution 4.0 (CC BY 4.0) |

The blob contains a derivative database of OpenStreetMap road data, so that data is
distributed under the ODbL 1.0 (https://opendatacommons.org/licenses/odbl/) and must keep the
attribution "(c) OpenStreetMap contributors" (https://www.openstreetmap.org/copyright). If you
redistribute a modified map blob, keep the attribution and share the database under the same
licence. GeoNames data is used under CC BY 4.0 (https://www.geonames.org/).

## Runtime data and services (not stored in this repository)
- Flight positions are fetched at runtime from the adsb.fi open data API. adsb.fi data is for
  personal, non-commercial use at no more than 1 request/second and requires a visible credit
  (shown in the status bar, list title and detail footer).
- Aircraft photos are fetched at runtime from Airport-Data.com and shown with the
  photographer credit; the photos remain (c) their photographers.
  `tools/preview/sample_photo.jpg` is one such thumbnail, included only so the desktop
  preview can render the detail screen.
- This project is not affiliated with adsb.fi, Airport-Data.com, Espressif, or the map data
  providers. All of these are third-party services with no SLA.

## Third-party code
The libraries below are fetched at build time by PlatformIO (see `platformio.ini`) or used by
the desktop preview; they are not vendored in this repository and remain under their own
licences.
- TFT_eSPI - MIT, with Adafruit_GFX (BSD) and Adafruit_ILI9341 (MIT) code
- TJpg_Decoder - TJpgDec by ChaN / BSD-style terms
- WiFiManager - MIT
- ArduinoJson - MIT
- Arduino-ESP32 core 2.0.17 - LGPL-2.1
- `tools/preview/stb_image.h`, `tools/preview/stb_image_write.h` - public domain / MIT (Sean Barrett)
- `tools/preview/font5x7.h` - Adafruit_GFX 5x7 font, BSD

If you redistribute the merged binary `dist/cyd-flight-radar-esp32-024.bin`, ship this NOTICE
(or its credits) with it.
