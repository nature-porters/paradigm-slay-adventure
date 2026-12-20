"""Run from the project root: python server/test_relay_server.py"""
import asyncio
import json
import unittest

from relay_server import RelayServer


class RelayTests(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        self.relay = RelayServer(wait_timeout=0.5)
        self.server = await asyncio.start_server(
            self.relay.handle, "127.0.0.1", 0, limit=4096
        )
        self.port = self.server.sockets[0].getsockname()[1]
        self.writers = []

    async def asyncTearDown(self):
        for writer in self.writers:
            writer.close()
        await asyncio.gather(
            *(w.wait_closed() for w in self.writers), return_exceptions=True
        )
        self.server.close()
        await self.server.wait_closed()
        for _ in range(100):
            if self.relay.connections == 0:
                break
            await asyncio.sleep(0.01)

    async def connect(self, action, **kwargs):
        reader, writer = await asyncio.open_connection("127.0.0.1", self.port)
        self.writers.append(writer)
        writer.write(
            json.dumps(dict(version=1, action=action, **kwargs)).encode() + b"\n"
        )
        await writer.drain()
        return reader, writer, await self.receive(reader)

    async def receive(self, reader):
        return json.loads(await asyncio.wait_for(reader.readline(), 2))

    async def test_create_unique_codes(self):
        _, _, a = await self.connect("create")
        _, _, b = await self.connect("create")
        self.assertRegex(a["code"], r"^[0-9]{6}$")
        self.assertNotEqual(a["code"], b["code"])

    async def test_unknown_invalid_room(self):
        _, _, invalid = await self.connect("join", code="abc")
        _, _, missing = await self.connect("join", code="000000")
        self.assertEqual(invalid["reason"], "invalid_code")
        self.assertEqual(missing["reason"], "room_not_found")

    async def test_pair_and_bidirectional_bytes(self):
        hr, hw, created = await self.connect("create")
        code = created["code"]
        gr, gw, joined = await self.connect("join", code=code)
        self.assertEqual(joined["status"], "joined")
        self.assertEqual((await self.receive(hr))["status"], "paired")

        # Simulate an existing binary length-prefixed game frame.
        payload = b'{"type":"PING","data":"' + b"A" * 100000 + b'"}'
        frame = len(payload).to_bytes(4, "big") + payload
        hw.write(frame[:2])
        await hw.drain()
        hw.write(frame[2:])
        await hw.drain()
        self.assertEqual(await asyncio.wait_for(gr.readexactly(len(frame)), 2), frame)
        gw.write(frame)
        await gw.drain()
        self.assertEqual(await asyncio.wait_for(hr.readexactly(len(frame)), 2), frame)

    async def test_full_room(self):
        hr, _, created = await self.connect("create")
        code = created["code"]
        await self.connect("join", code=code)
        await self.receive(hr)
        _, _, third = await self.connect("join", code=code)
        self.assertEqual(third["reason"], "room_full")

    async def test_disconnect_and_release(self):
        hr, _, created = await self.connect("create")
        code = created["code"]
        _, gw, _ = await self.connect("join", code=code)
        await self.receive(hr)
        gw.close()
        await gw.wait_closed()
        self.assertEqual(await asyncio.wait_for(hr.read(1), 2), b"")
        _, _, missing = await self.connect("join", code=code)
        self.assertEqual(missing["reason"], "room_not_found")

    async def test_host_leaves_before_pairing(self):
        _, hw, created = await self.connect("create")
        hw.close()
        await hw.wait_closed()
        for _ in range(100):
            if created["code"] not in self.relay.rooms:
                break
            await asyncio.sleep(0.01)
        self.assertNotIn(created["code"], self.relay.rooms)

    async def test_timeout(self):
        hr, _, created = await self.connect("create")
        self.assertEqual((await self.receive(hr))["reason"], "room_timeout")
        self.assertNotIn(created["code"], self.relay.rooms)

    async def test_malformed_handshake(self):
        reader, writer = await asyncio.open_connection("127.0.0.1", self.port)
        self.writers.append(writer)
        writer.write(b"not json\n")
        await writer.drain()
        self.assertEqual((await self.receive(reader))["reason"], "bad_handshake")


if __name__ == "__main__":
    unittest.main(verbosity=2)
