"""FastAPI app exposing the REST + WebSocket API over a Store + Broadcaster."""
import time

from fastapi import FastAPI, HTTPException, WebSocket, WebSocketDisconnect
from fastapi.middleware.cors import CORSMiddleware

from app.db import Store
from app.broadcaster import Broadcaster


def create_app(store: Store, broadcaster: Broadcaster, lifespan=None) -> FastAPI:
    app = FastAPI(title="Vibration Signature API", version="1.0.0", lifespan=lifespan)
    app.add_middleware(
        CORSMiddleware, allow_origins=["*"], allow_methods=["*"], allow_headers=["*"],
    )

    @app.get("/devices")
    def list_devices():
        return store.get_devices()

    @app.get("/devices/{device_id}/telemetry")
    def get_telemetry(device_id: str, limit: int = 200):
        return store.get_telemetry(device_id, limit)

    @app.get("/devices/{device_id}/spectrum/latest")
    def latest_spectrum(device_id: str):
        sp = store.get_latest_spectrum(device_id)
        if sp is None:
            raise HTTPException(status_code=404, detail="no spectrum for device")
        return sp

    @app.get("/devices/{device_id}/alerts")
    def get_alerts(device_id: str, limit: int = 100):
        return store.get_alerts(device_id, limit)

    @app.post("/devices/{device_id}/baseline/approve")
    def approve_baseline(device_id: str):
        now = time.time()
        store.approve_baseline(device_id, now)
        return {"device_id": device_id, "approved_at": now}

    @app.websocket("/devices/{device_id}/live")
    async def live(ws: WebSocket, device_id: str):
        await ws.accept()
        await ws.send_json({"kind": "connected", "device_id": device_id})
        q = broadcaster.subscribe(device_id)
        try:
            while True:
                await ws.send_json(await q.get())
        except WebSocketDisconnect:
            pass
        finally:
            broadcaster.unsubscribe(device_id, q)

    return app
