"""Route an inbound MQTT message to the store and the live broadcaster.

Resilient by design: a malformed or unexpected message returns a status string
and never raises, so the MQTT listener loop can't be killed by bad input.
"""
import json
import logging

from pydantic import ValidationError

from app.db import Store
from app.broadcaster import Broadcaster
from app.models import Telemetry, Spectrum

log = logging.getLogger("ingest")


async def handle_message(topic: str, payload, store: Store,
                         broadcaster: Broadcaster, now: float) -> str:
    parts = topic.split("/")
    if len(parts) != 3 or parts[0] != "transformers":
        return "ignored"
    kind = parts[2]
    if kind not in ("telemetry", "alert", "spectrum"):
        return "ignored"

    try:
        data = json.loads(payload)
    except (ValueError, TypeError):
        log.warning("dropping non-JSON payload on %s", topic)
        return "error"

    try:
        if kind == "telemetry":
            t = Telemetry.model_validate(data)
            store.insert_telemetry(t, now)
            await broadcaster.publish(t.device_id, {
                "kind": "telemetry", "received_at": now,
                "status": t.status, "score": t.score,
                "features": t.features.model_dump(),
                "top": [tf.model_dump() for tf in t.top],
            })
            return "telemetry"
        if kind == "alert":
            t = Telemetry.model_validate(data)
            store.insert_alert(t, now)
            await broadcaster.publish(t.device_id, {
                "kind": "alert", "received_at": now,
                "status": t.status, "score": t.score,
            })
            return "alert"
        if kind == "spectrum":
            s = Spectrum.model_validate(data)
            store.replace_spectrum(s, now)
            await broadcaster.publish(s.device_id, {
                "kind": "spectrum", "received_at": now,
                "bin_hz": s.bin_hz, "mag": s.mag,
            })
            return "spectrum"
    except ValidationError as e:
        log.warning("dropping invalid %s payload: %s", kind, e)
        return "error"
    return "ignored"
