// =============================================================================
// 文件：Classes/adventure/RelicManager.cpp
// 负责人：C
//
// 遗物系统：
//   1. 从 relics.json 读定义；
//   2. 给玩家装备遗物；
//   3. 在战斗时点（IRelicService::OnTrigger）按优先级结算效果。
//
// 结算顺序（写死，与 docs/04-C 第 6 节一致）：
//   同一玩家、同一时机，按 priority 降序；相同 priority 按装备顺序升序。
// =============================================================================
#include "adventure/RelicManager.h"

#include <algorithm>
#include <fstream>
#include <utility>

#include <nlohmann_json/json.hpp>

namespace ccg {

namespace {

RelicTrigger ParseTrigger(const std::string& s) {
  if (s == "battle_start") return RelicTrigger::kBattleStart;
  if (s == "turn_start") return RelicTrigger::kTurnStart;
  if (s == "card_played") return RelicTrigger::kCardPlayed;
  if (s == "turn_end") return RelicTrigger::kTurnEnd;
  if (s == "battle_end") return RelicTrigger::kBattleEnd;
  if (s == "damage_taken") return RelicTrigger::kDamageTaken;
  if (s == "enemy_killed") return RelicTrigger::kEnemyKilled;
  return RelicTrigger::kBattleStart;  // 未知按战斗开始兜底
}

}  // namespace

bool RelicManager::LoadFromJson(const std::string& path, std::string* error) {
  std::ifstream in(path);
  if (!in.is_open()) {
    if (error) *error = "无法打开遗物文件: " + path;
    return false;
  }

  nlohmann::json j;
  try {
    in >> j;
  } catch (const std::exception& e) {
    if (error) *error = std::string("遗物 JSON 解析失败: ") + e.what();
    return false;
  }

  defs_.clear();
  for (const auto& item : j) {
    RelicDef def;
    def.id = item.value("id", "");
    def.name = item.value("name", "");
    def.text = item.value("text", "");
    def.trigger = ParseTrigger(item.value("trigger", ""));
    def.every_n = item.value("every_n", 0);
    def.priority = item.value("priority", 0);
    def.target = item.value("target", "");
    def.rarity = ParseRarity(item.value("rarity", "common"));

    for (const auto& e : item.value("effects", nlohmann::json::array())) {
      EffectDef eff;
      eff.kind = e.value("kind", "");
      eff.amount = e.value("amount", 0);
      eff.times = e.value("times", 1);
      eff.target = e.value("target", "");
      eff.status = e.value("status", "");
      eff.stacks = e.value("stacks", 0);
      eff.per_stack = e.value("per_stack", 0);
      def.effects.push_back(eff);
    }
    defs_.push_back(std::move(def));
  }
  return true;
}

void RelicManager::Attach(int player_id, const std::vector<RelicDefId>& relics) {
  std::vector<RelicInstance> instances;
  instances.reserve(relics.size());
  for (const auto& id : relics) {
    RelicInstance inst;
    inst.def_id = id;
    inst.counter = 0;
    instances.push_back(inst);
  }
  players_[player_id] = std::move(instances);
}

void RelicManager::OnTrigger(RelicTrigger trigger, BattleContext& ctx,
                             int player_id) {
  auto it = players_.find(player_id);
  if (it == players_.end()) return;
  std::vector<RelicInstance>& instances = it->second;

  // 1. 收集该时机匹配的遗物（定义 + 装备槽位），按 priority 降序、槽位升序。
  struct Pending {
    const RelicDef* def;
    int slot;
  };
  std::vector<Pending> pending;
  for (int i = 0; i < static_cast<int>(instances.size()); ++i) {
    const RelicDef* def = Get(instances[i].def_id);
    if (def == nullptr || def->trigger != trigger) continue;
    pending.push_back({def, i});
  }
  std::sort(pending.begin(), pending.end(),
            [](const Pending& a, const Pending& b) {
              if (a.def->priority != b.def->priority) {
                return a.def->priority > b.def->priority;
              }
              return a.slot < b.slot;
            });

  // 2. 逐个结算。
  for (const Pending& p : pending) {
    RelicInstance& inst = instances[p.slot];
    const RelicDef& def = *p.def;

    // every_n：每累计 N 次触发一次，满 N 归零。
    if (def.every_n > 0) {
      inst.counter = (inst.counter + 1) % def.every_n;
      if (inst.counter != 0) continue;  // 还没到第 N 次
    }

    // 执行效果（复用 B 的 CardEffect，遗物与卡牌共享一套效果原语）。
    for (const auto& eff : def.effects) {
      auto effect = CardFactory::CreateEffect(eff);
      if (effect == nullptr) continue;

      CardTarget target;
      target.player_id = player_id;  // 第一版遗物都作用在自己
      target.enemy_id = kNoEnemy;
      effect->Execute(ctx, player_id, target);
    }
  }
}

bool RelicManager::Has(int player_id, const RelicDefId& id) const {
  auto it = players_.find(player_id);
  if (it == players_.end()) return false;
  for (const auto& inst : it->second) {
    if (inst.def_id == id) return true;
  }
  return false;
}

int RelicManager::Counter(int player_id, const RelicDefId& id) const {
  auto it = players_.find(player_id);
  if (it == players_.end()) return 0;
  for (const auto& inst : it->second) {
    if (inst.def_id == id) return inst.counter;
  }
  return 0;
}

const RelicDef* RelicManager::Get(const RelicDefId& id) const {
  for (const auto& def : defs_) {
    if (def.id == id) return &def;
  }
  return nullptr;
}

std::vector<RelicDefId> RelicManager::AllIds() const {
  std::vector<RelicDefId> ids;
  for (const auto& def : defs_) ids.push_back(def.id);
  return ids;
}

}  // namespace ccg
