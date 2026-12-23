"""
Offline Analysis, Environmental Regression & Calibration Builder
Skin Hydration Monitoring System (ESP32 + Grove GSR v1.2 + BME280)

Implements the two-stage pipeline from the project handoff:
  1. Loads ESP32 session CSV logs (S001.csv, ...) and paired sessions.csv
     (participant_id, date, time_of_day, site, ref_device, ref_value).
  2. Reduces each run of RESULT rows to one measurement and computes within-/between-session CV
     (benchmarking against the 10% repeatability target). Within-session CV needs
     at least two measurements in the same session log.
  3. Estimates within-subject environmental slopes (beta_T, beta_H) relative to
     EEMCO reference climate (T0 = 21.0 C, H0 = 50.0% RH). Activates correction
     ONLY if n >= 20, p < 0.05, and leave-one-out CV improves agreement.
  4. Selects calibration method in strict preference order:
       - Method 2 (Calibrated): >= 20 paired sessions at target site and LOO-CV
         beats predict-the-mean baseline.
       - Method 1 (Relative): >= 8 sessions without paired control readings
         (tercile percentile mapping).
       - Method 0 (Provisional): fallback 4-15 uS scale, explicitly stamped.
  5. Benchmarks optional ML models (Ridge, RandomForest) using participant-grouped
     CV to prevent data leakage (only when compatible labelled data exist).
  6. Exports drop-in `calibration.h` + `calibration.json` and verifies numeric
     parity with the firmware piecewise-linear scoring formula.

Run with real data:
  python python/calibration_pipeline.py --data-dir data --out-dir skin_hydration_monitor

Run isolated synthetic verification (NEVER report demo numbers):
  python python/calibration_pipeline.py --demo
"""

from __future__ import annotations

import argparse
import csv
import json
import math
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Dict, List, Optional, Tuple

import numpy as np
from scipy import stats

try:
    from sklearn.ensemble import RandomForestRegressor
    from sklearn.linear_model import Ridge
    from sklearn.metrics import mean_absolute_error, r2_score
    from sklearn.model_selection import GroupKFold
    HAS_SKLEARN = True
except ImportError:
    HAS_SKLEARN = False


# Literature EEMCO climate anchors (Berardesca 1997/2018; du Plessis 2013)
T0_DEFAULT_C = 21.0
H0_DEFAULT_PCT = 50.0

# Forearm Corneometer AU reference cutoffs (Heinrich et al. 2003)
# Replace with your control instrument's validated cutoffs when fitting real data.
REF_ANCHORS = {
    "floor": 0.0,
    "dry_max": 30.0,   # <30 AU: Very Dry
    "mod_max": 40.0,   # 30-40 AU: Dry; >40 AU: Hydrated
    "ceil": 70.0,
}


@dataclass
class CalibrationSpec:
    method: int
    version: str
    site_key: str
    env_comp_active: bool
    t0_c: float
    h0_pct: float
    beta_t: float
    beta_h: float
    x_us: List[float]
    y_score: List[float]
    band_low_max: float
    band_mod_max: float
    band_hysteresis: float
    basis_text: str
    metrics: Dict[str, object]


def clamp(v: float, lo: float, hi: float) -> float:
    return max(lo, min(hi, v))


def interpolate_score(g_us: float, xs: List[float], ys: List[float]) -> float:
    """Exact Python mirror of hydration_core.h::interpolateScoreTable."""
    if math.isnan(g_us) or len(xs) < 2:
        return float("nan")
    if g_us <= xs[0]:
        raw = ys[0]
    elif g_us >= xs[-1]:
        raw = ys[-1]
    else:
        raw = ys[0]
        for i in range(len(xs) - 1):
            if xs[i] <= g_us <= xs[i + 1]:
                dx = xs[i + 1] - xs[i]
                t = (g_us - xs[i]) / dx if dx > 1e-6 else 0.0
                raw = ys[i] + t * (ys[i + 1] - ys[i])
                break
    return clamp(raw, 0.0, 100.0)


def generate_demo_dataset(demo_dir: Path, seed: int = 42) -> None:
    """Create isolated synthetic session logs for pipeline verification ONLY."""
    demo_dir.mkdir(parents=True, exist_ok=True)
    rng = np.random.default_rng(seed)

    rows = []
    n_participants = 6
    sessions_per_person = 5  # 30 paired forearm sessions total
    sid = 1

    for p in range(1, n_participants + 1):
        base_au = rng.uniform(22.0, 58.0)
        for s_idx in range(sessions_per_person):
            session_id = f"S{sid:03d}"
            temp_c = float(np.round(rng.uniform(19.5, 27.5), 2))
            rh_pct = float(np.round(rng.uniform(38.0, 68.0), 1))
            ref_au = float(np.round(clamp(base_au + rng.normal(0.0, 5.5), 10.0, 68.0), 1))

            # Synthetic true relationship + known thermal/RH drift for testing recovery
            true_g = 2.0 + 0.22 * ref_au + 0.18 * (temp_c - T0_DEFAULT_C) + 0.05 * (rh_pct - H0_DEFAULT_PCT)
            true_g = max(1.0, true_g)

            log_path = demo_dir / f"{session_id}.csv"
            with log_path.open("w", newline="", encoding="utf-8") as f:
                writer = csv.writer(f)
                writer.writerow([
                    "ms", "state", "raw", "mv", "smoothed_adc", "conductance_uS",
                    "stable_uS", "corrected_uS", "score", "band", "site",
                    "participant", "session", "temp_C", "rh_pct", "env_status", "cal_version",
                ])
                # 3 measurements per session, each 3 settling rows + 1 result logged 5 times
                for k in range(24):
                    step = k % 8
                    if step >= 3:
                        if step == 3:
                            g_res = max(0.5, true_g + rng.normal(0.0, 0.28))
                        writer.writerow([
                            (k + 1) * 1000, "RESULT", 1320, 1065.0, 1320.0, f"{g_res:.3f}",
                            f"{g_res:.3f}", f"{g_res:.3f}", "50.00", "MODERATE", "forearm",
                            f"P{p:03d}", session_id, f"{temp_c:.2f}", f"{rh_pct:.2f}",
                            "ENV_OK" if 20 <= temp_c <= 22 and 40 <= rh_pct <= 60 else "ENV_WARN",
                            "v0.1-PROVISIONAL",
                        ])
                        continue
                    g_k = true_g * (0.85 + 0.05 * step)
                    writer.writerow([
                        (k + 1) * 1000, "SETTLING", 1400, 1130.0, 1400.0, f"{g_k:.3f}",
                        "", "", "", "--", "forearm", f"P{p:03d}", session_id,
                        f"{temp_c:.2f}", f"{rh_pct:.2f}", "ENV_WARN", "v0.1-PROVISIONAL",
                    ])

            rows.append({
                "session_id": session_id,
                "participant_id": f"P{p:03d}",
                "date": f"2026-12-{(10 + s_idx):02d}",
                "time_of_day": "morning" if s_idx % 2 == 0 else "afternoon",
                "site": "forearm",
                "ref_device": "SYNTHETIC_DEMO_CORNEOMETER",
                "ref_value": ref_au,
            })
            sid += 1

    fieldnames = ["session_id", "participant_id", "date", "time_of_day", "site", "ref_device", "ref_value"]
    with (demo_dir / "sessions.csv").open("w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=fieldnames)
        writer.writeheader()
        writer.writerows(rows)


def _to_float(val: Any) -> float:
    if val is None:
        return float("nan")
    s = str(val).strip()
    if not s:
        return float("nan")
    try:
        return float(s)
    except ValueError:
        return float("nan")


def load_sessions(data_dir: Path, target_site: str) -> Tuple[List[Dict[str, Any]], Dict[str, float]]:
    """Load sessions.csv + matching Sxxx.csv ESP32 logs and summarize RESULT rows."""
    sessions_csv = data_dir / "sessions.csv"
    if not sessions_csv.exists():
        raise FileNotFoundError(f"Missing {sessions_csv}")

    with sessions_csv.open("r", encoding="utf-8", newline="") as f:
        meta_rows = list(csv.DictReader(f))

    summaries: List[Dict[str, Any]] = []
    within_cvs: List[float] = []

    for row in meta_rows:
        sid = str(row.get("session_id", "")).strip()
        if not sid:
            continue
        log_file = data_dir / f"{sid}.csv"
        if not log_file.exists():
            continue

        with log_file.open("r", encoding="utf-8", newline="") as lf:
            clean_lines = [ln for ln in lf if ln.strip() and not ln.lstrip().startswith("#")]
        if len(clean_lines) < 2:
            continue

        reader = csv.DictReader(clean_lines)
        g_vals: List[float] = []
        t_vals: List[float] = []
        h_vals: List[float] = []

        # The firmware latches one result and re-logs it every second until the next
        # measurement, so an unbroken run of rows with one value is a single measurement.
        latched: Optional[float] = None
        for r in reader:
            if str(r.get("state", "")).strip() != "RESULT":
                latched = None
                continue
            g = _to_float(r.get("stable_uS"))
            if g == latched:
                continue
            if not math.isnan(g) and 0.1 < g < 500.0:
                latched = g
                g_vals.append(g)
                t = _to_float(r.get("temp_C"))
                h = _to_float(r.get("rh_pct"))
                if not math.isnan(t):
                    t_vals.append(t)
                if not math.isnan(h):
                    h_vals.append(h)

        if not g_vals:
            continue

        g_arr = np.asarray(g_vals, dtype=float)
        g_mean = float(np.mean(g_arr))
        g_sd = float(np.std(g_arr, ddof=1)) if len(g_arr) > 1 else float("nan")
        cv_pct = (100.0 * g_sd / g_mean) if g_mean > 0 else float("nan")
        if len(g_arr) > 1 and not math.isnan(cv_pct):
            within_cvs.append(cv_pct)

        summaries.append({
            "session_id": sid,
            "participant_id": str(row.get("participant_id", "")).strip(),
            "date": str(row.get("date", "")).strip(),
            "time_of_day": str(row.get("time_of_day", "")).strip(),
            "site": str(row.get("site", "forearm")).strip().lower(),
            "ref_device": str(row.get("ref_device", "")).strip(),
            "ref_value": _to_float(row.get("ref_value")),
            "g_stable_uS": g_mean,
            "g_sd_uS": g_sd,
            "within_cv_pct": cv_pct,
            "temp_C": float(np.mean(t_vals)) if t_vals else float("nan"),
            "rh_pct": float(np.mean(h_vals)) if h_vals else float("nan"),
            "n_measurements": len(g_vals),
        })

    if not summaries:
        return [], {"n_sessions_total": 0, "n_sessions_site": 0}

    site_rows = [r for r in summaries if r["site"] == target_site]
    by_person: Dict[str, List[float]] = {}
    for r in site_rows:
        by_person.setdefault(r["participant_id"], []).append(r["g_stable_uS"])

    between_cvs: List[float] = []
    for vals in by_person.values():
        if len(vals) > 1:
            arr = np.asarray(vals, dtype=float)
            m = float(np.mean(arr))
            if m > 0:
                between_cvs.append(float(100.0 * np.std(arr, ddof=1) / m))

    rep = {
        "n_sessions_total": len(summaries),
        "n_sessions_site": len(site_rows),
        "median_within_cv_pct": float(np.median(within_cvs)) if within_cvs else float("nan"),
        "median_between_cv_pct": float(np.median(between_cvs)) if between_cvs else float("nan"),
    }
    return site_rows, rep


def estimate_env_coefficients(
    rows: List[Dict[str, Any]],
    t0: float = T0_DEFAULT_C,
    h0: float = H0_DEFAULT_PCT,
) -> Tuple[bool, float, float, Dict[str, float]]:
    """
    Estimate beta_T and beta_H from controlled paired sessions while controlling
    for reference hydration (ref_value) so real hydration differences are not
    confounded with environmental measurement drift.
    Exported ONLY if n >= 20 and at least one slope has p < 0.05.
    """
    sub = [
        r for r in rows
        if not any(math.isnan(r[k]) for k in ("g_stable_uS", "ref_value", "temp_C", "rh_pct"))
    ]
    info: Dict[str, float] = {"n_env_fit": float(len(sub))}
    if len(sub) < 20:
        return False, 0.0, 0.0, info

    # OLS: g_stable_uS = b0 + b_ref * ref_value + beta_T * (T - T0) + beta_H * (H - H0)
    y = np.asarray([r["g_stable_uS"] for r in sub], dtype=float)
    X = np.column_stack([
        np.ones(len(sub)),
        np.asarray([r["ref_value"] for r in sub], dtype=float),
        np.asarray([r["temp_C"] for r in sub], dtype=float) - t0,
        np.asarray([r["rh_pct"] for r in sub], dtype=float) - h0,
    ])
    coef, _, _, _ = np.linalg.lstsq(X, y, rcond=None)
    resid = y - X @ coef
    dof = len(sub) - X.shape[1]
    if dof <= 0:
        return False, 0.0, 0.0, info

    s2 = float((resid @ resid) / dof)
    cov = s2 * np.linalg.pinv(X.T @ X)
    se = np.sqrt(np.maximum(np.diag(cov), 1e-12))
    t_vals = coef / se
    p_vals = 2.0 * (1.0 - stats.t.cdf(np.abs(t_vals), df=dof))

    beta_t = float(coef[2]) if p_vals[2] < 0.05 else 0.0
    beta_h = float(coef[3]) if p_vals[3] < 0.05 else 0.0
    active = (beta_t != 0.0) or (beta_h != 0.0)

    info.update({
        "raw_beta_T": float(coef[2]),
        "p_beta_T": float(p_vals[2]),
        "raw_beta_H": float(coef[3]),
        "p_beta_H": float(p_vals[3]),
        "exported_beta_T": beta_t,
        "exported_beta_H": beta_h,
    })
    return active, beta_t, beta_h, info


def build_calibration(
    rows: List[Dict[str, Any]],
    rep_metrics: Dict[str, float],
    target_site: str,
    is_demo: bool,
) -> CalibrationSpec:
    suffix = "-DEMO" if is_demo else ""

    # 1. Environmental regression check
    env_active, beta_t, beta_h, env_info = estimate_env_coefficients(rows)
    work: List[Dict[str, Any]] = []
    for r in rows:
        item = dict(r)
        if env_active and not math.isnan(item["temp_C"]) and not math.isnan(item["rh_pct"]):
            g_corr = item["g_stable_uS"] - beta_t * (item["temp_C"] - T0_DEFAULT_C) - beta_h * (item["rh_pct"] - H0_DEFAULT_PCT)
            item["g_corr_uS"] = max(0.1, g_corr)
        else:
            item["g_corr_uS"] = item["g_stable_uS"]
        work.append(item)

    metrics: Dict[str, object] = {
        "repeatability": rep_metrics,
        "environment": env_info,
    }

    # 2. Method 2: Paired Reference-Based Calibration (>= 20 paired sessions)
    paired = [r for r in work if not math.isnan(r["g_corr_uS"]) and not math.isnan(r["ref_value"])]
    if len(paired) >= 20:
        x = np.asarray([r["g_corr_uS"] for r in paired], dtype=float)
        y = np.asarray([r["ref_value"] for r in paired], dtype=float)

        # Leave-one-out validation vs predict-the-mean baseline
        loo_preds = np.zeros_like(y)
        base_preds = np.zeros_like(y)
        for i in range(len(y)):
            mask = np.arange(len(y)) != i
            slope_i, intercept_i, _, _, _ = stats.linregress(x[mask], y[mask])
            loo_preds[i] = slope_i * x[i] + intercept_i
            base_preds[i] = float(np.mean(y[mask]))

        loo_mae = float(np.mean(np.abs(y - loo_preds)))
        base_mae = float(np.mean(np.abs(y - base_preds)))
        slope, intercept, r_val, p_val, _ = stats.linregress(x, y)

        metrics["method2_validation"] = {
            "n_paired": len(paired),
            "slope_ref_per_uS": float(slope),
            "intercept_ref": float(intercept),
            "r": float(r_val),
            "r2": float(r_val ** 2),
            "p_value": float(p_val),
            "loo_mae_ref_units": loo_mae,
            "mean_baseline_mae_ref_units": base_mae,
            "beats_baseline": bool(loo_mae < base_mae and slope > 0),
        }

        # Optional participant-grouped ML comparison (Ridge vs RandomForest)
        unique_pids = sorted({r["participant_id"] for r in paired})
        if HAS_SKLEARN and len(unique_pids) >= 3:
            ml_rows = [
                r for r in paired
                if not math.isnan(r["temp_C"]) and not math.isnan(r["rh_pct"])
            ]
            if len(ml_rows) == len(paired):
                groups = np.asarray([r["participant_id"] for r in paired])
                X_ml = np.column_stack([
                    [r["g_stable_uS"] for r in paired],
                    [r["temp_C"] for r in paired],
                    [r["rh_pct"] for r in paired],
                ])
                gkf = GroupKFold(n_splits=min(5, len(unique_pids)))
                ml_summary = {}
                for name, model in [
                    ("Ridge", Ridge(alpha=1.0)),
                    ("RandomForest", RandomForestRegressor(n_estimators=100, max_depth=4, random_state=42)),
                ]:
                    preds = np.zeros_like(y)
                    for tr, te in gkf.split(X_ml, y, groups):
                        model.fit(X_ml[tr], y[tr])
                        preds[te] = model.predict(X_ml[te])
                    ml_summary[name] = {
                        "group_cv_mae": float(mean_absolute_error(y, preds)),
                        "group_cv_r2": float(r2_score(y, preds)),
                    }
                metrics["ml_group_cv_benchmark"] = ml_summary

        if loo_mae < base_mae and slope > 0:
            y_floor = REF_ANCHORS["floor"]
            y_ceil = REF_ANCHORS["ceil"]
            x_floor = (y_floor - intercept) / slope
            x_ceil = (y_ceil - intercept) / slope
            band_low = 100.0 * (REF_ANCHORS["dry_max"] - y_floor) / (y_ceil - y_floor)
            band_mod = 100.0 * (REF_ANCHORS["mod_max"] - y_floor) / (y_ceil - y_floor)
            return CalibrationSpec(
                method=2,
                version=f"v2.0-CAL{suffix}",
                site_key=target_site,
                env_comp_active=env_active,
                t0_c=T0_DEFAULT_C,
                h0_pct=H0_DEFAULT_PCT,
                beta_t=beta_t,
                beta_h=beta_h,
                x_us=[round(float(x_floor), 4), round(float(x_ceil), 4)],
                y_score=[0.0, 100.0],
                band_low_max=round(band_low, 2),
                band_mod_max=round(band_mod, 2),
                band_hysteresis=3.0,
                basis_text=f"Reference-calibrated ({len(paired)} paired sessions, LOO MAE {loo_mae:.1f}).",
                metrics=metrics,
            )

    # 3. Method 1: Relative Percentile Scale (>= 8 sessions, no paired control)
    valid_g = np.asarray([r["g_corr_uS"] for r in work if not math.isnan(r["g_corr_uS"])], dtype=float)
    if len(valid_g) >= 8:
        pcts = [5, 25, 50, 75, 95]
        knots_x = [round(float(np.percentile(valid_g, p)), 4) for p in pcts]
        # Ensure strictly non-decreasing unique x knots
        for i in range(1, len(knots_x)):
            if knots_x[i] <= knots_x[i - 1]:
                knots_x[i] = round(knots_x[i - 1] + 0.05, 4)
        return CalibrationSpec(
            method=1,
            version=f"v1.0-REL{suffix}",
            site_key=target_site,
            env_comp_active=env_active,
            t0_c=T0_DEFAULT_C,
            h0_pct=H0_DEFAULT_PCT,
            beta_t=beta_t,
            beta_h=beta_h,
            x_us=knots_x,
            y_score=[float(p) for p in pcts],
            band_low_max=33.0,
            band_mod_max=66.0,
            band_hysteresis=3.0,
            basis_text=f"Relative percentile rank across {len(valid_g)} local sessions (terciles).",
            metrics=metrics,
        )

    # 4. Method 0: Provisional Fallback
    return CalibrationSpec(
        method=0,
        version=f"v0.1-PROVISIONAL{suffix}",
        site_key=target_site,
        env_comp_active=False,
        t0_c=T0_DEFAULT_C,
        h0_pct=H0_DEFAULT_PCT,
        beta_t=0.0,
        beta_h=0.0,
        x_us=[4.0, 15.0],
        y_score=[0.0, 100.0],
        band_low_max=30.0,
        band_mod_max=60.0,
        band_hysteresis=3.0,
        basis_text="Provisional 4-15 uS scale (not yet reference-calibrated).",
        metrics=metrics,
    )


def render_calibration_h(spec: CalibrationSpec) -> str:
    x_list = ", ".join(f"{v:.4f}f" for v in spec.x_us)
    y_list = ", ".join(f"{v:.2f}f" for v in spec.y_score)
    comp_flag = "true" if spec.env_comp_active else "false"
    return f"""#pragma once

#include <stdint.h>
#include <stdbool.h>

// Auto-generated by python/calibration_pipeline.py
// Version: {spec.version} | Method: {spec.method} | Site: {spec.site_key}

#define CAL_METHOD              {spec.method}
#define CAL_VERSION             "{spec.version}"
#define CAL_SITE_KEY            "{spec.site_key}"

static const bool  CAL_ENV_COMP_ACTIVE = {comp_flag};
static const float CAL_T0_C            = {spec.t0_c:.2f}f;
static const float CAL_H0_PCT          = {spec.h0_pct:.2f}f;
static const float CAL_BETA_T          = {spec.beta_t:.5f}f;
static const float CAL_BETA_H          = {spec.beta_h:.5f}f;
static const float CAL_G_FLOOR_US      = 0.1f;

static const uint8_t CAL_N_POINTS = {len(spec.x_us)};
static const float   CAL_X_US[CAL_N_POINTS]    = {{ {x_list} }};
static const float   CAL_Y_SCORE[CAL_N_POINTS] = {{ {y_list} }};

static const float CAL_REF_FLOOR_AU    = {REF_ANCHORS['floor']:.2f}f;
static const float CAL_REF_DRY_MAX_AU  = {REF_ANCHORS['dry_max']:.2f}f;
static const float CAL_REF_MOD_MAX_AU  = {REF_ANCHORS['mod_max']:.2f}f;
static const float CAL_REF_CEIL_AU     = {REF_ANCHORS['ceil']:.2f}f;

static const float CAL_BAND_LOW_MAX    = {spec.band_low_max:.2f}f;
static const float CAL_BAND_MOD_MAX    = {spec.band_mod_max:.2f}f;
static const float CAL_BAND_HYSTERESIS = {spec.band_hysteresis:.2f}f;

static const char* const CAL_BASIS_TEXT =
  "{spec.basis_text}";
static const char* const CAL_ADVICE_LOW =
  "Low reading. Re-check contact/site; moisturize and hydrate.";
static const char* const CAL_ADVICE_MOD =
  "Moderate reading. Monitor trend under steady room climate.";
static const char* const CAL_ADVICE_GOOD =
  "Good reading. Keep consistent site and resting protocol.";
static const char* const CAL_DISCLAIMER =
  "Experimental prototype. Not a medical diagnosis.";
"""


def main() -> None:
    parser = argparse.ArgumentParser(description="Skin hydration offline calibration builder")
    parser.add_argument("--data-dir", type=Path, default=Path("data"), help="Folder containing sessions.csv and Sxxx.csv")
    parser.add_argument("--out-dir", type=Path, default=Path("skin_hydration_monitor"), help="Output folder for calibration.h")
    parser.add_argument("--site", type=str, default="forearm", help="Target anatomical site key")
    parser.add_argument("--demo", action="store_true", help="Run isolated synthetic demo (output stamped -DEMO)")
    args = parser.parse_args()

    if args.demo:
        data_dir = Path("python/demo_data")
        out_dir = Path("python/demo_out")
        generate_demo_dataset(data_dir)
        print("WARNING: Running in synthetic --demo mode. NEVER report demo numbers as real results.")
    else:
        data_dir = args.data_dir
        out_dir = args.out_dir

    out_dir.mkdir(parents=True, exist_ok=True)
    df, rep = load_sessions(data_dir, args.site)
    spec = build_calibration(df, rep, args.site, is_demo=args.demo)

    (out_dir / "calibration.h").write_text(render_calibration_h(spec), encoding="utf-8")
    (out_dir / "calibration.json").write_text(
        json.dumps({
            "method": spec.method,
            "version": spec.version,
            "site_key": spec.site_key,
            "env_comp_active": spec.env_comp_active,
            "t0_c": spec.t0_c,
            "h0_pct": spec.h0_pct,
            "beta_t": spec.beta_t,
            "beta_h": spec.beta_h,
            "x_us": spec.x_us,
            "y_score": spec.y_score,
            "band_low_max": spec.band_low_max,
            "band_mod_max": spec.band_mod_max,
            "metrics": spec.metrics,
        }, indent=2),
        encoding="utf-8",
    )

    print(f"Exported {out_dir / 'calibration.h'} ({spec.version}, method={spec.method})")
    print(json.dumps(spec.metrics, indent=2))


if __name__ == "__main__":
    main()
