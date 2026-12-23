#pragma once

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "config.h"
#include "calibration.h"
#include "hydration_core.h"
#include "storage_history.h"

// ============================================================================
// 3.5" SPI TFT ILI9488 (480x320 Landscape) + XPT2046 Touchscreen UI
// Implements the Final Recommended UI Specification:
// - Home Dashboard (Title, Date/Time, Wi-Fi, Brightness, 4 navigation icons;
//   NO latest hydration result on Home)
// - Start Measurement (all 8 telemetry items, 4 controls + Recal, warnings,
//   countdown, completion & save confirmation banners)
// - History (max 10 records newest-first, detail drill-down, CSV export,
//   clear-history confirmation modal, integrated Weekly Trends line graph with
//   daily reading inspection and zero invented days)
// - Metadata Input (6 session fields persisted to NVS)
// - Geographical Information (6 location/GPS fields persisted to NVS)
// - Return-to-Home button on every sub-screen
// ============================================================================

enum UiScreen : uint8_t {
  SCR_HOME = 0,
  SCR_MEASURE,
  SCR_HISTORY,
  SCR_HIST_DETAIL,
  SCR_WEEKLY,
  SCR_METADATA,
  SCR_GEO
};

enum UiAction : uint8_t {
  ACT_NONE = 0,
  ACT_START_MEASURE,
  ACT_CANCEL_MEASURE,
  ACT_REPEAT_MEASURE,
  ACT_SAVE_RESULT,
  ACT_RECALIBRATE,
  ACT_CYCLE_BRIGHTNESS,
  ACT_EXPORT_HISTORY,
  ACT_CLEAR_HISTORY,
  ACT_SAVE_METADATA,
  ACT_SAVE_GEO
};

struct Rect {
  int16_t x;
  int16_t y;
  int16_t w;
  int16_t h;

  bool contains(uint16_t px, uint16_t py) const {
    return ((int16_t)px >= x) && ((int16_t)px <= (x + w)) &&
           ((int16_t)py >= y) && ((int16_t)py <= (y + h));
  }
};

// Dark-mode RGB565 palette matching the UI specification
static const uint16_t COL_BG          = 0x0842; // #080A10
static const uint16_t COL_BAR         = 0x10C4; // #101824
static const uint16_t COL_CARD        = 0x1106; // #121B2E
static const uint16_t COL_CARD_DARK   = 0x0883; // #0B101A
static const uint16_t COL_BORDER      = 0x2989; // #2A3548
static const uint16_t COL_TEXT        = 0xFFFF; // White
static const uint16_t COL_MUTED       = 0x94B2; // Slate #94A3B8
static const uint16_t COL_BLUE_BG     = 0x08E5; // Deep navy
static const uint16_t COL_BLUE        = 0x3B9F; // #3B82F6
static const uint16_t COL_GREEN_BG    = 0x0902; // Deep forest
static const uint16_t COL_GREEN       = 0x262B; // #22C55E
static const uint16_t COL_PURPLE_BG   = 0x1884; // Deep plum
static const uint16_t COL_PURPLE      = 0xA2BF; // #A855F7
static const uint16_t COL_AMBER_BG    = 0x20C1; // Deep amber
static const uint16_t COL_AMBER       = 0xFD82; // #F59E0B
static const uint16_t COL_RED         = 0xF208; // #EF4444
static const uint16_t COL_RED_BG      = 0x3041; // Dark crimson
static const uint16_t COL_CYAN        = 0x267F; // #22D3EE

class HydrationUI {
public:
  // Run TFT_eSPI -> Generic -> Touch_calibrate once and replace these 5 values
  // if touch coordinates are offset or inverted on your specific 3.5" module.
  uint16_t touchCal[5] = { 300, 3550, 280, 3520, 7 };

  void begin(uint8_t initialBrightnessPwm) {
    initBacklight(initialBrightnessPwm);
    _tft.init();
    _tft.setRotation(1); // 480x320 landscape
    _tft.setTouch(touchCal);
    _tft.fillScreen(COL_BG);
    _screen = SCR_HOME;
    _dirtyFull = true;
  }

  void setBacklightPwm(uint8_t pwm) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcWrite(PIN_TFT_BL, pwm);
#else
    ledcWrite(0, pwm);
#endif
  }

  UiScreen currentScreen() const { return _screen; }

  void showToast(const char* msg, uint16_t color, uint32_t nowMs) {
    strncpy(_toastMsg, msg, sizeof(_toastMsg) - 1);
    _toastMsg[sizeof(_toastMsg) - 1] = '\0';
    _toastColor  = color;
    _toastUntil  = nowMs + 2500UL;
    _toastActive = true;
    drawToastBanner();
  }

  void forceRedraw() {
    _dirtyFull = true;
  }

  // Poll touch input (debounced) and return any action for the main sketch
  UiAction handleTouch(
      uint32_t              nowMs,
      const SensorSnapshot& snap,
      StorageManager&       store) {
    uint16_t tx = 0, ty = 0;
    if (!_tft.getTouch(&tx, &ty, 350)) {
      // Only a sustained gap is a release; single missed reads happen mid-press.
      if (!_releasing) {
        _releasing    = true;
        _releaseSince = nowMs;
      } else if ((nowMs - _releaseSince) >= TOUCH_RELEASE_MS) {
        _touchHeld = false;
      }
      return ACT_NONE;
    }
    _releasing = false;

    // One press = one action, except that holding a Metadata < > button keeps stepping.
    bool onStepper = (_screen == SCR_METADATA && !_confirmClearOpen && ty >= 52 && ty < 256);
    if (_touchHeld) {
      if (!_holdRepeats || !onStepper || (int32_t)(nowMs - _nextRepeatMs) < 0) {
        return ACT_NONE;
      }
      _nextRepeatMs = nowMs + TOUCH_REPEAT_MS;
      return handleMetadataTouch(tx, ty, store);
    }
    _touchHeld    = true;
    _holdRepeats  = onStepper;
    _nextRepeatMs = nowMs + TOUCH_REPEAT_DELAY_MS;

    // Clear-history confirmation modal intercepts all touches when open
    if (_confirmClearOpen) {
      Rect btnYes = { 126, 186, 108, 40 };
      Rect btnNo  = { 246, 186, 108, 40 };
      if (btnYes.contains(tx, ty)) {
        _confirmClearOpen = false;
        _histPage = 0;
        _dirtyFull = true;
        return ACT_CLEAR_HISTORY;
      }
      if (btnNo.contains(tx, ty)) {
        _confirmClearOpen = false;
        _dirtyFull = true;
        return ACT_NONE;
      }
      return ACT_NONE;
    }

    // Top-right Brightness button (present on every screen)
    Rect btnBri = { 434, 6, 40, 30 };
    if (btnBri.contains(tx, ty)) {
      _dirtyHeader = true;
      return ACT_CYCLE_BRIGHTNESS;
    }

    // Top-left Return-to-Home button on all sub-screens
    if (_screen != SCR_HOME) {
      Rect btnHome = { 8, 6, 76, 30 };
      if (btnHome.contains(tx, ty)) {
        _screen = SCR_HOME;
        _dirtyFull = true;
        return ACT_NONE;
      }
    }

    switch (_screen) {
      case SCR_HOME:        return handleHomeTouch(tx, ty);
      case SCR_MEASURE:     return handleMeasureTouch(tx, ty, snap);
      case SCR_HISTORY:     return handleHistoryTouch(tx, ty, store);
      case SCR_HIST_DETAIL: return handleHistDetailTouch(tx, ty);
      case SCR_WEEKLY:      return handleWeeklyTouch(tx, ty, store);
      case SCR_METADATA:    return handleMetadataTouch(tx, ty, store);
      case SCR_GEO:         return handleGeoTouch(tx, ty, store);
      default:              return ACT_NONE;
    }
  }

  // Non-blocking partial render called at 4 Hz
  void render(
      uint32_t              nowMs,
      const SensorSnapshot& snap,
      const StorageManager& store,
      const char*           dateTimeStr,
      uint32_t              nowEpoch,
      uint8_t               nowWeekday,
      bool                  wifiConnected) {
    _nowEpoch   = nowEpoch;
    _nowWeekday = nowWeekday;

    // Expire temporary toast notification cleanly
    if (_toastActive && nowMs >= _toastUntil) {
      _toastActive = false;
      _dirtyFull   = true;
    }

    if (_dirtyFull) {
      _dirtyFull   = false;
      _dirtyHeader = false;
      drawFullScreen(snap, store, dateTimeStr, wifiConnected);
      if (_toastActive) drawToastBanner();
      if (_confirmClearOpen) drawClearConfirmModal();
      return;
    }

    // Refresh header clock / brightness / Wi-Fi indicator when changed
    if (_dirtyHeader || strncmp(_lastDateTime, dateTimeStr, sizeof(_lastDateTime)) != 0 ||
        _lastWifi != wifiConnected) {
      _dirtyHeader = false;
      drawHeader(store, dateTimeStr, wifiConnected);
    }

    // Live dynamic partial updates ONLY on Start Measurement screen
    if (_screen == SCR_MEASURE && !_confirmClearOpen) {
      updateMeasureDynamic(snap, store.metadata());
    }
  }

private:
  TFT_eSPI _tft;
  UiScreen _screen           = SCR_HOME;
  bool     _dirtyFull        = true;
  bool     _dirtyHeader      = false;
  bool     _confirmClearOpen = false;

  // Touch press tracking
  static const uint32_t TOUCH_RELEASE_MS      = 80;
  static const uint32_t TOUCH_REPEAT_DELAY_MS = 500;
  static const uint32_t TOUCH_REPEAT_MS       = 230;
  bool     _touchHeld    = false;
  bool     _releasing    = false;
  bool     _holdRepeats  = false;
  uint32_t _releaseSince = 0;
  uint32_t _nextRepeatMs = 0;

  // Clock at the last render (weekday 255 = unsynced), used by the weekly graph
  uint32_t _nowEpoch   = 0;
  uint8_t  _nowWeekday = 255;

  // Toast overlay state
  bool     _toastActive = false;
  uint32_t _toastUntil  = 0;
  uint16_t _toastColor  = COL_GREEN;
  char     _toastMsg[44] = "";

  // History / Weekly navigation state
  uint8_t  _histPage        = 0;
  uint8_t  _selectedRecIdx  = 0;
  uint8_t  _selectedWeekday = 0;

  // Cached values to avoid redundant SPI redraws
  char     _lastDateTime[20] = "";
  bool     _lastWifi         = false;
  int16_t  _prevScore10      = -999;
  int16_t  _prevCond100      = -999;
  int16_t  _prevTemp10       = -999;
  int16_t  _prevRh10         = -999;
  uint8_t  _prevState        = 255;
  uint8_t  _prevEnv          = 255;
  uint8_t  _prevProgress     = 255;
  uint8_t  _prevCountdown    = 255;
  bool     _prevContact      = false;
  bool     _measureCacheInit = false;

  void initBacklight(uint8_t pwm) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcAttach(PIN_TFT_BL, 5000, 8);
    ledcWrite(PIN_TFT_BL, pwm);
#else
    ledcSetup(0, 5000, 8);
    ledcAttachPin(PIN_TFT_BL, 0);
    ledcWrite(0, pwm);
#endif
  }

  // ---- Vector UI Icon Primitives ----
  void drawHistoryIcon(int16_t cx, int16_t cy, uint16_t col) {
    _tft.drawCircle(cx, cy, 13, col);
    _tft.drawCircle(cx, cy, 12, col);
    _tft.drawLine(cx, cy, cx, cy - 7, col);
    _tft.drawLine(cx, cy, cx + 6, cy + 3, col);
    _tft.fillTriangle(cx - 14, cy - 4, cx - 9, cy - 9, cx - 8, cy - 2, col);
  }

  void drawMeasureIcon(int16_t cx, int16_t cy, uint16_t col) {
    _tft.drawRoundRect(cx - 14, cy - 11, 28, 22, 4, col);
    _tft.drawLine(cx - 10, cy + 2, cx - 5, cy + 2, col);
    _tft.drawLine(cx - 5, cy + 2, cx - 2, cy - 6, col);
    _tft.drawLine(cx - 2, cy - 6, cx + 2, cy + 6, col);
    _tft.drawLine(cx + 2, cy + 6, cx + 5, cy - 1, col);
    _tft.drawLine(cx + 5, cy - 1, cx + 10, cy - 1, col);
  }

  void drawMetadataIcon(int16_t cx, int16_t cy, uint16_t col) {
    _tft.drawRoundRect(cx - 11, cy - 12, 22, 25, 3, col);
    _tft.fillRoundRect(cx - 5, cy - 15, 10, 5, 2, col);
    _tft.drawLine(cx - 6, cy - 3, cx + 6, cy - 3, col);
    _tft.drawLine(cx - 6, cy + 2, cx + 6, cy + 2, col);
    _tft.drawLine(cx - 6, cy + 7, cx + 3, cy + 7, col);
  }

  void drawGeoIcon(int16_t cx, int16_t cy, uint16_t col) {
    _tft.drawCircle(cx, cy - 4, 9, col);
    _tft.drawCircle(cx, cy - 4, 8, col);
    _tft.fillCircle(cx, cy - 4, 3, col);
    _tft.drawLine(cx - 7, cy + 2, cx, cy + 13, col);
    _tft.drawLine(cx + 7, cy + 2, cx, cy + 13, col);
  }

  void drawButton(const Rect& r, const char* label, uint16_t bg, uint16_t border, uint16_t fg, uint8_t font = 2) {
    _tft.fillRoundRect(r.x, r.y, r.w, r.h, 6, bg);
    _tft.drawRoundRect(r.x, r.y, r.w, r.h, 6, border);
    _tft.setTextDatum(MC_DATUM);
    _tft.setTextColor(fg, bg);
    _tft.drawString(label, r.x + r.w / 2, r.y + r.h / 2, font);
  }

  uint16_t bandColor(HydrationBand b) const {
    switch (b) {
      case BAND_LOW:      return COL_RED;
      case BAND_MODERATE: return COL_AMBER;
      case BAND_GOOD:     return COL_GREEN;
      default:            return COL_MUTED;
    }
  }

  // ---- Persistent Top Bar ----
  void drawHeader(const StorageManager& store, const char* dateTimeStr, bool wifiConnected) {
    strncpy(_lastDateTime, dateTimeStr, sizeof(_lastDateTime) - 1);
    _lastDateTime[sizeof(_lastDateTime) - 1] = '\0';
    _lastWifi = wifiConnected;

    _tft.fillRect(0, 0, 480, 42, COL_BAR);
    _tft.drawFastHLine(0, 42, 480, COL_BORDER);

    if (_screen == SCR_HOME) {
      _tft.setTextDatum(ML_DATUM);
      _tft.setTextColor(COL_TEXT, COL_BAR);
      _tft.drawString("Skin Hydration Monitor", 14, 21, 4);
    } else {
      Rect btnHome = { 8, 6, 76, 30 };
      drawButton(btnHome, "< HOME", COL_CARD, COL_BLUE, COL_TEXT, 2);

      const char* title = "";
      switch (_screen) {
        case SCR_MEASURE:     title = "Start Measurement";   break;
        case SCR_HISTORY:     title = "History";             break;
        case SCR_HIST_DETAIL: title = "Record Details";      break;
        case SCR_WEEKLY:      title = "Weekly Trends";       break;
        case SCR_METADATA:    title = "Metadata Input";      break;
        case SCR_GEO:         title = "Geographical Info";   break;
        default:              break;
      }
      _tft.setTextDatum(ML_DATUM);
      _tft.setTextColor(COL_TEXT, COL_BAR);
      _tft.drawString(title, 94, 21, 4);
    }

    // Date & time stamp
    _tft.setTextDatum(MR_DATUM);
    _tft.setTextColor(COL_MUTED, COL_BAR);
    _tft.drawString(dateTimeStr, 392, 21, 2);

    // Wi-Fi status pill
    Rect wifiPill = { 398, 9, 32, 24 };
    uint16_t wfCol = wifiConnected ? COL_GREEN : COL_MUTED;
    _tft.fillRoundRect(wifiPill.x, wifiPill.y, wifiPill.w, wifiPill.h, 4, COL_CARD_DARK);
    _tft.drawRoundRect(wifiPill.x, wifiPill.y, wifiPill.w, wifiPill.h, 4, wfCol);
    _tft.setTextDatum(MC_DATUM);
    _tft.setTextColor(wfCol, COL_CARD_DARK);
    _tft.drawString(wifiConnected ? "WF" : "--", wifiPill.x + 16, wifiPill.y + 12, 1);

    // Brightness button
    char briBuf[8];
    snprintf(briBuf, sizeof(briBuf), "%u%%", (unsigned)store.brightnessPct());
    Rect btnBri = { 434, 6, 40, 30 };
    drawButton(btnBri, briBuf, COL_CARD_DARK, COL_AMBER, COL_AMBER, 1);
  }

  // ---- Screen Dispatcher ----
  void drawFullScreen(
      const SensorSnapshot& snap,
      const StorageManager& store,
      const char*           dateTimeStr,
      bool                  wifiConnected) {
    _tft.fillScreen(COL_BG);
    drawHeader(store, dateTimeStr, wifiConnected);

    switch (_screen) {
      case SCR_HOME:        drawHomeScreen(store);             break;
      case SCR_MEASURE:     drawMeasureStatic(snap, store);    break;
      case SCR_HISTORY:     drawHistoryScreen(store);          break;
      case SCR_HIST_DETAIL: drawHistDetailScreen(store);       break;
      case SCR_WEEKLY:      drawWeeklyScreen(store);           break;
      case SCR_METADATA:    drawMetadataScreen(store, dateTimeStr); break;
      case SCR_GEO:         drawGeoScreen(store);              break;
      default:              break;
    }
  }

  // ==========================================================================
  // SCREEN 1: HOME DASHBOARD (4 main icons, NO latest hydration result)
  // ==========================================================================
  void drawHomeScreen(const StorageManager& store) {
    _tft.setTextDatum(ML_DATUM);
    _tft.setTextColor(COL_MUTED, COL_BG);
    _tft.drawString("HOME DASHBOARD", 14, 56, 2);

    _tft.setTextDatum(MR_DATUM);
    _tft.setTextColor(CAL_METHOD == 0 ? COL_AMBER : COL_GREEN, COL_BG);
    _tft.drawString(CAL_VERSION, 466, 56, 1);

    // Card 1: History
    Rect cHist = { 14, 72, 220, 112 };
    _tft.fillRoundRect(cHist.x, cHist.y, cHist.w, cHist.h, 10, COL_BLUE_BG);
    _tft.drawRoundRect(cHist.x, cHist.y, cHist.w, cHist.h, 10, COL_BLUE);
    drawHistoryIcon(cHist.x + 110, cHist.y + 30, COL_BLUE);
    _tft.setTextDatum(MC_DATUM);
    _tft.setTextColor(COL_TEXT, COL_BLUE_BG);
    _tft.drawString("History", cHist.x + 110, cHist.y + 64, 4);
    char histSub[32];
    snprintf(histSub, sizeof(histSub), "%u/10 records + weekly graph", (unsigned)store.count());
    _tft.setTextColor(COL_MUTED, COL_BLUE_BG);
    _tft.drawString(histSub, cHist.x + 110, cHist.y + 92, 2);

    // Card 2: Start Measurement
    Rect cMeas = { 246, 72, 220, 112 };
    _tft.fillRoundRect(cMeas.x, cMeas.y, cMeas.w, cMeas.h, 10, COL_GREEN_BG);
    _tft.drawRoundRect(cMeas.x, cMeas.y, cMeas.w, cMeas.h, 10, COL_GREEN);
    drawMeasureIcon(cMeas.x + 110, cMeas.y + 30, COL_GREEN);
    _tft.setTextDatum(MC_DATUM);
    _tft.setTextColor(COL_TEXT, COL_GREEN_BG);
    _tft.drawString("Start Measurement", cMeas.x + 110, cMeas.y + 64, 4);
    _tft.setTextColor(COL_MUTED, COL_GREEN_BG);
    _tft.drawString("Sensors + score + results", cMeas.x + 110, cMeas.y + 92, 2);

    // Card 3: Metadata Input
    Rect cMeta = { 14, 196, 220, 112 };
    _tft.fillRoundRect(cMeta.x, cMeta.y, cMeta.w, cMeta.h, 10, COL_PURPLE_BG);
    _tft.drawRoundRect(cMeta.x, cMeta.y, cMeta.w, cMeta.h, 10, COL_PURPLE);
    drawMetadataIcon(cMeta.x + 110, cMeta.y + 30, COL_PURPLE);
    _tft.setTextDatum(MC_DATUM);
    _tft.setTextColor(COL_TEXT, COL_PURPLE_BG);
    _tft.drawString("Metadata Input", cMeta.x + 110, cMeta.y + 64, 4);
    char metaSub[32];
    snprintf(metaSub, sizeof(metaSub), "P%03u | S%03u | %s",
             (unsigned)store.metadata().participantNum,
             (unsigned)store.metadata().sessionNum,
             SITE_KEYS[store.metadata().siteIdx % SITE_COUNT]);
    _tft.setTextColor(COL_MUTED, COL_PURPLE_BG);
    _tft.drawString(metaSub, cMeta.x + 110, cMeta.y + 92, 2);

    // Card 4: Geographical Information
    Rect cGeo = { 246, 196, 220, 112 };
    _tft.fillRoundRect(cGeo.x, cGeo.y, cGeo.w, cGeo.h, 10, COL_AMBER_BG);
    _tft.drawRoundRect(cGeo.x, cGeo.y, cGeo.w, cGeo.h, 10, COL_AMBER);
    drawGeoIcon(cGeo.x + 110, cGeo.y + 30, COL_AMBER);
    _tft.setTextDatum(MC_DATUM);
    _tft.setTextColor(COL_TEXT, COL_AMBER_BG);
    _tft.drawString("Geographical Info", cGeo.x + 110, cGeo.y + 64, 4);
    char geoSub[34];
    snprintf(geoSub, sizeof(geoSub), "%s, %s", store.geo().city, store.geo().country);
    _tft.setTextColor(COL_MUTED, COL_AMBER_BG);
    _tft.drawString(geoSub, cGeo.x + 110, cGeo.y + 92, 2);
  }

  UiAction handleHomeTouch(uint16_t tx, uint16_t ty) {
    Rect cHist = { 14, 72, 220, 112 };
    Rect cMeas = { 246, 72, 220, 112 };
    Rect cMeta = { 14, 196, 220, 112 };
    Rect cGeo  = { 246, 196, 220, 112 };

    if (cHist.contains(tx, ty)) { _screen = SCR_HISTORY;  _dirtyFull = true; }
    else if (cMeas.contains(tx, ty)) { _screen = SCR_MEASURE;  _dirtyFull = true; }
    else if (cMeta.contains(tx, ty)) { _screen = SCR_METADATA; _dirtyFull = true; }
    else if (cGeo.contains(tx, ty))  { _screen = SCR_GEO;      _dirtyFull = true; }
    return ACT_NONE;
  }

  // ==========================================================================
  // SCREEN 2: START MEASUREMENT (8 telemetry items + 4 controls + Recal)
  // ==========================================================================
  void drawMeasureStatic(const SensorSnapshot& snap, const StorageManager& store) {
    _measureCacheInit = false;

    // Left hero card
    _tft.fillRoundRect(12, 50, 230, 204, 8, COL_CARD);
    _tft.drawRoundRect(12, 50, 230, 204, 8, COL_BORDER);

    // Session tag & provisional/calibrated tag
    char sessTag[32];
    snprintf(sessTag, sizeof(sessTag), "P%03u S%03u | %s",
             (unsigned)store.metadata().participantNum,
             (unsigned)store.metadata().sessionNum,
             SITE_KEYS[store.metadata().siteIdx % SITE_COUNT]);
    _tft.setTextDatum(ML_DATUM);
    _tft.setTextColor(COL_MUTED, COL_CARD);
    _tft.drawString(sessTag, 20, 62, 1);

    _tft.setTextDatum(MR_DATUM);
    if (!siteMatchesCalibration(SITE_KEYS[store.metadata().siteIdx % SITE_COUNT])) {
      _tft.setTextColor(COL_RED, COL_CARD);
      _tft.drawString("SITE UNCAL", 234, 62, 1);
    } else {
      _tft.setTextColor(CAL_METHOD == 0 ? COL_AMBER : COL_GREEN, COL_CARD);
      _tft.drawString(CAL_METHOD == 0 ? "PROVISIONAL" : "CALIBRATED", 234, 62, 1);
    }

    // Static color meter bar background (Red / Amber / Green)
    _tft.fillRect(24, 166, 62, 10, COL_RED);
    _tft.fillRect(86, 166, 62, 10, COL_AMBER);
    _tft.fillRect(148, 166, 82, 10, COL_GREEN);

    // Experimental disclaimer
    _tft.setTextDatum(MC_DATUM);
    _tft.setTextColor(COL_MUTED, COL_CARD);
    _tft.drawString("Experimental. Not a medical diagnosis.", 127, 245, 1);

    // Right telemetry 2x2 boxes
    const char* labels[4] = { "AMBIENT TEMP", "AMBIENT RH", "SKIN TEMP", "CLIMATE GATE" };
    Rect boxes[4] = {
      { 250,  50, 106, 52 },
      { 362,  50, 106, 52 },
      { 250, 108, 106, 52 },
      { 362, 108, 106, 52 }
    };
    for (uint8_t i = 0; i < 4; ++i) {
      _tft.fillRoundRect(boxes[i].x, boxes[i].y, boxes[i].w, boxes[i].h, 6, COL_CARD);
      _tft.drawRoundRect(boxes[i].x, boxes[i].y, boxes[i].w, boxes[i].h, 6, COL_BORDER);
      _tft.setTextDatum(TC_DATUM);
      _tft.setTextColor(COL_MUTED, COL_CARD);
      _tft.drawString(labels[i], boxes[i].x + boxes[i].w / 2, boxes[i].y + 6, 1);
    }

    // Skin temp static value if sensor not fitted
    _tft.setTextDatum(MC_DATUM);
    _tft.setTextColor(COL_MUTED, COL_CARD);
    _tft.drawString(USE_SKIN_TEMP_SENSOR ? "--.- C" : "N/A", 303, 140, 2);

    updateMeasureDynamic(snap, store.metadata());
  }

  void updateMeasureDynamic(const SensorSnapshot& snap, const SessionMetadata& meta) {
    (void)meta;
    int16_t score10 = isnan(snap.score) ? -1 : (int16_t)lroundf(snap.score * 10.0f);
    float dispUs    = (snap.state == STATE_RESULT && !isnan(snap.correctedUs))
                          ? snap.correctedUs
                          : snap.conductanceUs;
    int16_t cond100 = isnan(dispUs) ? -1 : (int16_t)lroundf(dispUs * 100.0f);
    int16_t temp10  = isnan(snap.tempC) ? -999 : (int16_t)lroundf(snap.tempC * 10.0f);
    int16_t rh10    = isnan(snap.rhPct) ? -999 : (int16_t)lroundf(snap.rhPct * 10.0f);

    bool stateChanged = (!_measureCacheInit || (uint8_t)snap.state != _prevState);

    // 1. Score & category & marker
    if (!_measureCacheInit || score10 != _prevScore10 || stateChanged) {
      _prevScore10 = score10;
      _tft.fillRect(18, 72, 218, 92, COL_CARD);
      _tft.setTextDatum(MC_DATUM);

      if (snap.state == STATE_RESULT && !isnan(snap.score)) {
        char scBuf[12];
        snprintf(scBuf, sizeof(scBuf), "%d", (int)lroundf(snap.score));
        uint16_t bc = bandColor(snap.band);
        _tft.setTextColor(bc, COL_CARD);
        _tft.drawString(scBuf, 110, 102, 6);
        _tft.setTextColor(COL_MUTED, COL_CARD);
        _tft.drawString("/100", 174, 114, 2);

        _tft.fillRoundRect(34, 134, 186, 24, 5, bc);
        _tft.setTextColor(COL_BG, bc);
        _tft.drawString(bandName(snap.band), 127, 146, 2);

        // Redraw meter marker
        _tft.fillRect(20, 177, 214, 9, COL_CARD);
        int16_t mx = 24 + (int16_t)((snap.score / 100.0f) * 206.0f);
        _tft.fillTriangle(mx, 177, mx - 5, 185, mx + 5, 185, COL_TEXT);
      } else {
        _tft.setTextColor(COL_MUTED, COL_CARD);
        _tft.drawString("--", 127, 102, 6);
        _tft.setTextColor(COL_CYAN, COL_CARD);
        const char* hint = (snap.state == STATE_CALIBRATING) ? "Calibrating (hands off)"
                         : (snap.state == STATE_CAL_FAILED)  ? "Cal Failed - retrying"
                         : (snap.state == STATE_IDLE)        ? "Tap START to measure"
                                                             : "Measuring...";
        _tft.drawString(hint, 127, 146, 2);
        _tft.fillRect(20, 177, 214, 9, COL_CARD);
      }
    }

    // 2. Conductance line
    if (!_measureCacheInit || cond100 != _prevCond100 || stateChanged) {
      _prevCond100 = cond100;
      _tft.fillRect(18, 188, 218, 18, COL_CARD);
      char gBuf[34];
      if (snap.state == STATE_RESULT && !isnan(snap.correctedUs)) {
        snprintf(gBuf, sizeof(gBuf), "G: %.2f uS %s",
                 snap.correctedUs, snap.envCompApplied ? "(env-comp)" : "(stable)");
      } else {
        snprintf(gBuf, sizeof(gBuf), "Live G: %.2f uS", snap.conductanceUs);
      }
      _tft.setTextDatum(MC_DATUM);
      _tft.setTextColor(COL_TEXT, COL_CARD);
      _tft.drawString(gBuf, 127, 197, 2);
    }

    // 3. Progress bar & countdown / completion notice
    if (!_measureCacheInit || snap.progressPct != _prevProgress ||
        snap.countdownSec != _prevCountdown || stateChanged) {
      _prevProgress  = snap.progressPct;
      _prevCountdown = snap.countdownSec;

      _tft.fillRect(22, 210, 210, 28, COL_CARD);
      _tft.drawRoundRect(24, 211, 206, 12, 3, COL_BORDER);
      int16_t fillW = (int16_t)((snap.progressPct * 202UL) / 100UL);
      if (fillW > 0) {
        uint16_t barCol = (snap.state == STATE_RESULT) ? COL_GREEN
                        : (snap.state == STATE_RISING || snap.state == STATE_UNSTABLE) ? COL_AMBER
                                                                                       : COL_BLUE;
        _tft.fillRect(26, 213, fillW, 8, barCol);
      }
      char cdBuf[34];
      if (snap.state == STATE_RESULT) {
        snprintf(cdBuf, sizeof(cdBuf), "Complete! Tap SAVE or REPEAT");
      } else if (snap.state == STATE_CALIBRATING || snap.state == STATE_SETTLING ||
                 snap.state == STATE_STABILIZING) {
        snprintf(cdBuf, sizeof(cdBuf), "Countdown: %us (%u%%)",
                 (unsigned)snap.countdownSec, (unsigned)snap.progressPct);
      } else if (snap.state == STATE_CAL_FAILED) {
        snprintf(cdBuf, sizeof(cdBuf), "Retrying in %us...", (unsigned)snap.countdownSec);
      } else {
        snprintf(cdBuf, sizeof(cdBuf), "Progress: %u%%", (unsigned)snap.progressPct);
      }
      _tft.setTextDatum(MC_DATUM);
      _tft.setTextColor(snap.state == STATE_RESULT ? COL_GREEN : COL_MUTED, COL_CARD);
      _tft.drawString(cdBuf, 127, 231, 1);
    }

    // 4. BME280 Temp & RH & Climate status
    if (!_measureCacheInit || temp10 != _prevTemp10) {
      _prevTemp10 = temp10;
      _tft.fillRect(256, 70, 94, 26, COL_CARD);
      char tBuf[14];
      if (isnan(snap.tempC)) snprintf(tBuf, sizeof(tBuf), "FAULT");
      else snprintf(tBuf, sizeof(tBuf), "%.1f C", snap.tempC);
      _tft.setTextDatum(MC_DATUM);
      _tft.setTextColor(isnan(snap.tempC) ? COL_RED : COL_TEXT, COL_CARD);
      _tft.drawString(tBuf, 303, 83, 2);
    }

    if (!_measureCacheInit || rh10 != _prevRh10) {
      _prevRh10 = rh10;
      _tft.fillRect(368, 70, 94, 26, COL_CARD);
      char hBuf[14];
      if (isnan(snap.rhPct)) snprintf(hBuf, sizeof(hBuf), "FAULT");
      else snprintf(hBuf, sizeof(hBuf), "%.1f %%", snap.rhPct);
      _tft.setTextDatum(MC_DATUM);
      _tft.setTextColor(isnan(snap.rhPct) ? COL_RED : COL_TEXT, COL_CARD);
      _tft.drawString(hBuf, 415, 83, 2);
    }

    if (!_measureCacheInit || (uint8_t)snap.envStatus != _prevEnv) {
      _prevEnv = (uint8_t)snap.envStatus;
      _tft.fillRect(368, 128, 94, 26, COL_CARD);
      const char* eTxt = (snap.envStatus == ENV_OK)   ? "EEMCO OK"
                       : (snap.envStatus == ENV_WARN) ? "WARN"
                       : (snap.envStatus == ENV_OUT)  ? "OUTSIDE"
                                                      : "NO BME280";
      uint16_t eCol    = (snap.envStatus == ENV_OK)   ? COL_GREEN
                       : (snap.envStatus == ENV_WARN) ? COL_AMBER
                                                      : COL_RED;
      _tft.setTextDatum(MC_DATUM);
      _tft.setTextColor(eCol, COL_CARD);
      _tft.drawString(eTxt, 415, 141, 2);
    }

    // 5. Electrode contact warning banner
    if (!_measureCacheInit || snap.contact != _prevContact || stateChanged) {
      _prevContact = snap.contact;
      Rect rCont = { 250, 166, 218, 38 };
      bool warn = !snap.contact && (snap.state == STATE_WAIT_CONTACT || snap.state == STATE_RANGE_ERR);
      uint16_t bg = snap.contact ? COL_GREEN_BG : (warn ? COL_RED_BG : COL_CARD);
      uint16_t bd = snap.contact ? COL_GREEN    : (warn ? COL_RED    : COL_BORDER);
      uint16_t fg = snap.contact ? COL_GREEN    : (warn ? COL_RED    : COL_MUTED);
      const char* cTxt = snap.contact
                             ? "ELECTRODE: CONTACT OK"
                             : (warn ? "WARN: NO SKIN CONTACT" : "ELECTRODE: NOT APPLIED");
      drawButton(rCont, cTxt, bg, bd, fg, 2);
    }

    // 6. Signal stability indicator
    if (stateChanged) {
      _prevState = (uint8_t)snap.state;
      Rect rStab = { 250, 210, 218, 44 };
      uint16_t sBg = COL_CARD;
      uint16_t sBd = COL_BORDER;
      uint16_t sFg = COL_TEXT;
      const char* sMain = "STATUS: READY";
      const char* sSub  = "Place electrodes on forearm";

      switch (snap.state) {
        case STATE_CALIBRATING:
          sBd = COL_CYAN;  sFg = COL_CYAN;  sMain = "CALIBRATING";    sSub = "Keep fingers off electrodes"; break;
        case STATE_CAL_FAILED:
          sBg = COL_RED_BG; sBd = COL_RED;  sFg = COL_RED; sMain = "CAL FAILED"; sSub = "Check open electrodes"; break;
        case STATE_WAIT_CONTACT:
          sBd = COL_AMBER; sFg = COL_AMBER; sMain = "WAITING CONTACT"; sSub = "Apply strap with steady pressure"; break;
        case STATE_SETTLING:
          sBd = COL_BLUE;  sFg = COL_BLUE;  sMain = "SETTLING (5s)";  sSub = "Hold still on test site"; break;
        case STATE_STABILIZING:
          sBd = COL_CYAN;  sFg = COL_CYAN;  sMain = "STABILIZING (3s)"; sSub = "Checking sweat & drift"; break;
        case STATE_RISING:
          sBg = COL_AMBER_BG; sBd = COL_AMBER; sFg = COL_AMBER; sMain = "SWEAT / RISING"; sSub = "Slope > 0.15 uS/s - hold still"; break;
        case STATE_UNSTABLE:
          sBg = COL_AMBER_BG; sBd = COL_AMBER; sFg = COL_AMBER; sMain = "UNSTABLE SIGNAL"; sSub = "Keep contact pressure steady"; break;
        case STATE_RESULT:
          sBg = COL_GREEN_BG; sBd = COL_GREEN; sFg = COL_GREEN; sMain = "STABLE RESULT"; sSub = "Ready to SAVE or REPEAT"; break;
        case STATE_RANGE_ERR:
          sBg = COL_RED_BG; sBd = COL_RED; sFg = COL_RED; sMain = "SENSOR FAULT"; sSub = "ADC rail error - check wiring"; break;
        default: break;
      }

      _tft.fillRoundRect(rStab.x, rStab.y, rStab.w, rStab.h, 6, sBg);
      _tft.drawRoundRect(rStab.x, rStab.y, rStab.w, rStab.h, 6, sBd);
      _tft.setTextDatum(TC_DATUM);
      _tft.setTextColor(sFg, sBg);
      _tft.drawString(sMain, rStab.x + rStab.w / 2, rStab.y + 6, 2);
      _tft.setTextColor(COL_MUTED, sBg);
      _tft.drawString(sSub, rStab.x + rStab.w / 2, rStab.y + 27, 1);

      // Bottom interactive buttons: START/CANCEL, REPEAT, SAVE, RECAL
      bool active = (snap.state == STATE_WAIT_CONTACT || snap.state == STATE_SETTLING ||
                     snap.state == STATE_STABILIZING  || snap.state == STATE_RISING   ||
                     snap.state == STATE_UNSTABLE);
      bool hasRes = (snap.state == STATE_RESULT && !isnan(snap.score));

      Rect bStart  = {  12, 264, 108, 44 };
      Rect bRepeat = { 128, 264, 108, 44 };
      Rect bSave   = { 244, 264, 108, 44 };
      Rect bRecal  = { 360, 264, 108, 44 };

      drawButton(bStart,  active ? "CANCEL" : "START",
                 active ? COL_RED_BG : COL_GREEN_BG,
                 active ? COL_RED    : COL_GREEN,
                 active ? COL_RED    : COL_GREEN, 2);
      drawButton(bRepeat, "REPEAT", COL_BLUE_BG, COL_BLUE, COL_TEXT, 2);
      drawButton(bSave,   "SAVE",
                 hasRes ? COL_GREEN_BG : COL_CARD_DARK,
                 hasRes ? COL_GREEN    : COL_BORDER,
                 hasRes ? COL_TEXT     : COL_MUTED, 2);
      drawButton(bRecal,  "RECAL",  COL_AMBER_BG, COL_AMBER, COL_AMBER, 2);
    }

    _measureCacheInit = true;
  }

  UiAction handleMeasureTouch(uint16_t tx, uint16_t ty, const SensorSnapshot& snap) {
    Rect bStart  = {  12, 264, 108, 44 };
    Rect bRepeat = { 128, 264, 108, 44 };
    Rect bSave   = { 244, 264, 108, 44 };
    Rect bRecal  = { 360, 264, 108, 44 };

    bool active = (snap.state == STATE_WAIT_CONTACT || snap.state == STATE_SETTLING ||
                   snap.state == STATE_STABILIZING  || snap.state == STATE_RISING   ||
                   snap.state == STATE_UNSTABLE);

    if (bStart.contains(tx, ty))  return active ? ACT_CANCEL_MEASURE : ACT_START_MEASURE;
    if (bRepeat.contains(tx, ty)) return ACT_REPEAT_MEASURE;
    if (bSave.contains(tx, ty) && snap.state == STATE_RESULT && !isnan(snap.score)) {
      return ACT_SAVE_RESULT;
    }
    if (bRecal.contains(tx, ty))  return ACT_RECALIBRATE;
    return ACT_NONE;
  }

  // ==========================================================================
  // SCREEN 3A: HISTORY LIST (up to 10 records, newest first, paged 5/page)
  // ==========================================================================
  void drawHistoryTopTabs(const StorageManager& store, bool weeklyActive) {
    char recTab[22];
    snprintf(recTab, sizeof(recTab), "RECORDS (%u/10)", (unsigned)store.count());

    Rect tRec = {  12, 48, 126, 30 };
    Rect tWk  = { 144, 48, 134, 30 };
    Rect bExp = { 286, 48,  88, 30 };
    Rect bClr = { 380, 48,  88, 30 };

    drawButton(tRec, recTab,
               !weeklyActive ? COL_BLUE_BG : COL_CARD_DARK,
               !weeklyActive ? COL_BLUE    : COL_BORDER,
               !weeklyActive ? COL_TEXT    : COL_MUTED, 2);
    drawButton(tWk, "WEEKLY GRAPH",
               weeklyActive ? COL_BLUE_BG : COL_CARD_DARK,
               weeklyActive ? COL_BLUE    : COL_BORDER,
               weeklyActive ? COL_TEXT    : COL_MUTED, 2);
    drawButton(bExp, "EXPORT", COL_CARD, COL_CYAN, COL_CYAN, 2);
    drawButton(bClr, "CLEAR",  COL_RED_BG, COL_RED, COL_RED, 2);
  }

  void drawHistoryScreen(const StorageManager& store) {
    drawHistoryTopTabs(store, false);

    uint8_t total = store.count();
    if (total == 0) {
      _tft.fillRoundRect(14, 92, 452, 168, 8, COL_CARD);
      _tft.drawRoundRect(14, 92, 452, 168, 8, COL_BORDER);
      _tft.setTextDatum(MC_DATUM);
      _tft.setTextColor(COL_MUTED, COL_CARD);
      _tft.drawString("No measurements saved yet.", 240, 160, 4);
      _tft.drawString("Run Start Measurement and tap SAVE.", 240, 194, 2);
      return;
    }

    if (_histPage > 1 || (_histPage == 1 && total <= 5)) _histPage = 0;
    uint8_t startIdx = _histPage * 5;
    uint8_t endIdx   = (uint8_t)((startIdx + 5 < total) ? (startIdx + 5) : total);

    for (uint8_t i = startIdx; i < endIdx; ++i) {
      const MeasurementRecord& r = store.record(i);
      int16_t y = 86 + (i - startIdx) * 38;

      _tft.fillRoundRect(12, y, 456, 34, 5, COL_CARD);
      _tft.drawRoundRect(12, y, 456, 34, 5, COL_BORDER);
      _tft.fillCircle(26, y + 17, 5, bandColor(r.band));

      char rowLeft[40];
      snprintf(rowLeft, sizeof(rowLeft), "#%u  %s  P%03u",
               (unsigned)(i + 1), r.dateTimeStr, (unsigned)r.participantNum);
      _tft.setTextDatum(ML_DATUM);
      _tft.setTextColor(COL_TEXT, COL_CARD);
      _tft.drawString(rowLeft, 38, y + 17, 2);

      char rowRight[36];
      snprintf(rowRight, sizeof(rowRight), "Idx:%3d  %.2f uS  >",
               (int)lroundf(r.score), r.correctedUs);
      _tft.setTextDatum(MR_DATUM);
      _tft.setTextColor(bandColor(r.band), COL_CARD);
      _tft.drawString(rowRight, 460, y + 17, 2);
    }

    // Bottom pagination & tip bar
    Rect bPrev = {  12, 280, 96, 32 };
    Rect bNext = { 372, 280, 96, 32 };
    drawButton(bPrev, "< PREV", COL_CARD, _histPage > 0 ? COL_BLUE : COL_BORDER,
               _histPage > 0 ? COL_TEXT : COL_MUTED, 2);
    drawButton(bNext, "NEXT >", COL_CARD, (total > 5 && _histPage == 0) ? COL_BLUE : COL_BORDER,
               (total > 5 && _histPage == 0) ? COL_TEXT : COL_MUTED, 2);

    char pgTxt[38];
    snprintf(pgTxt, sizeof(pgTxt), "Page %u/%u  (Tap row for details)",
             (unsigned)(_histPage + 1), (unsigned)((total > 5) ? 2 : 1));
    _tft.setTextDatum(MC_DATUM);
    _tft.setTextColor(COL_MUTED, COL_BG);
    _tft.drawString(pgTxt, 240, 296, 2);
  }

  UiAction handleHistoryTouch(uint16_t tx, uint16_t ty, const StorageManager& store) {
    Rect tWk   = { 144, 48, 134, 30 };
    Rect bExp  = { 286, 48,  88, 30 };
    Rect bClr  = { 380, 48,  88, 30 };
    Rect bPrev = {  12, 280, 96, 32 };
    Rect bNext = { 372, 280, 96, 32 };

    if (tWk.contains(tx, ty))  { _screen = SCR_WEEKLY; _dirtyFull = true; return ACT_NONE; }
    if (bExp.contains(tx, ty)) return ACT_EXPORT_HISTORY;
    if (bClr.contains(tx, ty) && store.count() > 0) {
      _confirmClearOpen = true;
      drawClearConfirmModal();
      return ACT_NONE;
    }

    uint8_t total = store.count();
    if (bPrev.contains(tx, ty) && _histPage > 0) {
      _histPage--;
      _dirtyFull = true;
      return ACT_NONE;
    }
    if (bNext.contains(tx, ty) && total > 5 && _histPage == 0) {
      _histPage = 1;
      _dirtyFull = true;
      return ACT_NONE;
    }

    // Row selection -> open Record Detail screen
    uint8_t startIdx = _histPage * 5;
    uint8_t endIdx   = (uint8_t)((startIdx + 5 < total) ? (startIdx + 5) : total);
    for (uint8_t i = startIdx; i < endIdx; ++i) {
      Rect rowRect = { 12, (int16_t)(86 + (i - startIdx) * 38), 456, 34 };
      if (rowRect.contains(tx, ty)) {
        _selectedRecIdx = i;
        _screen         = SCR_HIST_DETAIL;
        _dirtyFull      = true;
        return ACT_NONE;
      }
    }
    return ACT_NONE;
  }

  // ==========================================================================
  // SCREEN 3B: INDIVIDUAL HISTORY RECORD DETAILS
  // ==========================================================================
  void drawHistDetailScreen(const StorageManager& store) {
    if (_selectedRecIdx >= store.count()) {
      _screen = SCR_HISTORY;
      _dirtyFull = true;
      return;
    }
    const MeasurementRecord& r = store.record(_selectedRecIdx);

    _tft.fillRoundRect(12, 50, 456, 212, 8, COL_CARD);
    _tft.drawRoundRect(12, 50, 456, 212, 8, bandColor(r.band));

    char line[64];
    _tft.setTextDatum(ML_DATUM);

    snprintf(line, sizeof(line), "Hydration Index: %.1f / 100  (%s)", r.score, bandName(r.band));
    _tft.setTextColor(bandColor(r.band), COL_CARD);
    _tft.drawString(line, 24, 70, 2);

    snprintf(line, sizeof(line), "Date/Time: %s (%s)",
             r.dateTimeStr, r.weekday < 7 ? WEEKDAY_SHORT[r.weekday] : "NA");
    _tft.setTextColor(COL_TEXT, COL_CARD);
    _tft.drawString(line, 24, 96, 2);

    snprintf(line, sizeof(line), "Conductance: %.2f uS (Comp: %.2f uS)", r.stableUs, r.correctedUs);
    _tft.drawString(line, 24, 120, 2);

    char tStr[10], hStr[10];
    if (isnan(r.tempC)) snprintf(tStr, sizeof(tStr), "N/A"); else snprintf(tStr, sizeof(tStr), "%.1fC", r.tempC);
    if (isnan(r.rhPct)) snprintf(hStr, sizeof(hStr), "N/A"); else snprintf(hStr, sizeof(hStr), "%.1f%%", r.rhPct);
    snprintf(line, sizeof(line), "Ambient: %s | %s (%s)", tStr, hStr, envStatusName(r.envStatus));
    _tft.drawString(line, 24, 144, 2);

    snprintf(line, sizeof(line), "Participant: P%03u (%s) | Site: %s | S%03u",
             (unsigned)r.participantNum,
             r.ageGroupIdx < AGE_GROUP_COUNT ? AGE_GROUP_LABELS[r.ageGroupIdx] : "N/A",
             r.siteIdx < SITE_COUNT ? SITE_KEYS[r.siteIdx] : "forearm",
             (unsigned)r.sessionNum);
    _tft.setTextColor(COL_MUTED, COL_CARD);
    _tft.drawString(line, 24, 170, 2);

    snprintf(line, sizeof(line), "Location: %s, %s, %s", r.city, r.region, r.country);
    _tft.drawString(line, 24, 194, 2);

    snprintf(line, sizeof(line), "Note: %s  |  Cal: %s", r.note, r.calVersion);
    _tft.drawString(line, 24, 218, 2);

    if (!isnan(r.latitude) && !isnan(r.longitude)) {
      snprintf(line, sizeof(line), "GPS: %.5f, %.5f", r.latitude, r.longitude);
    } else {
      snprintf(line, sizeof(line), "GPS: Not recorded");
    }
    _tft.drawString(line, 24, 242, 2);

    Rect bBack = { 12, 274, 140, 36 };
    drawButton(bBack, "< BACK TO LIST", COL_BLUE_BG, COL_BLUE, COL_TEXT, 2);
  }

  UiAction handleHistDetailTouch(uint16_t tx, uint16_t ty) {
    Rect bBack = { 12, 274, 140, 36 };
    if (bBack.contains(tx, ty)) {
      _screen = SCR_HISTORY;
      _dirtyFull = true;
    }
    return ACT_NONE;
  }

  // ==========================================================================
  // SCREEN 3C: WEEKLY TRENDS LINE GRAPH (inside History; NEVER invents days)
  // ==========================================================================
  void drawWeeklyScreen(const StorageManager& store) {
    drawHistoryTopTabs(store, true);

    const uint16_t pNum = store.metadata().participantNum;
    WeeklyTrendSummary wt = store.computeWeeklyTrend(pNum, _nowEpoch, _nowWeekday);

    // Plot area box
    const int16_t gx = 46, gy = 90, gw = 416, gh = 148;
    _tft.fillRoundRect(12, 84, 456, 178, 8, COL_CARD);
    _tft.drawRoundRect(12, 84, 456, 178, 8, COL_BORDER);

    // Horizontal Y-axis gridlines (0, 25, 50, 75, 100)
    _tft.setTextDatum(MR_DATUM);
    for (uint8_t step = 0; step <= 4; ++step) {
      int16_t py = gy + gh - (int16_t)((step * gh) / 4);
      _tft.drawFastHLine(gx, py, gw, COL_BORDER);
      char yLbl[6];
      snprintf(yLbl, sizeof(yLbl), "%u", (unsigned)(step * 25));
      _tft.setTextColor(COL_MUTED, COL_CARD);
      _tft.drawString(yLbl, gx - 6, py, 1);
    }

    // X-axis weekday labels (Mon..Sun)
    int16_t dayX[7];
    _tft.setTextDatum(TC_DATUM);
    for (uint8_t d = 0; d < 7; ++d) {
      dayX[d] = gx + 24 + (int16_t)((d * (gw - 48)) / 6);
      bool sel = (d == _selectedWeekday);
      _tft.setTextColor(sel ? COL_CYAN : COL_MUTED, COL_CARD);
      _tft.drawString(WEEKDAY_SHORT[d], dayX[d], gy + gh + 6, 1);
      if (sel) {
        _tft.drawFastHLine(dayX[d] - 12, gy + gh + 16, 24, COL_CYAN);
      }
    }

    if (wt.totalPlotted == 0) {
      _tft.setTextDatum(MC_DATUM);
      _tft.setTextColor(COL_MUTED, COL_CARD);
      char emptyMsg[48];
      if (_nowWeekday > 6) snprintf(emptyMsg, sizeof(emptyMsg), "Set the clock to see this graph.");
      else snprintf(emptyMsg, sizeof(emptyMsg), "No P%03u results in the last 7 days.", (unsigned)pNum);
      _tft.drawString(emptyMsg, gx + gw / 2, gy + gh / 2 - 8, 2);
      _tft.drawString("Missing days are never invented.", gx + gw / 2, gy + gh / 2 + 12, 1);
    } else {
      // Connect ONLY days that have recorded measurements
      int16_t prevX = -1, prevY = -1;
      for (uint8_t d = 0; d < 7; ++d) {
        if (!wt.hasData[d]) continue;
        int16_t py = gy + gh - (int16_t)((wt.avgScore[d] / 100.0f) * gh);
        if (prevX >= 0) {
          _tft.drawLine(prevX, prevY, dayX[d], py, COL_BLUE);
          _tft.drawLine(prevX, prevY + 1, dayX[d], py + 1, COL_BLUE);
        }
        prevX = dayX[d];
        prevY = py;
      }

      // Draw data points + numeric labels
      for (uint8_t d = 0; d < 7; ++d) {
        if (!wt.hasData[d]) continue;
        int16_t py = gy + gh - (int16_t)((wt.avgScore[d] / 100.0f) * gh);
        uint16_t ptCol = (d == _selectedWeekday) ? COL_CYAN : COL_BLUE;
        _tft.fillCircle(dayX[d], py, 5, ptCol);
        _tft.fillCircle(dayX[d], py, 2, COL_TEXT);

        char vLbl[8];
        snprintf(vLbl, sizeof(vLbl), "%d", (int)lroundf(wt.avgScore[d]));
        _tft.setTextDatum(BC_DATUM);
        _tft.setTextColor(COL_TEXT, COL_CARD);
        _tft.drawString(vLbl, dayX[d], py - 7, 1);
      }
    }

    // Bottom interactive daily detail bar
    Rect bDayL = {  12, 270,  46, 38 };
    Rect bDayR = { 422, 270,  46, 38 };
    drawButton(bDayL, "<", COL_CARD, COL_BLUE, COL_TEXT, 2);
    drawButton(bDayR, ">", COL_CARD, COL_BLUE, COL_TEXT, 2);

    _tft.fillRoundRect(64, 270, 352, 38, 6, COL_CARD_DARK);
    _tft.drawRoundRect(64, 270, 352, 38, 6, COL_BORDER);

    char dayInfo[72];
    if (!wt.hasData[_selectedWeekday]) {
      snprintf(dayInfo, sizeof(dayInfo), "P%03u %s: No recorded measurements",
               (unsigned)pNum, WEEKDAY_SHORT[_selectedWeekday]);
    } else {
      // List individual daily readings for selected weekday
      char vals[40] = "";
      uint8_t shown = 0;
      for (uint8_t i = 0; i < store.count() && shown < 4; ++i) {
        const MeasurementRecord& r = store.record(i);
        if (r.weekday == _selectedWeekday &&
            StorageManager::inWeeklyTrend(r, pNum, _nowEpoch, _nowWeekday)) {
          char tmp[10];
          snprintf(tmp, sizeof(tmp), "%s%d", shown > 0 ? "," : "", (int)lroundf(r.score));
          strncat(vals, tmp, sizeof(vals) - strlen(vals) - 1);
          shown++;
        }
      }
      snprintf(dayInfo, sizeof(dayInfo), "P%03u %s (%u): [%s] | Avg %.1f",
               (unsigned)pNum, WEEKDAY_SHORT[_selectedWeekday],
               (unsigned)wt.count[_selectedWeekday],
               vals,
               wt.avgScore[_selectedWeekday]);
    }
    _tft.setTextDatum(MC_DATUM);
    _tft.setTextColor(COL_TEXT, COL_CARD_DARK);
    _tft.drawString(dayInfo, 240, 289, 2);
  }

  UiAction handleWeeklyTouch(uint16_t tx, uint16_t ty, const StorageManager& store) {
    Rect tRec  = {  12, 48, 126, 30 };
    Rect bExp  = { 286, 48,  88, 30 };
    Rect bClr  = { 380, 48,  88, 30 };
    Rect bDayL = {  12, 270, 46, 38 };
    Rect bDayR = { 422, 270, 46, 38 };

    if (tRec.contains(tx, ty)) { _screen = SCR_HISTORY; _dirtyFull = true; return ACT_NONE; }
    if (bExp.contains(tx, ty)) return ACT_EXPORT_HISTORY;
    if (bClr.contains(tx, ty) && store.count() > 0) {
      _confirmClearOpen = true;
      drawClearConfirmModal();
      return ACT_NONE;
    }
    if (bDayL.contains(tx, ty)) {
      _selectedWeekday = (uint8_t)((_selectedWeekday + 6) % 7);
      _dirtyFull = true;
      return ACT_NONE;
    }
    if (bDayR.contains(tx, ty)) {
      _selectedWeekday = (uint8_t)((_selectedWeekday + 1) % 7);
      _dirtyFull = true;
      return ACT_NONE;
    }

    // Tap directly on any weekday column in the plot
    if (ty >= 88 && ty <= 258 && tx >= 46 && tx <= 462) {
      int idx = ((int)tx - 46) * 7 / 416;
      if (idx < 0) idx = 0;
      if (idx > 6) idx = 6;
      _selectedWeekday = (uint8_t)idx;
      _dirtyFull = true;
    }
    return ACT_NONE;
  }

  // ==========================================================================
  // SCREEN 4: METADATA INPUT (6 session fields)
  // ==========================================================================
  void drawStepperCard(int16_t x, int16_t y, int16_t w, const char* label, const char* val) {
    _tft.fillRoundRect(x, y, w, 62, 6, COL_CARD);
    _tft.drawRoundRect(x, y, w, 62, 6, COL_BORDER);
    _tft.setTextDatum(TL_DATUM);
    _tft.setTextColor(COL_MUTED, COL_CARD);
    _tft.drawString(label, x + 8, y + 6, 1);

    Rect bL = { (int16_t)(x + 8),         (int16_t)(y + 24), 38, 30 };
    Rect bR = { (int16_t)(x + w - 46),    (int16_t)(y + 24), 38, 30 };
    drawButton(bL, "<", COL_PURPLE_BG, COL_PURPLE, COL_TEXT, 2);
    drawButton(bR, ">", COL_PURPLE_BG, COL_PURPLE, COL_TEXT, 2);

    _tft.setTextDatum(MC_DATUM);
    _tft.setTextColor(COL_TEXT, COL_CARD);
    _tft.drawString(val, x + w / 2, y + 39, 2);
  }

  void drawMetadataScreen(const StorageManager& store, const char* dateTimeStr) {
    const SessionMetadata& m = store.metadata();
    char pStr[12], sStr[12];
    snprintf(pStr, sizeof(pStr), "P%03u", (unsigned)m.participantNum);
    snprintf(sStr, sizeof(sStr), "S%03u", (unsigned)m.sessionNum);

    const char* noteShow = (m.noteIdx == NOTE_PRESET_COUNT - 1 && m.customNote[0] != '\0')
                               ? m.customNote
                               : NOTE_PRESETS[m.noteIdx % NOTE_PRESET_COUNT];

    drawStepperCard( 12,  52, 224, "1. PARTICIPANT ID (CODE)", pStr);
    drawStepperCard(244,  52, 224, "2. AGE GROUP",             AGE_GROUP_LABELS[m.ageGroupIdx % AGE_GROUP_COUNT]);
    drawStepperCard( 12, 122, 224, "3. MEASUREMENT SITE",      SITE_LABELS[m.siteIdx % SITE_COUNT]);
    drawStepperCard(244, 122, 224, "4. SESSION NUMBER",        sStr);

    // 5. Auto-populated Date & Time (read-only)
    _tft.fillRoundRect(12, 192, 224, 62, 6, COL_CARD_DARK);
    _tft.drawRoundRect(12, 192, 224, 62, 6, COL_BORDER);
    _tft.setTextDatum(TL_DATUM);
    _tft.setTextColor(COL_MUTED, COL_CARD_DARK);
    _tft.drawString("5. DATE & TIME (AUTO)", 20, 198, 1);
    _tft.setTextDatum(MC_DATUM);
    _tft.setTextColor(COL_CYAN, COL_CARD_DARK);
    _tft.drawString(dateTimeStr, 124, 230, 2);

    // 6. Notes / Observations
    drawStepperCard(244, 192, 224, "6. NOTES / OBSERVATION",   noteShow);

    // Bottom bar
    _tft.setTextDatum(ML_DATUM);
    _tft.setTextColor(COL_MUTED, COL_BG);
    _tft.drawString("Avoid PII. Use participant codes only.", 14, 288, 2);

    Rect bSave = { 318, 266, 150, 42 };
    drawButton(bSave, "SAVE METADATA", COL_GREEN_BG, COL_GREEN, COL_TEXT, 2);
  }

  UiAction handleMetadataTouch(uint16_t tx, uint16_t ty, StorageManager& store) {
    SessionMetadata& m = store.metadata();

    // Row 1: Participant ID & Age Group
    if (Rect{  20,  76, 38, 30 }.contains(tx, ty)) { m.participantNum = (m.participantNum > 1) ? m.participantNum - 1 : 999; _dirtyFull = true; return ACT_NONE; }
    if (Rect{ 190,  76, 38, 30 }.contains(tx, ty)) { m.participantNum = (m.participantNum < 999) ? m.participantNum + 1 : 1; _dirtyFull = true; return ACT_NONE; }
    if (Rect{ 252,  76, 38, 30 }.contains(tx, ty)) { m.ageGroupIdx = (uint8_t)((m.ageGroupIdx + AGE_GROUP_COUNT - 1) % AGE_GROUP_COUNT); _dirtyFull = true; return ACT_NONE; }
    if (Rect{ 422,  76, 38, 30 }.contains(tx, ty)) { m.ageGroupIdx = (uint8_t)((m.ageGroupIdx + 1) % AGE_GROUP_COUNT); _dirtyFull = true; return ACT_NONE; }

    // Row 2: Site & Session #
    if (Rect{  20, 146, 38, 30 }.contains(tx, ty)) { m.siteIdx = (uint8_t)((m.siteIdx + SITE_COUNT - 1) % SITE_COUNT); _dirtyFull = true; return ACT_NONE; }
    if (Rect{ 190, 146, 38, 30 }.contains(tx, ty)) { m.siteIdx = (uint8_t)((m.siteIdx + 1) % SITE_COUNT); _dirtyFull = true; return ACT_NONE; }
    if (Rect{ 252, 146, 38, 30 }.contains(tx, ty)) { m.sessionNum = (m.sessionNum > 1) ? m.sessionNum - 1 : 999; _dirtyFull = true; return ACT_NONE; }
    if (Rect{ 422, 146, 38, 30 }.contains(tx, ty)) { m.sessionNum = (m.sessionNum < 999) ? m.sessionNum + 1 : 1; _dirtyFull = true; return ACT_NONE; }

    // Row 3: Notes
    if (Rect{ 252, 216, 38, 30 }.contains(tx, ty)) { m.noteIdx = (uint8_t)((m.noteIdx + NOTE_PRESET_COUNT - 1) % NOTE_PRESET_COUNT); _dirtyFull = true; return ACT_NONE; }
    if (Rect{ 422, 216, 38, 30 }.contains(tx, ty)) { m.noteIdx = (uint8_t)((m.noteIdx + 1) % NOTE_PRESET_COUNT); _dirtyFull = true; return ACT_NONE; }

    if (Rect{ 318, 266, 150, 42 }.contains(tx, ty)) return ACT_SAVE_METADATA;
    return ACT_NONE;
  }

  // ==========================================================================
  // SCREEN 5: GEOGRAPHICAL INFORMATION (6 location/GPS fields)
  // ==========================================================================
  void drawGeoScreen(const StorageManager& store) {
    const GeoInfo& g = store.geo();

    drawStepperCard( 12,  52, 224, "1. COUNTRY",       g.country);
    drawStepperCard(244,  52, 224, "2. REGION",        g.region);
    drawStepperCard( 12, 122, 224, "3. CITY / TOWN",   g.city);

    // 4 & 5: GPS Latitude & Longitude
    char latStr[20], lonStr[20];
    if (isnan(g.latitude))  snprintf(latStr, sizeof(latStr), "N/A (no GPS)");
    else                    snprintf(latStr, sizeof(latStr), "%.5f", g.latitude);
    if (isnan(g.longitude)) snprintf(lonStr, sizeof(lonStr), "N/A (no GPS)");
    else                    snprintf(lonStr, sizeof(lonStr), "%.5f", g.longitude);

    _tft.fillRoundRect(244, 122, 224, 62, 6, COL_CARD_DARK);
    _tft.drawRoundRect(244, 122, 224, 62, 6, COL_BORDER);
    _tft.setTextDatum(TL_DATUM);
    _tft.setTextColor(COL_MUTED, COL_CARD_DARK);
    _tft.drawString("4-5. GPS LAT / LON", 252, 128, 1);
    _tft.setTextColor(COL_TEXT, COL_CARD_DARK);
    _tft.drawString(latStr, 252, 146, 2);
    _tft.drawString(lonStr, 252, 164, 2);

    // 6: Location Acquisition Status + ESP32 GPS notice
    _tft.fillRoundRect(12, 192, 456, 62, 6, COL_CARD_DARK);
    _tft.drawRoundRect(12, 192, 456, 62, 6, COL_AMBER);
    _tft.setTextDatum(TL_DATUM);
    _tft.setTextColor(COL_AMBER, COL_CARD_DARK);
    char stBuf[48];
    snprintf(stBuf, sizeof(stBuf), "6. STATUS: %s",
             GEO_STATUS_LABELS[g.fixStatus % 3]);
    _tft.drawString(stBuf, 22, 200, 2);
    _tft.setTextColor(COL_MUTED, COL_CARD_DARK);
    _tft.drawString("ESP32 has no built-in GPS. Use presets or Serial 'g' sync.", 22, 228, 2);

    Rect bClearGps = {  12, 266, 150, 42 };
    Rect bSaveGeo  = { 318, 266, 150, 42 };
    drawButton(bClearGps, "CLEAR GPS",     COL_CARD,     COL_BORDER, COL_MUTED, 2);
    drawButton(bSaveGeo,  "SAVE LOCATION", COL_AMBER_BG, COL_AMBER,  COL_TEXT,  2);
  }

  // Coordinates belong to the previous place once a preset changes.
  static void dropGpsFix(GeoInfo& g) {
    g.latitude  = NAN;
    g.longitude = NAN;
    g.fixStatus = 0;
  }

  UiAction handleGeoTouch(uint16_t tx, uint16_t ty, StorageManager& store) {
    GeoInfo& g = store.geo();

    if (Rect{  20,  76, 38, 30 }.contains(tx, ty)) {
      g.countryIdx = (uint8_t)((g.countryIdx + COUNTRY_PRESET_COUNT - 1) % COUNTRY_PRESET_COUNT);
      strncpy(g.country, COUNTRY_PRESETS[g.countryIdx], sizeof(g.country) - 1);
      dropGpsFix(g);
      _dirtyFull = true;
      return ACT_NONE;
    }
    if (Rect{ 190,  76, 38, 30 }.contains(tx, ty)) {
      g.countryIdx = (uint8_t)((g.countryIdx + 1) % COUNTRY_PRESET_COUNT);
      strncpy(g.country, COUNTRY_PRESETS[g.countryIdx], sizeof(g.country) - 1);
      dropGpsFix(g);
      _dirtyFull = true;
      return ACT_NONE;
    }
    if (Rect{ 252,  76, 38, 30 }.contains(tx, ty)) {
      g.regionIdx = (uint8_t)((g.regionIdx + REGION_PRESET_COUNT - 1) % REGION_PRESET_COUNT);
      strncpy(g.region, REGION_PRESETS[g.regionIdx], sizeof(g.region) - 1);
      dropGpsFix(g);
      _dirtyFull = true;
      return ACT_NONE;
    }
    if (Rect{ 422,  76, 38, 30 }.contains(tx, ty)) {
      g.regionIdx = (uint8_t)((g.regionIdx + 1) % REGION_PRESET_COUNT);
      strncpy(g.region, REGION_PRESETS[g.regionIdx], sizeof(g.region) - 1);
      dropGpsFix(g);
      _dirtyFull = true;
      return ACT_NONE;
    }
    if (Rect{  20, 146, 38, 30 }.contains(tx, ty)) {
      g.cityIdx = (uint8_t)((g.cityIdx + CITY_PRESET_COUNT - 1) % CITY_PRESET_COUNT);
      strncpy(g.city, CITY_PRESETS[g.cityIdx], sizeof(g.city) - 1);
      dropGpsFix(g);
      _dirtyFull = true;
      return ACT_NONE;
    }
    if (Rect{ 190, 146, 38, 30 }.contains(tx, ty)) {
      g.cityIdx = (uint8_t)((g.cityIdx + 1) % CITY_PRESET_COUNT);
      strncpy(g.city, CITY_PRESETS[g.cityIdx], sizeof(g.city) - 1);
      dropGpsFix(g);
      _dirtyFull = true;
      return ACT_NONE;
    }
    if (Rect{ 12, 266, 150, 42 }.contains(tx, ty)) {
      g.latitude  = NAN;
      g.longitude = NAN;
      g.fixStatus = 2;
      _dirtyFull  = true;
      return ACT_NONE;
    }
    if (Rect{ 318, 266, 150, 42 }.contains(tx, ty)) return ACT_SAVE_GEO;
    return ACT_NONE;
  }

  // ---- Overlays (Clear Confirmation & Save Toast) ----
  void drawClearConfirmModal() {
    _tft.fillRoundRect(94, 86, 292, 156, 10, COL_BAR);
    _tft.drawRoundRect(94, 86, 292, 156, 10, COL_RED);
    _tft.setTextDatum(MC_DATUM);
    _tft.setTextColor(COL_RED, COL_BAR);
    _tft.drawString("Clear All History?", 240, 114, 4);
    _tft.setTextColor(COL_MUTED, COL_BAR);
    _tft.drawString("Deletes all saved measurements.", 240, 148, 2);
    _tft.drawString("Export CSV over Serial first if needed.", 240, 166, 1);

    drawButton(Rect{ 126, 186, 108, 40 }, "YES, CLEAR", COL_RED_BG, COL_RED, COL_RED, 2);
    drawButton(Rect{ 246, 186, 108, 40 }, "CANCEL",     COL_CARD,   COL_BORDER, COL_TEXT, 2);
  }

  void drawToastBanner() {
    _tft.fillRoundRect(90, 46, 300, 28, 6, COL_BAR);
    _tft.drawRoundRect(90, 46, 300, 28, 6, _toastColor);
    _tft.setTextDatum(MC_DATUM);
    _tft.setTextColor(_toastColor, COL_BAR);
    _tft.drawString(_toastMsg, 240, 60, 2);
  }
};
