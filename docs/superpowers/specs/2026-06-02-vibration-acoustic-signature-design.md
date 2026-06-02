# Vibration & Acoustic Signature — Predictive Maintenance for Power Transformers

**Design document**
Date: 2026-06-02
Status: Approved by delegation ("you decide end to end")
Author: Vlad Bordei

---

## 1. Problem & Objective

Monitor the mechanical condition of power transformers by capturing structural
vibration, computing a frequency-domain signature on-device (FFT), and detecting
anomalies (mechanical loosening, core/winding vibration changes) by comparing the
live signature against a stored "healthy" baseline.

### Physics that drives every decision

- A power transformer core vibrates by **magnetostriction**: the core steel
  deforms twice per electrical cycle, so the dominant mechanical/acoustic energy
  is at **2× line frequency = 100 Hz** and its harmonics (200, 300, 400 … Hz).
- Winding vibration is driven by electromagnetic force ∝ load current², also
  dominated by 100 Hz.
- The **50 Hz** line frequency is the electrical excitation; odd harmonics of 50 Hz
  (50, 150, 250 …) carry information about asymmetries (e.g. DC-bias / saturation).
- **Consequence:** the diagnostic watches harmonics of 50 Hz (50,100,…,800 Hz),
  with the even (100-based) series carrying most healthy-state energy.
- **Operating-condition caveat:** vibration amplitude scales with load current²
  and shifts with core temperature. A baseline taken at one load won't match a
  different load — the #1 source of false alarms. MVP mitigates by comparing at
  *comparable load*; load-aware baselining is future work.

---

## 2. System Decomposition

Three independent subsystems, connected by a versioned data contract. Built in
this order (UI last, per decision):

| # | Subsystem | Owns | Depends on |
|---|-----------|------|------------|
| 1 | **Edge firmware** (ESP32-S3, ESP-IDF) | Acquisition → FFT → features → baseline → diagnostic → telemetry. **Defines the data contract.** | — |
| 2 | **Backend** (FastAPI + MQTT + SQLite) | Ingest telemetry, store time-series, device registry, baseline mirror, REST + WebSocket API | Contract from #1 |
| 3 | **Dashboard** (React + Vite + uPlot) | Live/historical spectra, waterfall, harmonic trends, fleet health, alerts, approve-baseline | API from #2 |

Each subsystem gets its own implementation plan/cycle. This doc specifies #1 in
full and #2/#3 at a level sufficient to start.

---

## 3. Subsystem 1 — Edge Firmware (detailed)

### 3.1 Hardware & framework

- **MCU:** ESP32-S3 (has SIMD/vector instructions used by `esp-dsp`).
- **Sensor:** ADXL345 3-axis MEMS accelerometer over **SPI (4-wire)**.
- **Interrupt:** ADXL345 `INT1` → ESP32-S3 GPIO (FIFO watermark).
- **Framework:** **ESP-IDF** (required for `esp-dsp`, SPI-DMA, precise GPIO IRQ).
- **Status LED:** on-board addressable RGB (WS2812) — green/amber/red.

### 3.2 Acquisition (jitter-free)

- ADXL345 config: `FULL_RES`, range ±4 g, **ODR = 1600 Hz** (lowest rate ≥ the
  1 kHz floor; the part's steps are …/800/1600/3200).
- **FIFO stream mode**, watermark = 24 of 32 samples. On watermark IRQ, an ISR
  gives a semaphore to `acq_task`, which burst-reads the FIFO over SPI-DMA.
- The ADXL345's **internal clock** times the samples uniformly, so host-side
  scheduling jitter never affects sample spacing → clean FFT bins.
- Samples (int16 per axis) → converted to float g → pushed into a ring buffer.
- **Primary axis:** configurable (default Z, normal to tank wall). All 3 axes are
  read from the FIFO; one axis is analyzed for the MVP.

### 3.3 DSP pipeline (`esp-dsp`)

- Frame size **N = 1024** samples. At 1600 Hz: frame = 0.64 s, **bin width =
  1.5625 Hz**. Harmonics land on exact bins (100 Hz → bin 64, 200 → 128 …).
- Per frame: subtract mean (DC removal) → apply **Hann window** → real FFT
  (`dsps_fft2r` / `dsps_rfft`) → magnitude spectrum (512 usable bins, 0–800 Hz) →
  correct for window coherent gain.
- No overlap for MVP (one frame ≈ every 0.64 s). Overlap is a later tuning knob.

### 3.4 Feature extraction (portable C)

Per frame, produce an **18-element feature vector**:

- `H[0..15]`: amplitude at harmonics of 50 Hz → 50,100,150,…,800 Hz. Each feature
  is the summed magnitude in a ±2-bin window around the harmonic (robust to
  spectral leakage).
- `rms`: overall RMS vibration level (broadband energy).
- `nonharm`: total spectral energy minus energy in the harmonic windows
  (broadband rattle / looseness indicator).

### 3.5 Baseline & diagnostic (portable C)

- **Learn command** (serial command or button): collect M = 64 frames (~41 s) of
  healthy operation, compute per-feature **mean μ[18]** and **std σ[18]**. Persist
  `{μ, σ, ODR, N, axis, timestamp, frame_count, fw_version}` to **NVS**.
- **Per-frame diagnostic:** `z_i = (x_i − μ_i) / max(σ_i, ε)`.
  - Score = `max_i |z_i|`.
  - **Status:** `OK` if all |z| < k1 (=3); `WARN` if max |z| ∈ [k1, k2);
    `ALARM` if max |z| ≥ k2 (=6). Report top-3 contributing features.

### 3.6 Local output & telemetry

- **LED:** green (OK) / amber (WARN) / red (ALARM).
- **Console:** status + top deviating harmonics; optional spectrum dump for the
  host visualizer.
- **Transport:** **MQTT over WiFi** (QoS 1). Topics:
  - `transformers/{device_id}/telemetry` — every frame (small).
  - `transformers/{device_id}/alert` — on WARN/ALARM transition.
  - `transformers/{device_id}/spectrum` — throttled (e.g. every ~30 s or on alert).

### 3.7 Data contract (v1) — firmware owns this

Telemetry payload (JSON):

```json
{
  "schema": 1,
  "device_id": "txfmr-001",
  "ts": 1717000000000,
  "fw": "1.0.0",
  "sample_rate": 1600,
  "fft_size": 1024,
  "axis": "z",
  "status": "OK",
  "score": 1.8,
  "features": { "rms": 0.041, "nonharm": 0.0012, "h": [16 floats] },
  "z": [18 floats],
  "top": [{"name": "h100", "z": 1.8}]
}
```

Spectrum payload (throttled):

```json
{
  "schema": 1, "device_id": "txfmr-001", "ts": 1717000000000,
  "bin_hz": 1.5625, "mag": [512 floats]
}
```

### 3.8 FreeRTOS task structure

- `acq_task` (high prio): FIFO IRQ → burst read → ring buffer.
- `dsp_task`: assemble frame → window → FFT → features → diagnostic.
- `net_task`: WiFi + MQTT publish; handle commands (`learn`, `get_spectrum`).
- Inter-task: ring buffer (acq→dsp), queue (dsp→net).

### 3.9 Module layout & isolation

```
firmware/main/
  main.c            app init, task creation
  adxl345.{c,h}     SPI driver, FIFO read, config
  acquisition.{c,h} IRQ + ring buffer
  dsp_pipeline.{c,h} window + FFT wrapper (esp-dsp on target)
  features.{c,h}    PORTABLE: spectrum → 18-feature vector
  diagnostic.{c,h}  PORTABLE: baseline math + z-score + status
  baseline_store.{c,h} NVS persistence
  telemetry.{c,h}   MQTT JSON publish
  wifi.{c,h}        STA connect
  config.h          pins, ODR, N, thresholds
```

**Portability boundary:** `features.c` and `diagnostic.c` depend only on plain C
+ a magnitude-spectrum array — no ESP-IDF headers — so they compile and unit-test
on the host. The FFT lives behind a small interface: `esp-dsp` on target, a
reference real-FFT in host tests.

### 3.10 Testing strategy (proven here, no hardware needed)

- **Host unit tests** (CMake + a tiny assert harness) for the portable core:
  1. Synthesize a signal = 100 Hz + harmonics + noise at 1600 Hz, run the
     reference FFT + `features()`, assert energy lands in the expected harmonic
     bins.
  2. Build a healthy baseline from N synthetic "healthy" frames; feed a frame with
     an injected anomaly (e.g. inflated 300 Hz) → assert `ALARM` and that `h300`
     is the top contributor.
  3. Edge cases: zero-variance feature (σ→ε), DC-only signal, all-zero frame.
- **On-target smoke test:** build with ESP-IDF, confirm it compiles and links
  against `esp-dsp`; SPI/FIFO/WiFi verified during hardware bring-up by the user.

### 3.11 Host visualizer (`tools/serial_plot.py`)

Minimal Python (pyserial + matplotlib) that reads the spectrum dump over USB
serial and live-plots magnitude vs frequency, marks harmonic bins, and can send
the `learn` command. This is how the user validates the FFT and captures the first
baseline during bring-up.

---

## 4. Subsystem 2 — Backend (design level)

- **Stack:** Python 3.11+, FastAPI, an asyncio MQTT client (subscribe), SQLite
  (time-series for MVP; swappable to TimescaleDB later).
- **Responsibilities:** subscribe to `transformers/+/telemetry|alert|spectrum`,
  persist rows, maintain a device registry, mirror baselines, expose:
  - `GET /devices`, `GET /devices/{id}/telemetry?from&to`,
    `GET /devices/{id}/spectrum/latest`, `GET /devices/{id}/alerts`
  - `WS /devices/{id}/live` — push live telemetry/spectrum to the dashboard
  - `POST /devices/{id}/baseline/approve`
- **Local broker:** Mosquitto (docker-compose for dev).

---

## 5. Subsystem 3 — Dashboard (design level, built last)

- **Stack:** React + Vite + TypeScript + Tailwind + **uPlot** (fast real-time
  charts).
- **Views:** fleet list with status chips; device detail with live spectrum,
  **waterfall/spectrogram** (spectrum over time), harmonic trend lines, alert log,
  and an "approve baseline" action.
- Visual-design pass (mockups via the brainstorming Visual Companion) happens when
  this subsystem's cycle begins.

---

## 6. Build Sequence

1. **Firmware portable core** (features + diagnostic) + host unit tests — proves
   the math.
2. **Firmware acquisition + DSP + NVS + LED** (ESP-IDF, compiles).
3. **Firmware telemetry (MQTT + WiFi)** + `tools/serial_plot.py`.
4. **Backend** ingestion + API + local Mosquitto.
5. **Dashboard** (last).

Each step has a verifiable success criterion (tests pass / project compiles /
endpoint returns expected payload).

---

## 7. Known Limitations / Future Work

- Load- and temperature-aware baselining (multiple baselines per operating point).
- Overlap / averaging (Welch) for lower-variance spectra.
- 3200 Hz ODR mode for harmonics > 800 Hz.
- Multi-axis fusion.
- OTA firmware update + secure provisioning.
- Security: MQTT TLS + auth (MVP uses plain MQTT on a trusted LAN).
