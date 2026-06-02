#!/usr/bin/env python3
"""Simulated transformer device — publishes the v1 contract to MQTT so the backend
and dashboard can be demoed without real hardware.

Publishes to transformers/<id>/telemetry every ~0.5 s and .../spectrum every ~5 s.
With --anomaly it inflates the 300 Hz harmonic so the diagnostic trips WARN/ALARM.

    pip install aiomqtt
    python3 sim_device.py --host localhost --id sim-001 [--anomaly]
"""
import argparse
import asyncio
import json
import math
import random

import aiomqtt

FS, N = 1600, 1024
NBINS = N // 2
BIN_HZ = FS / N
HARMONICS = [50 * (k + 1) for k in range(16)]  # 50..800 Hz

# A plausible "healthy" baseline amplitude per harmonic (even harmonics dominate).
HEALTHY = [0.02 if (50 * (k + 1)) % 100 else 0.20 / (1 + k // 2) for k in range(16)]
SIGMA = [max(0.002, h * 0.05) for h in HEALTHY]


def synth_spectrum(h_amps):
    mag = [random.gauss(0.003, 0.001) for _ in range(NBINS + 1)]
    for amp, f in zip(h_amps, HARMONICS):
        center = round(f / BIN_HZ)
        for b in (center - 1, center, center + 1):
            if 0 <= b <= NBINS:
                mag[b] += amp * (1.0 if b == center else 0.5)
    return [max(0.0, m) for m in mag]


def diagnose(h_amps):
    z = [(h_amps[i] - HEALTHY[i]) / SIGMA[i] for i in range(16)]
    az = [abs(v) for v in z]
    score = max(az)
    status = "ALARM" if score >= 6 else "WARN" if score >= 3 else "OK"
    order = sorted(range(16), key=lambda i: az[i], reverse=True)[:3]
    top = [{"name": f"h{HARMONICS[i]}", "z": round(z[i], 2)} for i in order]
    return status, score, top


async def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="localhost")
    ap.add_argument("--port", type=int, default=1883)
    ap.add_argument("--id", default="sim-001")
    ap.add_argument("--anomaly", action="store_true")
    args = ap.parse_args()

    base = f"transformers/{args.id}"
    async with aiomqtt.Client(hostname=args.host, port=args.port) as client:
        print(f"publishing as {args.id} -> {args.host}:{args.port} "
              f"({'ANOMALY' if args.anomaly else 'healthy'})")
        frame = 0
        while True:
            h = [random.gauss(HEALTHY[i], SIGMA[i]) for i in range(16)]
            if args.anomaly:
                h[5] = HEALTHY[5] + 8 * SIGMA[5]  # inflate 300 Hz -> ALARM
            status, score, top = diagnose(h)
            rms = math.sqrt(sum(v * v for v in h))
            tel = {
                "schema": 1, "device_id": args.id, "ts": frame * 640, "fw": "1.0.0-sim",
                "sample_rate": FS, "fft_size": N, "axis": "z",
                "status": status, "score": round(score, 3),
                "features": {"rms": round(rms, 5), "nonharm": round(random.uniform(0, 0.01), 5),
                             "h": [round(v, 5) for v in h]},
                "top": top,
            }
            await client.publish(f"{base}/telemetry", json.dumps(tel))
            if status != "OK":
                await client.publish(f"{base}/alert", json.dumps(tel))
            if frame % 10 == 0:
                spec = {"schema": 1, "device_id": args.id, "bin_hz": BIN_HZ,
                        "mag": [round(m, 5) for m in synth_spectrum(h)]}
                await client.publish(f"{base}/spectrum", json.dumps(spec))
            frame += 1
            await asyncio.sleep(0.5)


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        pass
