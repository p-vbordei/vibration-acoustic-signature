# Backend API Reference

Base URL (dev): `http://localhost:8000`. The dashboard reaches it via the Vite
proxy at `/api` and `/ws`. No authentication in the MVP. Source:
[`backend/app/api.py`](../backend/app/api.py). All examples below are real responses
from a live run against the simulator.

## REST

### `GET /devices`
Fleet list with last-known status.

```json
[
  { "device_id": "sim-001", "fw": "1.0.0-sim", "last_status": "OK",
    "last_seen": 1780433047.05, "baseline_approved_at": null },
  { "device_id": "sim-002", "fw": "1.0.0-sim", "last_status": "ALARM",
    "last_seen": 1780433046.69, "baseline_approved_at": null }
]
```

### `GET /devices/{id}/telemetry?limit=200`
Recent telemetry rows, newest first. `h` is the 16 harmonic amplitudes; `top` is the
ranked deviations.

```json
[{
  "id": 1366, "device_id": "sim-002", "device_ts": 432640,
  "received_at": 1780433046.69, "status": "ALARM", "score": 8.0,
  "rms": 0.26188, "nonharm": 0.00082,
  "h": [0.02278, 0.19758, 0.01834, 0.10342, "..."],
  "top": [{ "name": "h300", "z": 8.0 }, { "name": "h350", "z": -2.09 }]
}]
```

### `GET /devices/{id}/spectrum/latest`
Latest single-sided amplitude spectrum. **404** if the device hasn't sent one.

```json
{ "device_id": "sim-001", "received_at": 1780433046.6,
  "bin_hz": 1.5625, "mag": [/* 513 floats */] }
```

### `GET /devices/{id}/alerts?limit=100`
Recent alert rows (one per OK→WARN/ALARM transition published by the device).

```json
[{ "id": 713, "device_id": "sim-002", "received_at": 1780433047.19,
   "status": "ALARM", "score": 8.0,
   "top": [{ "name": "h300", "z": 8.0 }] }]
```

### `POST /devices/{id}/baseline/approve`
Records an operator acknowledgment that the device's current baseline is trusted.

```json
{ "device_id": "txfmr-001", "approved_at": 1780433100.12 }
```

## WebSocket

### `WS /devices/{id}/live`
On connect the server sends a `connected` frame, then pushes live frames as the
device publishes. Frame shapes (discriminated by `kind`):

```json
{ "kind": "connected", "device_id": "sim-001" }
{ "kind": "telemetry", "received_at": 1780.., "status": "OK", "score": 1.7,
  "features": { "rms": 0.04, "nonharm": 0.001, "h": [/*16*/] },
  "top": [{ "name": "h100", "z": 1.7 }] }
{ "kind": "spectrum", "received_at": 1780.., "bin_hz": 1.5625, "mag": [/*513*/] }
{ "kind": "alert", "received_at": 1780.., "status": "ALARM", "score": 8.0 }
```

Verified live (see [end-to-end-demo.md](end-to-end-demo.md)):

```
connected -> sim-001
telemetry -> status=OK score=2.3
telemetry -> status=OK score=2.47
```

## Errors

| Code | Meaning |
|------|---------|
| 404 | device has no spectrum yet (`/spectrum/latest`) |
| 422 | malformed query/path params (FastAPI validation) |

## Notes

- Timestamps (`received_at`, `last_seen`, `approved_at`) are **server** epoch seconds.
- CORS is open (`*`) in the MVP for local dev.
