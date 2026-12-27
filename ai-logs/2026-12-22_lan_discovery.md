
# LAN Discovery and Room Integration

**Date:** 2026-12-22
**Module:** D - Network and Scenes
**Author:** 黎锦珊
**AI Tool:** ChatGPT

## Objective

Improve the multiplayer experience by allowing players to
discover local rooms automatically without manually entering
IP addresses or TCP ports.

## Implementation

- Added LanDiscovery for UDP-based room discovery.
- Implemented automatic broadcast requests and host responses.
- Added room deduplication and expiration handling.
- Used background threads to avoid blocking discovery operations.
- Integrated LAN discovery into RoomManager.
- Reused existing TCP connections and host-authoritative battle logic.
- Stopped room discovery when a guest connects or a room closes.
- Preserved direct IP connections and relay-based multiplayer.

## Files Changed

- Classes/network/LanDiscovery.h
- Classes/network/LanDiscovery.cpp
- Classes/network/RoomManager.h
- Classes/network/RoomManager.cpp
- tests/lan_discovery_test.cpp
- tests/room_lan_test.cpp
- CMakeLists.txt

## Verification

- LAN discovery checks: 28/28 passed.
- LAN room integration checks: 74/74 passed.
- Existing CTest targets: 15/15 passed.
- Relay network checks: 26/26 passed.
- Relay room integration checks: 81/81 passed.

All executed tests passed without failures.

## AI Assistance

ChatGPT assisted with network architecture design, UDP discovery
implementation, RoomManager integration, test generation,
and regression test planning.

The implementation was built and tested locally using Visual
Studio 2022 with the x86-Debug configuration.

## Limitations and Next Steps

- LAN discovery requires network communication between devices.
- Firewall restrictions and network isolation may prevent discovery.
- The existing TCP join operation remains synchronous.
- In-game room discovery UI is not yet integrated.
- Cross-device LAN testing is still required.
- Public relay deployment remains optional.

## Post-Rebase Verification (2026-12-23)

Rebased the LAN discovery implementation onto upstream develop
at commit 696a9e1.

Resolved documentation conflicts while preserving contributions
from other team members.

Successfully rebuilt all targets using Visual Studio 2022
with the x86-Debug configuration.

Regression test results:

- Existing CTest targets: 17/17 passed.
- LAN discovery checks: 28/28 passed.
- LAN room integration checks: 74/74 passed.
- Relay network checks: 26/26 passed.
- Relay room integration checks: 81/81 passed.

All executed tests passed after the rebase.