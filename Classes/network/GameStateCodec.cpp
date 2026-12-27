
#include "network/GameStateCodec.h"

#include <limits>
#include <stdexcept>
#include <utility>

#include "nlohmann_json/json.hpp"

namespace ccg
{

    using Json = nlohmann::json;

    // ============================================================
    // 基础字段检查
    // ============================================================

    namespace
    {

        int ReadInt(const Json &value)
        {
            if (!value.is_number_integer())
            {
                throw std::runtime_error("字段必须是整数");
            }

            if (value.is_number_unsigned())
            {
                auto number = value.get<uint64_t>();

                if (number >
                    static_cast<uint64_t>(
                        std::numeric_limits<int>::max()))
                {
                    throw std::runtime_error("整数超出范围");
                }

                return static_cast<int>(number);
            }

            auto number = value.get<int64_t>();

            if (number < std::numeric_limits<int>::min() ||
                number > std::numeric_limits<int>::max())
            {
                throw std::runtime_error("整数超出范围");
            }

            return static_cast<int>(number);
        }

        uint32_t ReadSeq(const Json &value)
        {
            if (!value.is_number_integer())
            {
                throw std::runtime_error("seq 必须是整数");
            }

            if (!value.is_number_unsigned() &&
                value.get<int64_t>() < 0)
            {
                throw std::runtime_error("seq 不能为负数");
            }

            auto number = value.get<uint64_t>();

            if (number > std::numeric_limits<uint32_t>::max())
            {
                throw std::runtime_error("seq 超出范围");
            }

            return static_cast<uint32_t>(number);
        }

        Phase ReadPhase(const Json &value)
        {
            int phase = ReadInt(value);

            if (phase < static_cast<int>(Phase::kBattleStart) ||
                phase > static_cast<int>(Phase::kBattleEnd))
            {
                throw std::runtime_error("无效的战斗阶段");
            }

            return static_cast<Phase>(phase);
        }

        BattleResult ReadResult(const Json &value)
        {
            int result = ReadInt(value);

            if (result < static_cast<int>(BattleResult::kNone) ||
                result > static_cast<int>(BattleResult::kDefeat))
            {
                throw std::runtime_error("无效的战斗结果");
            }

            return static_cast<BattleResult>(result);
        }

    } // namespace

    // ============================================================
    // CardSnapshot
    // ============================================================

    void to_json(Json &j, const CardSnapshot &value)
    {
        j = {
            {"instance_id", value.instance_id},
            {"def_id", value.def_id},
            {"cost", value.cost}};
    }

    void from_json(const Json &j, CardSnapshot &value)
    {
        value.instance_id = ReadInt(j.at("instance_id"));
        value.def_id = j.at("def_id").get<std::string>();
        value.cost = ReadInt(j.at("cost"));
    }

    // ============================================================
    // StatusSnapshot
    // ============================================================

    void to_json(Json &j, const StatusSnapshot &value)
    {
        j = {
            {"id", value.id},
            {"stacks", value.stacks}};
    }

    void from_json(const Json &j, StatusSnapshot &value)
    {
        value.id = j.at("id").get<std::string>();
        value.stacks = ReadInt(j.at("stacks"));
    }

    // ============================================================
    // RelicSnapshot
    // ============================================================

    void to_json(Json &j, const RelicSnapshot &value)
    {
        j = {
            {"def_id", value.def_id},
            {"counter", value.counter}};
    }

    void from_json(const Json &j, RelicSnapshot &value)
    {
        value.def_id = j.at("def_id").get<std::string>();
        value.counter = ReadInt(j.at("counter"));
    }

    // ============================================================
    // IntentSnapshot
    // ============================================================

    void to_json(Json &j, const IntentSnapshot &value)
    {
        j = {
            {"kind", value.kind},
            {"damage", value.damage},
            {"hits", value.hits},
            {"block", value.block},
            {"status", value.status},
            {"stacks", value.stacks},
            {"target_player", value.target_player},
            {"label", value.label}};
    }

    void from_json(const Json &j, IntentSnapshot &value)
    {
        value.kind = j.at("kind").get<std::string>();
        value.damage = ReadInt(j.at("damage"));
        value.hits = ReadInt(j.at("hits"));
        value.block = ReadInt(j.at("block"));
        value.status = j.at("status").get<std::string>();
        value.stacks = ReadInt(j.at("stacks"));
        value.target_player = ReadInt(j.at("target_player"));
        value.label = j.at("label").get<std::string>();
    }

    // ============================================================
    // PlayerSnapshot
    // ============================================================

    void to_json(Json &j, const PlayerSnapshot &value)
    {
        j = {
            {"player_id", value.player_id},
            {"character", value.character},
            {"hp", value.hp},
            {"max_hp", value.max_hp},
            {"block", value.block},
            {"energy", value.energy},
            {"max_energy", value.max_energy},
            {"hand", value.hand},
            {"draw_count", value.draw_count},
            {"discard_count", value.discard_count},
            {"exhaust_count", value.exhaust_count},
            {"draw_pile", value.draw_pile},
            {"discard_pile", value.discard_pile},
            {"relics", value.relics},
            {"statuses", value.statuses},
            {"alive", value.alive},
            {"ready", value.ready},
            {"connected", value.connected}};
    }

    void from_json(const Json &j, PlayerSnapshot &value)
    {
        value.player_id = ReadInt(j.at("player_id"));
        value.character =
            j.at("character").get<std::string>();

        value.hp = ReadInt(j.at("hp"));
        value.max_hp = ReadInt(j.at("max_hp"));
        value.block = ReadInt(j.at("block"));
        value.energy = ReadInt(j.at("energy"));
        value.max_energy = ReadInt(j.at("max_energy"));

        value.hand =
            j.at("hand").get<std::vector<CardSnapshot>>();

        value.draw_count = ReadInt(j.at("draw_count"));
        value.discard_count = ReadInt(j.at("discard_count"));
        value.exhaust_count = ReadInt(j.at("exhaust_count"));

        // 新字段：旧协议消息里没有时按空牌堆处理，保持兼容。
        if (j.contains("draw_pile")) {
            value.draw_pile =
                j.at("draw_pile").get<std::vector<CardSnapshot>>();
        }
        if (j.contains("discard_pile")) {
            value.discard_pile =
                j.at("discard_pile").get<std::vector<CardSnapshot>>();
        }

        value.relics =
            j.at("relics").get<std::vector<RelicSnapshot>>();

        value.statuses =
            j.at("statuses").get<std::vector<StatusSnapshot>>();

        value.alive = j.at("alive").get<bool>();
        value.ready = j.at("ready").get<bool>();
        value.connected = j.at("connected").get<bool>();
    }

    // ============================================================
    // EnemySnapshot
    // ============================================================

    void to_json(Json &j, const EnemySnapshot &value)
    {
        j = {
            {"enemy_id", value.enemy_id},
            {"def_id", value.def_id},
            {"name", value.name},
            {"hp", value.hp},
            {"max_hp", value.max_hp},
            {"block", value.block},
            {"intent", value.intent},
            {"statuses", value.statuses}};
    }

    void from_json(const Json &j, EnemySnapshot &value)
    {
        value.enemy_id = ReadInt(j.at("enemy_id"));
        value.def_id = j.at("def_id").get<std::string>();
        value.name = j.at("name").get<std::string>();

        value.hp = ReadInt(j.at("hp"));
        value.max_hp = ReadInt(j.at("max_hp"));
        value.block = ReadInt(j.at("block"));

        value.intent =
            j.at("intent").get<IntentSnapshot>();

        value.statuses =
            j.at("statuses").get<std::vector<StatusSnapshot>>();
    }

    // ============================================================
    // GameState
    // ============================================================

    void to_json(Json &j, const GameState &value)
    {
        j = {
            {"seq", value.seq},
            {"round", value.round},
            {"phase", static_cast<int>(value.phase)},
            {"active_player", value.active_player},
            {"players", value.players},
            {"enemies", value.enemies},
            {"result", static_cast<int>(value.result)}};
    }

    void from_json(const Json &j, GameState &value)
    {
        value.seq = ReadSeq(j.at("seq"));
        value.round = ReadInt(j.at("round"));
        value.phase = ReadPhase(j.at("phase"));
        value.active_player = ReadInt(j.at("active_player"));

        value.players =
            j.at("players").get<std::vector<PlayerSnapshot>>();

        value.enemies =
            j.at("enemies").get<std::vector<EnemySnapshot>>();

        value.result = ReadResult(j.at("result"));

        if (value.players.size() > kMaxPlayers)
        {
            throw std::runtime_error("玩家数量超过上限");
        }
    }

    // ============================================================
    // GameStateCodec 对外接口
    // ============================================================

    std::string GameStateCodec::Encode(
        const GameState &state)
    {

        Json data = state;
        return data.dump();
    }

    bool GameStateCodec::Decode(
        const std::string &text,
        GameState *out,
        std::string *error)
    {

        if (out == nullptr)
        {
            if (error)
            {
                *error = "输出指针不能为空";
            }

            return false;
        }

        try
        {
            const Json data = Json::parse(text);

            if (!data.is_object())
            {
                throw std::runtime_error(
                    "GameState 必须是 JSON 对象");
            }

            // 先解析到临时变量。
            // 所有字段解析成功后，才覆盖原来的状态。
            GameState result = data.get<GameState>();

            *out = std::move(result);

            if (error)
            {
                error->clear();
            }

            return true;
        }
        catch (const std::exception &e)
        {
            if (error)
            {
                *error = std::string("战斗快照解析失败: ") +
                         e.what();
            }

            return false;
        }
    }

} // namespace ccg
