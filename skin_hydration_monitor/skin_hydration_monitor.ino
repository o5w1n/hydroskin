// ============================================================================
// Skin Hydration Monitoring System — ESP32 DevKit v1 (Arduino IDE)
// Hardware: ESP32 DevKit v1 + Grove GSR v1.2 + BME280 (I2C) + 3.5" SPI ILI9488
//           Touchscreen (XPT2046) + Skin Contact Electrodes
//
// Pipeline:
//   1. Data acquisition      (sensor_processing.h — 10 Hz calibrated ADC + 1 Hz BME280)
//   2. Signal processing     (sensor_processing.h — MA filter, contact, sweat/stability FSM)
//   3. Env. compensation     (environment_compensation.h — EEMCO gates + beta_T/beta_H)
//   4. Hydration calibration (calibration.h + hydration_core.h — Method 0/1/2 + hysteresis)
//   5. Persistent storage    (storage_history.h — NVS 10-record history + weekly trends)
//   6. Touch UI & CSV log    (ui_tft_ili9488.h + Serial 115200 baud CLI)
// ============================================================================

#include <Arduino.h>
#include <time.h>
#include <sys/time.h>

#include "config.h"  // Must precede the USE_* checks below

#if USE_WIFI_NTP
  #include <WiFi.h>
#endif

#if USE_WATCHDOG
  #include <esp_task_wdt.h>
#endif

#include "calibration.h"
#include "environment_compensation.h"
#include "hydration_core.h"
#include "sensor_processing.h"
#include "storage_history.h"
#include "ui_tft_ili9488.h"

// ============================================================================
// Global Subsystem Instances
// ============================================================================
static SensorProcessor gSensor;
static StorageManager  gStorage;
static HydrationUI     gUi;

static uint32_t gLastSampleMs  = 0;
static uint32_t gLastEnvMs     = 0;
static uint32_t gLastUiMs      = 0;
static uint32_t gLastLogMs     = 0;
static bool     gCsvLogEnabled = true;
static bool     gTimeSynced    = false;
static char     gSerialBuf[128];
static uint8_t  gSerialPos     = 0;

// Labels of the result on screen once it is saved. The session counter moves on
// at save time, so the log must keep using these until the next measurement.
static bool            gResultSaved = false;
static SessionMetadata gSavedMeta;

// ============================================================================
// Watchdog Setup (ESP32 Arduino Core 2.x and 3.x compatible)
// ============================================================================
static void initWatchdog() {
#if USE_WATCHDOG
  #if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
    esp_task_wdt_config_t wdtCfg = {};
    wdtCfg.timeout_ms     = WDT_TIMEOUT_SEC * 1000U;
    wdtCfg.idle_core_mask = 0;
    wdtCfg.trigger_panic  = true;
    if (esp_task_wdt_reconfigure(&wdtCfg) == ESP_ERR_INVALID_STATE) {
      esp_task_wdt_init(&wdtCfg);
    }
    esp_task_wdt_add(NULL);
  #else
    esp_task_wdt_init(WDT_TIMEOUT_SEC, true);
    esp_task_wdt_add(NULL);
  #endif
#endif
}

static void feedWatchdog() {
#if USE_WATCHDOG
  esp_task_wdt_reset();
#endif
}

// ============================================================================
// Clock & Wi-Fi Helpers
// ============================================================================
static bool isWifiConnected() {
#if USE_WIFI_NTP
  return WiFi.status() == WL_CONNECTED;
#else
  return false;
#endif
}

static void initWifiAndNtp() {
#if USE_WIFI_NTP
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && (millis() - start) < 5000UL) {
    delay(100);
    feedWatchdog();
  }
  if (WiFi.status() == WL_CONNECTED) {
    configTime(GMT_OFFSET_SEC, DAYLIGHT_OFFSET_SEC, NTP_SERVER);
    struct tm timeinfo;
    if (getLocalTime(&timeinfo, 2500)) {
      gTimeSynced = true;
    }
  }
#endif
}

// Format current date/time string + weekday (0=Mon..6=Sun, or 255 if clock unsynced)
static void getCurrentDateTime(char* outBuf, size_t outLen, uint8_t* outWeekday, uint32_t* outEpoch) {
  time_t nowSec = time(NULL);
  struct tm tmNow;
  if (gTimeSynced && nowSec > 1700000000L && localtime_r(&nowSec, &tmNow) != NULL) {
    snprintf(outBuf, outLen, "%04d-%02d-%02d %02d:%02d",
             tmNow.tm_year + 1900, tmNow.tm_mon + 1, tmNow.tm_mday,
             tmNow.tm_hour, tmNow.tm_min);
    if (outWeekday) *outWeekday = (uint8_t)((tmNow.tm_wday + 6) % 7); // Mon=0..Sun=6
    if (outEpoch)   *outEpoch   = (uint32_t)nowSec;
    return;
  }

  // Fallback before NTP or Serial 't' clock sync: report uptime cleanly
  uint32_t upSec = millis() / 1000UL;
  uint32_t hrs   = (upSec / 3600UL) % 100UL;
  uint32_t mins  = (upSec / 60UL) % 60UL;
  snprintf(outBuf, outLen, "NoSync %02lu:%02lu", (unsigned long)hrs, (unsigned long)mins);
  if (outWeekday) *outWeekday = 255;
  if (outEpoch)   *outEpoch   = upSec;
}

// ============================================================================
// CSV Serial Telemetry (matches Python calibration_pipeline.py schema)
// ============================================================================
static void printCsvHeader() {
  Serial.println(F("ms,state,raw,mv,smoothed_adc,conductance_uS,stable_uS,corrected_uS,score,band,site,participant,session,temp_C,rh_pct,env_status,cal_version"));
}

static void printFloatCsv(float v, uint8_t dec) {
  if (!isnan(v)) Serial.print(v, dec);
}

static void logCsvRow(const SensorSnapshot& s) {
  const SessionMetadata& m = gResultSaved ? gSavedMeta : gStorage.metadata();
  char pBuf[8], sBuf[8];
  snprintf(pBuf, sizeof(pBuf), "P%03u", (unsigned)m.participantNum);
  snprintf(sBuf, sizeof(sBuf), "S%03u", (unsigned)m.sessionNum);

  Serial.print(s.timestampMs);                          Serial.print(',');
  Serial.print(measureStateName(s.state));              Serial.print(',');
  Serial.print(s.rawAdc);                               Serial.print(',');
  Serial.print(s.millivolts, 1);                        Serial.print(',');
  Serial.print(s.smoothedAdc, 2);                       Serial.print(',');
  printFloatCsv(s.conductanceUs, 3);                    Serial.print(',');
  printFloatCsv(s.stableUs, 3);                         Serial.print(',');
  printFloatCsv(s.correctedUs, 3);                      Serial.print(',');
  printFloatCsv(s.score, 2);                            Serial.print(',');
  Serial.print(bandName(s.band));                       Serial.print(',');
  Serial.print(SITE_KEYS[m.siteIdx % SITE_COUNT]);      Serial.print(',');
  Serial.print(pBuf);                                   Serial.print(',');
  Serial.print(sBuf);                                   Serial.print(',');
  printFloatCsv(s.tempC, 2);                            Serial.print(',');
  printFloatCsv(s.rhPct, 2);                            Serial.print(',');
  Serial.print(envStatusName(s.envStatus));             Serial.print(',');
  Serial.println(CAL_VERSION);
}

static void printStatusReport() {
  const SensorSnapshot& s = gSensor.snapshot();
  char dtBuf[20];
  getCurrentDateTime(dtBuf, sizeof(dtBuf), NULL, NULL);
  Serial.println(F("# ---- SYSTEM STATUS ----"));
  Serial.print(F("# Time: "));          Serial.println(dtBuf);
  Serial.print(F("# State: "));         Serial.println(measureStateName(s.state));
  Serial.print(F("# Open-ADC idle: ")); Serial.println(s.idleAdc, 1);
  Serial.print(F("# BME280 ready: "));
  Serial.println(gSensor.isEnvSensorReady() ? "YES"
                 : gSensor.isBmp280Fitted() ? "NO (this is a BMP280, which cannot measure humidity)"
                                            : "NO (not found at 0x76 or 0x77)");
  Serial.print(F("# Temp/RH: "));       printFloatCsv(s.tempC, 2); Serial.print(F(" C / "));
                                        printFloatCsv(s.rhPct, 1); Serial.println(F(" %"));
  Serial.print(F("# Env comp active: ")); Serial.println(CAL_ENV_COMP_ACTIVE ? "YES" : "NO");
  Serial.print(F("# Cal version: "));   Serial.println(CAL_VERSION);
  Serial.print(F("# Saved history: ")); Serial.print(gStorage.count()); Serial.println(F("/10"));
  Serial.println(F("# Commands: r=recal, l=toggle log, h=header, s=status, e=export history"));
  Serial.println(F("#           t YYYY-MM-DD HH:MM:SS | n <note> | g Country,Region,City,Lat,Lon"));
}

// ============================================================================
// Save Current Result into NVS History (newest first, auto-evicts oldest >10)
// ============================================================================
static void saveCurrentResult(uint32_t nowMs) {
  const SensorSnapshot& s = gSensor.snapshot();
  if (s.state != STATE_RESULT || isnan(s.score)) {
    gUi.showToast("No stable result to save", COL_AMBER, nowMs);
    return;
  }

  if (gResultSaved) {
    gUi.showToast("Already saved. Tap REPEAT", COL_AMBER, nowMs);
    return;
  }

  MeasurementRecord rec;
  memset(&rec, 0, sizeof(rec));
  getCurrentDateTime(rec.dateTimeStr, sizeof(rec.dateTimeStr), &rec.weekday, &rec.epoch);

  const SessionMetadata& m = gStorage.metadata();
  const GeoInfo&         g = gStorage.geo();

  rec.score          = s.score;
  rec.band           = s.band;
  rec.stableUs       = s.stableUs;
  rec.correctedUs    = s.correctedUs;
  rec.tempC          = s.tempC;
  rec.rhPct          = s.rhPct;
  rec.skinTempC      = s.skinTempC;
  rec.envStatus      = s.envStatus;
  rec.participantNum = m.participantNum;
  rec.ageGroupIdx    = m.ageGroupIdx;
  rec.siteIdx        = m.siteIdx;
  rec.sessionNum     = m.sessionNum;

  const char* noteTxt = (m.noteIdx == NOTE_PRESET_COUNT - 1 && m.customNote[0] != '\0')
                            ? m.customNote
                            : NOTE_PRESETS[m.noteIdx % NOTE_PRESET_COUNT];
  strncpy(rec.note,       noteTxt,     sizeof(rec.note)       - 1);
  strncpy(rec.country,    g.country,   sizeof(rec.country)    - 1);
  strncpy(rec.region,     g.region,    sizeof(rec.region)     - 1);
  strncpy(rec.city,       g.city,      sizeof(rec.city)       - 1);
  strncpy(rec.calVersion, CAL_VERSION, sizeof(rec.calVersion) - 1);
  rec.latitude  = g.latitude;
  rec.longitude = g.longitude;

  gStorage.addRecord(rec);
  gSavedMeta   = m;
  gResultSaved = true;

  // Auto-increment session counter for next measurement
  SessionMetadata& mutMeta = gStorage.metadata();
  mutMeta.sessionNum = (mutMeta.sessionNum < 999) ? (mutMeta.sessionNum + 1) : 1;
  gStorage.saveMetadata();

  Serial.println(F("# Saved measurement to NVS history."));
  gUi.showToast("Result Saved to History!", COL_GREEN, nowMs);
}

// ============================================================================
// Serial Command Line Handler
// ============================================================================
static void processSerialCommand(const char* cmd, uint32_t nowMs) {
  if (cmd[0] == '\0') return;

  if (strcmp(cmd, "r") == 0) {
    gSensor.startCalibration(nowMs);
    Serial.println(F("# Recalibration started (keep electrodes open)."));
  } else if (strcmp(cmd, "l") == 0) {
    gCsvLogEnabled = !gCsvLogEnabled;
    Serial.print(F("# CSV logging: "));
    Serial.println(gCsvLogEnabled ? "ON" : "OFF");
  } else if (strcmp(cmd, "h") == 0) {
    printCsvHeader();
  } else if (strcmp(cmd, "s") == 0) {
    printStatusReport();
  } else if (strcmp(cmd, "e") == 0) {
    gStorage.exportHistoryCsv(Serial);
  } else if (cmd[0] == 't' && cmd[1] == ' ') {
    // Format: t YYYY-MM-DD HH:MM:SS
    int yr, mo, dy, hr, mn, sc;
    if (sscanf(cmd + 2, "%d-%d-%d %d:%d:%d", &yr, &mo, &dy, &hr, &mn, &sc) == 6) {
      struct tm t;
      memset(&t, 0, sizeof(t));
      t.tm_year = yr - 1900;
      t.tm_mon  = mo - 1;
      t.tm_mday = dy;
      t.tm_hour = hr;
      t.tm_min  = mn;
      t.tm_sec  = sc;
      time_t epoch = mktime(&t);
      struct timeval tv;
      tv.tv_sec  = epoch;
      tv.tv_usec = 0;
      settimeofday(&tv, NULL);
      gTimeSynced = true;
      Serial.println(F("# System clock updated."));
      gUi.forceRedraw();
    } else {
      Serial.println(F("# Invalid time format. Use: t YYYY-MM-DD HH:MM:SS"));
    }
  } else if (cmd[0] == 'n' && cmd[1] == ' ') {
    SessionMetadata& m = gStorage.metadata();
    m.noteIdx = NOTE_PRESET_COUNT - 1; // Custom
    strncpy(m.customNote, cmd + 2, sizeof(m.customNote) - 1);
    m.customNote[sizeof(m.customNote) - 1] = '\0';
    gStorage.saveMetadata();
    Serial.println(F("# Custom observation note saved."));
    gUi.forceRedraw();
  } else if (cmd[0] == 'g' && cmd[1] == ' ') {
    // Format: g Country,Region,City,Lat,Lon
    char ctry[20] = "", reg[24] = "", cty[24] = "";
    float lat = NAN, lon = NAN;
    int matched = sscanf(cmd + 2, "%19[^,],%23[^,],%23[^,],%f,%f", ctry, reg, cty, &lat, &lon);
    if (matched >= 3) {
      GeoInfo& g = gStorage.geo();
      strncpy(g.country, ctry, sizeof(g.country) - 1);
      strncpy(g.region,  reg,  sizeof(g.region)  - 1);
      strncpy(g.city,    cty,  sizeof(g.city)    - 1);
      if (matched == 5) {
        g.latitude  = lat;
        g.longitude = lon;
        g.fixStatus = 1; // Phone/Serial GPS sync
      } else {
        g.latitude  = NAN;
        g.longitude = NAN;
        g.fixStatus = 0;
      }
      gStorage.saveGeo();
      Serial.println(F("# Geographical info updated."));
      gUi.forceRedraw();
    } else {
      Serial.println(F("# Format: g Country,Region,City,Lat,Lon"));
    }
  } else {
    Serial.println(F("# Unknown command. Send 's' for command list."));
  }
}

static void pollSerial(uint32_t nowMs) {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      gSerialBuf[gSerialPos] = '\0';
      processSerialCommand(gSerialBuf, nowMs);
      gSerialPos = 0;
    } else if (gSerialPos < sizeof(gSerialBuf) - 1) {
      gSerialBuf[gSerialPos++] = c;
    }
  }
}

// ============================================================================
// Touch Action Dispatcher
// ============================================================================
static void warnIfSiteUncalibrated(uint32_t nowMs) {
  const char* site = SITE_KEYS[gStorage.metadata().siteIdx % SITE_COUNT];
  if (siteMatchesCalibration(site)) return;
  Serial.print(F("# WARNING: score scale is for "));
  Serial.print(CAL_SITE_KEY);
  Serial.print(F(", but site is "));
  Serial.println(site);
  gUi.showToast("Score scale is for " CAL_SITE_KEY " only", COL_RED, nowMs);
}

static void executeUiAction(UiAction act, uint32_t nowMs) {
  switch (act) {
    case ACT_START_MEASURE:
      gSensor.startMeasurement(nowMs);
      warnIfSiteUncalibrated(nowMs);
      break;
    case ACT_CANCEL_MEASURE:
      gSensor.cancelMeasurement();
      gUi.showToast("Measurement Cancelled", COL_AMBER, nowMs);
      break;
    case ACT_REPEAT_MEASURE:
      gSensor.startMeasurement(nowMs);
      gUi.showToast("Repeating Measurement...", COL_BLUE, nowMs);
      warnIfSiteUncalibrated(nowMs);
      break;
    case ACT_SAVE_RESULT:
      saveCurrentResult(nowMs);
      break;
    case ACT_RECALIBRATE:
      gSensor.startCalibration(nowMs);
      gUi.showToast("Keep fingers off electrodes", COL_CYAN, nowMs);
      break;
    case ACT_CYCLE_BRIGHTNESS:
      gStorage.cycleBrightness();
      gUi.setBacklightPwm(gStorage.brightnessPwm());
      break;
    case ACT_EXPORT_HISTORY:
      gStorage.exportHistoryCsv(Serial);
      gUi.showToast("Exported CSV to Serial!", COL_CYAN, nowMs);
      break;
    case ACT_CLEAR_HISTORY:
      gStorage.clearHistory();
      gUi.showToast("History Cleared", COL_RED, nowMs);
      break;
    case ACT_SAVE_METADATA:
      gStorage.saveMetadata();
      gUi.showToast("Metadata Saved!", COL_GREEN, nowMs);
      break;
    case ACT_SAVE_GEO:
      gStorage.saveGeo();
      gUi.showToast("Location Saved!", COL_AMBER, nowMs);
      break;
    case ACT_NONE:
    default:
      break;
  }
}

// ============================================================================
// Arduino setup() & Non-Blocking loop()
// ============================================================================
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println(F("# Skin Hydration Monitoring System booting..."));

  initWatchdog();
  gStorage.begin();
  gSensor.begin();
  gSensor.pollEnvironment();
  gUi.begin(gStorage.brightnessPwm());

  initWifiAndNtp();

  printStatusReport();
  printCsvHeader();

  uint32_t now = millis();
  gLastSampleMs = now;
  gLastEnvMs    = now;
  gLastUiMs     = now;
  gLastLogMs    = now;
}

void loop() {
  uint32_t now = millis();
  feedWatchdog();
  pollSerial(now);

  // 1. Poll touch input responsively
  UiAction act = gUi.handleTouch(now, gSensor.snapshot(), gStorage);
  if (act != ACT_NONE) {
    executeUiAction(act, now);
  }

  // 2. 10 Hz GSR acquisition & stability state machine
  if ((now - gLastSampleMs) >= SAMPLE_INTERVAL_MS) {
    gLastSampleMs = now;
    gSensor.sampleGsr(now);
  }
  if (gSensor.snapshot().state != STATE_RESULT) {
    gResultSaved = false;
  }

  // 3. 1 Hz BME280 environmental read
  if ((now - gLastEnvMs) >= ENV_INTERVAL_MS) {
    gLastEnvMs = now;
    gSensor.pollEnvironment();
  }

  // 4. 4 Hz partial ILI9488 screen update
  if ((now - gLastUiMs) >= UI_INTERVAL_MS) {
    gLastUiMs = now;
    char     dtBuf[20];
    uint8_t  weekday;
    uint32_t epoch;
    getCurrentDateTime(dtBuf, sizeof(dtBuf), &weekday, &epoch);
    gUi.render(now, gSensor.snapshot(), gStorage, dtBuf, epoch, weekday, isWifiConnected());
  }

  // 5. 1 Hz CSV telemetry logging over Serial
  if (gCsvLogEnabled && (now - gLastLogMs) >= LOG_INTERVAL_MS) {
    gLastLogMs = now;
    logCsvRow(gSensor.snapshot());
  }
}
