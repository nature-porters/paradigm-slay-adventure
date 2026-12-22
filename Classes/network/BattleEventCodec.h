#pragma once

#include <string>
#include "battle/BattleLog.h"

namespace ccg
{
    // 联机战斗事件的 JSON 编解码。
    class BattleEventCodec
    {
    public:
        static std::string Encode(
            const BattleEvent& event
        );

        static bool Decode(
            const std::string& text,
            BattleEvent* out,
            std::string* error = nullptr
        );
    };

} // namespace ccg