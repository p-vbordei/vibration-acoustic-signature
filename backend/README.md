# Backend — Ingestion + API

FastAPI service that subscribes to the device MQTT topics, persists telemetry /
alerts / latest-spectrum to SQLite, and serves a REST + WebSocket API for the
dashboard. Consumes the v1 data contract defined by the firmware.

## Architecture

```
MQTT broker ──► mqtt_listener ──► ingest.handle_message ──► Store (SQLite)
                                          │
                                          └──► Broadcaster ──► WS /devices/{id}/live
REST/WS clients ──► api (FastAPI) ──► Store / Broadcaster
```

Everything except the aiomqtt glue is unit-tested (`models`, `Store`,
`Broadcaster`, `ingest`, `api`). The listener is thin glue over the tested
`handle_message` and is validated against a live broker.

## Install

```bash
cd backend
python3 -m venv .venv && . .venv/bin/activate
pip install -e ".[dev]"
```

## Test

```bash
pytest            # 25 tests, no broker required
```

## Run

Start a broker (see `deploy/` for a one-line Mosquitto via Docker), then:

```bash
export MQTT_HOST=localhost MQTT_PORT=1883 VIB_DB=vibration.db
python -m app.main         # serves on http://0.0.0.0:8000
```

## API

| Method | Path | Purpose |
|--------|------|---------|
| GET | `/devices` | fleet list with last status/seen |
| GET | `/devices/{id}/telemetry?limit=N` | recent telemetry (for trend charts) |
| GET | `/devices/{id}/spectrum/latest` | latest 512-bin spectrum (404 if none) |
| GET | `/devices/{id}/alerts?limit=N` | recent alerts |
| POST | `/devices/{id}/baseline/approve` | record operator baseline approval |
| WS | `/devices/{id}/live` | live telemetry/spectrum push |

## Notes

- `received_at` is server-stamped epoch seconds (the device `ts` is uptime-ms).
- SQLite writes are synchronous (fast, fine for MVP); move to a threadpool /
  Timescale for high fan-in. Only the latest spectrum is retained per device.
- MVP uses anonymous MQTT on a trusted LAN; add TLS + auth for production.
