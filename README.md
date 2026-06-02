# Vibration & Acoustic Signature — Predictive Maintenance for Power Transformers

Monitor the **mechanical condition** of power transformers by capturing structural
vibration, computing a frequency-domain signature **on the device** (FFT), and
detecting anomalies (mechanical loosening, core/winding vibration changes) by
comparing the live signature against a stored **healthy baseline**.

> **The physics:** a transformer core vibrates by *magnetostriction* — it deforms
> twice per electrical cycle — so the dominant mechanical energy sits at
> **2× line frequency = 100 Hz** and its harmonics, not at 50 Hz. The diagnostic
> watches harmonics of 50 Hz (50, 100, … 800 Hz); the even (100-based) series
> carries most of the healthy-state energy.

![Dashboard — live spectrum with harmonic gridlines](docs/images/dashboard-healthy.png)

*Live dashboard against a simulated healthy transformer: the spectrum peaks at
100 Hz and its harmonics. See the [end-to-end demo](docs/end-to-end-demo.md).*

## Architecture

Three independent subsystems connected by a versioned MQTT data contract:

```
 ┌──────────────────────────┐   MQTT    ┌─────────────────────┐   REST/WS   ┌───────────────┐
 │  Edge firmware (ESP32-S3) │ ────────► │  Backend (FastAPI)  │ ──────────► │  Dashboard     │
 │  ADXL345 @1600Hz → FFT    │ transformers/  ingest → SQLite  │             │  (React+uPlot) │
 │  → harmonic z-score → MQTT│  {id}/...  │  + WebSocket fan-out│             │  fleet + live  │
 └──────────────────────────┘           └─────────────────────┘             └───────────────┘
```

| # | Subsystem | Stack | Status |
|---|-----------|-------|--------|
| 1 | [`firmware/`](firmware/) | ESP-IDF, esp-dsp, ADXL345 SPI | Portable DSP/diagnostic core **unit-tested**; target modules build with `idf.py`, validated on hardware during bring-up |
| 2 | [`backend/`](backend/) | FastAPI, aiomqtt, SQLite | **25 tests passing** |
| 3 | [`dashboard/`](dashboard/) | React, Vite, TypeScript, uPlot | **builds clean, vitest passing** |

**Full documentation** is in [`docs/`](docs/): [architecture](docs/architecture.md) ·
[data contract](docs/data-contract.md) · [API reference](docs/api.md) ·
[end-to-end demo](docs/end-to-end-demo.md) · [runbook](docs/runbook.md). Design &
plans (how it was built): [`docs/superpowers/`](docs/superpowers/).

## How it works

1. The ESP32-S3 samples the ADXL345 at **1600 Hz** (FIFO + watermark interrupt →
   jitter-free), runs a **1024-point Hann-windowed FFT** via `esp-dsp`, and extracts
   an **18-element feature vector** (16 harmonic amplitudes + broadband RMS +
   non-harmonic energy).
2. A **healthy baseline** (per-feature mean/σ over 64 frames) is captured on demand
   and stored in NVS. Each new frame is scored by **z-score**; status is
   OK / WARN (≥3σ) / ALARM (≥6σ) with the top deviating harmonics attributed.
3. Status + features stream over MQTT; the backend persists them and pushes live
   updates to the dashboard.

## Quick start (no hardware needed — uses the simulator)

```bash
# 1. broker
docker compose -f deploy/docker-compose.yml up -d

# 2. backend
cd backend && python3 -m venv .venv && . .venv/bin/activate && pip install -e ".[dev]"
MQTT_HOST=localhost python -m app.main          # :8000

# 3. simulated device (new shell, same venv has aiomqtt)
python ../tools/sim_device.py --host localhost --id sim-001          # or --anomaly

# 4. dashboard (new shell)
cd dashboard && npm install && npm run dev       # http://localhost:5173
```

The dashboard shows `sim-001` with a live spectrum (peaks at 100/200/300 Hz),
harmonic trends, and — with `--anomaly` — a red ALARM attributing `h300`.

## Real hardware

Flash the firmware and wire an ADXL345 — see [`firmware/README.md`](firmware/README.md)
for pinout, build/flash, and baseline capture. Use
[`tools/serial_plot.py`](tools/serial_plot.py) to view the spectrum over USB during
bring-up.

## Testing

```bash
cd test && make                         # firmware portable core (C)
cd backend && pytest                    # backend (Python)
cd dashboard && npm run test && npm run build   # dashboard (TS)
```

## What's proven vs. pending hardware

- **Proven here:** the firmware's signal-processing + diagnostic math (FFT scaling,
  harmonic extraction, baseline z-score, serialization, JSON contract) via host
  unit tests; the **full pipeline run live** — mosquitto → simulated devices →
  backend (REST + WebSocket) → dashboard — catching a healthy signature (OK, 100 Hz
  peak) and an injected fault (ALARM, `h300`). See [docs/end-to-end-demo.md](docs/end-to-end-demo.md).
- **Pending your hardware:** flashing the ESP32-S3, ADXL345 SPI/FIFO/INT timing,
  WiFi/MQTT on-device, and capturing/validating a real transformer baseline.

## Known limitations / roadmap

- Load- & temperature-aware baselining (amplitude scales with load²; compare at
  comparable load for now).
- Welch averaging / overlap for lower-variance spectra; 3200 Hz mode for >800 Hz.
- SNTP for wall-clock timestamps (firmware sends uptime; backend stamps receive time).
- MQTT TLS + auth; spectrum history / waterfall persistence.

## License

Licensed under the [Apache License 2.0](LICENSE).

---

**Author:** Vlad Bordei · bordeivlad@gmail.com · [github.com/p-vbordei](https://github.com/p-vbordei)
