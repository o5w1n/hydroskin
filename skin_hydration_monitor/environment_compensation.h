#pragma once

#include <math.h>
#include <stdbool.h>
#include "config.h"
#include "calibration.h"

// ============================================================================
// Stage 3: Environmental Assessment & Compensation
// Pure C++ (no Arduino.h) for identical execution on ESP32 and host PC tests.
// ============================================================================

struct EnvCompResult {
  float     correctedUs;
  float     deltaTempUs;
  float     deltaRhUs;
  EnvStatus status;
  bool      compApplied;
};

// Classify BME280 ambient temperature and relative humidity against EEMCO
// (20-22 C, 40-60% RH) and empirical thermal-sweating / chamber limits.
inline EnvStatus evaluateEnvironment(float tempC, float rhPct) {
  if (isnan(tempC) || isnan(rhPct)) {
    return ENV_FAULT;
  }
  if (tempC < -10.0f || tempC > 60.0f || rhPct < 0.0f || rhPct > 100.0f) {
    return ENV_FAULT;
  }
  if (tempC >= ENV_IDEAL_T_MIN_C && tempC <= ENV_IDEAL_T_MAX_C &&
      rhPct >= ENV_IDEAL_H_MIN_PCT && rhPct <= ENV_IDEAL_H_MAX_PCT) {
    return ENV_OK;
  }
  if (tempC >= ENV_WARN_T_MIN_C && tempC <= ENV_WARN_T_MAX_C &&
      rhPct >= ENV_VALID_H_MIN_PCT && rhPct <= ENV_VALID_H_MAX_PCT) {
    return ENV_WARN;
  }
  return ENV_OUT;
}

// Apply validated linear environmental compensation when enabled in calibration.h:
//   G_corrected = G_stable - beta_T * (T - T0) - beta_H * (H - H0)
// When CAL_ENV_COMP_ACTIVE is false or BME280 readings are invalid, passes
// G_stable through unmodified so unvalidated coefficients never corrupt data.
inline EnvCompResult applyEnvironmentCompensation(
    float stableUs,
    float tempC,
    float rhPct,
    bool  compActive = CAL_ENV_COMP_ACTIVE,
    float t0         = CAL_T0_C,
    float h0         = CAL_H0_PCT,
    float betaT      = CAL_BETA_T,
    float betaH      = CAL_BETA_H) {
  EnvCompResult out;
  out.status      = evaluateEnvironment(tempC, rhPct);
  out.deltaTempUs = 0.0f;
  out.deltaRhUs   = 0.0f;
  out.compApplied = false;
  out.correctedUs = stableUs;

  if (isnan(stableUs) || !compActive || out.status == ENV_FAULT) {
    return out;
  }

  out.deltaTempUs = betaT * (tempC - t0);
  out.deltaRhUs   = betaH * (rhPct - h0);
  float gCorr     = stableUs - out.deltaTempUs - out.deltaRhUs;
  if (gCorr < CAL_G_FLOOR_US) {
    gCorr = CAL_G_FLOOR_US;
  }

  out.correctedUs = gCorr;
  out.compApplied = true;
  return out;
}
