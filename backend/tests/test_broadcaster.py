import asyncio

from app.broadcaster import Broadcaster


def test_publish_reaches_subscriber():
    async def run():
        b = Broadcaster()
        q = b.subscribe("dev1")
        await b.publish("dev1", {"x": 1})
        return await asyncio.wait_for(q.get(), 1)
    assert asyncio.run(run()) == {"x": 1}


def test_unsubscribe_stops_delivery():
    async def run():
        b = Broadcaster()
        q = b.subscribe("dev1")
        b.unsubscribe("dev1", q)
        await b.publish("dev1", {"x": 1})
        return q.qsize()
    assert asyncio.run(run()) == 0


def test_topics_are_isolated():
    async def run():
        b = Broadcaster()
        q1 = b.subscribe("dev1")
        q2 = b.subscribe("dev2")
        await b.publish("dev1", {"x": 1})
        return q1.qsize(), q2.qsize()
    assert asyncio.run(run()) == (1, 0)


def test_publish_no_subscribers_is_noop():
    async def run():
        b = Broadcaster()
        await b.publish("nobody", {"x": 1})  # must not raise
        return True
    assert asyncio.run(run()) is True
