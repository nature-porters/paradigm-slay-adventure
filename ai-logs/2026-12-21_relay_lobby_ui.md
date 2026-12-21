# Relay Lobby UI and Dual Connection Modes

**Date:** 2026-12-21
**Module:** D - Network and Scenes
**AI Tool:** ChatGPT

## 1. Objective

Integrate room-code matchmaking into the game interface while preserving the original direct IP connection mode.

## 2. Implementation

- Added relay server configuration shared by the lobby and join scenes.
- Integrated asynchronous relay room creation and six-digit room-code joining.
- Added connection mode switching for both hosts and guests.
- Updated room information, connection status, and error messages.
- Restored direct IP hosting and joining as an alternative connection method.
- Handled asynchronous connection failures and room recovery.
- Centered the guest's ready button while preserving the host's ready and start buttons.
- Preserved existing character selection, battle synchronization, and result scene behavior.

## 3. Manual Verification

All builds completed successfully in Visual Studio 2022 using the x86-Debug configuration.

The following scenarios were manually tested:

- Relay room creation and room-code joining.
- Character selection and ready-state synchronization.
- Complete cooperative battle and victory result scenes.
- Invalid or expired room codes.
- Relay server unavailable.
- Room recreation after connection failure.
- Lobby disconnection handling.
- Battle disconnection handling.
- Guest ready-button alignment.
- Connection mode switching.
- Direct IP room creation and joining without the relay server.
- Complete cooperative battle using direct IP.
- Relay mode regression testing.

All listed scenarios passed local manual verification.

## 4. Human Review

The developer reviewed and integrated the generated code in Visual Studio 2022, resolved compilation and validation issues, and manually tested the game using two running instances.

## 5. Limitations and Next Steps

The relay server currently runs locally. Public server deployment and cross-network Internet testing remain pending.

The lobby still uses temporary backgrounds and existing button assets. Future work will improve character selection cards, button hierarchy, typography, localization, and visual consistency.

Visual improvements will be implemented separately from the networking functionality.