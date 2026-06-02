from app.db import Store
from app.models import Telemetry, Spectrum


def _tel(status="OK", score=1.0, ts=111):
    return Telemetry.model_validate({
        "schema": 1, "device_id": "txfmr-001", "ts": ts, "fw": "1.0.0",
        "sample_rate": 1600, "fft_size": 1024, "axis": "z",
        "status": status, "score": score,
        "features": {"rms": 0.04, "nonharm": 0.001, "h": [float(i) for i in range(16)]},
        "top": [{"name": "h100", "z": score}],
    })


def _store(tmp_path):
    return Store(str(tmp_path / "vib.db"))


def test_insert_telemetry_creates_device(tmp_path):
    s = _store(tmp_path)
    s.insert_telemetry(_tel(), received_at=1000.0)
    devs = s.get_devices()
    assert len(devs) == 1
    assert devs[0]["device_id"] == "txfmr-001"
    assert devs[0]["last_status"] == "OK"
    assert devs[0]["fw"] == "1.0.0"


def test_get_telemetry_returns_features(tmp_path):
    s = _store(tmp_path)
    s.insert_telemetry(_tel(score=2.5), received_at=1000.0)
    rows = s.get_telemetry("txfmr-001", limit=10)
    assert len(rows) == 1
    assert rows[0]["score"] == 2.5
    assert rows[0]["rms"] == 0.04
    assert rows[0]["h"][1] == 1.0
    assert rows[0]["top"][0]["name"] == "h100"


def test_alerts_roundtrip(tmp_path):
    s = _store(tmp_path)
    s.insert_alert(_tel(status="ALARM", score=7.2), received_at=2000.0)
    alerts = s.get_alerts("txfmr-001", limit=10)
    assert len(alerts) == 1
    assert alerts[0]["status"] == "ALARM"
    assert alerts[0]["score"] == 7.2


def test_latest_spectrum_replaces(tmp_path):
    s = _store(tmp_path)
    s.replace_spectrum(Spectrum.model_validate(
        {"schema": 1, "device_id": "txfmr-001", "bin_hz": 1.5625, "mag": [0.1] * 513}),
        received_at=1000.0)
    s.replace_spectrum(Spectrum.model_validate(
        {"schema": 1, "device_id": "txfmr-001", "bin_hz": 1.5625, "mag": [0.9] * 513}),
        received_at=2000.0)
    sp = s.get_latest_spectrum("txfmr-001")
    assert sp["received_at"] == 2000.0
    assert len(sp["mag"]) == 513
    assert sp["mag"][0] == 0.9


def test_approve_baseline(tmp_path):
    s = _store(tmp_path)
    s.insert_telemetry(_tel(), received_at=1000.0)
    s.approve_baseline("txfmr-001", when=1234.0)
    assert s.get_devices()[0]["baseline_approved_at"] == 1234.0
