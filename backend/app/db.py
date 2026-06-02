"""SQLite persistence for telemetry, alerts, and the latest spectrum per device."""
import json
import sqlite3
import threading

from app.models import Telemetry, Spectrum

_SCHEMA = """
CREATE TABLE IF NOT EXISTS devices(
  device_id TEXT PRIMARY KEY,
  fw TEXT,
  last_status TEXT,
  last_seen REAL,
  baseline_approved_at REAL
);
CREATE TABLE IF NOT EXISTS telemetry(
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  device_id TEXT NOT NULL,
  device_ts INTEGER,
  received_at REAL,
  status TEXT,
  score REAL,
  rms REAL,
  nonharm REAL,
  h_json TEXT,
  top_json TEXT
);
CREATE TABLE IF NOT EXISTS alerts(
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  device_id TEXT NOT NULL,
  received_at REAL,
  status TEXT,
  score REAL,
  top_json TEXT
);
CREATE TABLE IF NOT EXISTS latest_spectrum(
  device_id TEXT PRIMARY KEY,
  received_at REAL,
  bin_hz REAL,
  mag_json TEXT
);
CREATE INDEX IF NOT EXISTS idx_telemetry_dev ON telemetry(device_id, id DESC);
CREATE INDEX IF NOT EXISTS idx_alerts_dev ON alerts(device_id, id DESC);
"""


class Store:
    def __init__(self, path: str):
        self._conn = sqlite3.connect(path, check_same_thread=False)
        self._conn.row_factory = sqlite3.Row
        self._lock = threading.Lock()
        with self._lock:
            self._conn.executescript(_SCHEMA)
            self._conn.commit()

    def close(self):
        self._conn.close()

    # ---- writes ----
    def insert_telemetry(self, t: Telemetry, received_at: float):
        with self._lock:
            self._conn.execute(
                """INSERT INTO devices(device_id, fw, last_status, last_seen)
                   VALUES(?,?,?,?)
                   ON CONFLICT(device_id) DO UPDATE SET
                     fw=excluded.fw, last_status=excluded.last_status,
                     last_seen=excluded.last_seen""",
                (t.device_id, t.fw, t.status, received_at),
            )
            self._conn.execute(
                """INSERT INTO telemetry(device_id, device_ts, received_at, status,
                       score, rms, nonharm, h_json, top_json)
                   VALUES(?,?,?,?,?,?,?,?,?)""",
                (t.device_id, t.ts, received_at, t.status, t.score,
                 t.features.rms, t.features.nonharm,
                 json.dumps(t.features.h),
                 json.dumps([tf.model_dump() for tf in t.top])),
            )
            self._conn.commit()

    def insert_alert(self, t: Telemetry, received_at: float):
        with self._lock:
            self._conn.execute(
                """INSERT INTO alerts(device_id, received_at, status, score, top_json)
                   VALUES(?,?,?,?,?)""",
                (t.device_id, received_at, t.status, t.score,
                 json.dumps([tf.model_dump() for tf in t.top])),
            )
            self._conn.commit()

    def replace_spectrum(self, s: Spectrum, received_at: float):
        with self._lock:
            self._conn.execute(
                """INSERT INTO latest_spectrum(device_id, received_at, bin_hz, mag_json)
                   VALUES(?,?,?,?)
                   ON CONFLICT(device_id) DO UPDATE SET
                     received_at=excluded.received_at, bin_hz=excluded.bin_hz,
                     mag_json=excluded.mag_json""",
                (s.device_id, received_at, s.bin_hz, json.dumps(s.mag)),
            )
            self._conn.commit()

    def approve_baseline(self, device_id: str, when: float):
        with self._lock:
            self._conn.execute(
                "UPDATE devices SET baseline_approved_at=? WHERE device_id=?",
                (when, device_id),
            )
            self._conn.commit()

    # ---- reads ----
    def get_devices(self):
        with self._lock:
            rows = self._conn.execute(
                "SELECT * FROM devices ORDER BY device_id").fetchall()
        return [dict(r) for r in rows]

    def get_telemetry(self, device_id: str, limit: int = 200):
        with self._lock:
            rows = self._conn.execute(
                "SELECT * FROM telemetry WHERE device_id=? ORDER BY id DESC LIMIT ?",
                (device_id, limit)).fetchall()
        out = []
        for r in rows:
            d = dict(r)
            d["h"] = json.loads(d.pop("h_json"))
            d["top"] = json.loads(d.pop("top_json"))
            out.append(d)
        return out

    def get_latest_spectrum(self, device_id: str):
        with self._lock:
            r = self._conn.execute(
                "SELECT * FROM latest_spectrum WHERE device_id=?",
                (device_id,)).fetchone()
        if r is None:
            return None
        d = dict(r)
        d["mag"] = json.loads(d.pop("mag_json"))
        return d

    def get_alerts(self, device_id: str, limit: int = 100):
        with self._lock:
            rows = self._conn.execute(
                "SELECT * FROM alerts WHERE device_id=? ORDER BY id DESC LIMIT ?",
                (device_id, limit)).fetchall()
        out = []
        for r in rows:
            d = dict(r)
            d["top"] = json.loads(d.pop("top_json"))
            out.append(d)
        return out
