"""In-process async pub/sub fan-out, keyed by device id, for the WS live feed."""
import asyncio


class Broadcaster:
    def __init__(self):
        self._subs: dict[str, set[asyncio.Queue]] = {}

    def subscribe(self, topic: str) -> asyncio.Queue:
        q: asyncio.Queue = asyncio.Queue()
        self._subs.setdefault(topic, set()).add(q)
        return q

    def unsubscribe(self, topic: str, q: asyncio.Queue):
        subs = self._subs.get(topic)
        if subs:
            subs.discard(q)
            if not subs:
                del self._subs[topic]

    async def publish(self, topic: str, message):
        for q in list(self._subs.get(topic, ())):
            q.put_nowait(message)
