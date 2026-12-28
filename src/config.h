// User-tunable configuration for the CYD flight radar.
#pragma once

// Radar range presets, refresh presets and units are device settings (src/settings.h),
// chosen on the on-device SETTINGS screen and stored in NVS.

// Clock timezone as a POSIX TZ string. "UTC0" shows UTC.
// UK example: "GMT0BST,M3.5.0/1,M10.5.0"
#define TIMEZONE "UTC0"

// Open ADS-B feed (keyless). adsb.fi asks for a visible credit, shown in the status bar.
// Field names match readsb/airplanes.live, so swapping the base to a mirror is a one-line edit.
#define ADSB_API_BASE "https://opendata.adsb.fi/api/v3"

// Aircraft photo lookup (airport-data.com, keyless). It returns a ~150 px baseline JPEG,
// which TJpg_Decoder can decode (Planespotters thumbnails are progressive JPEGs and will
// not decode here). The photographer credit is drawn on the photo.
#define PHOTO_API_BASE "https://www.airport-data.com/api/ac_thumb.json?m="

// Aircraft photos kept in LittleFS (the data partition is ~900 KB).
#define PHOTO_CACHE_MAX 30

// Setup access point raised for phone provisioning.
#define SETUP_AP_NAME "CYD-Radar"
#define SETUP_AP_PASS nullptr  // open network; set a password (8+ chars) to lock setup mode

// Landscape orientation: 1 or 3. If the picture is upside down, switch and recalibrate touch.
#define DISPLAY_ROTATION 1

// Touch pressure (raw Z) above which a finger counts as "held on screen" during power-on,
// which forces touch recalibration.
#define TOUCH_HOLD_Z 400
