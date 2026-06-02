# End-to-End Demo (simulated devices)

This walks the full pipeline — **broker → device → backend → dashboard** — using the
device simulator instead of physical hardware. Everything shown here was executed
live; the screenshots and JSON are real output.

## Why simulated

The firmware can't be flashed from a CI/dev box, so [`tools/sim_device.py`](../tools/sim_device.py)
publishes the exact [v1 contract](data-contract.md) to MQTT — letting us exercise and
demonstrate the backend and dashboard end-to-end. On real hardware the ESP32-S3 takes
the simulator's place; nothing else changes.

## Run it

```bash
# 1. broker (mosquitto, no Docker needed if installed locally)
mosquitto -c deploy/mosquitto.conf &           # or: docker compose -f deploy/docker-compose.yml up -d

# 2. backend
cd backend && python3 -m venv .venv && . .venv/bin/activate && pip install -e ".[dev]"
MQTT_HOST=localhost VIB_DB=/tmp/vib_demo.db python -m app.main &

# 3. simulated devices
python ../tools/sim_device.py --host localhost --id sim-001 &            # healthy
python ../tools/sim_device.py --host localhost --id sim-002 --anomaly &  # 300 Hz fault

# 4. dashboard
cd dashboard && npm install && npm run dev      # http://localhost:5173
```

## What was observed

### Fleet + REST (`GET /devices`)
```
sim-001    status=OK     fw=1.0.0-sim
sim-002    status=ALARM  fw=1.0.0-sim
```

### Healthy device (sim-001)
```
telemetry: status=OK score=2.292 rms=0.24078
           h[100Hz]=0.1872 h[200Hz]=0.0973 h[300Hz]=0.0635
spectrum:  513 bins, bin_hz=1.5625, peak=0.2064 @ 100.0 Hz   ← magnetostriction fundamental
```

The spectrum peak lands **exactly at 100 Hz** — the expected dominant transformer
vibration line.

![Healthy device dashboard](images/dashboard-healthy.png)

### Faulty device (sim-002, `--anomaly`)
The simulator inflates the 300 Hz harmonic by 8σ. The diagnostic catches it and
attributes the cause:
```
telemetry: status=ALARM score=8.00
           top=[{"name":"h300","z":8.0}, {"name":"h600","z":1.29}, {"name":"h500","z":-1.26}]
alerts stored: [("ALARM",8.0), ("ALARM",8.0), ("ALARM",8.0)]
```

![Faulty device dashboard — ALARM alerts](images/dashboard-alarm.png)

### WebSocket live feed (`WS /devices/sim-001/live`)
```
connected -> sim-001
telemetry -> status=OK score=2.3
telemetry -> status=OK score=2.47
telemetry -> status=OK score=1.72
```

## What this proves

- The MQTT contract round-trips through the real broker and backend ingest path.
- Persistence + REST + WebSocket all serve correct data.
- The dashboard renders the fleet, live spectrum (with harmonic gridlines), harmonic
  trends, and alerts, and updates live over the WebSocket.
- The diagnostic both passes a healthy signature (OK) and catches + attributes an
  injected fault (ALARM, `h300`).

The only thing not exercised here is the physical sensor/MCU path (ADXL345 SPI/FIFO,
on-device FFT, WiFi) — see [../firmware/README.md](../firmware/README.md) for hardware
bring-up. The on-device DSP/diagnostic math is identical to the host-tested portable
core, so its numerical behavior is already verified.
