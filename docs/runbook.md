# Runbook

Operational procedures for the vibration signature system.

## When to use
Deploying, demoing, capturing baselines, or diagnosing "device not showing
up / no alerts" issues.

## Prerequisites
- An MQTT broker reachable by both devices and the backend (mosquitto; see
  [`deploy/`](../deploy/)).
- Python 3.11+ for the backend; Node 20+ for the dashboard.
- ESP-IDF 5.x to build/flash firmware (hardware only).

## Procedure: bring up the stack

1. **Broker**
   ```bash
   docker compose -f deploy/docker-compose.yml up -d    # or: mosquitto -c deploy/mosquitto.conf
   ```
   Verify: `mosquitto_sub -t 'transformers/#' -v` shows device messages once a
   device (or simulator) is publishing.

2. **Backend**
   ```bash
   cd backend && . .venv/bin/activate
   MQTT_HOST=<broker-host> VIB_DB=vibration.db python -m app.main
   ```
   Verify: `curl http://localhost:8000/devices` returns `[]` then populates.
   The log prints `subscribed to transformers/# on <host>:1883`.

3. **Dashboard**
   ```bash
   cd dashboard && npm run dev          # dev; or `npm run build` + serve dist/ behind a proxy
   ```
   In production, route `/api`→backend REST and `/ws`→backend WS (same origin).

## Procedure: capture a healthy baseline (hardware)

1. Energize the transformer at a representative load; let it reach steady state.
2. Confirm a sane spectrum with [`tools/serial_plot.py`](../tools/serial_plot.py)
   (clear 100 Hz peak).
3. Press the **BOOT** button on the ESP32-S3, **or** publish `learn`:
   ```bash
   mosquitto_pub -t 'transformers/txfmr-001/cmd' -m 'learn'
   ```
   LED turns magenta for ~41 s (64 frames), then green. Baseline is saved to NVS and
   survives reboots.
4. Optionally record approval: `POST /devices/txfmr-001/baseline/approve`.

> Capture at the load you'll compare against — vibration scales with load². A
> baseline taken at light load will false-alarm under heavy load.

## Status meanings

| LED / status | Meaning | Action |
|--------------|---------|--------|
| Blue | No baseline stored | Capture a baseline |
| Green / OK | Within 3σ of baseline | None |
| Amber / WARN | A feature 3–6σ off | Watch; check the named harmonic and load |
| Red / ALARM | A feature ≥6σ off | Investigate the named harmonic (e.g. `h300` ⇒ 300 Hz) |

## Troubleshooting

| Symptom | Likely cause | Fix |
|---------|--------------|-----|
| Device missing from `/devices` | Device/sim not publishing, or backend on wrong broker | `mosquitto_sub -t 'transformers/#'`; check `MQTT_HOST` |
| `/spectrum/latest` 404 | No spectrum sent yet (cadence ~30 s) | Wait, or trigger an ALARM (forces a spectrum) |
| Dashboard empty | Backend down or proxy misconfigured | `curl /api/devices`; check Vite proxy / reverse proxy |
| Firmware: `DEVID mismatch` | ADXL345 wiring/CS wrong | Recheck SPI pins in `firmware/main/config.h` |
| Constant ALARM after deploy | Baseline taken at a different load/temp | Recapture baseline at operating load |
| Backend ignores messages | Payload failed schema validation | Check device `fw`/contract version; backend logs the drop |

## Rollback / restart

- Backend is stateless except SQLite (`VIB_DB`). Restart freely; to reset history,
  stop it and delete the DB file.
- Device baseline lives in NVS; re-running `learn` overwrites it. To wipe, reflash
  with `idf.py erase-flash`.

## Escalation
Persistent ALARM with a confirmed-good baseline at matching load indicates a real
mechanical change — escalate to transformer maintenance with the offending
harmonic(s) and the trend chart.
