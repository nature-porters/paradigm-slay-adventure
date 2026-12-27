#pragma once
#include "network/CoopRunState.h"

namespace ccg {

// RoomInfo, the run snapshot and GameState can arrive on different frames.
enum class CoopScreen { Wait, Battle, Adventure, Result, Disconnected };

inline CoopScreen CoopDestination(RoomPhase room, const CoopRunState& run,
                                  const GameState& battle) {
    const bool won = battle.result == BattleResult::kVictory;
    const bool lost = battle.result == BattleResult::kDefeat;
    // ResultScene can close the peer's socket during the final animation.
    if (run.finished && run.phase == CoopRunPhase::kFinished &&
        ((won && run.victory) || (lost && !run.victory))) {
        return CoopScreen::Result;
    }
    if (room == RoomPhase::kClosed) return CoopScreen::Disconnected;
    if (!run.active || run.finished || !run.battle_epoch) return CoopScreen::Wait;
    if (run.phase == CoopRunPhase::kBattle) {
        if (room == RoomPhase::kInBattle && battle.result == BattleResult::kNone &&
            battle.players.size() == 2 && !battle.enemies.empty())
            return CoopScreen::Battle;
    } else if (room == RoomPhase::kResult && won &&
               run.phase != CoopRunPhase::kIdle && run.phase != CoopRunPhase::kFinished) {
        return CoopScreen::Adventure;
    }
    return CoopScreen::Wait;
}

} // namespace ccg
