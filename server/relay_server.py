"""Local-development TCP room relay. Python 3.10+, standard library only.

Control messages: UTF-8 JSON + LF, version 1.
Host: create -> created(code) -> paired -> raw game TCP bytes.
Guest: join(code) -> joined(code) -> raw game TCP bytes.
After pairing, existing game frames are forwarded unchanged.
"""

import argparse
import asyncio
import json
import secrets
from dataclasses import dataclass, field

MAX_ROOMS = 64
MAX_CONNECTIONS = 128
HANDSHAKE_TIMEOUT = 10
WAIT_TIMEOUT = 300
SESSION_TIMEOUT = 7200
IO_TIMEOUT = 10


@dataclass
class Room:
    code: str
    ready: asyncio.Event = field(default_factory=asyncio.Event)
    done: asyncio.Event = field(default_factory=asyncio.Event)
    guest: tuple | None = None


class RelayServer:
    def __init__(self, wait_timeout=WAIT_TIMEOUT):
        self.rooms = {}
        self.connections = 0
        self.wait_timeout = wait_timeout

    @staticmethod
    async def reply(writer, **message):
        writer.write(json.dumps(message, separators=(",", ":")).encode() + b"\n")
        await asyncio.wait_for(writer.drain(), IO_TIMEOUT)

    @staticmethod
    async def close(writer):
        writer.close()
        try:
            await asyncio.wait_for(writer.wait_closed(), IO_TIMEOUT)
        except (OSError, TimeoutError):
            pass

    async def handle(self, reader, writer):
        if self.connections >= MAX_CONNECTIONS:
            await self.close(writer)
            return
        self.connections += 1
        try:
            try:
                line = await asyncio.wait_for(reader.readline(), HANDSHAKE_TIMEOUT)
                message = json.loads(line)
                if not line.endswith(b"\n") or len(line) > 4096:
                    raise ValueError("invalid handshake")
                if not isinstance(message, dict) or message.get("version") != 1:
                    raise ValueError("unsupported version")
            except (ValueError, RecursionError, TimeoutError):
                await self.reply(writer, status="error", reason="bad_handshake")
                return

            action = message.get("action")
            if action == "create":
                await self.create(reader, writer)
            elif action == "join":
                await self.join(message.get("code"), reader, writer)
            else:
                await self.reply(writer, status="error", reason="unknown_action")
        except (OSError, TimeoutError):
            pass
        finally:
            self.connections -= 1
            await self.close(writer)

    async def create(self, reader, writer):
        if len(self.rooms) >= MAX_ROOMS:
            await self.reply(writer, status="error", reason="server_full")
            return

        while True:
            code = f"{secrets.randbelow(900000) + 100000:06d}"
            if code not in self.rooms:
                break

        room = Room(code)
        self.rooms[code] = room
        try:
            await self.reply(writer, status="created", code=code)
            print(f"[CREATE] {code}", flush=True)

            # Detect host disconnects even while no guest has joined.
            # The host must not send game bytes before receiving "paired".
            waiting = asyncio.create_task(room.ready.wait())
            disconnect = asyncio.create_task(reader.read(1))
            try:
                done, _ = await asyncio.wait(
                    {waiting, disconnect},
                    timeout=self.wait_timeout,
                    return_when=asyncio.FIRST_COMPLETED,
                )
            finally:
                for task in (waiting, disconnect):
                    if not task.done():
                        task.cancel()
                await asyncio.gather(waiting, disconnect, return_exceptions=True)

            if not done:
                await self.reply(writer, status="error", reason="room_timeout")
                return
            if disconnect in done:
                return

            guest_reader, guest_writer = room.guest
            await self.reply(writer, status="paired", code=code)
            print(f"[PAIR] {code}", flush=True)
            await self.relay(reader, writer, guest_reader, guest_writer)
        finally:
            self.rooms.pop(code, None)
            if room.guest is not None:
                room.guest[1].close()
            room.done.set()
            print(f"[CLOSE] {code}", flush=True)

    async def join(self, code, reader, writer):
        if not isinstance(code, str) or len(code) != 6 or any(
            c not in "0123456789" for c in code
        ):
            await self.reply(writer, status="error", reason="invalid_code")
            return

        room = self.rooms.get(code)
        if room is None:
            await self.reply(writer, status="error", reason="room_not_found")
            return
        if room.guest is not None:
            await self.reply(writer, status="error", reason="room_full")
            return

        # Reserve the second slot before any await, preventing double joins.
        room.guest = (reader, writer)
        try:
            await self.reply(writer, status="joined", code=code)
        except (OSError, TimeoutError):
            if not room.done.is_set():
                room.guest = None
            return

        room.ready.set()
        await room.done.wait()

    @staticmethod
    async def pump(reader, writer):
        while True:
            data = await reader.read(65536)
            if not data:
                return
            writer.write(data)
            await asyncio.wait_for(writer.drain(), IO_TIMEOUT)

    async def relay(self, host_reader, host_writer, guest_reader, guest_writer):
        # One pump per direction. End both when either peer disconnects.
        tasks = {
            asyncio.create_task(self.pump(host_reader, guest_writer)),
            asyncio.create_task(self.pump(guest_reader, host_writer)),
        }
        try:
            await asyncio.wait(
                tasks, timeout=SESSION_TIMEOUT,
                return_when=asyncio.FIRST_COMPLETED,
            )
        finally:
            for task in tasks:
                task.cancel()
            await asyncio.gather(*tasks, return_exceptions=True)


async def main(port):
    relay = RelayServer()
    server = await asyncio.start_server(
        relay.handle, "127.0.0.1", port, limit=4096
    )
    print(f"Relay server listening on 127.0.0.1:{port}", flush=True)
    async with server:
        await server.serve_forever()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Local game relay server")
    parser.add_argument("--port", type=int, default=39090)
    args = parser.parse_args()
    try:
        asyncio.run(main(args.port))
    except KeyboardInterrupt:
        print("\nRelay server stopped.")
