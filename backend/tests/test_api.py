from fastapi.testclient import TestClient

from app.api import create_app
from app.db import Store
from app.broadcaster import Broadcaster
from app.models import Telemetry, Spectrum


def _tel(status="OK", score=1.0):
    return Telemetry.model_validate({
        "schema": 1, "device_id": "txfmr-001", "ts": 111, "fw": "1.0.0",
        "sample_rate": 1600, "fft_size": 1024, "axis": "z",
        "status": status, "score": score,
        "features": {"rms": 0.04, "nonharm": 0.001, "h": [0.2] * 16},
        "top": [{"name": "h100", "z": score}],
    })


def _client(tmp_path):
    store = Store(str(tmp_path / "api.db"))
    bc = Broadcaster()
    app = create_app(store, bc)
    return TestClient(app), store


def test_list_devices(tmp_path):
    client, store = _client(tmp_path)
    store.insert_telemetry(_tel(), received_at=1000.0)
    r = client.get("/devices")
    assert r.status_code == 200
    assert r.json()[0]["device_id"] == "txfmr-001"


def test_get_telemetry(tmp_path):
    client, store = _client(tmp_path)
    store.insert_telemetry(_tel(score=3.3), received_at=1000.0)
    r = client.get("/devices/txfmr-001/telemetry")
    assert r.status_code == 200
    rows = r.json()
    assert rows[0]["score"] == 3.3
    assert len(rows[0]["h"]) == 16


def test_latest_spectrum_404_when_absent(tmp_path):
    client, _ = _client(tmp_path)
    r = client.get("/devices/ghost/spectrum/latest")
    assert r.status_code == 404


def test_latest_spectrum_ok(tmp_path):
    client, store = _client(tmp_path)
    store.replace_spectrum(Spectrum.model_validate(
        {"schema": 1, "device_id": "txfmr-001", "bin_hz": 1.5625, "mag": [0.5] * 513}),
        received_at=1000.0)
    r = client.get("/devices/txfmr-001/spectrum/latest")
    assert r.status_code == 200
    assert len(r.json()["mag"]) == 513


def test_alerts(tmp_path):
    client, store = _client(tmp_path)
    store.insert_alert(_tel(status="ALARM", score=9.0), received_at=1000.0)
    r = client.get("/devices/txfmr-001/alerts")
    assert r.status_code == 200
    assert r.json()[0]["status"] == "ALARM"


def test_approve_baseline(tmp_path):
    client, store = _client(tmp_path)
    store.insert_telemetry(_tel(), received_at=1000.0)
    r = client.post("/devices/txfmr-001/baseline/approve")
    assert r.status_code == 200
    assert r.json()["approved_at"] > 0
    assert store.get_devices()[0]["baseline_approved_at"] is not None


def test_ws_sends_connected_frame(tmp_path):
    client, _ = _client(tmp_path)
    with client.websocket_connect("/devices/txfmr-001/live") as ws:
        hello = ws.receive_json()
    assert hello == {"kind": "connected", "device_id": "txfmr-001"}
