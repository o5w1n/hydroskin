#pragma once

#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include "config.h"
#include "hydration_core.h"

#if USE_BME280
  #include <Adafruit_BME280.h>
#endif

// ============================================================================
// Stage 1-2: Sensor Acquisition, Calibrated ADC, Grove GSR Conversion, BME280,
// Contact Detection, Sweat Rejection & Stability State Machine
// ============================================================================

class SensorProcessor {
public:
  void begin() {
    pinMode(PIN_GSR_ADC, INPUT);
    analogReadResolution(12);
    analogSetPinAttenuation(PIN_GSR_ADC, ADC_11db);

    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);

#if USE_BME280
    connectBme280();
#endif

    resetSnapshot();
    startCalibration(millis());
  }

  bool isEnvSensorReady() const { return _envReady; }

  // BMP280 boards look identical and are often sold as BME280, but have no humidity sensor
  bool isBmp280Fitted() {
#if USE_BME280
    uint32_t id = _bme280.sensorID();
    return !_envReady && id >= 0x56 && id <= 0x58;
#else
    return false;
#endif
  }

  const SensorSnapshot& snapshot() const { return _snap; }

  // Start open-circuit calibration (electrodes must NOT touch skin)
  void startCalibration(uint32_t nowMs) {
    _snap.state      = STATE_CALIBRATING;
    _snap.contact    = false;
    _snap.score      = NAN;
    _snap.stableUs   = NAN;
    _snap.correctedUs = NAN;
    _snap.band       = BAND_NONE;
    _snap.progressPct  = 0;
    _snap.countdownSec = (uint8_t)(CAL_DURATION_MS / 1000UL);

    _calStartMs  = nowMs;
    _calCount    = 0;
    _calSum      = 0.0f;
    _calMin      = 1e9f;
    _calMax      = -1e9f;
    _faultStreak = 0;
    resetBuffers();
  }

  // Arm a new skin measurement session (from Start Measurement screen)
  void startMeasurement(uint32_t nowMs) {
    if (!_calibrated) {
      startCalibration(nowMs);
      return;
    }
    _armed            = true;
    _snap.state       = STATE_WAIT_CONTACT;
    _snap.score       = NAN;
    _snap.stableUs    = NAN;
    _snap.correctedUs = NAN;
    _snap.progressPct = 0;
    _snap.countdownSec = (uint8_t)((SETTLE_DURATION_MS / 1000UL) + (STABILITY_WINDOW_LEN / 10));
    _phaseStartMs     = nowMs;
    _sessionStartMs   = nowMs;
    _stabCount        = 0;
    _stabIdx          = 0;
  }

  // Cancel active measurement and return to IDLE
  void cancelMeasurement() {
    _armed             = false;
    _snap.state        = STATE_IDLE;
    _snap.progressPct  = 0;
    _snap.countdownSec = 0;
    _stabCount         = 0;
    _stabIdx           = 0;
  }

  bool isMeasuring() const {
    return _armed &&
           (_snap.state == STATE_WAIT_CONTACT ||
            _snap.state == STATE_SETTLING     ||
            _snap.state == STATE_STABILIZING  ||
            _snap.state == STATE_RISING       ||
            _snap.state == STATE_UNSTABLE);
  }

  bool isCalibrated() const { return _calibrated; }

  // Poll BME280 (and optional skin-temperature sensor) at 1 Hz
  void pollEnvironment() {
#if USE_BME280
    // The library returns garbage instead of NAN once the sensor is unplugged, so
    // probe first. Reconnecting also restores its settings after a power loss.
    if (_envReady && !bme280Responds()) _envReady = false;
    if (!_envReady) connectBme280();

    if (_envReady && _bme280.takeForcedMeasurement()) {
      float t = _bme280.readTemperature();
      float h = _bme280.readHumidity();
      if (!isnan(t) && !isnan(h)) {
        _snap.tempC     = t;
        _snap.rhPct     = h;
        _snap.envStatus = evaluateEnvironment(t, h);
      } else {
        _snap.tempC     = NAN;
        _snap.rhPct     = NAN;
        _snap.envStatus = ENV_FAULT;
      }
    } else {
      _snap.tempC     = NAN;
      _snap.rhPct     = NAN;
      _snap.envStatus = ENV_FAULT;
    }
#else
    _snap.tempC     = NAN;
    _snap.rhPct     = NAN;
    _snap.envStatus = ENV_FAULT;
#endif

#if USE_SKIN_TEMP_SENSOR
    // Hook for future IR / NTC skin thermometer (e.g., MLX90614)
    _snap.skinTempC = NAN;
#else
    _snap.skinTempC = NAN;
#endif
  }

  // Main 10 Hz acquisition & state-machine step (non-blocking)
  void sampleGsr(uint32_t nowMs) {
    _snap.timestampMs = nowMs;

    // Raw 12-bit count for FMEA rail check + eFuse-calibrated mV to fix ESP32 ADC nonlinearity
    uint16_t raw = (uint16_t)analogRead(PIN_GSR_ADC);
    float mv     = (float)analogReadMilliVolts(PIN_GSR_ADC);
    float adcLin = (mv / ADC_VCC_MV) * ADC_MAX_COUNTS;
    if (adcLin < 0.0f) adcLin = 0.0f;
    if (adcLin > ADC_MAX_COUNTS) adcLin = ADC_MAX_COUNTS;

    _snap.rawAdc     = raw;
    _snap.millivolts = mv;

    // FMEA ADC rail-fault check (short to GND or saturated open high)
    if (raw <= ADC_FAULT_LOW || raw >= ADC_FAULT_HIGH) {
      if (_faultStreak < 255) _faultStreak++;
    } else {
      _faultStreak = 0;
    }

    if (_faultStreak >= ADC_FAULT_CONSEC) {
      _snap.state       = STATE_RANGE_ERR;
      _snap.contact     = false;
      _snap.progressPct = 0;
      return;
    } else if (_snap.state == STATE_RANGE_ERR) {
      _snap.state = _armed ? STATE_WAIT_CONTACT : (_calibrated ? STATE_IDLE : STATE_CALIBRATING);
    }

    // 10-sample (1.0 s) float moving average
    pushMovingAverage(adcLin);
    float smoothed    = computeMovingAverage();
    _snap.smoothedAdc = smoothed;

    // Handle calibration states first
    if (_snap.state == STATE_CALIBRATING) {
      stepCalibration(nowMs, adcLin);
      return;
    }
    if (_snap.state == STATE_CAL_FAILED) {
      uint32_t elapsed = nowMs - _calFailMs;
      _snap.countdownSec = (elapsed < CAL_RETRY_DELAY_MS)
                               ? (uint8_t)((CAL_RETRY_DELAY_MS - elapsed + 999UL) / 1000UL)
                               : 0;
      if (elapsed >= CAL_RETRY_DELAY_MS) {
        startCalibration(nowMs);
      }
      return;
    }

    // Convert smoothed 12-bit reading to resistance (Ohm) and conductance (uS)
    // Official Seeed Grove GSR 12-bit formula:
    //   R = ((4096 + 2 * adc) * 10000) / (A_cal - adc)
    //   G = 1e6 / R
    float denom = _snap.idleAdc - smoothed;
    if (denom <= GSR_DENOM_MIN_COUNTS) {
      _snap.resistanceOhm = 1e9f;
      _snap.conductanceUs = 0.0f;
    } else {
      float rOhm = ((4096.0f + 2.0f * smoothed) * 10000.0f) / denom;
      _snap.resistanceOhm = rOhm;
      _snap.conductanceUs = (rOhm > 1.0f) ? (1000000.0f / rOhm) : 0.0f;
    }

    // Relative contact detection with hysteresis
    float onThresh  = _snap.idleConductanceUs + CONTACT_MARGIN_US;
    float offThresh = onThresh - CONTACT_HYST_US;
    if (!_snap.contact && _snap.conductanceUs >= onThresh) {
      _snap.contact = true;
    } else if (_snap.contact && _snap.conductanceUs < offThresh) {
      _snap.contact = false;
    }

    // If not actively running a measurement session (IDLE or RESULT already latched)
    if (!_armed || _snap.state == STATE_RESULT) {
      return;
    }

    // Armed measurement state machine: WAIT_CONTACT -> SETTLING -> STABILIZING -> RESULT
    if (!_snap.contact) {
      _snap.state        = STATE_WAIT_CONTACT;
      _snap.progressPct  = 0;
      _snap.countdownSec = (uint8_t)((SETTLE_DURATION_MS / 1000UL) + (STABILITY_WINDOW_LEN / 10));
      _stabCount         = 0;
      _stabIdx           = 0;
      return;
    }

    // Contact just established
    if (_snap.state == STATE_WAIT_CONTACT) {
      _snap.state   = STATE_SETTLING;
      _phaseStartMs = nowMs;
      _stabCount    = 0;
      _stabIdx      = 0;
    }

    if (_snap.state == STATE_SETTLING) {
      uint32_t elapsed = nowMs - _phaseStartMs;
      uint32_t totalMs = SETTLE_DURATION_MS + (STABILITY_WINDOW_LEN * SAMPLE_INTERVAL_MS);
      if (elapsed < SETTLE_DURATION_MS) {
        _snap.progressPct  = (uint8_t)((elapsed * 100UL) / totalMs);
        _snap.countdownSec = (uint8_t)(((totalMs - elapsed) + 999UL) / 1000UL);
        return;
      }
      _snap.state   = STATE_STABILIZING;
      _phaseStartMs = nowMs;
      _stabCount    = 0;
      _stabIdx      = 0;
    }

    // Collect 3.0 s stability window (30 samples at 10 Hz)
    pushStabilitySample(_snap.conductanceUs);

    uint32_t totalWindowMs = STABILITY_WINDOW_LEN * SAMPLE_INTERVAL_MS;
    uint32_t settleTotalMs = SETTLE_DURATION_MS + totalWindowMs;
    uint32_t filledMs      = (uint32_t)_stabCount * SAMPLE_INTERVAL_MS;
    uint32_t doneMs        = SETTLE_DURATION_MS + filledMs;

    _snap.progressPct  = (doneMs >= settleTotalMs) ? 98 : (uint8_t)((doneMs * 100UL) / settleTotalMs);
    _snap.countdownSec = (doneMs >= settleTotalMs) ? 0 : (uint8_t)(((settleTotalMs - doneMs) + 999UL) / 1000UL);

    if (_stabCount < STABILITY_WINDOW_LEN) {
      _snap.state = STATE_STABILIZING;
      return;
    }

    // Evaluate window mean, peak-to-peak range, and linear slope (sweat detection)
    float wMean  = 0.0f;
    float wRange = 0.0f;
    float wSlope = 0.0f;
    computeStabilityMetrics(&wMean, &wRange, &wSlope);

    _snap.windowRangeUs     = wRange;
    _snap.windowSlopeUsPerS = wSlope;

    float maxAllowedRange = fmaxf(STABILITY_MIN_RANGE_US, STABILITY_REL_RANGE * wMean);

    if (wSlope > STABILITY_MAX_SLOPE_US) {
      _snap.state = STATE_RISING;     // Rapid upward rise -> likely sweat or electrode wetting
      return;
    }
    if (wRange > maxAllowedRange) {
      _snap.state = STATE_UNSTABLE;   // Pressure / motion fluctuation
      return;
    }

    // Signal is stable -> latch final measurement and compute compensated hydration score
    _snap.stableUs = wMean;
    // BAND_NONE: each result is independent, so the previous person's band must not bias it.
    HydrationEval eval = evaluateHydration(_snap.stableUs, _snap.tempC, _snap.rhPct, BAND_NONE);
    _snap.correctedUs    = eval.correctedUs;
    _snap.envCompApplied = eval.envCompApplied;
    _snap.envStatus      = eval.envStatus;
    _snap.score          = eval.score;
    _snap.band           = eval.band;

    _snap.state        = STATE_RESULT;
    _snap.progressPct  = 100;
    _snap.countdownSec = 0;
    _armed             = false;
  }

private:
#if USE_BME280
  Adafruit_BME280 _bme280;
  uint8_t         _bmeAddr = BME280_I2C_ADDR;

  bool bme280Responds() {
    Wire.beginTransmission(_bmeAddr);
    return Wire.endTransmission() == 0;
  }

  void connectBme280() {
    _bmeAddr  = BME280_I2C_ADDR;
    _envReady = _bme280.begin(_bmeAddr);
    if (!_envReady) {
      _bmeAddr  = BME280_I2C_ADDR_ALT;
      _envReady = _bme280.begin(_bmeAddr);
    }
    if (_envReady) {
      // One reading per poll, asleep in between: continuous mode warms the chip and
      // skews the ambient temperature. Pressure is not used.
      _bme280.setSampling(Adafruit_BME280::MODE_FORCED,
                          Adafruit_BME280::SAMPLING_X1,
                          Adafruit_BME280::SAMPLING_NONE,
                          Adafruit_BME280::SAMPLING_X1,
                          Adafruit_BME280::FILTER_OFF);
      delay(10); // Let the first conversion finish; until then the data registers are blank
    }
  }
#endif
  bool           _envReady   = false;
  bool           _calibrated = false;
  bool           _armed      = false;
  uint8_t        _faultStreak = 0;

  SensorSnapshot _snap;

  // Calibration accumulators
  uint32_t _calStartMs = 0;
  uint32_t _calFailMs  = 0;
  uint16_t _calCount   = 0;
  float    _calSum     = 0.0f;
  float    _calMin     = 0.0f;
  float    _calMax     = 0.0f;

  // Moving average ring buffer
  float    _maBuf[MA_WINDOW_SIZE];
  uint8_t  _maIdx   = 0;
  uint8_t  _maCount = 0;

  // 3 s stability ring buffer (chronological extraction via _stabIdx)
  float    _stabBuf[STABILITY_WINDOW_LEN];
  uint8_t  _stabIdx   = 0;
  uint8_t  _stabCount = 0;

  uint32_t _phaseStartMs   = 0;
  uint32_t _sessionStartMs = 0;

  void resetSnapshot() {
    memset(&_snap, 0, sizeof(_snap));
    _snap.state             = STATE_CALIBRATING;
    _snap.idleAdc           = 2048.0f;
    _snap.idleConductanceUs = 0.0f;
    _snap.stableUs          = NAN;
    _snap.correctedUs       = NAN;
    _snap.tempC             = NAN;
    _snap.rhPct             = NAN;
    _snap.skinTempC         = NAN;
    _snap.score             = NAN;
    _snap.envStatus         = ENV_FAULT;
    _snap.band              = BAND_NONE;
  }

  void resetBuffers() {
    _maIdx     = 0;
    _maCount   = 0;
    _stabIdx   = 0;
    _stabCount = 0;
    for (uint8_t i = 0; i < MA_WINDOW_SIZE; ++i)       _maBuf[i]   = 0.0f;
    for (uint8_t i = 0; i < STABILITY_WINDOW_LEN; ++i) _stabBuf[i] = 0.0f;
  }

  void pushMovingAverage(float val) {
    _maBuf[_maIdx] = val;
    _maIdx = (uint8_t)((_maIdx + 1) % MA_WINDOW_SIZE);
    if (_maCount < MA_WINDOW_SIZE) _maCount++;
  }

  float computeMovingAverage() const {
    if (_maCount == 0) return 0.0f;
    float sum = 0.0f;
    for (uint8_t i = 0; i < _maCount; ++i) sum += _maBuf[i];
    return sum / (float)_maCount;
  }

  void pushStabilitySample(float gUs) {
    _stabBuf[_stabIdx] = gUs;
    _stabIdx = (uint8_t)((_stabIdx + 1) % STABILITY_WINDOW_LEN);
    if (_stabCount < STABILITY_WINDOW_LEN) _stabCount++;
  }

  void computeStabilityMetrics(float* outMean, float* outRange, float* outSlope) const {
    const uint8_t n = _stabCount;
    float sum = 0.0f;
    float minV = 1e9f;
    float maxV = -1e9f;

    // Linear regression slope over chronological order (dt = 0.1 s per sample)
    float sumT  = 0.0f;
    float sumTT = 0.0f;
    float sumTG = 0.0f;

    uint8_t startIdx = (_stabCount == STABILITY_WINDOW_LEN) ? _stabIdx : 0;
    for (uint8_t k = 0; k < n; ++k) {
      float g = _stabBuf[(startIdx + k) % STABILITY_WINDOW_LEN];
      float t = (float)k * ((float)SAMPLE_INTERVAL_MS / 1000.0f);
      sum   += g;
      sumT  += t;
      sumTT += t * t;
      sumTG += t * g;
      if (g < minV) minV = g;
      if (g > maxV) maxV = g;
    }

    float mean = sum / (float)n;
    float denom = (float)n * sumTT - sumT * sumT;
    float slope = (fabsf(denom) > 1e-6f) ? (((float)n * sumTG - sumT * sum) / denom) : 0.0f;

    *outMean  = mean;
    *outRange = maxV - minV;
    *outSlope = slope;
  }

  void stepCalibration(uint32_t nowMs, float adcLin) {
    _calSum += adcLin;
    _calCount++;
    if (adcLin < _calMin) _calMin = adcLin;
    if (adcLin > _calMax) _calMax = adcLin;

    uint32_t elapsed = nowMs - _calStartMs;
    _snap.progressPct  = (elapsed >= CAL_DURATION_MS) ? 100 : (uint8_t)((elapsed * 100UL) / CAL_DURATION_MS);
    _snap.countdownSec = (elapsed >= CAL_DURATION_MS) ? 0 : (uint8_t)(((CAL_DURATION_MS - elapsed) + 999UL) / 1000UL);

    if (elapsed < CAL_DURATION_MS) {
      return;
    }

    float meanOpen = (_calCount > 0) ? (_calSum / (float)_calCount) : 0.0f;
    float spread   = _calMax - _calMin;

    bool ok = (_calCount >= CAL_MIN_SAMPLES) &&
              (spread <= CAL_MAX_SPREAD_COUNTS) &&
              (meanOpen >= CAL_OPEN_MIN_COUNTS) &&
              (meanOpen <= CAL_OPEN_MAX_COUNTS);

    if (!ok) {
      _calibrated       = false;
      _snap.state       = STATE_CAL_FAILED;
      _calFailMs        = nowMs;
      _snap.progressPct = 0;
      return;
    }

    // Valid open-circuit baseline established (no artificial +400 offset)
    _snap.idleAdc           = meanOpen;
    _snap.idleConductanceUs = 0.0f;
    _calibrated             = true;
    _snap.state             = _armed ? STATE_WAIT_CONTACT : STATE_IDLE;
    _snap.progressPct       = 0;
    _snap.countdownSec      = 0;
  }
};
