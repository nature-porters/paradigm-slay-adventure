// =============================================================================
// 文件：Classes/common/Interfaces.h
// 模块：common（跨模块接口）
// 所有者：A（BattleContext / IRelicService）、D（INetworkDelegate）
// 消费者：A、B、C、D
//
// 这个文件是四个人的"插座"：每个模块只依赖接口，不依赖对方的实现。
// 为什么必须这样：
//   - B 的卡牌效果不能直接改 Player 的血量，否则伤害公式会出现第二份实现；
//   - A 不能直接调用 C 的遗物代码，否则战斗模块依赖冒险模块；
//   - D 的网络层不能把 socket 细节漏给场景代码。
//
// 这里只有纯虚函数，没有成员变量，所以谁都能 include，不会引入实现依赖。
// =============================================================================
#pragma once

#include <cstdint>
#include <string>

#include "common/Types.h"

namespace ccg {

// 前向声明：只用到引用/指针，不需要完整定义。
// 这样 Interfaces.h 不会反过来 include 一堆业务头文件。
struct GameState;
struct RoomInfo;
struct BattleEvent;

// -----------------------------------------------------------------------------
// 一、BattleContext —— 卡牌效果能对战斗做的事
//
// 谁实现：A 的 BattleManager（它自己继承这个接口）
// 谁调用：B 的 CardEffect（伤害、护盾、上毒、抽牌……）
//
// 为什么要这层接口：
//   如果 Card 直接拿到 Player* 去改 hp，那么"护盾先吸收、虚弱乘 0.75"
//   这套公式就会在每张卡里复制一遍，迟早有人写错。
//   规定所有效果只能走这 12 个方法，公式就只有一份。
// -----------------------------------------------------------------------------
class BattleContext {
 public:
  virtual ~BattleContext() = default;

  // 对敌人造成伤害。
  //   player_id : 伤害来源（用于力量/虚弱加成、日志归属）
  //   enemy_id  : 被打的敌人
  //   amount    : 基础伤害（未加成）
  //   times     : 段数；每段单独和护盾交互，所以 6×3 打 10 盾会掉 8 血
  // 副作用：扣血/扣盾、可能触发死亡、发事件、重算意图。
  virtual void DealDamageToEnemy(int player_id, int enemy_id, int amount,
                                 int times) = 0;

  // 敌人对玩家造成伤害。敌人不吃力量/虚弱，amount 就是最终值。
  virtual void DealDamageToPlayer(int enemy_id, int player_id, int amount,
                                  int times) = 0;

  // 给玩家加护盾（无上限，回合开始清空，铁壁除外）。
  virtual void GainBlock(int player_id, int amount) = 0;

  // 回复生命，不会超过最大生命。
  virtual void HealPlayer(int player_id, int amount) = 0;

  // 给敌人/玩家施加状态。stacks 会累加（中毒 3+2=5）。
  virtual void ApplyStatusToEnemy(int enemy_id, const StatusId& id,
                                  int stacks) = 0;
  virtual void ApplyStatusToPlayer(int player_id, const StatusId& id,
                                   int stacks) = 0;

  // 消耗目标身上某状态的全部层数，返回消耗掉的层数。
  // 毒刃的"引爆"用：先取走 5 层中毒，再按 5×2 造成伤害。
  // 如果没有该状态，返回 0（调用方据此决定要不要造成伤害）。
  virtual int ConsumeStatusFromEnemy(int enemy_id, const StatusId& id) = 0;

  // 抽牌。抽牌堆空会先洗弃牌堆；两堆都空或手牌满时提前停止。
  virtual void DrawCards(int player_id, int count) = 0;

  // 加能量（不设上限，由卡牌自己控制）。
  virtual void GainEnergy(int player_id, int amount) = 0;

  // 查询：玩家当前护盾/某状态层数。卡牌效果做"按护盾加伤害"这类
  // 计算时需要读，但不能写。
  virtual int PlayerBlock(int player_id) const = 0;
  virtual int PlayerStatus(int player_id, const StatusId& id) const = 0;
};

// -----------------------------------------------------------------------------
// 二、IRelicService —— 遗物在战斗时点的回调
//
// 谁实现：C 的 RelicManager
// 谁调用：A 的 BattleManager（在固定的时点）
//
// A 只负责"什么时候触发"，C 负责"哪些遗物触发、按什么顺序、效果是什么"。
// 这样加一个遗物只改 JSON 和 C 的代码，A 的战斗流程不用动。
// -----------------------------------------------------------------------------
class IRelicService {
 public:
  virtual ~IRelicService() = default;

  // trigger  : 当前时点（战斗开始/回合开始/出牌/回合结束……）
  // ctx      : 遗物效果通过它改战斗状态（和卡牌用同一套接口）
  // player_id: 遗物属于谁（联机时两人遗物不同）
  //
  // 调用顺序约定：同一玩家、同一时机，按 priority 降序，
  // 相同 priority 按装备顺序（数组下标）升序。C 负责实现这个排序。
  virtual void OnTrigger(RelicTrigger trigger, BattleContext& ctx,
                         int player_id) = 0;
};

// -----------------------------------------------------------------------------
// 三、IBattleDriver —— 战斗界面的"遥控器"
//
// 谁实现：A 的 LocalBattleDriver（单机）、D 的 RoomManager（联机）
// 谁调用：D 的 BattleScene
//
// 有了它，BattleScene 不需要知道"现在是单机还是联机"：
//   - 单机：SubmitPlayCard 直接调 BattleManager
//   - 联机：SubmitPlayCard 把请求发给主机，等主机回 GAME_STATE
// -----------------------------------------------------------------------------
class IBattleDriver {
 public:
  virtual ~IBattleDriver() = default;

  // 请求打出一张手牌。
  //   card_instance_id : 手牌实例 id（不是卡牌定义 id）
  //   target_enemy_id  : 需要敌方目标时填，否则 -1
  //   target_player_id : 需要队友目标时填，否则 -1
  // 返回 void：成功/失败都通过状态变化和回调体现，
  // 不在这里返回结果，避免单机/联机的返回时机不一致。
  virtual void SubmitPlayCard(int card_instance_id, int target_enemy_id,
                              int target_player_id) = 0;

  // 请求结束当前玩家的回合。
  virtual void SubmitEndTurn() = 0;

  // 当前战斗状态（只读）。UI 每帧可以读它刷新显示。
  virtual const GameState& state() const = 0;

  // 本地玩家现在能不能操作：
  //   自己的回合 + 战斗未结束 + 动画播放完 + 联机时已连接。
  virtual bool CanAct() const = 0;
};

// -----------------------------------------------------------------------------
// 四、INetworkDelegate —— 网络层把消息交给上层
//
// 谁实现：D 的 RoomManager（也可以由测试替身实现）
// 谁调用：D 的 NetworkManager（在主线程 Poll 时回调）
//
// 注意：这些回调都在 Cocos 主线程里执行，可以直接碰 UI 和游戏状态；
// 但不要在回调里再调用 NetworkManager::Poll()。
// -----------------------------------------------------------------------------
class INetworkDelegate {
 public:
  virtual ~INetworkDelegate() = default;

  // 房间成员/准备状态变化（有人加入、退出、改角色、点准备）。
  virtual void OnRoomInfo(const RoomInfo& info) = 0;

  // 收到权威战斗状态。客机直接用它覆盖本地缓存，不做增量合并。
  virtual void OnGameState(const GameState& state) = 0;

  // 战斗结束（胜利/失败），两端都会收到。
  virtual void OnGameOver(BattleResult result) = 0;

  // 自己刚才的操作被主机拒绝。message 是给玩家看的中文提示。
  // seq 是拒绝时主机的状态版本，客户端可据此判断要不要重新拉状态。
  virtual void OnRejected(RejectReason reason, const std::string& message,
                          uint32_t seq) = 0;

  // 网络/协议/房间错误。调用后连接可能已经不可用。
  virtual void OnError(const std::string& message) = 0;
};

}  // namespace ccg
