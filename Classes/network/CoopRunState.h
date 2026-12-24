// =============================================================================
// File: Classes/network/CoopRunState.h
// Owner: D
// Read-only cooperative adventure state shared over the network.
// =============================================================================
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "adventure/CoopRunManager.h"
#include "adventure/MapNode.h"
#include "common/Types.h"

namespace ccg {

    // Individual adventure progression.
    struct CoopPlayerRunState {
        int player_id = -1;

        CharacterId character;

        int hp = 0;
        int max_hp = 0;
        int max_energy = 0;
        int gold = 0;

        std::vector<CardDefId> deck;
        std::vector<RelicDefId> relics;

        std::vector<CardDefId> reward_choices;
        bool reward_completed = false;
    };

    // Shared map snapshot.
    struct CoopMapState {
        std::string map_id;

        int start_node = -1;
        int current_node = -1;
        int rows = 0;
        int floor = 0;

        std::vector<MapNode> nodes;

        std::vector<int> visited;
        std::vector<int> reachable;
    };

    // Authoritative cooperative adventure snapshot.
    struct CoopRunState {
        bool active = false;

        CoopRunPhase phase = CoopRunPhase::kIdle;

        uint64_t seed = 0;

        // Increases whenever adventure progression changes.
        uint32_t revision = 0;

        // Identifies the current battle within the adventure.
        uint32_t battle_epoch = 0;

        bool finished = false;
        bool victory = false;

        // Resolved miner event on this map node: 0 trade, 1 leave, -1 otherwise.
        int event_choice = -1;

        CoopMapState map;

        std::array<CoopPlayerRunState, 2> players;
    };

}  // namespace ccg