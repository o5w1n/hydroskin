#pragma once

#include <stdint.h>
#include <math.h>
#include <string.h>
#include "config.h"
#include "calibration.h"
#include "environment_compensation.h"

// ============================================================================
// Stage 4-5: Hydration Scoring, Category Hysteresis & Plain-Language Summary
// Pure C++ (no Arduino.h) so Python calibration_pipeline.py can verify parity.
// ============================================================================

struct HydrationEval {
  float         correctedUs;
  float         score;
  HydrationBand band;
  EnvStatus     envStatus;
  bool          envCompApplied;
  const char*   bandLabel;
  const char*   basisText;
  const char*   adviceText;
  const char*   disclaimerText;
};

// Piecewise-linear interpolation across monotonic calibration knots, clamped to [0, 100].
inline float interpolateScoreTable(
    float        gUs,
    const float* xs,
    const float* ys,
    uint8_t      nPoints) {
  if (isnan(gUs) || nPoints < 2) {
    return NAN;
  }
  float rawScore = 0.0f;
  if (gUs <= xs[0]) {
    rawScore = ys[0];
  } else if (gUs >= xs[nPoints - 1]) {
    rawScore = ys[nPoints - 1];
  } else {
    for (uint8_t i = 0; i < nPoints - 1; ++i) {
      if (gUs >= xs[i] && gUs <= xs[i + 1]) {
        float dx = xs[i + 1] - xs[i];
        float t  = (dx > 1e-6f) ? ((gUs - xs[i]) / dx) : 0.0f;
        rawScore = ys[i] + t * (ys[i + 1] - ys[i]);
        break;
      }
    }
  }
  if (rawScore < 0.0f)   rawScore = 0.0f;
  if (rawScore > 100.0f) rawScore = 100.0f;
  return rawScore;
}

// Assign hydration band with 3-point hysteresis to prevent jitter near boundaries.
inline HydrationBand classifyBandWithHysteresis(
    float         score,
    HydrationBand prevBand,
    float         lowMax = CAL_BAND_LOW_MAX,
    float         modMax = CAL_BAND_MOD_MAX,
    float         hyst   = CAL_BAND_HYSTERESIS) {
  if (isnan(score)) {
    return BAND_NONE;
  }

  switch (prevBand) {
    case BAND_LOW:
      if (score > modMax + hyst) return BAND_GOOD;
      if (score > lowMax + hyst) return BAND_MODERATE;
      return BAND_LOW;

    case BAND_MODERATE:
      if (score < lowMax - hyst) return BAND_LOW;
      if (score > modMax + hyst) return BAND_GOOD;
      return BAND_MODERATE;

    case BAND_GOOD:
      if (score < lowMax - hyst) return BAND_LOW;
      if (score < modMax - hyst) return BAND_MODERATE;
      return BAND_GOOD;

    case BAND_NONE:
    default:
      if (score <= lowMax) return BAND_LOW;
      if (score <= modMax) return BAND_MODERATE;
      return BAND_GOOD;
  }
}

// The score table is only valid for the body site it was fitted on.
inline bool siteMatchesCalibration(const char* siteKey) {
  return strcmp(siteKey, CAL_SITE_KEY) == 0;
}

inline const char* adviceForBand(HydrationBand band) {
  switch (band) {
    case BAND_LOW:      return CAL_ADVICE_LOW;
    case BAND_MODERATE: return CAL_ADVICE_MOD;
    case BAND_GOOD:     return CAL_ADVICE_GOOD;
    default:            return "";
  }
}

// Complete Stage 3 + Stage 4 evaluation used both live and upon RESULT capture.
inline HydrationEval evaluateHydration(
    float         stableUs,
    float         tempC,
    float         rhPct,
    HydrationBand prevBand) {
  EnvCompResult env = applyEnvironmentCompensation(stableUs, tempC, rhPct);

  HydrationEval res;
  res.correctedUs    = env.correctedUs;
  res.envStatus      = env.status;
  res.envCompApplied = env.compApplied;
  res.score          = interpolateScoreTable(env.correctedUs, CAL_X_US, CAL_Y_SCORE, CAL_N_POINTS);
  res.band           = classifyBandWithHysteresis(res.score, prevBand);
  res.bandLabel      = bandName(res.band);
  res.basisText      = CAL_BASIS_TEXT;
  res.adviceText     = adviceForBand(res.band);
  res.disclaimerText = CAL_DISCLAIMER;
  return res;
}
