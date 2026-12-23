#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <string.h>
#include <stdio.h>
#include "config.h"

// ============================================================================
// Persistent NVS Storage:
// - Up to 10 measurement history records (newest first; auto-evicts oldest on 11th)
// - Weekly trend for one participant over the last 7 days (recorded days only; NEVER invents data)
// - SessionMetadata, GeoInfo, and screen brightness persisted across reboots
// ============================================================================

struct WeeklyTrendSummary {
  bool    hasData[7];      // Mon (0) .. Sun (6)
  float   avgScore[7];     // Daily mean score (NAN if !hasData[d])
  uint8_t count[7];        // Number of measurements on that weekday
  uint8_t totalPlotted;    // Total days with real data
};

class StorageManager {
public:
  void begin() {
    _prefs.begin("hydr_mon", false);
    loadSettings();
    loadHistory();
  }

  // ---- Metadata & Geo & Brightness ----
  SessionMetadata& metadata() { return _meta; }
  const SessionMetadata& metadata() const { return _meta; }

  GeoInfo& geo() { return _geo; }
  const GeoInfo& geo() const { return _geo; }

  uint8_t brightnessLevel() const { return _brightnessIdx; } // 0..3 -> 25/50/75/100%

  uint8_t brightnessPwm() const {
    static const uint8_t PWM_LEVELS[4] = { 64, 128, 192, 255 };
    return PWM_LEVELS[_brightnessIdx % 4];
  }

  uint8_t brightnessPct() const {
    static const uint8_t PCT_LEVELS[4] = { 25, 50, 75, 100 };
    return PCT_LEVELS[_brightnessIdx % 4];
  }

  void cycleBrightness() {
    _brightnessIdx = (uint8_t)((_brightnessIdx + 1) % 4);
    _prefs.putUChar("bri", _brightnessIdx);
  }

  void saveMetadata() {
    _prefs.putBytes("meta", &_meta, sizeof(_meta));
  }

  void saveGeo() {
    _prefs.putBytes("geo", &_geo, sizeof(_geo));
  }

  // ---- History Ring (newest at index 0, max 10 records) ----
  uint8_t count() const { return _histCount; }

  const MeasurementRecord& record(uint8_t idx) const {
    return _records[idx];
  }

  // Inserts newest record at index 0; automatically removes oldest when 11th is saved.
  void addRecord(const MeasurementRecord& rec) {
    uint8_t shiftLimit = (_histCount < HISTORY_MAX_RECORDS) ? _histCount : (HISTORY_MAX_RECORDS - 1);
    for (int i = (int)shiftLimit; i > 0; --i) {
      _records[i] = _records[i - 1];
    }
    _records[0] = rec;
    if (_histCount < HISTORY_MAX_RECORDS) {
      _histCount++;
    }
    persistHistory();
  }

  void clearHistory() {
    _histCount = 0;
    memset(_records, 0, sizeof(_records));
    _prefs.putUChar("h_cnt", 0);
  }

  // True if a record belongs on this participant's graph for the last 7 days.
  // nowWeekday is 255 while the clock is unsynced; no record can be placed then.
  static bool inWeeklyTrend(const MeasurementRecord& r, uint16_t participantNum,
                            uint32_t nowEpoch, uint8_t nowWeekday) {
    if (nowWeekday > 6 || r.weekday > 6 || isnan(r.score)) return false;
    if (r.participantNum != participantNum || r.epoch > nowEpoch) return false;
    uint32_t ageSec = nowEpoch - r.epoch;
    // Today's weekday could also match a reading from almost a week ago.
    return ageSec < (r.weekday == nowWeekday ? 86400UL : 7UL * 86400UL);
  }

  // Compute Mon..Sun daily averages STRICTLY from saved records (no invented days)
  WeeklyTrendSummary computeWeeklyTrend(uint16_t participantNum, uint32_t nowEpoch,
                                        uint8_t nowWeekday) const {
    WeeklyTrendSummary wt;
    wt.totalPlotted = 0;
    float sums[7] = { 0, 0, 0, 0, 0, 0, 0 };
    for (uint8_t d = 0; d < 7; ++d) {
      wt.hasData[d]  = false;
      wt.avgScore[d] = NAN;
      wt.count[d]    = 0;
    }

    for (uint8_t i = 0; i < _histCount; ++i) {
      if (inWeeklyTrend(_records[i], participantNum, nowEpoch, nowWeekday)) {
        uint8_t wd = _records[i].weekday;
        sums[wd] += _records[i].score;
        wt.count[wd]++;
      }
    }

    for (uint8_t d = 0; d < 7; ++d) {
      if (wt.count[d] > 0) {
        wt.hasData[d]  = true;
        wt.avgScore[d] = sums[d] / (float)wt.count[d];
        wt.totalPlotted++;
      }
    }
    return wt;
  }

  // Export full saved history as clean CSV over Serial for backup / Python notebook
  void exportHistoryCsv(Stream& out) const {
    out.println(F("# HISTORY EXPORT BEGIN"));
    out.println(F("idx,datetime,weekday,participant,age_group,site,session,score,band,stable_uS,corrected_uS,temp_C,rh_pct,skin_temp_C,env_status,country,region,city,lat,lon,note,cal_version"));
    for (uint8_t i = 0; i < _histCount; ++i) {
      const MeasurementRecord& r = _records[i];
      char pBuf[8], sBuf[8];
      snprintf(pBuf, sizeof(pBuf), "P%03u", (unsigned)r.participantNum);
      snprintf(sBuf, sizeof(sBuf), "S%03u", (unsigned)r.sessionNum);

      out.print(i + 1);                       out.print(',');
      out.print(r.dateTimeStr);               out.print(',');
      out.print(r.weekday < 7 ? WEEKDAY_SHORT[r.weekday] : "NA"); out.print(',');
      out.print(pBuf);                        out.print(',');
      out.print(r.ageGroupIdx < AGE_GROUP_COUNT ? AGE_GROUP_LABELS[r.ageGroupIdx] : "N/A"); out.print(',');
      out.print(r.siteIdx < SITE_COUNT ? SITE_KEYS[r.siteIdx] : "forearm"); out.print(',');
      out.print(sBuf);                        out.print(',');
      printFloatOrEmpty(out, r.score, 1);     out.print(',');
      out.print(bandName(r.band));            out.print(',');
      printFloatOrEmpty(out, r.stableUs, 2);  out.print(',');
      printFloatOrEmpty(out, r.correctedUs, 2); out.print(',');
      printFloatOrEmpty(out, r.tempC, 2);     out.print(',');
      printFloatOrEmpty(out, r.rhPct, 1);     out.print(',');
      printFloatOrEmpty(out, r.skinTempC, 2); out.print(',');
      out.print(envStatusName(r.envStatus));  out.print(',');
      out.print(r.country);                   out.print(',');
      out.print(r.region);                    out.print(',');
      out.print(r.city);                      out.print(',');
      printFloatOrEmpty(out, r.latitude, 5);  out.print(',');
      printFloatOrEmpty(out, r.longitude, 5); out.print(',');
      out.print(r.note);                      out.print(',');
      out.println(r.calVersion);
    }
    out.println(F("# HISTORY EXPORT END"));
  }

private:
  Preferences       _prefs;
  SessionMetadata   _meta;
  GeoInfo           _geo;
  uint8_t           _brightnessIdx = 3; // Default 100%
  uint8_t           _histCount     = 0;
  MeasurementRecord _records[HISTORY_MAX_RECORDS];

  static void printFloatOrEmpty(Stream& out, float val, uint8_t decimals) {
    if (!isnan(val)) {
      out.print(val, decimals);
    }
  }

  void setDefaults() {
    memset(&_meta, 0, sizeof(_meta));
    _meta.participantNum = 1;
    _meta.ageGroupIdx    = 0; // 18-24
    _meta.siteIdx        = 0; // forearm (recommended)
    _meta.sessionNum     = 1;
    _meta.noteIdx        = 0; // Standard rest
    _meta.customNote[0]  = '\0';

    memset(&_geo, 0, sizeof(_geo));
    _geo.countryIdx = 0;
    _geo.regionIdx  = 0;
    _geo.cityIdx    = 1; // Haatso (Academic City area)
    strncpy(_geo.country, COUNTRY_PRESETS[0], sizeof(_geo.country) - 1);
    strncpy(_geo.region,  REGION_PRESETS[0],  sizeof(_geo.region)  - 1);
    strncpy(_geo.city,    CITY_PRESETS[1],    sizeof(_geo.city)    - 1);
    _geo.latitude  = NAN;
    _geo.longitude = NAN;
    _geo.fixStatus = 0; // Manual Preset
  }

  void loadSettings() {
    setDefaults();
    _brightnessIdx = _prefs.getUChar("bri", 3) % 4;
    if (_prefs.getBytesLength("meta") == sizeof(_meta)) {
      _prefs.getBytes("meta", &_meta, sizeof(_meta));
    }
    if (_prefs.getBytesLength("geo") == sizeof(_geo)) {
      _prefs.getBytes("geo", &_geo, sizeof(_geo));
    }
  }

  void loadHistory() {
    _histCount = _prefs.getUChar("h_cnt", 0);
    if (_histCount > HISTORY_MAX_RECORDS) _histCount = HISTORY_MAX_RECORDS;
    char key[8];
    for (uint8_t i = 0; i < _histCount; ++i) {
      snprintf(key, sizeof(key), "h_%u", (unsigned)i);
      if (_prefs.getBytesLength(key) == sizeof(MeasurementRecord)) {
        _prefs.getBytes(key, &_records[i], sizeof(MeasurementRecord));
      }
    }
  }

  void persistHistory() {
    _prefs.putUChar("h_cnt", _histCount);
    char key[8];
    for (uint8_t i = 0; i < _histCount; ++i) {
      snprintf(key, sizeof(key), "h_%u", (unsigned)i);
      _prefs.putBytes(key, &_records[i], sizeof(MeasurementRecord));
    }
  }
};
