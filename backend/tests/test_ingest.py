import asyncio
import json

from app.db import Store
from app.broadcaster import Broadcaster
from app.ingest import handle_message

TEL = {
    "schema": 1, "device_id": "txfmr-001", "ts": 111, "fw": "1.0.0",
    "sample_rate": 1600, "fft_size": 1024, "axis": "z",
    "status": "OK", "score": 1.0,
    "features": {"rms": 0.04, "nonharm": 0.001, "h": [0.1] * 16},
    "top": [{"name": "h100", "z": 1.0}],
}
SPEC = {"schema": 1, "device_id": "txfmr-001", "bin_hz": 1.5625, "mag": [0.3] * 513}


def test_telemetry_stored_and_broadcast(tmp_path):
    async def run():
        store = Store(str(tmp_path / "v.db"))
        bc = Broadcaster()
        q = bc.subscribe("txfmr-001")
        action = await handle_message("transformers/txfmr-001/telemetry",
                                      json.dumps(TEL), store, bc, now=1000.0)
        msg = await asyncio.wait_for(q.get(), 1)
        return action, store.get_devices(), msg
    action, devs, msg = asyncio.run(run())
    assert action == "telemetry"
    assert devs[0]["device_id"] == "txfmr-001"
    assert msg["kind"] == "telemetry"
    assert msg["status"] == "OK"


def test_spectrum_stored_and_broadcast(tmp_path):
    async def run():
        store = Store(str(tmp_path / "v.db"))
        bc = Broadcaster()
        q = bc.subscribe("txfmr-001")
        action = await handle_message("transformers/txfmr-001/spectrum",
                                      json.dumps(SPEC), store, bc, now=1000.0)
        msg = await asyncio.wait_for(q.get(), 1)
        return action, store.get_latest_spectrum("txfmr-001"), msg
    action, sp, msg = asyncio.run(run())
    assert action == "spectrum"
    assert len(sp["mag"]) == 513
    assert msg["kind"] == "spectrum"


def test_alert_stored(tmp_path):
    async def run():
        store = Store(str(tmp_path / "v.db"))
        bc = Broadcaster()
        alarm = dict(TEL, status="ALARM", score=8.0)
        action = await handle_message("transformers/txfmr-001/alert",
                                      json.dumps(alarm), store, bc, now=1000.0)
        return action, store.get_alerts("txfmr-001")
    action, alerts = asyncio.run(run())
    assert action == "alert"
    assert alerts[0]["status"] == "ALARM"


def test_unknown_topic_ignored(tmp_path):
    async def run():
        store = Store(str(tmp_path / "v.db"))
        bc = Broadcaster()
        action = await handle_message("transformers/txfmr-001/cmd",
                                      b"learn", store, bc, now=1000.0)
        return action, store.get_devices()
    action, devs = asyncio.run(run())
    assert action == "ignored"
    assert devs == []


def test_malformed_payload_ignored(tmp_path):
    async def run():
        store = Store(str(tmp_path / "v.db"))
        bc = Broadcaster()
        action = await handle_message("transformers/txfmr-001/telemetry",
                                      b"{not json", store, bc, now=1000.0)
        return action, store.get_devices()
    action, devs = asyncio.run(run())
    assert action == "error"
    assert devs == []
