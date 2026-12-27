# Cooperative non-combat nodes

Date: 2026-12-24
Module: D
AI tool: ChatGPT
Base: b6534fe (reconstructed from the provided project archive and previous patch)

## Scope

- Extended SubmitSelectNode to publish pending rest, treasure and event phases.
- Added CanResolveNode and SubmitResolveNode(expected_revision, choice). Only the host can confirm the current node. The revision must match the displayed snapshot.
- Used the existing team heal and treasure rules. The host selects the miner encounter option for both players, following MapScene. Choice 0 trades HP for a relic and choice 1 leaves. The original event logic determines HP limits and pool exhaustion behavior.
- Added optional event_choice on map snapshots immediately after resolving an event. Each later node clears the value. Battle epochs stay unchanged until combat.
- Staged resolution on copies of both player runs and checked the outgoing snapshot before publishing.
- Kept the official chapter and single-player behavior unchanged.

## Verification

The assistant used GCC in C++17 mode on Linux. All 20 regression executables passed individually, including 160 cooperative codec checks. The separate LAN test passed 226 checks over loopback. Its temporary seven-row map covers both event choices, treasure, rest, stale requests, guest authorization, duplicate confirmations, and transfer into a boss encounter. The temporary files are isolated from the original map.

## Remaining work

Verify Windows x86 Debug and LAN play across two machines. Connect the new APIs to the multiplayer scenes. Chapter 1 has no event node in the supplied data. The test enters the boss battle without playing it to completion.
