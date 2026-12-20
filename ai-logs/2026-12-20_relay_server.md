# Relay Server Implementation

**Date:** 2026-12-20  
**Module:** D - Networking and Multiplayer Integration  
**Commit:** feat(D): add room matching and TCP relay server with tests

## 1. Overview

Implemented a Python-based TCP relay server to support room-code matchmaking and multiplayer connections across different networks.

The relay server uses Python's standard library and asyncio. No third-party Python packages are required.

## 2. Room Management

- Generate unique six-digit room codes.
- Allow a host to create a room.
- Allow a guest to join an existing room using its code.
- Restrict each room to two participants.
- Reject invalid, unknown, and full room codes.
- Remove room records when sessions terminate.

## 3. TCP Relay

After both participants are connected, the server forwards raw TCP data in both directions.

Existing game protocol frames are forwarded unchanged. This keeps the relay layer independent of the game's application-level message format.

Two asynchronous forwarding tasks handle host-to-guest and guest-to-host traffic.

## 4. Connection Management

Implemented the following safeguards:

- Maximum room and connection limits.
- Handshake timeout and protocol version validation.
- Room waiting timeout.
- Session timeout.
- I/O timeout.
- Disconnect detection and room cleanup.
- Invalid handshake and request handling.

## 5. Automated Testing

Executed:

`python -B server/test_relay_server.py`

All eight tests passed:

1. Unique room code generation.
2. Disconnect and room cleanup.
3. Full room rejection.
4. Host disconnect before pairing.
5. Malformed handshake rejection.
6. Pairing and bidirectional TCP forwarding.
7. Room waiting timeout.
8. Unknown and invalid room handling.

**Result: 8 tests passed, 0 failed.**

## 6. Current Limitations

- The server currently binds to `127.0.0.1`, so it is limited to local development.
- The C++ game client has not yet been integrated with the relay handshake.
- Public deployment requires a configurable listening address, firewall configuration, and external network testing.
- Production deployment still needs transport security, stronger session authentication, and operational monitoring.

## 7. Next Steps

1. Add a configurable relay server endpoint to the C++ NetworkManager.
2. Implement the create/join handshake in the C++ client.
3. Integrate room-code matchmaking into JoinScene and LobbyScene.
4. Test multiplayer sessions across different networks.
5. Deploy the relay server to a public host and perform end-to-end testing.

## 8. Development Notes

The relay server preserves the existing game TCP protocol by forwarding application data without modifying it. This minimizes changes to the battle synchronization layer and allows the existing host-authoritative game architecture to be reused.
