"""Entrypoint: wire Store + Broadcaster + API, run the MQTT listener in the app
lifespan, and serve with uvicorn.

Env:
  VIB_DB     SQLite path (default: vibration.db)
  MQTT_HOST  broker host (default: localhost)
  MQTT_PORT  broker port (default: 1883)
"""
import asyncio
import contextlib
import os
from contextlib import asynccontextmanager

import uvicorn

from app.api import create_app
from app.broadcaster import Broadcaster
from app.db import Store
from app.mqtt_listener import run_listener

DB_PATH = os.environ.get("VIB_DB", "vibration.db")
MQTT_HOST = os.environ.get("MQTT_HOST", "localhost")
MQTT_PORT = int(os.environ.get("MQTT_PORT", "1883"))

store = Store(DB_PATH)
broadcaster = Broadcaster()


@asynccontextmanager
async def lifespan(app):
    task = asyncio.create_task(run_listener(store, broadcaster, MQTT_HOST, MQTT_PORT))
    yield
    task.cancel()
    with contextlib.suppress(asyncio.CancelledError):
        await task


app = create_app(store, broadcaster, lifespan=lifespan)


def main():
    uvicorn.run(app, host="0.0.0.0", port=8000)


if __name__ == "__main__":
    main()
