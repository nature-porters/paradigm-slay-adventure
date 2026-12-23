#include <iostream>
#include <limits>
#include <string>

#include "network/BattleEventCodec.h"
#include "nlohmann_json/json.hpp"

using namespace ccg;
using Json = nlohmann::json;

namespace {

    int passed = 0;
    int failed = 0;

    void Check(bool condition, const std::string& name)
    {
        if (condition) {
            ++passed;
            std::cout << "[PASS] " << name << '\n';
        }
        else {
            ++failed;
            std::cout << "[FAIL] " << name << '\n';
        }
    }

    BattleEvent MakeEvent()
    {
        BattleEvent event;

        event.kind = EventKind::kDamageDealt;
        event.seq = 42;
        event.round = 3;

        event.source_player = 0;
        event.source_enemy = kNoEnemy;
        event.target_player = kNoPlayer;
        event.target_enemy = 1;

        event.amount = 12;
        event.blocked = 4;
        event.hp_loss = 8;

        event.status = "poison";
        event.card_def = "strike";
        event.text = "铁壁造成了8点伤害";

        return event;
    }

    void CheckRejected(
        const std::string& payload,
        const std::string& name)
    {
        BattleEvent output = MakeEvent();
        output.seq = 999;

        const auto before =
            BattleEventCodec::Encode(output);

        std::string error;

        const bool ok = BattleEventCodec::Decode(
            payload, &output, &error);

        Check(
            !ok &&
            !error.empty() &&
            BattleEventCodec::Encode(output) == before,
            name);
    }

} // namespace

int main()
{
    std::cout << "=== Battle Event Codec Tests ===\n\n";

    const BattleEvent original = MakeEvent();

    const std::string encoded =
        BattleEventCodec::Encode(original);

    BattleEvent decoded;
    std::string error = "old error";

    const bool ok = BattleEventCodec::Decode(
        encoded, &decoded, &error);

    Check(ok, "Decode valid battle event");
    Check(error.empty(), "Clear previous error");

    Check(
        decoded.kind == original.kind,
        "Preserve event kind");

    Check(
        decoded.seq == original.seq,
        "Preserve event sequence");

    Check(
        decoded.round == original.round,
        "Preserve round");

    Check(
        decoded.source_player == original.source_player &&
        decoded.source_enemy == original.source_enemy,
        "Preserve event source");

    Check(
        decoded.target_player == original.target_player &&
        decoded.target_enemy == original.target_enemy,
        "Preserve event target");

    Check(
        decoded.amount == original.amount &&
        decoded.blocked == original.blocked &&
        decoded.hp_loss == original.hp_loss,
        "Preserve damage information");

    Check(
        decoded.status == original.status,
        "Preserve status");

    Check(
        decoded.card_def == original.card_def,
        "Preserve card definition");

    Check(
        decoded.text == original.text,
        "Preserve UTF-8 event text");

    Check(
        BattleEventCodec::Encode(decoded) == encoded,
        "Complete round-trip consistency");

    // Verify every supported event kind.
    bool all_kinds_ok = true;

    for (int kind =
        static_cast<int>(EventKind::kBattleStarted);
        kind <=
        static_cast<int>(EventKind::kDrawFailed);
        ++kind)
    {
        BattleEvent event = original;
        event.kind = static_cast<EventKind>(kind);

        BattleEvent result;

        if (!BattleEventCodec::Decode(
            BattleEventCodec::Encode(event),
            &result,
            nullptr) ||
            result.kind != event.kind)
        {
            all_kinds_ok = false;
        }
    }

    Check(all_kinds_ok, "All supported event kinds");

    const Json valid = Json::parse(encoded);
    Json invalid;

    CheckRejected("{invalid", "Reject malformed JSON");
    CheckRejected("[]", "Reject JSON array");
    CheckRejected("null", "Reject JSON null");
    CheckRejected("{}", "Reject missing fields");

    invalid = valid;
    invalid["kind"] = -1;
    CheckRejected(invalid.dump(), "Reject negative kind");

    invalid = valid;
    invalid["kind"] = 999;
    CheckRejected(invalid.dump(), "Reject unknown kind");

    invalid = valid;
    invalid["kind"] = "damage";
    CheckRejected(invalid.dump(), "Reject string kind");

    invalid = valid;
    invalid["seq"] = 0;
    CheckRejected(invalid.dump(), "Reject zero sequence");

    invalid = valid;
    invalid["seq"] = -1;
    CheckRejected(invalid.dump(), "Reject negative sequence");

    invalid = valid;
    invalid["seq"] = 4294967296ULL;
    CheckRejected(invalid.dump(), "Reject sequence overflow");

    invalid = valid;
    invalid["seq"] = 1.5;
    CheckRejected(invalid.dump(), "Reject fractional sequence");

    invalid = valid;
    invalid["seq"] = "42";
    CheckRejected(invalid.dump(), "Reject string sequence");

    invalid = valid;
    invalid["amount"] = true;
    CheckRejected(invalid.dump(), "Reject boolean amount");

    invalid = valid;
    invalid["hp_loss"] = 2.5;
    CheckRejected(invalid.dump(), "Reject fractional damage");

    invalid = valid;
    invalid["round"] = 2147483648LL;
    CheckRejected(invalid.dump(), "Reject integer overflow");

    invalid = valid;
    invalid["round"] = -2147483649LL;
    CheckRejected(invalid.dump(), "Reject integer underflow");

    invalid = valid;
    invalid["text"] = 123;
    CheckRejected(invalid.dump(), "Reject non-string text");

    invalid = valid;
    invalid["status"] = nullptr;
    CheckRejected(invalid.dump(), "Reject null status");

    invalid = valid;
    invalid.erase("target_enemy");
    CheckRejected(invalid.dump(), "Reject missing target");

    // Sequence boundary values.
    BattleEvent boundary = original;
    boundary.seq = 1;

    Check(
        BattleEventCodec::Decode(
            BattleEventCodec::Encode(boundary),
            &decoded, nullptr) &&
        decoded.seq == 1,
        "Accept minimum sequence");

    boundary.seq = std::numeric_limits<uint32_t>::max();

    Check(
        BattleEventCodec::Decode(
            BattleEventCodec::Encode(boundary),
            &decoded, nullptr) &&
        decoded.seq == boundary.seq,
        "Accept maximum sequence");

    error.clear();

    Check(
        !BattleEventCodec::Decode(
            encoded, nullptr, &error) &&
        !error.empty(),
        "Reject null output pointer");

    Check(
        !BattleEventCodec::Decode(
            "invalid", &decoded, nullptr),
        "Handle null error pointer");

    std::cout << "\n=== Test Summary ===\n";
    std::cout << "Passed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';

    return failed == 0 ? 0 : 1;
}