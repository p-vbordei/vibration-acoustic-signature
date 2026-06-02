import pytest
from pydantic import ValidationError

from app.models import Telemetry, Spectrum


def _telemetry_dict(**over):
    d = {
        "schema": 1, "device_id": "txfmr-001", "ts": 1717000000000,
        "fw": "1.0.0", "sample_rate": 1600, "fft_size": 1024, "axis": "z",
        "status": "OK", "score": 1.8,
        "features": {"rms": 0.04, "nonharm": 0.001, "h": [0.1] * 16},
        "top": [{"name": "h100", "z": 1.8}],
    }
    d.update(over)
    return d


def test_parse_valid_telemetry():
    t = Telemetry.model_validate(_telemetry_dict())
    assert t.device_id == "txfmr-001"
    assert t.status == "OK"
    assert len(t.features.h) == 16
    assert t.top[0].name == "h100"


def test_reject_missing_device_id():
    d = _telemetry_dict()
    del d["device_id"]
    with pytest.raises(ValidationError):
        Telemetry.model_validate(d)


def test_reject_bad_status():
    with pytest.raises(ValidationError):
        Telemetry.model_validate(_telemetry_dict(status="EXPLODED"))


def test_parse_spectrum():
    s = Spectrum.model_validate({
        "schema": 1, "device_id": "txfmr-001", "bin_hz": 1.5625,
        "mag": [0.0] * 513,
    })
    assert s.bin_hz == pytest.approx(1.5625)
    assert len(s.mag) == 513
