
#include "network/BattleEventCodec.h"

#include <limits>
#include <stdexcept>
#include "nlohmann_json/json.hpp"

namespace ccg
{
    using Json = nlohmann::json;

    namespace
    {
        int ReadInt(const Json& json, const char* key)
        {
            const auto& value = json.at(key);

            if (!value.is_number_integer() ||
                value < std::numeric_limits<int>::min() ||
                value > std::numeric_limits<int>::max())
            {
                throw std::runtime_error(
                    std::string("Invalid integer: ") + key
                );
            }

            return value.get<int>();
        }
    }

    std::string BattleEventCodec::Encode(
        const BattleEvent& event)
    {
        Json json = {
            {"kind", static_cast<int>(event.kind)},
            {"seq", event.seq},
            {"round", event.round},

            {"source_player", event.source_player},
            {"source_enemy", event.source_enemy},
            {"target_player", event.target_player},
            {"target_enemy", event.target_enemy},

            {"amount", event.amount},
            {"blocked", event.blocked},
            {"hp_loss", event.hp_loss},

            {"status", event.status},
            {"card_def", event.card_def},
            {"text", event.text}
        };

        return json.dump();
    }

    bool BattleEventCodec::Decode(
        const std::string& text,
        BattleEvent* out,
        std::string* error)
    {
        if (error)
        {
            error->clear();
        }

        auto fail = [&](const std::string& reason)
            {
                if (error)
                {
                    *error = reason;
                }

                return false;
            };

        if (!out)
        {
            return fail("输出参数为空");
        }

        try
        {
            const Json json = Json::parse(text);

            if (!json.is_object())
            {
                return fail("战斗事件必须是 JSON 对象");
            }

            BattleEvent event;

            const int kind = ReadInt(json, "kind");

            if (kind < static_cast<int>(
                EventKind::kBattleStarted) ||
                kind > static_cast<int>(
                    EventKind::kDrawFailed))
            {
                return fail("未知战斗事件类型");
            }

            event.kind = static_cast<EventKind>(kind);

            const auto& seq = json.at("seq");

            if (!seq.is_number_integer() ||
                seq <= 0 ||
                seq > std::numeric_limits<uint32_t>::max())
            {
                return fail("战斗事件序号无效");
            }

            event.seq = seq.get<uint32_t>();
            event.round = ReadInt(json, "round");

            event.source_player =
                ReadInt(json, "source_player");

            event.source_enemy =
                ReadInt(json, "source_enemy");

            event.target_player =
                ReadInt(json, "target_player");

            event.target_enemy =
                ReadInt(json, "target_enemy");

            event.amount = ReadInt(json, "amount");
            event.blocked = ReadInt(json, "blocked");
            event.hp_loss = ReadInt(json, "hp_loss");

            event.status =
                json.at("status").get<std::string>();

            event.card_def =
                json.at("card_def").get<std::string>();

            event.text =
                json.at("text").get<std::string>();

            *out = event;

            return true;
        }
        catch (const std::exception& e)
        {
            return fail(
                std::string("战斗事件解析失败: ") + e.what()
            );
        }
    }

} // namespace ccg
