#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <math.h>

// ============================================================================
// Hardware Configuration — ESP32 DevKit v1 + Grove GSR v1.2 + BME280 + ILI9488
// ============================================================================
// Pin map avoids ESP32 boot-strapping conflicts (GPIO 0, 2, 12) and keeps GSR
// on ADC1 (GPIO 34) so analog readings remain valid while Wi-Fi is active.
// TFT SPI pins (MOSI=23, MISO=19, SCLK=18, CS=5, DC=27, RST=26, T_CS=25) are
// configured inside TFT_eSPI's User_Setup.h (see User_Setup_ILI9488_ESP32.h).

#define PIN_GSR_ADC         34      // ADC1_CH6 (input-only). Power Grove GSR from 3.3V!
#define PIN_I2C_SDA         21      // BME280 SDA
#define PIN_I2C_SCL         22      // BME280 SCL
#define PIN_TFT_BL          32      // TFT backlight PWM pin (brightness control)

// Optional future hardware hooks (0 = not fitted, 1 = fitted)
#define USE_BME280             1
#define USE_SKIN_TEMP_SENSOR  0     // Set 1 if an external skin-temp probe is added
#define USE_WIFI_NTP          0     // Set 1 and enter credentials below for NTP clock sync
#define USE_WATCHDOG          1     // 8-second hardware watchdog (set 0 if debugging)
#define USE_BATTERY_MONITOR   0     // Set 1 if a 1:1 voltage divider is wired to PIN_BAT_ADC
#define PIN_BAT_ADC          35

#define BME280_I2C_ADDR     0x76    // Most breakout boards (SDO low)
#define BME280_I2C_ADDR_ALT 0x77    // Adafruit boards (SDO high); tried automatically

// Optional Wi-Fi / NTP credentials (only used when USE_WIFI_NTP == 1)
#define WIFI_SSID           "YOUR_WIFI_SSID"
#define WIFI_PASSWORD       "YOUR_WIFI_PASSWORD"
#define NTP_SERVER          "pool.ntp.org"
#define GMT_OFFSET_SEC      0       // Ghana (GMT / UTC+0)
#define DAYLIGHT_OFFSET_SEC 0

// ============================================================================
// ADC & Grove GSR v1.2 Conversion Parameters
// ============================================================================
#define ADC_VCC_MV              3300.0f
#define ADC_MAX_COUNTS          4095.0f
#define ADC_FAULT_LOW           20      // FMEA short-to-GND threshold
#define ADC_FAULT_HIGH          4075    // FMEA open/saturated-high threshold
#define ADC_FAULT_CONSEC        3       // Consecutive bad samples before RANGE_ERR

// Valid open-circuit calibration window (potentiometer tuned near mid-rail ~2048)
#define CAL_DURATION_MS         5000UL
#define CAL_MIN_SAMPLES         20
#define CAL_MAX_SPREAD_COUNTS   60.0f
#define CAL_OPEN_MIN_COUNTS     800.0f
#define CAL_OPEN_MAX_COUNTS     3900.0f
#define CAL_RETRY_DELAY_MS      3000UL

// Grove GSR 12-bit asymptote safety margin (prevents divide-by-zero / negative R)
#define GSR_DENOM_MIN_COUNTS    5.0f

// ============================================================================
// Sampling, Filtering, Contact & Sweat/Stability Parameters
// ============================================================================
#define SAMPLE_INTERVAL_MS      100UL   // 10 Hz acquisition
#define ENV_INTERVAL_MS         1000UL  // 1 Hz BME280 poll
#define UI_INTERVAL_MS          250UL   // 4 Hz partial UI refresh
#define LOG_INTERVAL_MS         1000UL  // 1 Hz serial CSV log
#define WDT_TIMEOUT_SEC         8

#define MA_WINDOW_SIZE          10      // 1.0 s moving average at 10 Hz
#define CONTACT_MARGIN_US       1.5f    // Relative contact threshold above open-circuit idle
#define CONTACT_HYST_US         0.5f    // Release hysteresis

// Sweat & stability gating (rejects fast sweat spikes; waits for steady plateau)
#define SETTLE_DURATION_MS      5000UL  // 5 s initial electrode-skin settling countdown
#define STABILITY_WINDOW_LEN    30      // 3.0 s window at 10 Hz
#define STABILITY_MIN_RANGE_US  0.6f    // Max allowed peak-to-peak floor (µS)
#define STABILITY_REL_RANGE     0.08f   // Or 8% of window mean, whichever is larger
#define STABILITY_MAX_SLOPE_US  0.15f   // Max allowed upward drift (µS/s); above -> RISING (sweat)
#define MEASURE_TIMEOUT_MS      25000UL // Soft warning if signal stays unstable >25 s

// ============================================================================
// EEMCO & Literature Environmental Operating Gates
// Sources: Berardesca (1997, 2018), du Plessis (2013), Tagami (1980), Cravello & Ferri (2008)
// ============================================================================
#define ENV_IDEAL_T_MIN_C       20.0f
#define ENV_IDEAL_T_MAX_C       22.0f
#define ENV_IDEAL_H_MIN_PCT     40.0f
#define ENV_IDEAL_H_MAX_PCT     60.0f

// Empirical chamber validity / thermal-sweating warning thresholds
#define ENV_WARN_T_MIN_C        18.0f
#define ENV_WARN_T_MAX_C        25.0f   // >25 °C increases thermal sweating risk (Tagami 1980)
#define ENV_VALID_T_MAX_C       30.0f   // Cravello & Ferri (2008) upper bound
#define ENV_VALID_H_MIN_PCT     25.0f
#define ENV_VALID_H_MAX_PCT     85.0f

// ============================================================================
// History & Metadata Limits
// ============================================================================
#define HISTORY_MAX_RECORDS     10

// ============================================================================
// Enumerations & Shared Data Structures
// ============================================================================
enum MeasureState : uint8_t {
  STATE_IDLE = 0,          // Waiting for user to tap START
  STATE_CALIBRATING,       // 5 s open-circuit calibration
  STATE_CAL_FAILED,        // Calibration rejected (touched or noisy); auto-retry
  STATE_WAIT_CONTACT,      // Measurement armed; waiting for skin electrode contact
  STATE_SETTLING,          // Contact detected; 5 s settling countdown
  STATE_STABILIZING,       // Collecting 3 s stability window
  STATE_RISING,            // Upward conductance drift > 0.15 µS/s (possible sweat)
  STATE_UNSTABLE,          // Window range exceeds threshold (movement / pressure shift)
  STATE_RESULT,            // Stable measurement captured
  STATE_RANGE_ERR          // FMEA ADC rail fault (short or disconnected/saturated)
};

enum EnvStatus : uint8_t {
  ENV_FAULT = 0,           // BME280 missing or returning NaN/implausible values
  ENV_OK,                  // Inside EEMCO clinical band (20–22 °C, 40–60% RH)
  ENV_WARN,                // Acceptable non-clinical range, outside strict EEMCO band
  ENV_OUT                  // Extreme temp/RH or >25 °C thermal sweating risk
};

enum HydrationBand : uint8_t {
  BAND_NONE = 0,
  BAND_LOW,                // Low / Very Dry (RED)
  BAND_MODERATE,           // Moderate / Dry (YELLOW/AMBER)
  BAND_GOOD                // Good / Well Hydrated (GREEN)
};

struct SessionMetadata {
  uint16_t participantNum; // Formatted as P001..P999
  uint8_t  ageGroupIdx;    // 0:18-24, 1:25-34, 2:35-44, 3:45-54, 4:55+, 5:N/A
  uint8_t  siteIdx;        // 0:forearm, 1:palm, 2:upper_arm, 3:dorsal_hand, 4:shin
  uint16_t sessionNum;     // Formatted as S001..S999
  uint8_t  noteIdx;        // Preset condition tag (0..5)
  char     customNote[28]; // Optional serial-entered observation (no PII)
};

struct GeoInfo {
  uint8_t  countryIdx;     // Preset index (0=Ghana, 1=Nigeria, 2=Kenya, 3=Other)
  uint8_t  regionIdx;      // Preset index (0=Greater Accra, 1=Ashanti, 2=Central, 3=Eastern, 4=Other)
  uint8_t  cityIdx;        // Preset index (0=Accra, 1=Haatso, 2=Kumasi, 3=Tema, 4=Other)
  char     country[20];
  char     region[24];
  char     city[24];
  float    latitude;       // NAN when no GPS/phone fix
  float    longitude;      // NAN when no GPS/phone fix
  uint8_t  fixStatus;      // 0=Manual Preset, 1=Serial/Phone GPS, 2=No GPS Fix
};

struct SensorSnapshot {
  uint32_t     timestampMs;
  MeasureState state;
  bool         contact;
  uint16_t     rawAdc;
  float        millivolts;
  float        smoothedAdc;
  float        idleAdc;
  float        idleConductanceUs;
  float        resistanceOhm;
  float        conductanceUs;      // Filtered instantaneous conductance (µS)
  float        stableUs;           // Mean of 3 s stable window (µS)
  float        correctedUs;        // Environment-compensated conductance (µS)
  float        windowRangeUs;      // Stability window peak-to-peak (µS)
  float        windowSlopeUsPerS;  // Stability window drift rate (µS/s)
  float        tempC;              // BME280 ambient temperature (°C), NAN on fault
  float        rhPct;              // BME280 ambient relative humidity (%), NAN on fault
  float        skinTempC;          // Optional skin temperature (°C), NAN if not fitted
  EnvStatus    envStatus;
  bool         envCompApplied;
  float        score;              // 0–100 hydration index (NAN if not in RESULT)
  HydrationBand band;
  uint8_t      progressPct;        // 0–100 measurement progress bar
  uint8_t      countdownSec;       // Remaining countdown seconds
};

struct MeasurementRecord {
  uint32_t     epoch;              // Unix timestamp if synced, else seconds since boot
  char         dateTimeStr[20];    // "YYYY-MM-DD HH:MM"
  uint8_t      weekday;            // 0=Mon, 1=Tue, 2=Wed, 3=Thu, 4=Fri, 5=Sat, 6=Sun, 255=Unknown
  float        score;
  HydrationBand band;
  float        stableUs;
  float        correctedUs;
  float        tempC;
  float        rhPct;
  float        skinTempC;
  EnvStatus    envStatus;
  uint16_t     participantNum;
  uint8_t      ageGroupIdx;
  uint8_t      siteIdx;
  uint16_t     sessionNum;
  char         note[28];
  char         city[24];
  char         region[24];
  char         country[20];
  float        latitude;
  float        longitude;
  char         calVersion[24];
};

// Shared label lookup helpers (const char* only; avoids Arduino String heap fragmentation)
static const char* const AGE_GROUP_LABELS[] = {
  "18-24", "25-34", "35-44", "45-54", "55+", "N/A"
};
static const uint8_t AGE_GROUP_COUNT = 6;

static const char* const SITE_KEYS[] = {
  "forearm", "palm", "upper_arm", "dorsal_hand", "shin"
};
static const char* const SITE_LABELS[] = {
  "Volar Forearm", "Palm", "Upper Arm", "Dorsal Hand", "Shin"
};
static const uint8_t SITE_COUNT = 5;

static const char* const NOTE_PRESETS[] = {
  "Standard rest", "Post-wash", "Moisturized", "Warm room", "Dry air", "Custom"
};
static const uint8_t NOTE_PRESET_COUNT = 6;

static const char* const COUNTRY_PRESETS[] = {
  "Ghana", "Nigeria", "Kenya", "Other"
};
static const uint8_t COUNTRY_PRESET_COUNT = 4;

static const char* const REGION_PRESETS[] = {
  "Greater Accra", "Ashanti", "Central", "Eastern", "Other"
};
static const uint8_t REGION_PRESET_COUNT = 5;

static const char* const CITY_PRESETS[] = {
  "Accra", "Haatso", "Kumasi", "Tema", "Other"
};
static const uint8_t CITY_PRESET_COUNT = 5;

static const char* const GEO_STATUS_LABELS[] = {
  "Manual Preset", "Phone/Serial Sync", "No GPS Fix"
};

static const char* const WEEKDAY_SHORT[] = {
  "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"
};

inline const char* measureStateName(MeasureState s) {
  switch (s) {
    case STATE_IDLE:         return "IDLE";
    case STATE_CALIBRATING:  return "CALIBRATING";
    case STATE_CAL_FAILED:   return "CAL_FAILED";
    case STATE_WAIT_CONTACT: return "NO_CONTACT";
    case STATE_SETTLING:     return "SETTLING";
    case STATE_STABILIZING:  return "STABILIZING";
    case STATE_RISING:       return "RISING";
    case STATE_UNSTABLE:     return "UNSTABLE";
    case STATE_RESULT:       return "RESULT";
    case STATE_RANGE_ERR:    return "RANGE_ERR";
    default:                 return "UNKNOWN";
  }
}

inline const char* envStatusName(EnvStatus e) {
  switch (e) {
    case ENV_OK:    return "ENV_OK";
    case ENV_WARN:  return "ENV_WARN";
    case ENV_OUT:   return "ENV_OUT";
    case ENV_FAULT: return "ENV_FAULT";
    default:        return "ENV_FAULT";
  }
}

inline const char* bandName(HydrationBand b) {
  switch (b) {
    case BAND_LOW:      return "LOW / VERY DRY";
    case BAND_MODERATE: return "MODERATE";
    case BAND_GOOD:     return "GOOD HYDRATION";
    default:            return "--";
  }
}
