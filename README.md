# Skin Hydration Monitoring System — ESP32 DevKit v1 (Arduino IDE)

Modular Arduino IDE firmware and offline Python calibration pipeline for the ESP32 DevKit v1, Grove GSR v1.2, BME280 temperature/humidity sensor, and 3.5" SPI TFT ILI9488 touchscreen.

## Hardware Wiring (Zero Pin Conflicts)

| Module | Module Pin | ESP32 DevKit v1 Pin | Notes |
| :--- | :--- | :--- | :--- |
| **Grove GSR v1.2** | `VCC` | `3V3` | **Use 3.3V, NOT 5V** (ESP32 ADC max is 3.3V; Grove GSR v1.2 supports 3.3V). |
| | `GND` | `GND` | Common ground. |
| | `SIG` | `GPIO 34` | ADC1_CH6 (works even with Wi-Fi enabled). |
| **BME280 (I2C)** | `VIN` / `VCC` | `3V3` | Must be a **BME280** (chip ID `0x60`). Look-alike **BMP280** boards lack humidity and show `NO BME280`. |
| | `GND` | `GND` | Common ground. |
| | `SDA` | `GPIO 21` | Default I2C SDA (auto-detects `0x76` and `0x77`). |
| | `SCL` | `GPIO 22` | Default I2C SCL. |
| | `CSB` *(6-pin boards)* | `3V3` | Keeps BME280 in I2C mode (do not ground `CSB`, which selects SPI). |
| | `SDO` *(6-pin boards)* | `GND` or `3V3` | `GND` = `0x76` (default), `3V3` = `0x77`; leave unconnected only if board has an onboard pull-down/up. |
| **3.5" SPI TFT ILI9488 + XPT2046** | `VCC` | `3V3` (or `5V` if module has onboard regulator) | Verify your module's regulator silkscreen first. |
| | `GND` | `GND` | |
| | `SCK` + `T_CLK` | `GPIO 18` | Shared VSPI clock. |
| | `SDI (MOSI)` + `T_DIN` | `GPIO 23` | Shared VSPI MOSI. |
| | `T_DO` (`MISO`) | `GPIO 19` | **ILI9488 note:** Leave TFT `SDO` disconnected if touch stops responding; many ILI9488 boards do not tri-state `SDO`. |
| | `CS` | `GPIO 5` | Display chip select. |
| | `DC` | `GPIO 27` | Safe GPIO (no boot strapping conflict). |
| | `RESET` | `GPIO 26` | Safe GPIO. |
| | `T_CS` | `GPIO 25` | Touch controller chip select. |
| | `LED` (Backlight) | `GPIO 32` | PWM brightness control (25% / 50% / 75% / 100%). |

## Arduino IDE Setup

1. Install **esp32** board package (Espressif Systems, Core 2.x or 3.x) in Boards Manager and select **ESP32 Dev Module**.
2. Install these two libraries from Library Manager:
   * **TFT_eSPI** by Bodmer
   * **Adafruit BME280 Library** by Adafruit (accept its dependencies: `Adafruit Unified Sensor`, `Adafruit BusIO`)
3. Copy [User_Setup_ILI9488_ESP32.h](User_Setup_ILI9488_ESP32.h) over `Documents\Arduino\libraries\TFT_eSPI\User_Setup.h`.
4. Run `File -> Examples -> TFT_eSPI -> Generic -> Touch_calibrate` once, then paste the 5 printed calibration integers into `touchCal[5]` inside [ui_tft_ili9488.h](skin_hydration_monitor/ui_tft_ili9488.h).
5. Open [skin_hydration_monitor.ino](skin_hydration_monitor/skin_hydration_monitor.ino) in Arduino IDE and upload.

## BME280 Notes & Placement

* **Self-heating protection:** Firmware runs the BME280 in Bosch **forced mode** at 1 Hz (`SAMPLING_X1` temperature & humidity, pressure disabled, IIR filter off) so the sensor sleeps between polls instead of self-heating.
* **Enclosure placement:** Mount the BME280 away from the ESP32 voltage regulator and ILI9488 backlight, with ventilation slots to room air, so internal heat does not skew ambient temperature/RH readings.
* **Hot-plug & BMP280 check:** Send `s` in Serial Monitor (`115200` baud) to confirm `BME280 ready: YES`. If a BMP280 is fitted by mistake, `s` explicitly reports `NO (this is a BMP280, which cannot measure humidity)`.

## Bench Verification & Calibration Workflow

1. **Tune potentiometer:** With electrodes open (not touching skin), turn the Grove GSR onboard trimmer until `Open-ADC idle` in Serial Monitor (`115200` baud) reads near `2048`.
2. **Fixed-resistor check:** Place known resistors (`50 kOhm`, `100 kOhm`, `200 kOhm`, `500 kOhm`) across the electrode leads and confirm logged `conductance_uS` matches `1e6 / R`.
3. **Set clock (when Wi-Fi NTP is off):** Send `t YYYY-MM-DD HH:MM:SS` over Serial Monitor (e.g., `t 2026-12-23 14:30:00`) so History timestamps and Weekly Trends weekdays populate accurately. The clock resets on power-off, and the weekly graph (current participant, last 7 days) stays empty until it is set.
4. **Collect paired data:** Run at least 20 sessions under standardized protocol (mid-volar forearm 10 cm above wrist, 20–30 min rest, 12 h no topicals, steady strap tension), save serial CSV logs as `data/S001.csv`, `S002.csv`, ..., and record paired reference readings in `data/sessions.csv`. Tap **REPEAT** for at least 2 measurements per session before tapping **SAVE**; within-session repeatability cannot be computed from one. Note that measuring a site other than `CAL_SITE_KEY` (`forearm`) displays a `SITE UNCAL` warning, and **SAVE** blocks duplicate saves until you tap **REPEAT**.
5. **Build validated calibration:** Requires Python with `numpy` and `scipy` (optional `scikit-learn` for grouped-CV ML benchmarks; `pandas` is not required):
   ```bash
   python python/calibration_pipeline.py --data-dir data --out-dir skin_hydration_monitor
   ```
   Re-upload the sketch so the validated `calibration.h` (`beta_T`, `beta_H`, and Method 2 knots) takes effect.

## Serial Commands (`115200` baud)

* `r` — Recalibrate open-circuit GSR baseline
* `l` — Toggle 1 Hz CSV logging
* `h` — Print CSV header
* `s` — Print system status & command help
* `e` — Export saved 10-record NVS history as CSV
* `t YYYY-MM-DD HH:MM:SS` — Set internal real-time clock
* `n <text>` — Save custom observation note (no PII)
* `g Country,Region,City,Lat,Lon` — Update geographical info / phone-synced GPS coordinates
