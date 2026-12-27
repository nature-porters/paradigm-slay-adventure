// =============================================================================
// 文件：Classes/adventure/EventManager.cpp
// 负责人：C
//
// 处理非战斗节点：休息、宝箱、以及数据驱动的文本事件。
// 事件定义在 Resources/data/events.json，加载后按条件/效果结算。
// =============================================================================
#include "adventure/EventManager.h"

#include <algorithm>
#include <fstream>
#include <utility>

#include "adventure/RunManager.h"  // RunState 完整定义
#include "common/Rng.h"

#include <nlohmann_json/json.hpp>

namespace ccg {

namespace {

// 随机给一件玩家还没有的遗物。成功返回遗物 id，全拿过返回空串。
std::string GrantRandomRelic(RunState* run,
                             const std::vector<RelicDefId>& pool) {
  if (run == nullptr) return "";
  Rng rng(run->seed + run->floor);

  std::vector<RelicDefId> available;
  for (const auto& relic : pool) {
    if (std::find(run->relics.begin(), run->relics.end(), relic) ==
        run->relics.end()) {
      available.push_back(relic);
    }
  }
  if (available.empty()) return "";

  rng.Shuffle(available);
  const std::string granted = available.front();
  run->relics.push_back(granted);
  run->equipped_relics.push_back(granted);  // 新获得的遗物默认装备
  return granted;
}

// 回血：不超过上限。
void Heal(RunState* run, int amount) {
  if (run == nullptr || amount <= 0) return;
  run->hp += amount;
  if (run->hp > run->max_hp) run->hp = run->max_hp;
}

EventConditionKind ParseConditionKind(const std::string& s) {
  if (s == "hp_above") return EventConditionKind::kHpAbove;
  if (s == "hp_below") return EventConditionKind::kHpBelow;
  if (s == "gold_above") return EventConditionKind::kGoldAbove;
  if (s == "gold_below") return EventConditionKind::kGoldBelow;
  if (s == "has_relic") return EventConditionKind::kHasRelic;
  if (s == "has_card") return EventConditionKind::kHasCard;
  return EventConditionKind::kAlways;  // 未知按 always 兜底
}

EventEffectKind ParseEffectKind(const std::string& s) {
  if (s == "lose_hp") return EventEffectKind::kLoseHp;
  if (s == "gain_gold") return EventEffectKind::kGainGold;
  if (s == "lose_gold") return EventEffectKind::kLoseGold;
  if (s == "gain_relic") return EventEffectKind::kGainRelic;
  if (s == "gain_card") return EventEffectKind::kGainCard;
  if (s == "remove_card") return EventEffectKind::kRemoveCard;
  if (s == "gain_max_hp") return EventEffectKind::kGainMaxHp;
  return EventEffectKind::kHeal;  // "heal" 与未知都按 heal 兜底
}

}  // namespace

bool EventManager::LoadFromJson(const std::string& path, std::string* error) {
  auto fail = [&](const std::string& msg) {
    if (error != nullptr) *error = msg;
    return false;
  };

  std::ifstream in(path);
  if (!in.is_open()) {
    return fail("无法打开事件文件: " + path);
  }

  nlohmann::json j;
  try {
    in >> j;
  } catch (const std::exception& e) {
    return fail(std::string("事件 JSON 解析失败: ") + e.what());
  }

  if (!j.is_array()) {
    return fail("事件 JSON 根节点必须是数组");
  }

  events_.clear();
  for (const auto& item : j) {
    EventDef ev;
    ev.id = item.value("id", "");
    ev.title = item.value("title", "");
    ev.body = item.value("body", "");
    if (item.contains("options") && item["options"].is_array()) {
      for (const auto& opt : item["options"]) {
        EventOption o;
        o.text = opt.value("text", "");
        o.result = opt.value("result", "");
        if (opt.contains("condition") && opt["condition"].is_object()) {
          const auto& c = opt["condition"];
          o.condition.kind = ParseConditionKind(c.value("kind", "always"));
          o.condition.value = c.value("value", 0);
          o.condition.relic = c.value("relic", "");
          o.condition.card = c.value("card", "");
        }
        if (opt.contains("effects") && opt["effects"].is_array()) {
          for (const auto& e : opt["effects"]) {
            EventEffect eff;
            eff.kind = ParseEffectKind(e.value("kind", "heal"));
            eff.amount = e.value("amount", 0);
            eff.card = e.value("card", "");
            o.effects.push_back(eff);
          }
        }
        ev.options.push_back(o);
      }
    }
    events_.push_back(ev);
  }

  return true;
}

const EventDef* EventManager::Get(const std::string& id) const {
  for (const auto& ev : events_) {
    if (ev.id == id) return &ev;
  }
  return nullptr;
}

const EventDef* EventManager::PickRandom(const RunState& run) const {
  if (events_.empty()) return nullptr;
  Rng rng(run.seed + run.floor);
  const int idx = rng.Range(0, static_cast<int>(events_.size()) - 1);
  return &events_[idx];
}

void EventManager::SetRelicPool(std::vector<RelicDefId> pool) {
  relic_pool_ = std::move(pool);
}

EventOutcome EventManager::ResolveRest(RunState* run, int choice) {
  if (run == nullptr) return EventOutcome::kNone;

  if (choice == 0) {
    // 回 30% 最大生命，向上取整。
    const int heal = (run->max_hp * 30 + 99) / 100;
    Heal(run, heal);
    return EventOutcome::kHealed;
  }

  // choice == 1：删牌。具体删哪张由 RunManager::RestRemoveCard 指定。
  return run->deck.empty() ? EventOutcome::kNothing : EventOutcome::kRemovedCard;
}

EventOutcome EventManager::ResolveTreasure(RunState* run) {
  if (run == nullptr) return EventOutcome::kNone;
  return GrantRandomRelic(run, relic_pool_).empty() ? EventOutcome::kNothing
                                                   : EventOutcome::kGainedRelic;
}

bool EventManager::IsEligible(const RunState& run,
                              const EventOption& option) const {
  switch (option.condition.kind) {
    case EventConditionKind::kHpAbove:
      return run.hp >= option.condition.value;
    case EventConditionKind::kHpBelow:
      return run.hp < option.condition.value;
    case EventConditionKind::kGoldAbove:
      return run.gold >= option.condition.value;
    case EventConditionKind::kGoldBelow:
      return run.gold < option.condition.value;
    case EventConditionKind::kHasRelic:
      return std::find(run.relics.begin(), run.relics.end(),
                       option.condition.relic) != run.relics.end();
    case EventConditionKind::kHasCard:
      return std::find(run.deck.begin(), run.deck.end(),
                       option.condition.card) != run.deck.end();
    case EventConditionKind::kAlways:
    default:
      return true;
  }
}

std::vector<int> EventManager::EligibleOptions(const RunState& run,
                                               const EventDef& event) const {
  std::vector<int> idx;
  for (size_t i = 0; i < event.options.size(); ++i) {
    if (IsEligible(run, event.options[i])) {
      idx.push_back(static_cast<int>(i));
    }
  }
  return idx;
}

EventResult EventManager::Resolve(RunState* run, const EventDef& event,
                                  int option_index) {
  EventResult result;
  if (run == nullptr || option_index < 0 ||
      option_index >= static_cast<int>(event.options.size())) {
    return result;
  }

  const EventOption& opt = event.options[option_index];
  result.text = opt.result;

  for (const EventEffect& eff : opt.effects) {
    switch (eff.kind) {
      case EventEffectKind::kHeal:
        Heal(run, eff.amount);
        result.outcome = EventOutcome::kHealed;
        break;
      case EventEffectKind::kLoseHp:
        run->hp -= eff.amount;
        if (run->hp < 1) run->hp = 1;
        break;
      case EventEffectKind::kGainGold:
        run->gold += eff.amount;
        break;
      case EventEffectKind::kLoseGold:
        run->gold -= eff.amount;
        if (run->gold < 0) run->gold = 0;
        break;
      case EventEffectKind::kGainRelic: {
        const std::string relic = GrantRandomRelic(run, relic_pool_);
        if (!relic.empty()) {
          result.outcome = EventOutcome::kGainedRelic;
          result.relic_id = relic;
        }
        break;
      }
      case EventEffectKind::kGainCard:
        run->deck.push_back(eff.card);
        result.outcome = EventOutcome::kGainedCard;
        result.card_id = eff.card;
        break;
      case EventEffectKind::kRemoveCard: {
        auto it = std::find(run->deck.begin(), run->deck.end(), eff.card);
        if (it != run->deck.end()) {
          run->deck.erase(it);
          result.outcome = EventOutcome::kRemovedCard;
          result.card_id = eff.card;
        }
        break;
      }
      case EventEffectKind::kGainMaxHp:
        run->max_hp += eff.amount;
        run->hp += eff.amount;
        break;
    }
  }

  return result;
}

}  // namespace ccg
