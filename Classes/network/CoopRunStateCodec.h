// =============================================================================
// File: Classes/network/CoopRunStateCodec.h
// Owner: D
// JSON serialization for cooperative adventure snapshots.
// =============================================================================
#pragma once

#include <string>

#include "network/CoopRunState.h"

namespace ccg {

    class CoopRunStateCodec {
    public:
        // Convert an authoritative adventure snapshot to JSON.
        static std::string Encode(
            const CoopRunState& state
        );

        // Decode and validate a received adventure snapshot.
        // The output remains unchanged if decoding fails.
        static bool Decode(
            const std::string& text,
            CoopRunState* out,
            std::string* error
        );

        // Validate adventure state and internal consistency.
        static bool Validate(
            const CoopRunState& state,
            std::string* error
        );
    };

}  // namespace ccg