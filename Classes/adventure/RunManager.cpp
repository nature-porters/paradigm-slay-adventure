// =============================================================================
// 文件：Classes/adventure/RunManager.cpp
// 负责人：C
//
// 单机一局（Run）的完整流程：开局 -> 选节点 -> 战斗/休息/宝箱 -> 结算 -> 存档。
// 依赖：B 的 CharacterDatabase（角色定义）、A 的 BattleConfig/BattleResult。
// =============================================================================
#include "adventure/RunManager.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "cards/Character.h"  // CharacterDatabase / CharacterDef 完整定义
#include "common/Rng.h"

#include <nlohmann_json/json.hpp>

namespace ccg {

namespace {

// 数据文件默认路径（相对工作目录）。以后可以改成从配置/启动参数读。
constexpr const char* kMapPath = "Resources/data/maps/chapter1.json";
constexpr const char* kEnemiesPath = "Resources/data/enemies.json";
constexpr const char* kEncountersPath = "Resources/data/encounters.json";
constexpr const char* kRelicsPath = "Resources/data/relics.json";
constexpr const char* kEventsPath = "Resources/data/events.json";
constexpr const char* kChapterId = "chapter1";

// 每关战斗牌堆的余量规则：
//   - 史莱姆/邪教徒：起手抽完后手牌堆 25 张；
//   - 大头地精/颚虫：手牌堆 35 张；
//   - 首领：手牌堆 50 张；
//   - 其他敌人按基础 25 张，每超过 30 点血量 10 点加 2 张；
//   - 补牌按 2 张“打击” + 1 张“防御”的比例补充。
constexpr int kBattleBaseDrawPileSize = 25;
constexpr int kBattleEliteDrawPileSize = 35;
constexpr int kBattleBossDrawPileSize = 50;
constexpr int kBattleDeckHpThreshold = 30;
constexpr int kBattleDeckExtraPerTenHp = 2;

// 从 relics.json 读全部遗物 id（战后遗物奖励池）。
bool LoadRelicIds(const std::string& path, std::vector<RelicDefId>* out) {
  std::ifstream in(path);
  if (!in.is_open()) return false;
  nlohmann::json j;
  try {
    in >> j;
  } catch (const std::exception&) {
    return false;
  }
  out->clear();
  for (const auto& item : j) {
    out->push_back(item.value("id", ""));
  }
  return true;
}

// 从 cards.json / relics.json 读稀有度表（商店定价 + 奖励加权用）。
// 读不到某个文件就跳过，稀有度缺省 common。
void LoadRarityMaps(std::map<CardDefId, Rarity>* card_rarity,
                    std::map<RelicDefId, Rarity>* relic_rarity) {
  {
    std::ifstream in("Resources/data/cards.json");
    if (in.is_open()) {
      nlohmann::json j;
      try {
        in >> j;
      } catch (const std::exception&) {
        return;
      }
      if (j.is_array()) {
        for (const auto& item : j) {
          (*card_rarity)[item.value("id", "")] =
              ParseRarity(item.value("rarity", "common"));
        }
      }
    }
  }
  {
    std::ifstream in("Resources/data/relics.json");
    if (in.is_open()) {
      nlohmann::json j;
      try {
        in >> j;
      } catch (const std::exception&) {
        return;
      }
      if (j.is_array()) {
        for (const auto& item : j) {
          (*relic_rarity)[item.value("id", "")] =
              ParseRarity(item.value("rarity", "common"));
        }
      }
    }
  }
}

// 卡牌的直接伤害合计（amount × times），用于保证每关初始手牌堆
// 的总伤害足够打败本轮敌人。
int CardDamagePotential(const CardDefId& id) {
  static const std::map<CardDefId, int> damage_table = [] {
    std::map<CardDefId, int> table;
    std::ifstream in("Resources/data/cards.json");
    if (!in.is_open()) {
      return table;
    }
    nlohmann::json j;
    try {
      in >> j;
    } catch (const std::exception&) {
      return table;
    }
    if (!j.is_array()) {
      return table;
    }
    for (const auto& item : j) {
      int total = 0;
      if (item.contains("effects") && item["effects"].is_array()) {
        for (const auto& effect : item["effects"]) {
          if (effect.value("kind", "") == "damage") {
            total += effect.value("amount", 0) * effect.value("times", 1);
          }
        }
      }
      table[item.value("id", "")] = total;
    }
    return table;
  }();
  const auto it = damage_table.find(id);
  return it == damage_table.end() ? 0 : it->second;
}

}  // namespace

RunManager::RunManager(const CharacterDatabase& characters)
    : characters_(characters) {}

bool RunManager::StartNewRun(const CharacterId& character, uint64_t seed,
                             std::string* error, bool random_map) {
  auto fail = [&](const std::string& msg) {
    if (error != nullptr) *error = msg;
    return false;
  };

  const CharacterDef* def = characters_.Get(character);
  if (def == nullptr) {
    return fail("未知角色: " + character);
  }

  // 1. 地图：随机地图模式按 seed 生成；否则优先读 chapter1.json，读不到再兜底。
  if (random_map) {
    map_.Generate(seed);
  } else {
    std::string map_err;
    if (!map_.LoadFromJson(kMapPath, &map_err)) {
      map_.Generate(seed);
    }
  }

  // 2. 内容注册表（敌人 + 遭遇）+ 遗物池（奖励抽取用）。
  std::string content_err;
  if (!content_.Load(kEnemiesPath, kEncountersPath, &content_err)) {
    return fail("加载内容注册表失败: " + content_err);
  }
  std::vector<RelicDefId> all_relics;
  if (!LoadRelicIds(kRelicsPath, &all_relics)) {
    return fail(std::string("加载遗物失败: ") + kRelicsPath);
  }

  // 3. 初始化一局状态。
  run_ = RunState{};
  run_.seed = seed;
  run_.character = character;
  run_.hp = def->max_hp;
  run_.max_hp = def->max_hp;
  run_.max_energy = def->max_energy;
  run_.gold = kStartingGold;
  run_.deck = def->starting_deck;
  run_.relics = def->starting_relics;
  run_.equipped_relics = def->starting_relics;  // 开局初始遗物默认装备
  run_.map_id = random_map ? "random" : kChapterId;
  run_.current_node = map_.start_node();
  run_.floor = 0;
  run_.finished = false;
  run_.victory = false;

  // 4. 奖励池：卡池来自角色，遗物池来自全部遗物。
  rewards_.SetCardPool(def->card_pool);
  rewards_.SetRelicPool(all_relics);
  // 非战斗节点（休息/宝箱/事件）也需要遗物池。
  events_.SetRelicPool(all_relics);
  // 数据驱动事件：从 events.json 加载事件定义（缺文件不致命，事件节点走兜底）。
  std::string events_err;
  events_.LoadFromJson(kEventsPath, &events_err);
  // 商店与奖励共用同一套卡池/遗物池。
  shop_.SetCardPool(def->card_pool);
  shop_.SetRelicPool(all_relics);

  // 稀有度表：商店定价 + 奖励加权抽取。
  std::map<CardDefId, Rarity> card_rarity;
  std::map<RelicDefId, Rarity> relic_rarity;
  LoadRarityMaps(&card_rarity, &relic_rarity);
  rewards_.SetCardRarity(card_rarity);
  rewards_.SetRelicRarity(relic_rarity);
  shop_.SetCardRarity(card_rarity);
  shop_.SetRelicRarity(relic_rarity);

  return true;
}

std::vector<int> RunManager::ReachableNodes() const {
  return map_.Reachable(run_.current_node);
}

bool RunManager::EnterNode(int node_id, std::string* error) {
  auto fail = [&](const std::string& msg) {
    if (error != nullptr) *error = msg;
    return false;
  };

  if (run_.finished) return fail("本局已经结束");
  if (map_.Get(node_id) == nullptr) {
    return fail("节点不存在: " + std::to_string(node_id));
  }
  if (!map_.CanMove(run_.current_node, node_id)) {
    return fail("节点不可达: " + std::to_string(node_id));
  }

  run_.current_node = node_id;
  ++run_.floor;
  run_.visited.push_back(node_id);
  map_.MarkVisited(node_id);
  return true;
}

void RunManager::AbortNode() {
  if (run_.finished || run_.visited.empty()) {
    return;
  }

  const int current = run_.current_node;

  // 上一个节点：visited 里倒数第二个；只进过一个节点时回到起点。
  const int prev = (run_.visited.size() >= 2)
                       ? run_.visited[run_.visited.size() - 2]
                       : map_.start_node();

  run_.current_node = prev;
  if (run_.floor > 0) {
    --run_.floor;
  }
  run_.visited.pop_back();
  map_.UnmarkVisited(current);
}

NodeType RunManager::current_node_type() const {
  const MapNode* node = map_.Get(run_.current_node);
  if (node == nullptr) return NodeType::kBattle;
  return node->type;
}

BattleConfig RunManager::MakeBattleConfig() const {
  BattleConfig config;
  config.seed = run_.seed;

  PlayerSetup player;
  player.player_id = 0;
  player.character = run_.character;
  player.max_hp = run_.max_hp;
  player.hp = run_.hp;
  player.max_energy = run_.max_energy;
  player.deck = run_.deck;
  player.relics = run_.equipped_relics;  // 只有已装备的遗物进战斗
  const CharacterDef* char_def = characters_.Get(run_.character);
  player.retain_block = (char_def != nullptr) ? char_def->retain_block : false;
  config.players.push_back(player);

  const MapNode* node = map_.Get(run_.current_node);
  if (node != nullptr) {
    // 节点没写死遭遇时，按难度随机抽一个（确定性：seed + floor）。
    std::string encounter_id = node->encounter;
    if (encounter_id.empty()) {
      const char* tier = (node->type == NodeType::kElite) ? "elite"
                       : (node->type == NodeType::kBoss) ? "boss"
                       : "battle";
      const std::vector<std::string> ids = content_.EncounterIds(tier);
      if (!ids.empty()) {
        Rng rng(run_.seed + run_.floor);
        encounter_id = ids[rng.Range(0, static_cast<int>(ids.size()) - 1)];
      }
    }

    const EncounterDef* enc = content_.Encounter(encounter_id);
    if (enc != nullptr) {
      int enemy_id = 0;
      for (const auto& def_id : enc->enemies) {
        const EnemyDef* def = content_.Enemy(def_id);
        if (def == nullptr) continue;  // 配置错误，跳过这个敌人
        EnemySetup enemy;
        enemy.enemy_id = enemy_id++;
        enemy.def_id = def_id;
        enemy.max_hp = 0;  // 0 表示用 EnemyDef 里的默认血量
        enemy.def = def;
        config.enemies.push_back(enemy);
      }
    }
  }

  // 每关初始手牌堆要留出余量：
  //   - 起手抽 5 张后，手牌堆至少 20 张；
  //   - 敌人总血量较高时，每超过 30 点 10 点再增加 2 张；
  //   - 补牌按 2 张“打击” + 1 张“防御”的比例，保证既有伤害也能撑过抽牌轮次。
  // 这些补牌只进入本场战斗的牌堆，不写回整局牌组。
  if (!config.players.empty()) {
    int total_enemy_hp = 0;
    for (const auto& enemy : config.enemies) {
      if (enemy.def == nullptr) {
        continue;
      }
      total_enemy_hp += enemy.max_hp > 0 ? enemy.max_hp : enemy.def->max_hp;
    }

    if (total_enemy_hp > 0) {
      // 按敌人类型决定初始手牌堆数量。
      int target_draw_pile = kBattleBaseDrawPileSize;
      bool has_boss = false;
      bool has_elite = false;
      bool has_basic = false;
      for (const auto& enemy : config.enemies) {
        if (enemy.def == nullptr) {
          continue;
        }
        const std::string& id = enemy.def->id;
        if (id == "slime_boss") {
          has_boss = true;
        } else if (id == "gremlin_nob" || id == "jaw_worm") {
          has_elite = true;
        } else if (id == "slime" || id == "cultist") {
          has_basic = true;
        }
      }

      if (has_boss) {
        target_draw_pile = kBattleBossDrawPileSize;
      } else if (has_elite) {
        target_draw_pile = kBattleEliteDrawPileSize;
      } else if (has_basic) {
        target_draw_pile = kBattleBaseDrawPileSize;
      } else if (total_enemy_hp > kBattleDeckHpThreshold) {
        target_draw_pile +=
            ((total_enemy_hp - kBattleDeckHpThreshold) / 10) *
            kBattleDeckExtraPerTenHp;
      }

      const int target_deck_size = kStartingHand + target_draw_pile;

      int filler_index = 0;
      while (static_cast<int>(config.players[0].deck.size()) <
             target_deck_size) {
        // 2 张打击 + 1 张防御循环补充。
        if (filler_index % 3 == 2) {
          config.players[0].deck.push_back("defend");
        } else {
          config.players[0].deck.push_back("strike");
        }
        ++filler_index;
      }

      // 兜底：即使牌堆已经够大，直接伤害仍要至少覆盖敌人总血量。
      int total_damage = 0;
      for (const auto& card : config.players[0].deck) {
        total_damage += CardDamagePotential(card);
      }
      const int strike_damage = CardDamagePotential("strike");
      while (strike_damage > 0 && total_damage < total_enemy_hp) {
        config.players[0].deck.push_back("strike");
        total_damage += strike_damage;
      }


    }
  }

  return config;
}

void RunManager::ApplyBattleResult(BattleResult result, int remaining_hp) {
  run_.hp = remaining_hp;
  if (run_.hp < 0) run_.hp = 0;
  if (run_.hp > run_.max_hp) run_.hp = run_.max_hp;

  if (result == BattleResult::kVictory) {
    // 战斗胜利掉落金币：普通 / 精英 / Boss 依次递增。
    switch (current_node_type()) {
      case NodeType::kElite:
        run_.gold += kEliteGoldReward;
        break;
      case NodeType::kBoss:
        run_.gold += kBossGoldReward;
        break;
      default:
        run_.gold += kBattleGoldReward;
        break;
    }
    // 打赢 Boss 才算通关。
    if (current_node_type() == NodeType::kBoss) {
      run_.finished = true;
      run_.victory = true;
    }
  } else if (result == BattleResult::kDefeat) {
    run_.finished = true;
    run_.victory = false;
  }
}

void RunManager::ApplyCardReward(const CardDefId& card) {
  rewards_.ApplyCardChoice(&run_, card);
}

void RunManager::ApplyRelicReward(const RelicDefId& relic) {
  rewards_.ApplyRelicChoice(&run_, relic);
}

bool RunManager::EquipRelic(const RelicDefId& relic) {
  // 只能装备「已拥有」的遗物。
  if (std::find(run_.relics.begin(), run_.relics.end(), relic) ==
      run_.relics.end()) {
    return false;
  }
  if (IsRelicEquipped(relic)) return false;
  run_.equipped_relics.push_back(relic);
  return true;
}

bool RunManager::UnequipRelic(const RelicDefId& relic) {
  auto it = std::find(run_.equipped_relics.begin(), run_.equipped_relics.end(),
                      relic);
  if (it == run_.equipped_relics.end()) return false;
  run_.equipped_relics.erase(it);
  return true;
}

bool RunManager::IsRelicEquipped(const RelicDefId& relic) const {
  return std::find(run_.equipped_relics.begin(), run_.equipped_relics.end(),
                   relic) != run_.equipped_relics.end();
}

std::vector<CardDefId> RunManager::RollCardChoices(int count) {
  return rewards_.RollCardChoices(run_, count);
}

std::vector<RelicDefId> RunManager::RollRelicChoices(int count) {
  return rewards_.RollRelicChoices(run_, count);
}

void RunManager::RestHeal(int amount) {
  run_.hp += amount;
  if (run_.hp > run_.max_hp) run_.hp = run_.max_hp;
}

bool RunManager::RestRemoveCard(const CardDefId& card) {
  return rewards_.RemoveCard(&run_, card);
}

ShopStock RunManager::RollShopStock() {
  return shop_.RollStock(run_);
}

bool RunManager::BuyShopCard(const CardDefId& card) {
  return shop_.BuyCard(&run_, card);
}

bool RunManager::BuyShopRelic(const RelicDefId& relic) {
  return shop_.BuyRelic(&run_, relic);
}

EventOutcome RunManager::ResolveRest(int choice) {
  return events_.ResolveRest(&run_, choice);
}

EventOutcome RunManager::ResolveTreasure() {
  return events_.ResolveTreasure(&run_);
}

const EventDef* RunManager::CurrentEvent() const {
  const MapNode* node = map_.Get(run_.current_node);
  if (node == nullptr || node->type != NodeType::kEvent) {
    return nullptr;
  }
  // 节点没写死具体事件（event 为空）时，从事件池随机抽一个。
  if (node->event.empty()) {
    return events_.PickRandom(run_);
  }
  return events_.Get(node->event);
}

std::vector<int> RunManager::CurrentEventOptions() const {
  const EventDef* ev = CurrentEvent();
  if (ev == nullptr) return {};
  return events_.EligibleOptions(run_, *ev);
}

EventResult RunManager::ApplyCurrentEvent(int option_index) {
  const EventDef* ev = CurrentEvent();
  if (ev == nullptr) return EventResult{};
  return events_.Resolve(&run_, *ev, option_index);
}

std::string RunManager::ResolveEvent(int event_id, int choice) {
  // 兼容旧接口：event_id 当作 events.json 数组下标，choice 当作选项下标。
  const auto& evs = events_.events();
  if (event_id < 0 || event_id >= static_cast<int>(evs.size())) {
    return "";
  }
  return events_.Resolve(&run_, evs[event_id], choice).text;
}

bool RunManager::Save(const std::string& path) const {
  nlohmann::json j;
  j["version"] = 2;
  j["seed"] = run_.seed;
  j["character"] = run_.character;
  j["hp"] = run_.hp;
  j["max_hp"] = run_.max_hp;
  j["max_energy"] = run_.max_energy;
  j["gold"] = run_.gold;
  j["deck"] = run_.deck;
  j["relics"] = run_.relics;
  j["equipped_relics"] = run_.equipped_relics;
  j["map_id"] = run_.map_id;
  j["current_node"] = run_.current_node;
  j["visited"] = run_.visited;
  j["floor"] = run_.floor;
  j["finished"] = run_.finished;
  j["victory"] = run_.victory;

  std::ofstream out(std::filesystem::u8path(path));
  if (!out.is_open()) return false;
  out << j.dump(2);
  return !out.fail();
}

bool RunManager::Load(const std::string& path) {
  std::ifstream in(std::filesystem::u8path(path));
  if (!in.is_open()) return false;

  nlohmann::json j;
  try {
    in >> j;
  } catch (const std::exception&) {
    return false;
  }

  run_ = RunState{};
  run_.seed = j.value("seed", uint64_t{0});
  run_.character = j.value("character", std::string{});
  run_.hp = j.value("hp", 1);
  run_.max_hp = j.value("max_hp", 1);
  run_.max_energy = j.value("max_energy", kBaseEnergy);
  run_.gold = j.value("gold", kStartingGold);
  run_.deck = j.value("deck", std::vector<CardDefId>{});
  run_.relics = j.value("relics", std::vector<RelicDefId>{});
  // 旧存档没有 equipped_relics 字段，默认全部装备。
  run_.equipped_relics = j.value("equipped_relics", run_.relics);
  run_.map_id = j.value("map_id", std::string{});
  run_.current_node = j.value("current_node", 0);
  run_.visited = j.value("visited", std::vector<int>{});
  run_.floor = j.value("floor", 0);
  run_.finished = j.value("finished", false);
  run_.victory = j.value("victory", false);

  // 校验角色仍然存在；旧档/手改档不能把坏角色带进游戏。
  const CharacterDef* def = characters_.Get(run_.character);
  if (def == nullptr) {
    return false;
  }
  if (run_.max_hp <= 0) {
    run_.max_hp = def->max_hp;
  }
  run_.hp = std::max(0, std::min(run_.hp, run_.max_hp));

  // 读档时也要加载敌人/遭遇表，否则“继续游戏”后进战斗会找不到敌人定义。
  std::string content_err;
  if (!content_.Load(kEnemiesPath, kEncountersPath, &content_err)) {
    return false;
  }

  // 恢复奖励/事件/商店的候选池（与 StartNewRun 一致），否则“继续游戏”后
  // 战后奖励、宝箱、商店都会抽不到东西。
  rewards_.SetCardPool(def->card_pool);
  shop_.SetCardPool(def->card_pool);
  std::vector<RelicDefId> all_relics;
  if (!LoadRelicIds(kRelicsPath, &all_relics)) {
    return false;
  }
  rewards_.SetRelicPool(all_relics);
  events_.SetRelicPool(all_relics);
  shop_.SetRelicPool(all_relics);
  // 读档也要加载事件定义，否则“继续游戏”后事件节点没有内容。
  std::string events_err;
  events_.LoadFromJson(kEventsPath, &events_err);
  // 读档恢复稀有度表。
  std::map<CardDefId, Rarity> card_rarity;
  std::map<RelicDefId, Rarity> relic_rarity;
  LoadRarityMaps(&card_rarity, &relic_rarity);
  rewards_.SetCardRarity(card_rarity);
  rewards_.SetRelicRarity(relic_rarity);
  shop_.SetCardRarity(card_rarity);
  shop_.SetRelicRarity(relic_rarity);

  // 重新加载地图并恢复 visited 标记。随机地图用 seed 重建。
  if (run_.map_id == "random") {
    map_.Generate(run_.seed);
  } else {
    std::string map_err;
    if (!map_.LoadFromJson(kMapPath, &map_err)) {
      map_.Generate(run_.seed);
    }
  }
  for (int id : run_.visited) {
    map_.MarkVisited(id);
  }
  return true;
}

}  // namespace ccg
