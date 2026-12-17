// =============================================================================
// 文件：Classes/cards/Character.h
// 模块：cards（角色定义）
// 所有者：B
// 消费者：C 的 RunManager、D 的 CharacterSelectScene、A 的 Player
//
// 角色定义决定三件事：
//   1. 初始血量/能量；
//   2. 初始牌组（10 张）；
//   3. 专属机制（铁壁保留护盾 / 毒刃引爆中毒）。
//
// 为什么放在 cards 而不是 adventure：
//   角色最核心的差异是"初始牌组和卡池"，本质是卡牌数据；
//   冒险流程只是读取它。放这里 C 和 D 都能直接用，不会反向依赖。
// =============================================================================
#pragma once

#include <string>
#include <vector>

#include "common/Types.h"

namespace ccg {

struct CharacterDef {
  std::string id;    // "ironwall"
  std::string name;  // "铁壁"

  // 答辩时直接念的一句话，说明这个角色怎么玩。
  std::string mechanic_text;

  // 立绘路径，相对 Resources/，例如 "characters/portrait_ironwall.png"。
  // 选角色界面和战斗 HUD 用 Sprite::create(def->portrait) 直接加载。
  // JSON 里不写时按 id 拼成 "characters/portrait_<id>.png"。
  std::string portrait;

  int max_hp = 70;
  int max_energy = kBaseEnergy;

  // 专属机制：回合开始是否保留护盾。
  // true  = 铁壁，护盾跨回合累积；
  // false = 其他角色，回合开始清空。
  // A 的 Player::ClearBlock 会读这个字段。
  bool retain_block = false;

  // 初始牌组（10 张，可以有重复 id）。
  std::vector<CardDefId> starting_deck;

  // 初始遗物（通常 1 件）。
  std::vector<RelicDefId> starting_relics;

  // 战后三选一的卡池。只放这个角色能拿到的牌。
  std::vector<CardDefId> card_pool;
};

class CharacterDatabase {
 public:
  // 从 characters.json 加载所有角色。启动时调用一次。
  bool LoadFromJson(const std::string& path, std::string* error);

  // 按 id 查。查不到返回 nullptr。
  const CharacterDef* Get(const CharacterId& id) const;

  // 所有角色 id，角色选择界面用。
  std::vector<CharacterId> ids() const;

 private:
  std::vector<CharacterDef> characters_;
};

}  // namespace ccg
