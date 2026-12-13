
#pragma once

#include <string>

#include "battle/GameState.h"

namespace ccg
{

    // 战斗快照的 JSON 编解码工具。
    class GameStateCodec
    {
    public:
        // GameState -> JSON 字符串。
        static std::string Encode(const GameState &state);

        // JSON 字符串 -> GameState。
        // 解析失败时返回 false，并保持 out 原有状态。
        static bool Decode(const std::string &text,
                           GameState *out,
                           std::string *error);
    };

} // namespace ccg
