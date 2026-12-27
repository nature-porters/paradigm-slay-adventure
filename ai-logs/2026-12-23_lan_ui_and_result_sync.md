# LAN Lobby Integration and Co-op Result Synchronization

Date: 2026-12-23
Author: 黎锦珊
Module: D — Network and Scene Management
AI Tool: ChatGPT

## 1. Development Objectives

Integrate UDP-based LAN discovery into the multiplayer user interface, simplify room creation and joining, and improve co-op battle result synchronization and scene transitions.

## 2. Implementation

### LAN Lobby Integration

- Set LAN multiplayer as the default connection mode.
- Enable room creation without a relay server.
- Display LAN room availability and connection status.
- Preserve direct IP and relay connection modes as advanced options.

### Automatic Room Discovery

- Add a scrollable list of available LAN rooms.
- Automatically refresh discovered room information.
- Display host names, room codes, and player counts.
- Allow players to join rooms without manually entering IP addresses or ports.
- Release discovery resources when leaving the join scene.

### Co-op Result Synchronization

- Fix premature network shutdown when the host finishes a battle.
- Preserve the host network connection until the client receives the final battle result and disconnects.
- Allow received battle snapshots to be processed even if the transport connection has already closed.
- Continue network polling during the co-op result scene.

### Result Scene Navigation

- Distinguish single-player and multiplayer result scenes.
- Return multiplayer players to the main menu instead of the single-player adventure map.
- Preserve existing single-player result navigation.
- Release room resources after the co-op session ends.

## 3. Modified Files

- Classes/app/AppDelegate.cpp
- Classes/network/RoomManager.cpp
- Classes/scenes/JoinScene.cpp
- Classes/scenes/JoinScene.h
- Classes/scenes/LobbyScene.cpp
- Classes/scenes/LobbyScene.h
- Classes/scenes/ResultScene.cpp
- Classes/scenes/ResultScene.h

## 4. Verification

Development environment: Windows, Visual Studio 2022, x86-Debug.

| Test | Result |
|---|---|
| Project build | Passed |
| CTest regression suite | 17/17 passed |
| LAN discovery tests | 28/28 passed |
| LAN room integration tests | 74/74 passed |
| Automatic room discovery in the game UI | Passed |
| Room joining and character selection | Passed |
| Ready state synchronization | Passed |
| Co-op battle synchronization | Passed |
| Victory result on both clients | Passed |
| Return to the main menu | Passed |
| Git whitespace validation | Passed |

The graphical multiplayer workflow was manually verified using two game instances on the same computer.

## 5. AI Assistance and Manual Work

ChatGPT assisted with interface integration, implementation planning, code generation, debugging, and regression test analysis.

The developer manually integrated the changes in Visual Studio 2022, compiled the project, reproduced synchronization issues, corrected scene configuration, and verified the multiplayer workflow.

## 6. Known Limitations

- Cross-device LAN testing is still required.
- LAN discovery may be affected by firewall rules or network isolation.
- The current result synchronization mechanism does not use an explicit result acknowledgment message.
- A stalled client may delay the host's return from the result scene.
- Manual single-player regression testing, defeat scene verification, and additional disconnection scenarios remain pending.