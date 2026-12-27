// =============================================================================
// 文件：Classes/common/Types.h
// 模块：common（公共类型）
// 所有者：A（战斗系统）
// 消费者：全员
//
// 这个文件只放"到处都要用、但不依赖其他模块"的东西：
//   1. 各种 ID 的类型别名
//   2. 规则常量（抽几张、手牌上限、能量）
//   3. 跨模块共享的枚举（阶段、卡牌类型、目标、拒绝原因……）
//
// 为什么单独一个文件：
//   如果这些枚举散落在各模块头文件里，B 想用 CardType 就得 include A 的
//   BattleManager.h，会形成"卡牌依赖战斗"的反向依赖。集中到这里，
//   所有人只依赖 common，不会互相牵连。
//
// 注意：这里只放"类型和常量"，不放任何类，也不 include 任何业务头文件。
// =============================================================================
#pragma once

#include <cstdint>
#include <string>

namespace ccg {

// -----------------------------------------------------------------------------
// 一、ID 类型
//
// 全部用 int32_t 的别名，而不是裸 int。好处是函数签名能看出参数含义：
//   PlayCard(PlayerId, CardInstanceId, EnemyId)
// 比
//   PlayCard(int, int, int)
// 难写错。编译器不会帮你检查"传反了"，但读代码的人能看出来。
// -----------------------------------------------------------------------------
using PlayerId = int32_t;        // 玩家编号：0 = 主机/单人，1 = 客机
using EnemyId = int32_t;         // 敌人编号：同一场战斗内唯一，从 0 开始
using CardInstanceId = int32_t;  // 卡牌实例编号：同一场战斗内唯一，从 1 开始
using CardDefId = std::string;   // 卡牌定义 id，对应 cards.json 里的 "id"
using CharacterId = std::string; // 角色 id："ironwall" / "poisonblade"
using StatusId = std::string;    // 状态 id："poison" / "strength" / "weak"
using RelicDefId = std::string;  // 遗物定义 id，对应 relics.json
using EncounterId = std::string; // 遭遇 id，对应 encounters.json

// "没有"的哨兵值。用 -1 而不是 0，因为 0 是合法的玩家/敌人编号。
inline constexpr PlayerId kNoPlayer = -1;
inline constexpr EnemyId kNoEnemy = -1;
inline constexpr CardInstanceId kNoCard = 0;

// -----------------------------------------------------------------------------
// 二、规则常量
//
// 所有数值只在这里写一次。结算代码里禁止出现魔法数字（比如直接写 5 张）。
// 改平衡时只改这里，或者改成从 JSON 读。
// -----------------------------------------------------------------------------
inline constexpr int kMaxPlayers = 2;      // 最多两名玩家（联机上限）
inline constexpr int kHandLimit = 10;      // 手牌上限，超过就停止抽牌
inline constexpr int kDrawPerTurn = 5;     // 每名玩家每回合抽几张
inline constexpr int kStartingHand = 5;    // 战斗开始的起手牌数
inline constexpr int kBaseEnergy = 3;      // 默认每回合能量
inline constexpr int kPoisonDecayPerTurn = 1;  // 中毒每回合结束衰减几层

// 金币与商店。休息节点可进入商店，用金币购买卡牌/遗物。
inline constexpr int kStartingGold = 100;     // 开局金币
inline constexpr int kBattleGoldReward = 10;  // 普通战斗胜利掉落金币
inline constexpr int kEliteGoldReward = 25;   // 精英战斗胜利掉落金币
inline constexpr int kBossGoldReward = 50;    // Boss 战斗胜利掉落金币
inline constexpr int kShopCardCount = 3;      // 商店每次刷新几张卡牌
inline constexpr int kShopRelicCount = 1;     // 商店每次刷新几件遗物
inline constexpr int kShopCardPrice = 30;     // 商店卡牌单价（旧，普通价）
inline constexpr int kShopRelicPrice = 100;   // 商店遗物单价（旧，普通价）

// 稀有度分档价格（商店）。
inline constexpr int kShopCardPriceCommon   = 30;
inline constexpr int kShopCardPriceUncommon = 45;
inline constexpr int kShopCardPriceRare     = 60;
inline constexpr int kShopRelicPriceCommon  = 100;
inline constexpr int kShopRelicPriceRare    = 150;
inline constexpr int kShopRelicPriceBoss    = 200;

// 稀有度抽取权重（越高越容易抽到；稀有度越低权重越高 = 越少见）。
inline constexpr int kCardWeightCommon      = 60;
inline constexpr int kCardWeightUncommon    = 30;
inline constexpr int kCardWeightRare        = 10;
inline constexpr int kRelicWeightCommon     = 60;
inline constexpr int kRelicWeightRare       = 30;
inline constexpr int kRelicWeightBoss       = 10;

// -----------------------------------------------------------------------------
// 三、战斗阶段
//
// 状态机顺序（详见 docs/09-规则裁决.md）：
//   kBattleStart -> kPlayerTurn(0) -> kPlayerTurn(1) -> kEnemyTurn
//                -> kPlayerTurn(0) -> ... -> kBattleEnd
// -----------------------------------------------------------------------------
enum class Phase {
  kBattleStart,  // 初始化中：建牌堆、抽起手、触发战斗开始遗物
  kPlayerTurn,   // 某名玩家行动中，具体是谁看 GameState::active_player
  kEnemyTurn,    // 敌人依次行动中
  kBattleEnd,    // 已分胜负，不再接受任何操作
};

// 战斗结果。kNone 表示"还没结束"，不是"平局"。
enum class BattleResult {
  kNone,
  kVictory,  // 敌人全灭
  kDefeat,   // 玩家全灭
};

// 卡牌类型。只影响展示颜色和"能力牌不进弃牌堆"的规则，
// 不参与伤害计算。
enum class CardType {
  kAttack,  // 攻击牌：通常有伤害
  kSkill,   // 技能牌：护盾、抽牌、上状态
  kPower,   // 能力牌：打出后本场持续，不进入任何牌堆
  kStatus,  // 状态牌：不能打出，占手牌（如"伤口"）
  kCurse,   // 诅咒牌：不能打出，负面效果
};

// 目标类型。UI 根据它决定"点完牌之后要不要再点敌人"。
enum class TargetType {
  kNone,         // 不需要目标（如"抽 2 张牌"）
  kSelf,         // 目标是自己
  kSingleEnemy,  // 需要点一个敌人
  kAllEnemies,   // 全体敌人，不需要点
  kSingleAlly,   // 需要点一个队友（含自己）
  kAllAllies,    // 全体队友
};

// 地图节点类型。
enum class NodeType {
  kBattle,    // 普通战斗
  kElite,     // 精英战斗（更强，奖励更好）
  kRest,      // 休息：回血或删牌
  kTreasure,  // 宝箱：获得遗物
  kEvent,     // 文本事件
  kBoss,      // 首领战
};

// 卡牌/遗物稀有度。common 最常见，boss 遗物最稀有。
enum class Rarity {
  kCommon,    // 普通
  kUncommon,  // 罕见（卡牌用）
  kRare,      // 稀有
  kBoss,      // 首领（遗物专用）
};

// 房间阶段。联机大厅用。
enum class RoomPhase {
  kLobby,     // 选角色、准备
  kInBattle,  // 战斗中
  kResult,    // 已结束，可再来一局
  kClosed,    // 房间已关闭
};

// 遗物触发时机。
//
// 为什么要有这个枚举：
//   遗物效果不是"随时生效"，而是挂在固定的时点上。A 在结算流程里
//   按固定顺序调用 IRelicService::OnTrigger(时机)，C 的 RelicManager
//   收到后决定哪些遗物生效。这样加遗物不用改战斗主循环。
enum class RelicTrigger {
  kBattleStart,   // 战斗初始化完成、抽完起手之后
  kTurnStart,     // 某个角色回合开始、清完护盾之后
  kCardPlayed,    // 每张牌结算完成之后
  kTurnEnd,       // 角色回合结束、中毒结算之前
  kBattleEnd,     // 分出胜负之后
  kDamageTaken,   // 受到伤害之后
  kEnemyKilled,   // 敌人死亡时
};

// 出牌被拒绝的原因。
//
// 这是验收项 R3 的核心：拒绝时不仅要返回原因，还不能有任何副作用
// （不扣能量、不弃牌、不消耗随机数、seq 不变）。
enum class RejectReason {
  kNone = 0,           // 没有错误（成功时用）
  kNotYourTurn,        // 不是你的回合，或战斗阶段不对
  kNotYourCard,        // 这张牌在队友手里
  kCardNotInHand,      // 手牌里找不到这个实例
  kNotEnoughEnergy,    // 能量不足
  kInvalidTarget,      // 目标为空、已死、或类型不符
  kCardUnplayable,     // 状态牌 / 诅咒牌不能打出
  kBattleOver,         // 战斗已经结束
  kStaleSeq,           // 客户端的状态版本落后（联机时）
  kUnknownCard,        // 卡牌定义不存在（内容配错了）
};

// -----------------------------------------------------------------------------
// 稀有度辅助：JSON 字符串解析 + 价格/权重查表
// -----------------------------------------------------------------------------

// "common"/"uncommon"/"rare"/"boss" -> Rarity，未知按 common 兜底。
inline Rarity ParseRarity(const std::string& s) {
  if (s == "uncommon") return Rarity::kUncommon;
  if (s == "rare") return Rarity::kRare;
  if (s == "boss") return Rarity::kBoss;
  return Rarity::kCommon;
}

// 卡牌商店价 / 抽取权重。
inline int CardPriceByRarity(Rarity r) {
  if (r == Rarity::kUncommon) return kShopCardPriceUncommon;
  if (r == Rarity::kRare) return kShopCardPriceRare;
  return kShopCardPriceCommon;
}
inline int CardWeightByRarity(Rarity r) {
  if (r == Rarity::kUncommon) return kCardWeightUncommon;
  if (r == Rarity::kRare) return kCardWeightRare;
  return kCardWeightCommon;
}

// 遗物商店价 / 抽取权重。
inline int RelicPriceByRarity(Rarity r) {
  if (r == Rarity::kRare) return kShopRelicPriceRare;
  if (r == Rarity::kBoss) return kShopRelicPriceBoss;
  return kShopRelicPriceCommon;
}
inline int RelicWeightByRarity(Rarity r) {
  if (r == Rarity::kRare) return kRelicWeightRare;
  if (r == Rarity::kBoss) return kRelicWeightBoss;
  return kRelicWeightCommon;
}

// 把拒绝原因转成中文提示，UI 直接显示在 toast 上。
// 实现放在 src/common/Types.cpp（由 A 写）。
const char* ToString(RejectReason reason);

}  // namespace ccg
