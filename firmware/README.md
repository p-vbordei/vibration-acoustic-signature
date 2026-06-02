# Edge Firmware — ESP32-S3 Vibration Signature

Samples an ADXL345 at 1600 Hz, computes a 1024-point FFT (`esp-dsp`), extracts an
18-element harmonic feature vector, compares it to a stored healthy baseline via
z-score, and signals status over an RGB LED + MQTT.

## Hardware wiring (ESP32-S3 ↔ ADXL345, SPI)

| ADXL345 | ESP32-S3 GPIO | Note |
|---------|---------------|------|
| SDO (MISO) | 13 | |
| SDA/SDI (MOSI) | 11 | |
| SCL/SCLK | 12 | |
| CS | 10 | |
| INT1 | 4 | FIFO watermark interrupt |
| VCC | 3V3 | |
| GND | GND | |

Also used: on-board WS2812 RGB LED on GPIO48, BOOT button on GPIO0.
Pins are defined in [`main/config.h`](main/config.h) — adjust to your board.

> **Mounting:** bolt/stud-mount the sensor to the transformer tank wall so the
> **Z axis is normal to the wall** (the dominant vibration direction). Magnetic
> mounts add a low-pass resonance — fine for a first test, not for final accuracy.

## Prerequisites

- [ESP-IDF 5.x](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/get-started/)
  installed and exported (`. $IDF_PATH/export.sh`).
- Managed components (`esp-dsp`, `led_strip`) are pulled automatically from the
  registry on first build via [`main/idf_component.yml`](main/idf_component.yml).

## Configure

Edit [`main/config.h`](main/config.h):
- `WIFI_SSID`, `WIFI_PASS`
- `MQTT_URI` (e.g. `mqtt://192.168.1.10:1883`)
- `DEVICE_ID` (unique per unit; used in MQTT topics)

## Build, flash, monitor

```bash
cd firmware
idf.py set-target esp32s3
idf.py build
idf.py -p /dev/tty.usbserial-XXXX flash monitor
```

## First-run bring-up

1. On boot the LED is **blue** (no baseline yet). The monitor logs `DEVID` —
   confirm the ADXL345 is detected (`DEVID 0xE5`).
2. Start the live visualizer to sanity-check the spectrum:
   ```bash
   pip install pyserial matplotlib
   python3 ../tools/serial_plot.py /dev/tty.usbserial-XXXX
   ```
   You should see a clear peak at **100 Hz** (and harmonics) for an energized
   transformer.
3. With the transformer in a known-healthy state at representative load, **capture
   a baseline**: press the **BOOT** button (or publish `learn` to
   `transformers/<DEVICE_ID>/cmd`). The LED goes **magenta** while learning
   (~41 s, 64 frames), then green.
4. From then on: LED **green** = OK, **amber** = WARN (≥3σ), **red** = ALARM (≥6σ).

## MQTT topics

| Topic | Cadence | Payload |
|-------|---------|---------|
| `transformers/<id>/telemetry` | every frame (~0.64 s) | status, score, 18 features, top-3 z |
| `transformers/<id>/alert` | on OK→WARN/ALARM transition | same as telemetry |
| `transformers/<id>/spectrum` | ~30 s (and on ALARM) | 512-bin amplitude spectrum |
| `transformers/<id>/cmd` | inbound | `learn` to (re)capture baseline |

## Host unit tests (portable DSP/diagnostic core)

The signal-processing and diagnostic math is portable C and is unit-tested on the
host — no hardware required:

```bash
cd ../test && make
```

## Known limitations (MVP)

- **Timestamps are uptime-ms**, not wall-clock epoch (no SNTP yet). The backend
  should stamp receive-time, or add SNTP. See the design doc's "Future Work".
- **Baseline is load/temperature-specific** — capture and compare at comparable
  load. Load-aware baselining is future work.
- **Plain MQTT** (no TLS/auth) — intended for a trusted LAN in the MVP.
