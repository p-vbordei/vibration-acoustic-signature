# Data Contract (v1)

The MQTT/JSON contract is **owned by the firmware** and consumed by the backend and
dashboard. All payloads carry `"schema": 1`. Source of truth:
[`firmware/main/telemetry_json.c`](../firmware/main/telemetry_json.c) and the backend
models in [`backend/app/models.py`](../backend/app/models.py).

## Topics

| Topic | Direction | Cadence | Payload |
|-------|-----------|---------|---------|
| `transformers/{device_id}/telemetry` | device → broker | every frame (~0.64 s) | Telemetry |
| `transformers/{device_id}/alert` | device → broker | on OK→WARN/ALARM transition | Telemetry |
| `transformers/{device_id}/spectrum` | device → broker | ~30 s and on ALARM | Spectrum |
| `transformers/{device_id}/cmd` | broker → device | on demand | `learn` (string) |

The backend subscribes to `transformers/#` and routes by the last topic segment.

## Telemetry payload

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
  "features": {
    "rms": 0.041,
    "nonharm": 0.0012,
    "h": [/* 16 floats: 50,100,150,...,800 Hz amplitudes */]
  },
  "top": [{ "name": "h100", "z": 1.8 }]
}
```

| Field | Type | Notes |
|-------|------|-------|
| `ts` | int | device **uptime in ms** (not epoch — backend stamps receive time) |
| `status` | enum | `OK` / `WARN` (≥3σ) / `ALARM` (≥6σ) |
| `score` | float | max \|z\| across the 18 features |
| `features.h` | float[16] | harmonic amplitudes, index `i` = `50·(i+1)` Hz |
| `features.rms` | float | broadband spectral RMS |
| `features.nonharm` | float | energy outside harmonic lobes (rattle/looseness) |
| `top` | array | up to 3 highest-\|z\| contributors `{name, z}` |

## Spectrum payload

```json
{
  "schema": 1,
  "device_id": "txfmr-001",
  "bin_hz": 1.5625,
  "mag": [/* 513 floats: single-sided amplitude, bins 0..512 (0..800 Hz) */]
}
```

`bin_hz = sample_rate / fft_size = 1600 / 1024 = 1.5625`. Bin `k` is frequency
`k · bin_hz`; harmonic 100 Hz → bin 64, 200 Hz → bin 128, etc.

## Command payload

Publish the literal string `learn` to `transformers/{id}/cmd` to make the device
capture a fresh baseline (equivalent to pressing the BOOT button).

## Versioning

`schema` is the contract version. A breaking change increments it; the backend
rejects payloads it can't validate (logged, dropped — never crashes the listener,
see [`backend/app/ingest.py`](../backend/app/ingest.py)).
