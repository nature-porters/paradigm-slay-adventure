# Cooperative map selection and consecutive battles

Date: 2026-12-23
Module: D
AI tool: ChatGPT
Base commit: 07fe1e4

## Changes

- Added RoomManager::CanSelectNode and SubmitSelectNode for host-only navigation to reachable combat nodes.
- Reused the current cooperative run for subsequent encounters and rebuilt each player's relic service from the battle configuration.
- Shared battle startup between the opening encounter and later combat nodes. Reverted both routes and the adventure revision if preparation failed before publication.
- Attached battle_epoch to cooperative PLAY_CARD, END_TURN, GAME_STATE, BATTLE_EVENT, GAME_OVER and ACTION_REJECTED payloads. Both peers should use this version.
- Reset battle snapshot and event sequence tracking on a validated change of battle epoch.
- Extended room_lan_test to verify the second encounter, card multiplicities, HP, relics, event streams, and simultaneous guest selection and host skipping after victory.

## Verification

The assistant compiled the logic layer and test programs with GCC in C++17 mode on Linux. The 20 regression programs passed individually. The separate LAN test passed 182 checks on one machine using loopback.
A temporary diagnostic harness verified rollback on missing relic data, rejection of a prior-epoch end-turn request with a matching sequence, and rejection of a stale game-over message. The harness is excluded from the distribution.

## Remaining work

Windows x86 Debug, Cocos scene integration and two-computer LAN operation require local validation. Non-combat destinations are rejected until their multiplayer resolution is connected. The new API does not change single-player saves.
