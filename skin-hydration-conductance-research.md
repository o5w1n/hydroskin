# Skin Hydration & Conductance Research Compilation

Compiled reference of peer-reviewed papers covering:
1. Calculated quantitative references and classification cutoffs for good-to-bad (hydrated-to-dry) skin hydration.
2. Environmental conditions and procedural controls required to prevent confounding of skin conductance measurements.

---

## 1. Calculated Good-to-Bad Hydration Reference Summary

### A. Electrical Conductance (µS) & Stratum Corneum Water Content

| Device / Method | Site / Context | Low / Dry | Normal / Cutoff | High / Well-Hydrated | Notes & Source |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Skicon-200EX** (3.5 MHz conductance) | Face (30 sites, n = 125; 3,750 readings) | Down to **80 µS** (mapping low anchor; site mins 7–24 µS) | **132 µS** (median cutoff; 125 µS equivalent to 40 AU on facial regression) | Up to **250 µS** (mapping high anchor; site maxes 356–657 µS) | Medians by cluster: nasolabial fold **95 µS**, jaw **108 µS**, cheek **122 µS**, forehead **141 µS**, eye region **186 µS**. ([Voegeli et al., 2022](https://pmc.ncbi.nlm.nih.gov/articles/PMC9826081/)) |
| **Skicon-200EX** (mixed body sites) | Forearm / mixed body sites | <100 µS | **~100 µS** (equivalent to >40 AU literature cutoff) | >100 µS | Conductance probes superficial SC (**≤15 µm**) and outperforms capacitance at high hydration. ([Clarys et al., 2012](https://doi.org/10.1111/j.1600-0846.2011.00573.x); [Voegeli et al., 2022](https://pmc.ncbi.nlm.nih.gov/articles/PMC9826081/)) |
| **Skicon-200EX** calibrated vs Confocal Raman | Intact SC (TEWL ≤ 12 g/m²h) | **<10–15 mass%** SC water (usable floor ~20 µS) | **~25–30 mass%** SC water | **>45 mass%** SC water (usable ceiling 2,000 µS) | Linear up to **~37 mass%** water: `µS = (6.67 ± 1.56) × mass% − (123.7 ± 50.6)` (pooled r = 0.62, per-subject r = 0.75–0.97); exponential above 37 mass%. ([Boncheva et al., 2009](https://doi.org/10.1111/j.1600-0625.2009.00868.x)) |
| **DermaLab Combo HP** (300 kHz conductance, 8-pin probe) | Healthy volunteers (n = 184, XSS 0–4) | Shin mean **70.2 ± 32.4 µS** (10.0–194.7 µS) | Dorsal forearm **111.2 ± 50.8 µS** (23.7–391.7 µS) | Ventral forearm **116.7 ± 48.9 µS** (26.7–374.7 µS) | Test–retest ICC = **0.980–0.986**; correlates with Corneometer CM820 (r = 0.72–0.75). ([Park et al., 2024](https://pmc.ncbi.nlm.nih.gov/articles/PMC11439984/)) |

> **Device scaling caution:** Absolute µS cutoffs are strictly model- and probe-specific. [O'goshi & Serup (2007)](https://doi.org/10.1111/j.1600-0846.2006.00200.x) showed **Skicon-200EX reads 1.6× higher than Skicon-100**, and different probe heads on the same main unit yield systematically different conductance levels.

### B. Electrical Capacitance (Corneometer AU — Most Common Clinical Benchmark)

| Source | Population / Site | Very Dry | Dry / Dehydrated | Normal / Hydrated | Highly Hydrated / Notes |
| :--- | :--- | :--- | :--- | :--- | :--- |
| [Heinrich et al. (2003)](https://onlinelibrary.wiley.com/doi/10.1046/j.1467-2494.2003.00172.x) | 6 labs, n = 349, forearm (CM 825) | **<30 AU** | **30–40 AU** | **>40 AU** | Standard multicentre clinical reference; also used in [Roessle & Kerscher (2025)](https://pmc.ncbi.nlm.nih.gov/articles/PMC11712028/) and [Aiello et al. (2025)](https://www.scielo.br/j/bjps/a/RvHFjrWZpqhWPSx4VjysbfS/?lang=en). |
| [Constantin et al. (2014)](https://pmc.ncbi.nlm.nih.gov/articles/PMC4268288/) | Mid anterior forearm (CM 825, 0–130 AU) | **<30 AU** | **30–45 AU** | **>45 AU** | Standard working conditions: 20–22 °C, 40–60% RH, 15–20 min rest. |
| [Seo et al. (2022)](https://pubmed.ncbi.nlm.nih.gov/34747517/) | n = 434 Korean adults (tertile cutoff) | — | **<47.17 AU** | **≥47.17 AU** | Objective biophysical skin-type system (with TEWL >18.0 g/m²/h, pH >5.45). |
| [Voegeli et al. (2022)](https://pmc.ncbi.nlm.nih.gov/articles/PMC9826081/) | n = 125 women, 30 facial sites (CM 825) | Down to **10 AU** (mapping anchor) | **<48 AU** | **48 AU** (median cutoff) | Up to **70 AU** (mapping high anchor). |
| [Purwoko et al. (2025)](https://journals.ai-mrc.com/index.php/jrmmi/article/view/302) | n ≥ 1,068 Indonesian adults (CM 825) | <30 AU (mfr) | **<48.43 AU** (Mean ± 1 SD)<br>**<51.97 AU** (P25)<br>**<53.48 AU** (K-means) | **48.43–72.76 AU** (Mean ± 1 SD)<br>**51.97–69.08 AU** (P25–P75)<br>**53.48–68.21 AU** (K-means) | **>72.76 AU** (Mean + 1 SD); manufacturer reference >50 AU "very moist". |
| [Samadi et al. (2022)](https://pubmed.ncbi.nlm.nih.gov/35681001/) | Meta-analysis: 19 low-RoB studies, 12 sites | — | Site baselines span **12.5 AU** (back, 95% CI 11.05–13.94) | Up to **64.34 AU** (periorbital, 95% CI 62.07–64.59) | Confirms anatomical site dominates baseline hydration; age/sex differences not statistically significant. |

---

## 2. Environmental & Measurement Control Protocol for Skin Conductance

| Control Category | Target / Operational Requirement | Mechanism / Why It Matters | Key Sources |
| :--- | :--- | :--- | :--- |
| **Ambient temperature** | **20–22 °C** (SC hydration / EEMCO); **22–23 °C** (continuous EDA). Log continuously with calibrated thermometer. | Higher temperature increases ionic mobility, induces vasodilation and thermoregulatory sweating (drops resistance / spikes conductance). Cold triggers pilomotor reflex ("goose bumps"), squeezing dielectric sebum to the surface. Residual drift observed at **+0.867 AU/°C** even in stabilized rooms. | [Berardesca (1997)](https://doi.org/10.1111/j.1600-0846.1997.tb00174.x), [du Plessis (2013)](https://pmc.ncbi.nlm.nih.gov/articles/PMC4522909/), [Pires (2016)](https://pmc.ncbi.nlm.nih.gov/articles/PMC4845893/), [Qasim (2022)](https://doi.org/10.1088/1361-6579/ac72f4), [Iftime (2025)](https://pmc.ncbi.nlm.nih.gov/articles/PMC12467780/), [Bari (2026)](https://iopscience.iop.org/article/10.1088/1361-6579/ae7bae) |
| **Relative humidity (RH)** | **40–60% RH** (tight protocols: **45–50% ± 3–5% RH** or **40% RH**). Log continuously; enter as regression covariate if drifting. | Low RH desiccates outer SC (lowers conductance); high RH raises tonic SC/susceptance and can cause electrode condensation. Residual drift observed at **+0.204 AU/%RH**. | [Tagami (1980)](https://doi.org/10.1111/1523-1747.ep12524316), [Cravello & Ferri (2008)](https://onlinelibrary.wiley.com/doi/10.1111/j.1600-0846.2007.00275.x), [Pires (2016)](https://pmc.ncbi.nlm.nih.gov/articles/PMC4845893/), [Bari (2018)](https://doi.org/10.1159/000492275), [Voegeli (2022)](https://pmc.ncbi.nlm.nih.gov/articles/PMC9826081/), [Iftime (2025)](https://pmc.ncbi.nlm.nih.gov/articles/PMC12467780/) |
| **Airflow, radiation & season** | Eliminate drafts/fans/AC jets, heaters, and direct sunlight/windows. Restrict studies to one season or adjust statistically for seasonality. | Drafts trigger pilomotor reflex; radiative heat causes local sweating/vasodilation. Unconditioned summer rooms introduce statistically significant hydration bias (p = 0.002). | [Kim et al. (2018)](https://www.jidonline.org/article/S0022-202X(18)30940-0/fulltext), [Berardesca & Cameli (2020)](https://onlinelibrary.wiley.com/doi/10.1111/ijcp.13603), [Iftime (2025)](https://pmc.ncbi.nlm.nih.gov/articles/PMC12467780/), [Bari (2026)](https://iopscience.iop.org/article/10.1088/1361-6579/ae7bae) |
| **Acclimatization & posture** | **20–30 min** quiet seated rest in climate-controlled room (longer in summer); test site uncovered to air **≥10 min**; keep posture constant. | Eliminates thermal/physical sweating, establishes skin thermal steady state, and stabilizes postural fluid shifts (5–30 min time constants). | [du Plessis (2013)](https://pmc.ncbi.nlm.nih.gov/articles/PMC4522909/), [Park (2024)](https://pmc.ncbi.nlm.nih.gov/articles/PMC11439984/), [Iftime (2025)](https://pmc.ncbi.nlm.nih.gov/articles/PMC12467780/) |
| **Sweating & skin temperature** | Confirm absence of sweating; measure skin surface temperature prior to conductance readings; avoid emotionally reactive palms/forehead unless targeted. | Living sweat ducts act as ionic short-circuits/memristors; even imperceptible palmar sweating equalizes impedance across the entire palm. | [Tagami (1980)](https://doi.org/10.1111/1523-1747.ep12524316), [du Plessis (2013)](https://pmc.ncbi.nlm.nih.gov/articles/PMC4522909/), [Iftime (2025)](https://pmc.ncbi.nlm.nih.gov/articles/PMC12467780/) |
| **Topicals, electrolytes & lifestyle** | No lotions/cosmetics/topicals on test site for **12–24 h** (3 days in strict protocols); no caffeinated drinks **3 h** prior; record smoking, washing, and occlusive PPE/gloves (wait **>15–30 min** after water soaking or glove removal). | Conductance **cannot separate water from electrolytes, NMF, or conductive topical residues** (unlike insulated capacitance probes). Water immersion takes ~15 min to normalize; glove occlusion hyper-hydrates SC. | [Tagami (1980)](https://doi.org/10.1111/1523-1747.ep12524316), [Boncheva (2009)](https://doi.org/10.1111/j.1600-0625.2009.00868.x), [Clarys (2012)](https://doi.org/10.1111/j.1600-0846.2011.00573.x), [du Plessis (2013)](https://pmc.ncbi.nlm.nih.gov/articles/PMC4522909/), [Voegeli (2022)](https://pmc.ncbi.nlm.nih.gov/articles/PMC9826081/) |
| **Probe pressure, contact & hair** | Use spring-loaded probes at consistent trigger force (single trained operator); avoid/shave hairy sites (allow recovery); **3–5 sequential readings** with **5 s** wait; wipe probe with alcohol **between subjects only**. | High vs low probe trigger force inflates readings by **+40% (dry)**, **+20% (normal)**, and **+5–8% (hydrated)**. Multi-pin geometries (e.g., DermaLab 8-pin) reduce surface occlusion moisture buildup. | [Clarys et al. (2011)](https://doi.org/10.1111/j.1600-0846.2011.00516.x), [du Plessis (2013)](https://pmc.ncbi.nlm.nih.gov/articles/PMC4522909/), [Park (2024)](https://pmc.ncbi.nlm.nih.gov/articles/PMC11439984/) |
| **Continuous/wearable electrodes** | Allow **≥5 min** stabilization after attachment; prefer solid/low-sorption gels over wet gels; use AC excitation (e.g., 30 mV RMS) to avoid polarization; pair with co-located temp/RH/accelerometer sensors. | Wet gels cause baseline drift (r = 0.90–0.99 with desorption), large sweat-recovery offsets, and pressure artifacts; 24 h attachment can reduce electrode sensitivity by ~20%. | [Tronstad et al. (2010)](https://www.mn.uio.no/fysikk/english/research/projects/bioimpedance/publications/papers/gels.pdf), [Doberenz et al. (2011)](https://pmc.ncbi.nlm.nih.gov/articles/PMC3075336/), [Bari (2026)](https://iopscience.iop.org/article/10.1088/1361-6579/ae7bae) |
| **Calibration & reporting** | Warm up instrument **15–30 min** in test room; perform daily **2-point (low/high)** verification + periodic manufacturer calibration; report exact unit/probe model, anatomical site (include mid-volar forearm as reference), time of day, and **relative / % change** alongside raw values. | No universal validation phantom exists across manufacturers; absolute cutoffs vary by device generation, probe head, and body site. | [O'goshi & Serup (2007)](https://doi.org/10.1111/j.1600-0846.2006.00200.x), [du Plessis (2013)](https://pmc.ncbi.nlm.nih.gov/articles/PMC4522909/), [Berardesca (2018)](https://doi.org/10.1111/srt.12599), [Samadi (2022)](https://pubmed.ncbi.nlm.nih.gov/35681001/) |

---

## 3. Annotated Papers — Part A: Calculated Hydration References & Normative Scales

### 1. Voegeli, Cherel, Schoop & Rawlings (2022)
* **Title:** *A comprehensive comparison of facial skin hydration based on capacitance and conductance measurements in Chinese women*
* **Journal:** *International Journal of Cosmetic Science*, 44(6):703–718
* **Links:** [PMC9826081](https://pmc.ncbi.nlm.nih.gov/articles/PMC9826081/) | [DOI: 10.1111/ics.12814](https://doi.org/10.1111/ics.12814) | PMID: 35980652
* **Key Findings:** Paired Corneometer CM 825 (capacitance) and Skicon-200EX (conductance) measurements across 30 facial sites in 125 women (3,750 readings/device). Established facial normal-hydration cutoffs of **132 µS** (conductance) and **48 AU** (capacitance), mapping ranges **80–250 µS** and **10–70 AU**, and opposite skew distributions between devices. Demonstrates why forearm thresholds (>40 AU ≈ 100 µS) underestimate normal facial conductance (125–132 µS). Full environmental protocol: 3-day washout, distilled-water swab + 20 min dry, 30 min acclimatization at 22 ± 1 °C and 50 ± 3% RH.

### 2. Boncheva, de Sterke, Caspers & Puppels (2009)
* **Title:** *Depth profiling of Stratum corneum hydration in vivo: a comparison between conductance and confocal Raman spectroscopic measurements*
* **Journal:** *Experimental Dermatology*, 18(10):870–876
* **Links:** [DOI: 10.1111/j.1600-0625.2009.00868.x](https://doi.org/10.1111/j.1600-0625.2009.00868.x) | PMID: 19469890
* **Key Findings:** Calibrated Skicon-200EX conductance against in vivo confocal Raman water content (mass%). Showed conductance increases linearly up to **~37 mass%** SC water (`slope 6.67 ± 1.56`, `intercept −123.7 ± 50.6` for intact barrier TEWL ≤ 12 g/m²h) and exponentially above 37 mass% due to bound vs free water proton mobility. Separates dry (<10–15 mass%), normal (~25–30 mass%), and highly hydrated (>45 mass%) SC across ~20–2,000 µS. Highlights strong temperature dependence, barrier-damage flux artifacts above TEWL 12 g/m²h, and confounding by NMF/electrolytes/conductive topicals.

### 3. Park et al. (2024)
* **Title:** *Skin Hydration Measurement: Comparison Between Devices and Clinical Evaluations*
* **Journal:** *Annals of Dermatology*, 36(5):275–281
* **Links:** [PMC11439984](https://pmc.ncbi.nlm.nih.gov/articles/PMC11439984/) | [Ann Dermatol](https://anndermatol.org/DOIx.php?id=10.5021%2Fad.23.103) | [DOI: 10.5021/ad.23.103](https://doi.org/10.5021/ad.23.103) | [PubMed 39343754](https://pubmed.ncbi.nlm.nih.gov/39343754/)
* **Key Findings:** Prospective clinical trial (n = 184, ages 7–88) comparing DermaLab Combo Hydration Pin (300 kHz conductance, µS) and Corneometer CM820 (AU) against clinician-scored Xerosis Severity Scale (XSS 0–6) on ventral forearm, dorsal forearm, and shin. Reports full site reference distributions, excellent repeatability (HP ICC 0.980–0.986), and strong inter-device correlation (PCC 0.72–0.75). Controlled at 20–22 °C, 45–55% RH, 30 min rest, 12 h topical washout, non-woven tissue wipe, spring-loaded 8-pin anti-occlusion probe.

### 4. Heinrich et al. (2003)
* **Title:** *Multicentre comparison of skin hydration in terms of physical-, physiological- and product-dependent parameters by the capacitive method (Corneometer CM 825)*
* **Journal:** *International Journal of Cosmetic Science*, 25(1–2):45–53
* **Links:** [DOI: 10.1046/j.1467-2494.2003.00172.x](https://onlinelibrary.wiley.com/doi/10.1046/j.1467-2494.2003.00172.x)
* **Key Findings:** Six-laboratory multicentre study (n = 349) statistically integrating visual expert assessment, self-assessment, and Corneometer CM 825 measurements to establish the foundational forearm hydration categories: **<30 AU (very dry)**, **30–40 AU (dry)**, and **>40 AU (normal)**.

### 5. Constantin, Poenaru, Poenaru & Constantin (2014)
* **Title:** *Skin Hydration Assessment through Modern Non-Invasive Bioengineering Technologies*
* **Journal:** *Maedica (Bucur)*, 9(1):33–38
* **Links:** [PMC4268288](https://pmc.ncbi.nlm.nih.gov/articles/PMC4268288/)
* **Key Findings:** Reports Corneometer CM 825 mid-anterior forearm reference brackets under 20–22 °C, 40–60% RH, 15–20 min rest: **<30 AU very dry**, **30–45 AU dry**, **>45 AU sufficiently hydrated**. Explains why insulated capacitance avoids galvanic ion-conductivity and polarization artifacts.

### 6. Seo, Ham, Baek & Shin (2022)
* **Title:** *An objective skin-type classification based on non-invasive biophysical parameters*
* **Journal:** *Journal of the European Academy of Dermatology and Venereology*, 36(3):444–452
* **Links:** [PubMed 34747517](https://pubmed.ncbi.nlm.nih.gov/34747517/)
* **Key Findings:** Biophysical classification in 434 healthy adults using tertile cutoffs across 8 instruments, establishing **<47.17 AU** (Corneometer) as the objective threshold for dehydrated skin.

### 7. Roessle & Kerscher (2025)
* **Title:** *Objectification of Skin Firmness: In Vivo Evaluation of 300 Women in Relation to Age*
* **Journal:** *Journal of Cosmetic Dermatology* (2025)
* **Links:** [PMC11712028](https://pmc.ncbi.nlm.nih.gov/articles/PMC11712028/)
* **Key Findings:** Evaluates 300 women (20–69 years, 5 cohorts) across 5 sites under EEMCO conditions (20–22 °C, 40–60% RH, 30 min acclimatization, single investigator, 3 adjacent readings). Applies the <30 / 30–40 / >40 AU classification and derives 25th–75th percentile (IQR) reference ranges.

### 8. Purwoko, Saputra & Asmail (2025)
* **Title:** *Revolutionizing Skin-Type Classification: Insights from Secondary Data Analysis of Biophysical Skin Measurements*
* **Journal:** *Journal of Regenerative Medicine and Molecular Innovation* (2025)
* **Links:** [JRMMI Article 302](https://journals.ai-mrc.com/index.php/jrmmi/article/view/302)
* **Key Findings:** Large cross-sectional dataset (n ≥ 1,068, Corneometer CM 825) comparing three statistical cutoff derivations—Mean ± 1 SD (<48.43 / 48.43–72.76 / >72.76 AU), 25th–75th percentiles (<51.97 / 51.97–69.08 / >69.08 AU), and K-means clustering (<53.48 / 53.48–68.21 / >68.21 AU)—showing how distribution assumptions alter skin-type boundaries.

### 9. Aiello, Vergílio, Silva & Leonardi (2025)
* **Title:** *Evaluation of operational parameters for clinical evaluation of skin hydration by corneometry method*
* **Journal:** *Brazilian Journal of Pharmaceutical Sciences* (2025)
* **Links:** [SciELO](https://www.scielo.br/j/bjps/a/RvHFjrWZpqhWPSx4VjysbfS/?lang=en) | [DOI: 10.1590/s2175-97902025e23182](https://doi.org/10.1590/s2175-97902025e23182)
* **Key Findings:** Evaluates precision, CV (<10% repeatability, elevated inter-observer variance), and operational conformity against standard classification thresholds (<30 very dry, 30–40 dry, >40 hydrated) under 20 ± 2 °C, 50 ± 5% RH, 20 min acclimatization.

### 10. Samadi et al. (2022)
* **Title:** *Stratum corneum hydration in healthy adult humans according to the skin area, age and sex: a systematic review and meta-analysis*
* **Journal:** *Journal of the European Academy of Dermatology and Venereology*, 36(10):1713–1721
* **Links:** [PubMed 35681001](https://pubmed.ncbi.nlm.nih.gov/35681001/) | [DOI: 10.1111/jdv.18297](https://doi.org/10.1111/jdv.18297)
* **Key Findings:** Meta-analysis of 19 low-risk-of-bias studies (113 records, 12 anatomical sites; pooled n up to 3,202 for cheeks). Establishes site-specific healthy adult baselines ranging from **12.5 AU** (back) to **64.34 AU** (periorbital) and flags poor reporting quality across the broader literature (240 of 259 full-text studies excluded).

---

## 4. Annotated Papers — Part B: Environmental Effects, Artifacts & Controls for Skin Conductance

### 11. Berardesca & EEMCO Group (1997)
* **Title:** *EEMCO guidance for the assessment of stratum corneum hydration: electrical methods*
* **Journal:** *Skin Research and Technology*, 3(2):126–132
* **Links:** [DOI: 10.1111/j.1600-0846.1997.tb00174.x](https://doi.org/10.1111/j.1600-0846.1997.tb00174.x) | [PubMed 27333374](https://pubmed.ncbi.nlm.nih.gov/27333374/)
* **Key Findings:** Foundational European consensus guideline detailing electrical biophysics (conductance, capacitance, impedance), individual and environmental confounders, instrumentation drawbacks, study design, and clinical measurement standardization.

### 12. Berardesca, Lodén, Serup, Masson & Rodrigues (2018)
* **Title:** *The revised EEMCO guidance for the in vivo measurement of water in the skin*
* **Journal:** *Skin Research and Technology*, 24(3):351–358
* **Links:** [DOI: 10.1111/srt.12599](https://doi.org/10.1111/srt.12599) | PMID: 29923639
* **Key Findings:** Updates the 1997/2001 EEMCO guidelines with surface hydration imaging, depth-profiling methods, and semi-open/closed-chamber TEWL probes; emphasizes that electrical conductance/capacitance remain preferred techniques but lack a universal validation phantom for intra-/inter-instrument harmonization.

### 13. du Plessis et al. (2013)
* **Title:** *International guidelines for the in vivo assessment of skin properties in non-clinical settings: Part 2. transepidermal water loss and skin hydration*
* **Journal:** *Skin Research and Technology*, 19(3):265–278
* **Links:** [PMC4522909](https://pmc.ncbi.nlm.nih.gov/articles/PMC4522909/) | [DOI: 10.1111/srt.12037](https://doi.org/10.1111/srt.12037)
* **Key Findings:** Comprehensive open-access SOP for clinical and field ("worst-case" workplace) measurements. Details warm-up (15–30 min), 2-point calibration checks, ambient/skin temperature & RH logging, acclimatization (20 min at 20–22 °C and 40–60% RH; ≥10 min site exposure), washout (12 h topicals, 3 h caffeine), hair management, 3 sequential readings with 5 s lag, single-operator execution, alcohol cleaning between participants only, and reporting **percent/relative change** rather than relying solely on contested absolute reference scales.

### 14. Iftime et al. (2025)
* **Title:** *Confounding Factors and Their Mitigation in Measurements of Bioelectrical Impedance at the Skin Interface*
* **Journal:** *Bioengineering*, 12(9):926
* **Links:** [PMC12467780](https://pmc.ncbi.nlm.nih.gov/articles/PMC12467780/) | [DOI: 10.3390/bioengineering12090926](https://doi.org/10.3390/bioengineering12090926) | PMID: 41007171
* **Key Findings:** 60-year interdisciplinary review cataloging **40 confounders across 10 categories** with concrete mitigations: ambient temperature (ion mobility, vasodilation, pre-warming cutting dry impedance 50%, sweat ducts acting as short-circuits/memristors, imperceptible palmar sweating equalizing impedance), cold/air-draft pilomotor reflex expressing dielectric sebum, RH desiccation vs electrode condensation, radiative heat/sunlight, 15 min thermal accommodation, postural stabilization (5–30 min fluid shifts), and seasonality.

### 15. Clarys, Clijsen & Barel (2011)
* **Title:** *Influence of probe application pressure on in vitro and in vivo capacitance (Corneometer CM 825) and conductance (Skicon 200 EX) measurements*
* **Journal:** *Skin Research and Technology*, 17(4):445–450
* **Links:** [DOI: 10.1111/j.1600-0846.2011.00516.x](https://doi.org/10.1111/j.1600-0846.2011.00516.x) | PMID: 21338409
* **Key Findings:** Demonstrates that even with spring-loaded probes, triggering at high vs low contact force artificially elevates readings by **40% on dry skin**, **20% on normal skin**, and **5–8% on hydrated skin**.

### 16. Clarys, Clijsen, Taeymans & Barel (2012)
* **Title:** *Hydration measurements of the stratum corneum: comparison between the capacitance method (digital version of the Corneometer CM 825) and the impedance method (Skicon-200EX)*
* **Journal:** *Skin Research and Technology*, 18(3):316–323
* **Links:** [DOI: 10.1111/j.1600-0846.2011.00573.x](https://doi.org/10.1111/j.1600-0846.2011.00573.x)
* **Key Findings:** Establishes key physical differences: Skicon-200EX conductance samples shallower SC (**≤15 µm** vs **≤45 µm** for Corneometer), is **confounded by electrolytes** (whereas capacitance is not), correlates strongly in vivo (r = 0.97), and retains resolution at high hydration where capacitance saturates.

### 17. Fluhr et al. (1999) — Parts I & II
* **Title:** *Comparative study of five instruments measuring stratum corneum hydration (Corneometer CM 820 and CM 825, Skicon 200, Nova DPM 9003, DermaLab)*
* **Journal:** *Skin Research and Technology*, 5(3)
* **Links:** [Part I (In vitro) — DOI: 10.1111/j.1600-0846.1999.tb00126.x](https://doi.org/10.1111/j.1600-0846.1999.tb00126.x) | [Part II (In vivo) — DOI: 10.1111/j.1600-0846.1999.tb00127.x](https://onlinelibrary.wiley.com/doi/10.1111/j.1600-0846.1999.tb00127.x)
* **Key Findings:** Benchmarks five hydration instruments across in vitro dielectric/depth tests and 7 in vivo body sites (r = 0.79–0.94, p < 0.0001). Shows Skicon-200 exhibits higher CV (53.0–167.3%) than Corneometer (9.3–36.8%) and confirms conductance is better suited to hydrated states while capacitance differentiates dry skin more precisely.

### 18. O'goshi & Serup (2007)
* **Title:** *Skin conductance; validation of Skicon-200EX compared to the original model, Skicon-100*
* **Journal:** *Skin Research and Technology*, 13(1):13–18
* **Links:** [DOI: 10.1111/j.1600-0846.2006.00200.x](https://doi.org/10.1111/j.1600-0846.2006.00200.x)
* **Key Findings:** Across 26 volunteers and 6 sites, Skicon-200EX produced systematically **1.6-fold higher** conductance values than Skicon-100, and three probes on the same unit measured systematically different levels—mandating exact hardware/probe disclosure.

### 19. Tagami et al. (1980) & Tagami (2014)
* **Title (1980):** *Evaluation of the Skin Surface Hydration in Vivo by Electrical Measurement* (*J Invest Dermatol*, 75(6):500–507) — [DOI: 10.1111/1523-1747.ep12524316](https://doi.org/10.1111/1523-1747.ep12524316)
* **Title (2014):** *Electrical measurement of the hydration state of the skin surface in vivo* (*Br J Dermatol*, 171:29–33) — [DOI: 10.1111/bjd.13245](https://doi.org/10.1111/bjd.13245)
* **Key Findings:** Foundational high-frequency conductance papers. Demonstrates large ambient RH shifts on the same forearm even below 25 °C without sweating (85% summer RH vs 35% winter RH), ~15 min return to baseline after 5 min 42 °C water soaking at 24 °C / 50% RH, and unavoidable emotional sweating interference on palms and forehead.

### 20. Cravello & Ferri (2008)
* **Title:** *Relationships between skin properties and environmental parameters*
* **Journal:** *Skin Research and Technology*, 14(2):180–186
* **Links:** [DOI: 10.1111/j.1600-0846.2007.00275.x](https://onlinelibrary.wiley.com/doi/10.1111/j.1600-0846.2007.00275.x)
* **Key Findings:** Full factorial climatic-chamber experiment (T_a = 20, 25, 30 °C × RH = 25, 45, 65, 85%) proving skin surface hydration is strongly governed by both ambient temperature and RH, and providing empirical adjustment equations valid over 20–30 °C and 25–85% RH.

### 21. Pires et al. (2016)
* **Title:** *A population-based study of the stratum corneum moisture*
* **Journal:** *PLoS ONE* (2016)
* **Links:** [PMC4845893](https://pmc.ncbi.nlm.nih.gov/articles/PMC4845893/)
* **Key Findings:** Population study (n = 1,339; 3 sites, 10 replicates/site, 24 h cosmetic washout) quantifying residual environmental confounding even in stabilized rooms via multivariate modeling: room temperature **+0.867 AU/°C** (p < 10⁻¹⁰) and air humidity **+0.204 AU/%RH** (p < 10⁻¹⁰).

### 22. Kim, Cho, Park & Seol (2018)
* **Title:** *A study about the importance of constant temperature and humidity system in analyzing skin barrier function*
* **Journal:** *Journal of Investigative Dermatology*, 138(5), Abstract 705
* **Links:** [JID Fulltext](https://www.jidonline.org/article/S0022-202X(18)30940-0/fulltext)
* **Key Findings:** Compares uncontrolled vs 20-minute thermohygrostat-conditioned readings across all four seasons; conditioning lowered variance across seasons and prevented statistically significant summer measurement distortion (SCH p = 0.002, TEWL p = 0.009).

### 23. Engebretsen et al. (2016)
* **Title:** *The effect of environmental humidity and temperature on skin barrier function and dermatitis*
* **Journal:** *Journal of the European Academy of Dermatology and Venereology*, 30(2):223–249
* **Links:** [DOI: 10.1111/jdv.13301](https://onlinelibrary.wiley.com/doi/10.1111/jdv.13301)
* **Key Findings:** Comprehensive review distinguishing absolute humidity, relative humidity, and dew point, and detailing how cold/dry conditions and seasonal transitions degrade stratum corneum barrier function and hydration.

### 24. Berardesca & Cameli (2020)
* **Title:** *Non-invasive assessment of urea efficacy: A review*
* **Journal:** *International Journal of Clinical Practice*, 74(11):e13603
* **Links:** [DOI: 10.1111/ijcp.13603](https://onlinelibrary.wiley.com/doi/10.1111/ijcp.13603)
* **Key Findings:** Summarizes clinical measurement standardization: 15–30 min pre-measurement acclimatization at 20–22 °C (longer in summer to prevent sweating), 40% RH, and keeping subjects away from direct light sources and sunlit windows.

### 25. Bari et al. (2018)
* **Title:** *Influence of Relative Humidity on Electrodermal Levels and Responses*
* **Journal:** *Skin Pharmacology and Physiology*, 31(6):298–307
* **Links:** [Karger](https://karger.com/spp/article-abstract/31/6/298/295920/Influence-of-Relative-Humidity-on-Electrodermal) | [DOI: 10.1159/000492275](https://doi.org/10.1159/000492275)
* **Key Findings:** Simultaneous recording of skin conductance (SC), skin susceptance (SS), and skin potential (SP) under low vs high RH shows high RH significantly increases tonic SC and SS levels, while phasic responses are not significantly changed (p > 0.05).

### 26. Qasim, Bari & Martinsen (2022)
* **Title:** *Influence of ambient temperature on tonic and phasic electrodermal activity components*
* **Journal:** *Physiological Measurement* (2022)
* **Links:** [DOI: 10.1088/1361-6579/ac72f4](https://doi.org/10.1088/1361-6579/ac72f4) | PMID: 35609614
* **Key Findings:** Across 36 healthy participants at three ambient temperatures, tonic SC, SS, and SP increased significantly with ambient temperature, confirming strict room-temperature control is mandatory for tonic skin conductance readings.

### 27. Bari, Aldosky & Martinsen (2026)
* **Title:** *Electrodermal activity measurements: a review of artifacts*
* **Journal:** *Physiological Measurement* (2026)
* **Links:** [IOPscience](https://iopscience.iop.org/article/10.1088/1361-6579/ae7bae)
* **Key Findings:** Comprehensive artifact and best-practice review for skin conductance: recommends **22–23 °C**, **~50% RH** (logged continuously), seasonal constraints, minimal constant electrode pressure, **≥5 min electrode stabilization** before continuous acquisition, sound-controlled room, and integrated temp/RH/accelerometer sensors for wearable/field compensation.

### 28. Doberenz et al. (2011)
* **Title:** *Methodological considerations in ambulatory skin conductance monitoring*
* **Journal:** *International Journal of Psychophysiology* (2011)
* **Links:** [PMC3075336](https://pmc.ncbi.nlm.nih.gov/articles/PMC3075336/)
* **Key Findings:** 24-hour ambulatory SC monitoring (n = 48) quantifying strong within-subject ambient temperature effects during waking hours (effect sizes d = 0.7–1.5), waking vs sleep shifts, and ~20% electrode site sensitivity decline over 24 h (old vs fresh manual comparison).

### 29. Tronstad, Johnsen, Grimnes & Martinsen (2010)
* **Title:** *A study on electrode gels for skin conductance measurements*
* **Journal:** *Physiological Measurement*, 31(10):1395–1410
* **Links:** [UiO PDF](https://www.mn.uio.no/fysikk/english/research/projects/bioimpedance/publications/papers/gels.pdf)
* **Key Findings:** Compares four electrode gels (n = 18): wetter gels induce greater initial baseline drift (correlated with desorption, r = 0.901–0.988), larger post-sweating recovery offsets, negative sweat responses on non-palmar sites, and stronger pressure artifacts compared to solid gels. Recommends 3-electrode unipolar AC measurement (30 mV RMS) to avoid polarization.

---

## 5. Master Reference Link Index

| # | Authors & Year | Primary Focus | Device / Metric | Direct Link(s) |
| :--- | :--- | :--- | :--- | :--- |
| 1 | Voegeli et al. (2022) | Facial cutoffs (132 µS / 48 AU) & controls | Skicon-200EX (µS), Corneometer CM 825 (AU) | [PMC](https://pmc.ncbi.nlm.nih.gov/articles/PMC9826081/) · [DOI](https://doi.org/10.1111/ics.12814) |
| 2 | Boncheva et al. (2009) | Conductance ↔ water mass% equations & limits | Skicon-200EX (µS), Confocal Raman | [DOI](https://doi.org/10.1111/j.1600-0625.2009.00868.x) |
| 3 | Park et al. (2024) | Site µS/AU distributions, ICC & clinical XSS | DermaLab Combo HP (µS), Corneometer CM820 (AU) | [PMC](https://pmc.ncbi.nlm.nih.gov/articles/PMC11439984/) · [DOI](https://doi.org/10.5021/ad.23.103) · [PubMed](https://pubmed.ncbi.nlm.nih.gov/39343754/) |
| 4 | Heinrich et al. (2003) | Multicentre dry/normal AU cutoffs (<30/30–40/>40) | Corneometer CM 825 (AU) | [DOI](https://onlinelibrary.wiley.com/doi/10.1046/j.1467-2494.2003.00172.x) |
| 5 | Constantin et al. (2014) | Forearm AU scale & capacitance principles | Corneometer CM 825 (AU) | [PMC](https://pmc.ncbi.nlm.nih.gov/articles/PMC4268288/) |
| 6 | Seo et al. (2022) | Objective tertile skin-type cutoff (<47.17 AU) | Corneometer (AU), Tewameter, pH | [PubMed](https://pubmed.ncbi.nlm.nih.gov/34747517/) |
| 7 | Roessle & Kerscher (2025) | Age-stratified IQR hydration reference ranges | Corneometer CM 825 (AU) | [PMC](https://pmc.ncbi.nlm.nih.gov/articles/PMC11712028/) |
| 8 | Purwoko et al. (2025) | Mean ± SD, percentile & K-means cutoffs | Corneometer CM 825 (AU) | [Article](https://journals.ai-mrc.com/index.php/jrmmi/article/view/302) |
| 9 | Aiello et al. (2025) | Operational CV & protocol standardization | Corneometer CM 825 (AU) | [SciELO](https://www.scielo.br/j/bjps/a/RvHFjrWZpqhWPSx4VjysbfS/?lang=en) · [DOI](https://doi.org/10.1590/s2175-97902025e23182) |
| 10 | Samadi et al. (2022) | Meta-analysis of baselines across 12 body sites | Corneometry (AU) | [PubMed](https://pubmed.ncbi.nlm.nih.gov/35681001/) · [DOI](https://doi.org/10.1111/jdv.18297) |
| 11 | Berardesca & EEMCO (1997) | Foundational EEMCO electrical hydration guideline | Conductance / Capacitance / Impedance | [DOI](https://doi.org/10.1111/j.1600-0846.1997.tb00174.x) · [PubMed](https://pubmed.ncbi.nlm.nih.gov/27333374/) |
| 12 | Berardesca et al. (2018) | Revised EEMCO in vivo skin water guideline | Electrical methods, imaging, TEWL | [DOI](https://doi.org/10.1111/srt.12599) |
| 13 | du Plessis et al. (2013) | Non-clinical & clinical SOP & reporting checklist | Conductance / Capacitance / TEWL | [PMC](https://pmc.ncbi.nlm.nih.gov/articles/PMC4522909/) · [DOI](https://doi.org/10.1111/srt.12037) |
| 14 | Iftime et al. (2025) | 40 skin-electrode impedance confounders & fixes | Bioimpedance / Conductance / EIS / EIT | [PMC](https://pmc.ncbi.nlm.nih.gov/articles/PMC12467780/) · [DOI](https://doi.org/10.3390/bioengineering12090926) |
| 15 | Clarys, Clijsen & Barel (2011) | Probe pressure bias (+40% dry / +20% normal) | Skicon-200EX (µS), Corneometer CM 825 (AU) | [DOI](https://doi.org/10.1111/j.1600-0846.2011.00516.x) |
| 16 | Clarys et al. (2012) | Depth (15 vs 45 µm), electrolyte & calibration | Skicon-200EX (µS), Corneometer CM 825 (AU) | [DOI](https://doi.org/10.1111/j.1600-0846.2011.00573.x) |
| 17 | Fluhr et al. (1999) | 5-device in vitro & in vivo CV / sensitivity | CM 820/825, Skicon 200, Nova DPM, DermaLab | [Part I](https://doi.org/10.1111/j.1600-0846.1999.tb00126.x) · [Part II](https://onlinelibrary.wiley.com/doi/10.1111/j.1600-0846.1999.tb00127.x) |
| 18 | O'goshi & Serup (2007) | Inter-model (1.6×) & probe-head scaling bias | Skicon-200EX vs Skicon-100 (µS) | [DOI](https://doi.org/10.1111/j.1600-0846.2006.00200.x) |
| 19 | Tagami et al. (1980) & Tagami (2014) | Foundational high-freq conductance & RH/sweat | High-frequency conductance (µS) | [1980 DOI](https://doi.org/10.1111/1523-1747.ep12524316) · [2014 DOI](https://doi.org/10.1111/bjd.13245) |
| 20 | Cravello & Ferri (2008) | Climatic chamber empirical T_a & RH models | Capacitance, TEWL, T_sk | [DOI](https://onlinelibrary.wiley.com/doi/10.1111/j.1600-0846.2007.00275.x) |
| 21 | Pires et al. (2016) | Multivariate T_a (+0.867/°C) & RH (+0.204/%RH) | Corneometer CM820 (AU) | [PMC](https://pmc.ncbi.nlm.nih.gov/articles/PMC4845893/) |
| 22 | Kim et al. (2018) | Seasonal thermohygrostat conditioning impact | SCH, TEWL | [JID](https://www.jidonline.org/article/S0022-202X(18)30940-0/fulltext) |
| 23 | Engebretsen et al. (2016) | Humidity, temperature & seasonal barrier review | SC hydration, TEWL | [DOI](https://onlinelibrary.wiley.com/doi/10.1111/jdv.13301) |
| 24 | Berardesca & Cameli (2020) | Clinical acclimatization, 40% RH & light rules | Electrical hydration / TEWL | [DOI](https://doi.org/10.1111/ijcp.13603) |
| 25 | Bari et al. (2018) | RH effect on tonic SC & susceptance vs phasic | Skin conductance, susceptance, potential | [Karger](https://karger.com/spp/article-abstract/31/6/298/295920/Influence-of-Relative-Humidity-on-Electrodermal) · [DOI](https://doi.org/10.1159/000492275) |
| 26 | Qasim, Bari & Martinsen (2022) | Ambient temperature effect on tonic SC | Skin conductance, susceptance, potential | [DOI](https://doi.org/10.1088/1361-6579/ac72f4) |
| 27 | Bari, Aldosky & Martinsen (2026) | Artifact review & continuous SC best practices | Skin conductance / EDA | [IOPscience](https://iopscience.iop.org/article/10.1088/1361-6579/ae7bae) |
| 28 | Doberenz et al. (2011) | 24 h ambulatory SC temp & electrode drift | Ambulatory skin conductance (µS) | [PMC](https://pmc.ncbi.nlm.nih.gov/articles/PMC3075336/) |
| 29 | Tronstad et al. (2010) | Electrode gel sorption, pressure & sweat offsets | Skin surface conductance density (µS/cm²) | [PDF](https://www.mn.uio.no/fysikk/english/research/projects/bioimpedance/publications/papers/gels.pdf) |
