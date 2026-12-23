# Cooperative Adventure Progression

- Date: 2026-12-23
- Owner: D
- AI Tool: ChatGPT
- Module: Cooperative Adventure

## Objective

Implement a reusable cooperative adventure manager
that supports continuous two-player battles and
shared map progression without modifying the
existing single-player adventure system.

## Implementation

- Added CoopRunManager with two independent
  RunManager instances.
- Reused existing map, reward, relic and event
  management interfaces.
- Implemented synchronized route progression.
- Implemented individual HP, deck, gold and
  relic persistence between battles.
- Added independent card reward selection.
- Required both players to complete their
  rewards before advancing.
- Added teammate revival with one HP after
  a cooperative victory.
- Implemented shared rest and treasure resolution.
- Implemented final boss victory and team defeat.
- Added adventure phase and revision tracking.

## Files Changed

- Classes/adventure/CoopRunManager.h
- Classes/adventure/CoopRunManager.cpp
- tests/coop_run_test.cpp
- CMakeLists.txt

## AI Assistance

ChatGPT assisted with architecture design,
interface definition, implementation,
validation logic and automated test generation.

## Human Integration

The developer reviewed and integrated the code
in Visual Studio 2022, configured the CMake
test target, compiled the project and executed
the automated tests.

## Verification

Environment: Windows, Visual Studio 2022,
x86-Debug.

- Build: successful.
- Cooperative adventure checks: 110/110 passed.
- CTest regression suite: 19/19 passed.
- Failed tests: 0.
- Total CTest execution time: 2.14 seconds.

The simulated adventure route was:

0 -> 2 -> 4 -> 6 -> 8 -> 9 -> 11

The tests verified shared route progression,
HP persistence, independent rewards, revival,
rest healing, relic acquisition, boss victory,
team defeat and adventure reset.

## Current Limitations

- Network synchronization is not integrated yet.
- Cooperative map and reward scenes are pending.
- Battle results are simulated in the unit tests.
- Cooperative shop interactions are pending.
- Event validation requires additional testing.
- Full two-computer gameplay is not verified.

## Next Step

Integrate cooperative adventure state into
RoomManager and extend the network protocol
to support continuous adventure progression.