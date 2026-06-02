"""aiomqtt glue: subscribe to the device topics and feed each message to ingest.

Thin by design — all routing/parsing lives in the unit-tested ingest.handle_message.
Reconnects with a fixed backoff if the broker drops.
"""
import asyncio
import logging
import time

import aiomqtt

from app.db import Store
from app.broadcaster import Broadcaster
from app.ingest import handle_message

log = logging.getLogger("mqtt")


async def run_listener(store: Store, broadcaster: Broadcaster,
                       host: str, port: int = 1883,
                       topic: str = "transformers/#", reconnect_s: float = 5.0):
    while True:
        try:
            async with aiomqtt.Client(hostname=host, port=port) as client:
                await client.subscribe(topic)
                log.info("subscribed to %s on %s:%d", topic, host, port)
                async for message in client.messages:
                    await handle_message(str(message.topic), message.payload,
                                         store, broadcaster, time.time())
        except aiomqtt.MqttError as e:
            log.warning("MQTT error (%s); reconnecting in %ss", e, reconnect_s)
            await asyncio.sleep(reconnect_s)
