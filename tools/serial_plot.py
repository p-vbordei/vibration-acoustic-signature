#!/usr/bin/env python3
"""Live vibration-spectrum visualizer for the ESP32-S3 firmware.

The firmware prints two line types over the USB-serial console:
  SPEC,<bin_hz>,m0,m1,...,m512      single-sided amplitude spectrum (every ~30 s)
  STAT,<status>,<score>,<feat:z>... per-frame diagnostic (status 0=OK,1=WARN,2=ALARM)

This tool plots the spectrum with harmonic-of-50 Hz gridlines and shows the latest
status. Use it during bring-up to confirm the FFT looks sane before capturing a
baseline (press the BOOT button on the board, or publish "learn" to the cmd topic).

Usage:
    python3 serial_plot.py /dev/tty.usbserial-XXXX [--baud 115200]
"""
import argparse
import threading

import serial          # pip install pyserial
import matplotlib.pyplot as plt
from matplotlib.animation import FuncAnimation

STATUS_LABEL = {0: ("OK", "green"), 1: ("WARN", "orange"), 2: ("ALARM", "red")}

state = {"bin_hz": 1.5625, "mag": [], "status": "—", "color": "gray", "score": 0.0, "top": ""}
lock = threading.Lock()


def reader(port, baud):
    with serial.Serial(port, baud, timeout=2) as ser:
        while True:
            try:
                line = ser.readline().decode("ascii", "replace").strip()
            except Exception:
                continue
            if line.startswith("SPEC,"):
                parts = line.split(",")
                try:
                    bin_hz = float(parts[1])
                    mag = [float(x) for x in parts[2:]]
                except ValueError:
                    continue
                with lock:
                    state["bin_hz"], state["mag"] = bin_hz, mag
            elif line.startswith("STAT,"):
                parts = line.split(",")
                if parts[1] == "NO_BASELINE":
                    with lock:
                        state["status"], state["color"], state["top"] = "NO BASELINE", "blue", ""
                    continue
                try:
                    st = int(parts[1]); score = float(parts[2])
                except (ValueError, IndexError):
                    continue
                label, color = STATUS_LABEL.get(st, ("?", "gray"))
                with lock:
                    state["status"], state["color"], state["score"] = label, color, score
                    state["top"] = "  ".join(parts[3:])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port")
    ap.add_argument("--baud", type=int, default=115200)
    args = ap.parse_args()

    threading.Thread(target=reader, args=(args.port, args.baud), daemon=True).start()

    fig, ax = plt.subplots(figsize=(10, 5))
    (line,) = ax.plot([], [], lw=1.0, color="#1f77b4")
    ax.set_xlabel("Frequency (Hz)")
    ax.set_ylabel("Amplitude (g)")
    ax.set_title("Transformer vibration spectrum")
    ax.grid(alpha=0.3)
    for h in range(50, 850, 50):                       # harmonics of 50 Hz
        # even harmonics (100,200,...) carry the dominant magnetostriction energy
        is_even = (h % 100 == 0)
        ax.axvline(h, color="#ff9999" if is_even else "#dddddd",
                   ls="--" if is_even else ":", lw=0.8 if is_even else 0.6, zorder=0)
    txt = ax.text(0.99, 0.95, "", transform=ax.transAxes, ha="right", va="top",
                  fontsize=13, fontweight="bold")

    def update(_):
        with lock:
            mag = list(state["mag"]); bin_hz = state["bin_hz"]
            status, color, score, top = state["status"], state["color"], state["score"], state["top"]
        if mag:
            freqs = [i * bin_hz for i in range(len(mag))]
            line.set_data(freqs, mag)
            ax.set_xlim(0, freqs[-1])
            ax.set_ylim(0, max(mag) * 1.15 + 1e-6)
        txt.set_text(f"{status}  (max|z|={score:.1f})\n{top}")
        txt.set_color(color)
        return line, txt

    FuncAnimation(fig, update, interval=300, cache_frame_data=False)
    plt.tight_layout()
    plt.show()


if __name__ == "__main__":
    main()
