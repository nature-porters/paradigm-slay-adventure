// =============================================================================
// 文件：Classes/adventure/ContentDatabase.cpp
// 负责人：C
//
// 内容注册表的实现：把 enemies.json / encounters.json 读成对象，供查询。
// =============================================================================
#include "adventure/ContentDatabase.h"

#include <fstream>
#include <utility>

#include <nlohmann_json/json.hpp>

namespace ccg {

namespace {

// JSON 里的条件 kind -> IntentCondition::Kind。
IntentCondition::Kind ParseConditionKind(const std::string& s) {
  if (s == "hp_below_pct") return IntentCondition::Kind::kHpBelowPct;
  if (s == "round_at_least") return IntentCondition::Kind::kRoundAtLeast;
  if (s == "enemy_count_at_most") return IntentCondition::Kind::kEnemyCountAtMost;
  return IntentCondition::Kind::kAlways;  // "always" 或未知都兜底
}

}  // namespace

bool ContentDatabase::Load(const std::string& enemies_path,
                           const std::string& encounters_path,
                           std::string* error) {
  auto fail = [&](const std::string& msg) {
    if (error != nullptr) *error = msg;
    return false;
  };

  // 1. 敌人定义。
  {
    std::ifstream in(enemies_path);
    if (!in.is_open()) return fail("无法打开敌人文件: " + enemies_path);

    nlohmann::json j;
    try {
      in >> j;
    } catch (const std::exception& e) {
      return fail(std::string("敌人 JSON 解析失败: ") + e.what());
    }

    enemies_.clear();
    for (const auto& item : j) {
      EnemyDef def;
      def.id = item.value("id", "");
      def.name = item.value("name", "");
      def.max_hp = item.value("max_hp", 1);

      for (const auto& r : item.value("rules", nlohmann::json::array())) {
        IntentRule rule;

        const auto& when = r.value("when", nlohmann::json::object());
        rule.condition.kind = ParseConditionKind(when.value("kind", "always"));
        rule.condition.value = when.value("value", 0);

        const auto& intent = r.value("intent", nlohmann::json::object());
        rule.intent.kind = intent.value("kind", "");
        rule.intent.damage = intent.value("damage", 0);
        rule.intent.hits = intent.value("hits", 1);
        rule.intent.block = intent.value("block", 0);
        rule.intent.status = intent.value("status", "");
        rule.intent.stacks = intent.value("stacks", 0);
        rule.intent.target_player = intent.value("target_player", kNoPlayer);
        rule.intent.label = intent.value("label", "");

        def.rules.push_back(std::move(rule));
      }

      enemies_[def.id] = std::move(def);
    }
  }

  // 2. 遭遇定义。
  {
    std::ifstream in(encounters_path);
    if (!in.is_open()) return fail("无法打开遭遇文件: " + encounters_path);

    nlohmann::json j;
    try {
      in >> j;
    } catch (const std::exception& e) {
      return fail(std::string("遭遇 JSON 解析失败: ") + e.what());
    }

    encounters_.clear();
    for (const auto& item : j) {
      EncounterDef enc;
      enc.id = item.value("id", "");
      enc.name = item.value("name", "");
      enc.enemies = item.value("enemies", std::vector<std::string>{});
      enc.boss = item.value("boss", false);
      enc.tier = item.value("tier", "battle");
      encounters_[enc.id] = std::move(enc);
    }
  }

  return true;
}

const EnemyDef* ContentDatabase::Enemy(const std::string& id) const {
  auto it = enemies_.find(id);
  return it == enemies_.end() ? nullptr : &it->second;
}

const EncounterDef* ContentDatabase::Encounter(const EncounterId& id) const {
  auto it = encounters_.find(id);
  return it == encounters_.end() ? nullptr : &it->second;
}

std::vector<std::string> ContentDatabase::EncounterIds(
    const std::string& tier) const {
  std::vector<std::string> ids;
  for (const auto& kv : encounters_) {
    if (kv.second.tier == tier) {
      ids.push_back(kv.first);
    }
  }
  return ids;
}

}  // namespace ccg
