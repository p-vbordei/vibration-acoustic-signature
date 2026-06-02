# Architecture

## Context & goals

Detect incipient **mechanical** faults in power transformers (core/winding
looseness, clamping degradation) by continuously measuring tank-wall vibration,
reducing it to a frequency-domain **signature** on the device, and flagging
deviations from a learned **healthy baseline**.

Goals:
- Diagnose on the edge (no raw-waveform streaming); send only a compact signature.
- Be **interpretable** — an alert names the harmonic that moved, not just a score.
- Scale to a fleet via a simple, versioned MQTT contract.

Non-goals (MVP): load/temperature-normalized baselining, OTA, MQTT security — see
[../README.md](../README.md#known-limitations--roadmap).

## The physics that shapes the design

A transformer core deforms twice per electrical cycle (magnetostriction), so the
dominant mechanical energy is at **2× line frequency = 100 Hz** and its harmonics
(200, 300 … Hz). Winding vibration (∝ load²) is also 100 Hz-dominated. The diagnostic
therefore tracks harmonics of 50 Hz up to 800 Hz, with the even (100-based) series
carrying most healthy-state energy. This is why the sample rate (1600 Hz → 800 Hz
Nyquist) and the 1024-point FFT (1.5625 Hz/bin, harmonics on exact bins) were chosen.

## System overview

```mermaid
flowchart LR
  subgraph Edge["Edge device (ESP32-S3)"]
    A[ADXL345<br/>1600 Hz, SPI+FIFO+IRQ] --> B[esp-dsp<br/>1024-pt FFT]
    B --> C[18-feature<br/>harmonic vector]
    C --> D[z-score vs<br/>NVS baseline]
    D --> E[LED + MQTT]
  end
  E -- "transformers/{id}/telemetry|alert|spectrum" --> F[(MQTT broker<br/>mosquitto)]
  subgraph Backend["Backend (FastAPI)"]
    F --> G[mqtt_listener] --> H[ingest.handle_message]
    H --> I[(SQLite store)]
    H --> J[Broadcaster]
  end
  I --> K[REST API]
  J --> L[WS /live]
  subgraph UI["Dashboard (React+uPlot)"]
    K --> M[Fleet + history]
    L --> M
  end
```

## Data flow (one frame)

```mermaid
sequenceDiagram
  participant S as ADXL345
  participant F as Firmware
  participant B as Broker
  participant BE as Backend
  participant UI as Dashboard
  S->>F: 24-sample FIFO watermark IRQ
  F->>F: assemble 1024 frame → Hann → FFT → features → z-score
  F->>B: publish telemetry (status, score, 18 features, top-3)
  alt status != OK
    F->>B: publish alert
  end
  F->>B: publish spectrum (every ~30 s / on alarm)
  B->>BE: deliver messages (topic-routed)
  BE->>BE: validate → SQLite → broadcast
  BE-->>UI: WS push (live status / spectrum)
  UI->>BE: GET /devices, /telemetry, /spectrum/latest, /alerts
```

## Components

### 1. Edge firmware (`firmware/`)
Portable, host-tested core + ESP-IDF platform glue. See
[firmware/README.md](../firmware/README.md).

| Module | Responsibility | Tested |
|--------|----------------|--------|
| `dsp_core` | DC removal, Hann window, single-sided amplitude | host |
| `features` | spectrum → 18-feature vector | host |
| `diagnostic` | Welford baseline, z-score, status, top-3 | host |
| `baseline_blob` | NVS serialization | host |
| `telemetry_json` | MQTT JSON payload | host |
| `adxl345`/`acquisition` | SPI driver, FIFO IRQ, ring buffer | on-target |
| `dsp_pipeline` | esp-dsp FFT wired to portable math | on-target |
| `baseline_store`/`wifi`/`telemetry`/`main` | NVS, STA, MQTT, orchestration | on-target |

### 2. Backend (`backend/`)
Tested core (`models`, `Store`, `Broadcaster`, `ingest`) + thin glue
(`mqtt_listener`, `api`, `main`). See [backend/README.md](../backend/README.md) and
[api.md](api.md).

### 3. Dashboard (`dashboard/`)
React SPA; pure logic in `lib/status` is unit-tested, charts via uPlot. See
[dashboard/README.md](../dashboard/README.md).

## Key decisions & trade-offs

| Decision | Why | Trade-off |
|----------|-----|-----------|
| ADXL345 accelerometer (not I2S mic) | Measures structural vibration directly; immune to ambient noise | More firmware work (jitter-free FIFO sampling); ~3.2 kHz ODR ceiling |
| 1600 Hz ODR | Lowest ADXL345 rate ≥ 1 kHz floor; Nyquist 800 Hz covers dominant band | Harmonics > 800 Hz need 3200 Hz mode |
| Harmonic z-score (not full-spectrum distance) | Interpretable, tiny storage, attributes the fault | Misses faults outside tracked harmonics (mitigated by `nonharm` term) |
| FFT + features on device | No raw streaming; tiny telemetry | Baseline/threshold logic lives on the MCU |
| MQTT contract | Decouples fleet from backend; standard IoT | Plain MQTT in MVP (add TLS/auth) |
| Firmware-first build order | Firmware defines the data contract everything else consumes | UI feedback comes late (acceptable; UI was explicitly last) |

See the full design rationale in
[specs/2026-06-02-vibration-acoustic-signature-design.md](superpowers/specs/2026-06-02-vibration-acoustic-signature-design.md).
