// =============================================================================
// 文件：Classes/battle/BattleManager.h
// 模块：battle（战斗门面）
// 所有者：A
// 消费者：A 的 LocalBattleDriver、D 的 RoomManager、测试
//
// 这是整场战斗唯一的入口。外部只能通过三个方法改状态：
//   StartBattle() 开始
//   PlayCard()    出牌
//   EndTurn()     结束回合
// 其余全部是只读查询。
//
// 为什么所有东西都从这里进：
//   如果允许 UI 直接改 Player.hp，或者网络层直接调 Enemy::TakeDamage，
//   校验和事件就会散落各处，联机时两端行为必然不一致。
//   收敛到一个入口后，"校验 -> 结算 -> 发事件 -> 更新快照"只有一条路径。
//
// 线程：只在 Cocos 主线程使用。网络层把请求投递到主线程后再调用这里。
// =============================================================================
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "battle/BattleLog.h"
#include "battle/Enemy.h"
#include "battle/EnemyAI.h"
#include "battle/GameState.h"
#include "battle/Player.h"
#include "battle/TurnManager.h"
#include "common/Interfaces.h"
#include "common/Rng.h"
#include "common/Types.h"

namespace ccg {

class CardManager;  // B 的卡池，只用来查定义/建牌堆
class DeckManager;  // B 的牌堆，每个玩家一个

// -----------------------------------------------------------------------------
// 开战参数
// -----------------------------------------------------------------------------

// 一名玩家的开局配置。单机时只有一个，联机时两个。
struct PlayerSetup {
  int player_id = 0;
  std::string character;           // 角色 id，用来查 CharacterDef
  int max_hp = 70;
  // 开局当前血量；小于 0 表示用 max_hp（兼容旧配置）。
  int hp = -1;
  int max_energy = kBaseEnergy;
  // 铁壁的专属机制：回合开始是否保留护盾。
  // 由 C/D 从 CharacterDef 复制过来，A 不依赖 cards 模块。
  bool retain_block = false;
  std::vector<CardDefId> deck;     // 初始牌组（会按 seed 洗牌）
  std::vector<RelicDefId> relics;  // 初始遗物
};

// 一个敌人的开局配置。
struct EnemySetup {
  int enemy_id = 0;
  std::string def_id;
  int max_hp = 0;  // 0 表示用 EnemyDef 里的默认值
  // 敌人定义指针，由 C 的内容注册表提供，生命周期长于本场战斗。
  // 为空时 StartBattle 会跳过这个敌人（配置错误，不应发生）。
  const EnemyDef* def = nullptr;
};

// 一场战斗的完整配置。由 C 的 RunManager（单机）或 D 的 RoomManager（联机）构造。
struct BattleConfig {
  uint64_t seed = 0;  // 随机种子，决定洗牌顺序；联机由主机生成
  std::vector<PlayerSetup> players;
  std::vector<EnemySetup> enemies;
};

// -----------------------------------------------------------------------------
// 出牌请求与结果
// -----------------------------------------------------------------------------

struct PlayCardRequest {
  int player_id = kNoPlayer;       // 谁出的牌
  int card_instance_id = kNoCard;  // 手牌实例 id（不是定义 id）
  int target_enemy_id = kNoEnemy;  // 需要敌方目标时填
  int target_player_id = kNoPlayer;  // 需要队友目标时填
  // 客户端看到的状态版本。服务端比对，防止重复/乱序提交。
  // 单机时传 state().seq 即可。
  uint32_t expected_seq = 0;
};

struct PlayCardResult {
  bool ok = false;
  RejectReason reason = RejectReason::kNone;
  std::string message;    // 中文提示，UI 直接 toast
  uint32_t seq = 0;       // 结算后的版本号
};

// -----------------------------------------------------------------------------
// 观察者：战斗过程中把事件和快照推给 UI / 网络层
// -----------------------------------------------------------------------------
class IBattleObserver {
 public:
  virtual ~IBattleObserver() = default;

  // 每产生一条事件调用一次。UI 在这里播放动画、写日志。
  virtual void OnEvent(const BattleEvent& event) = 0;

  // 状态发生变化（一次操作结算完）后调用，参数是完整快照。
  // 联机时 RoomManager 在这里广播 GAME_STATE。
  virtual void OnStateChanged(const GameState& state) = 0;

  // 战斗结束。只会调用一次。
  virtual void OnBattleEnd(BattleResult result) = 0;
};

// -----------------------------------------------------------------------------
// BattleManager
// -----------------------------------------------------------------------------
class BattleManager : public BattleContext {
 public:
  BattleManager();
  ~BattleManager() override;

  // 禁止拷贝：它持有牌堆、敌人等资源，拷贝没有意义且危险。
  BattleManager(const BattleManager&) = delete;
  BattleManager& operator=(const BattleManager&) = delete;

  // 开始战斗。
  //   config   : 玩家/敌人/种子
  //   cards    : 卡池（B 提供），必须非空：建牌堆、查出牌定义都要它
  //   relics   : 遗物服务（C 提供），可以为 nullptr（无遗物）
  //   observer : 事件接收者，可以为 nullptr（纯逻辑测试）
  // 内部流程：建牌堆 -> 抽起手 -> 触发 kBattleStart 遗物 -> 生成初始意图。
  void StartBattle(const BattleConfig& config, CardManager* cards,
                   IRelicService* relics, IBattleObserver* observer);

  // 出牌。这是最复杂的一个方法，顺序固定：
  //   1. 校验（回合/归属/手牌/能量/目标/可打出）
  //   2. 扣能量、移出手牌
  //   3. Card::Apply 结算效果
  //   4. 按卡牌类型进弃牌堆/消耗堆
  //   5. 重算敌人意图
  //   6. 触发 kCardPlayed 遗物
  //   7. 判定胜负
  //   8. seq + 1，推送快照
  // 任何一步校验失败：直接返回，不扣能量、不弃牌、不取随机数、seq 不变。
  PlayCardResult PlayCard(const PlayCardRequest& request);

  // 结束当前玩家回合。返回 false 表示现在不该他结束。
  bool EndTurn(int player_id);

  // 只读查询。UI 每帧可以读 state() 刷新显示。
  // 战斗开始后补挂观察者：UI 场景通常在 StartBattle 之后才创建。
  void SetObserver(IBattleObserver* observer) { observer_ = observer; }

  const GameState& state() const { return state_; }
  const BattleLog& log() const { return log_; }
  bool IsOver() const { return state_.result != BattleResult::kNone; }

  // ---- BattleContext 的实现（供 B 的卡牌效果调用）----
  // 这些方法的注释见 common/Interfaces.h，这里不重复。
  void DealDamageToEnemy(int player_id, int enemy_id, int amount,
                         int times) override;
  void DealDamageToPlayer(int enemy_id, int player_id, int amount,
                          int times) override;
  void GainBlock(int player_id, int amount) override;
  void HealPlayer(int player_id, int amount) override;
  void ApplyStatusToEnemy(int enemy_id, const StatusId& id,
                          int stacks) override;
  void ApplyStatusToPlayer(int player_id, const StatusId& id,
                           int stacks) override;
  int ConsumeStatusFromEnemy(int enemy_id, const StatusId& id) override;
  void DrawCards(int player_id, int count) override;
  void GainEnergy(int player_id, int amount) override;
  int PlayerBlock(int player_id) const override;
  int PlayerStatus(int player_id, const StatusId& id) const override;

 private:
  // TurnManager 负责"谁该行动"，它需要调用下面这些内部动作。
  // 用 friend 而不是把内部方法公开，避免 UI/网络层绕过校验直接调。
  friend class TurnManager;

  // ---- 回合内部动作（只由 TurnManager 调用）----
  void BeginRoundInternal();
  void BeginPlayerTurnInternal(int player_id);
  void EndPlayerTurnInternal(int player_id);
  void BeginEnemyTurnInternal(int enemy_id);

  // 查询存活角色，TurnManager 用来决定下一个是谁。
  int FirstAlivePlayer() const;
  int NextAlivePlayer(int after) const;
  std::vector<int> AliveEnemyIds() const;

  // 校验出牌请求。失败时把原因写进 out_reason。
  // 只读，不产生任何副作用。
  bool ValidatePlay(const PlayCardRequest& request,
                    RejectReason* out_reason) const;

  // 重算所有存活敌人的意图。变化的发 kEnemyIntentChanged。
  // 调用时机：战斗开始、每次操作结算后、敌人行动后、角色死亡后。
  void RefreshIntents();

  // 判定胜负。敌人全灭 -> 胜利；玩家全灭 -> 失败。
  // 结束后把 phase 设为 kBattleEnd 并停止接受操作。
  void CheckBattleEnd();

  // 记录并派发一条事件：写 BattleLog，再通知 observer。
  void Emit(BattleEvent event);

  // 用当前内部状态重建 GameState，并回调 observer->OnStateChanged。
  void PublishState();

  // 生成一份当前状态快照（不改 state_），供 EnemyAI 决策使用。
  GameState BuildSnapshot() const;

  Player* FindPlayer(int player_id);
  Enemy* FindEnemy(int enemy_id);

  // ---- 运行时数据 ----
  std::vector<std::unique_ptr<Player>> players_;
  std::vector<std::unique_ptr<Enemy>> enemies_;
  std::vector<std::unique_ptr<EnemyAI>> ai_;  // 每个敌人一个决策器

  // Enemy 内部持有 EnemyDef 的引用，所以定义必须由 BattleManager 持有，
  // 且用 unique_ptr 保证地址稳定（vector 扩容不会搬走对象）。
  std::vector<std::unique_ptr<EnemyDef>> enemy_defs_;
  // 每个玩家一个牌堆，Player 只持指针，不负责释放。
  std::vector<std::unique_ptr<DeckManager>> decks_;

  TurnManager turns_;  // 依赖 *this，声明在下面也安全
  BattleLog log_;
  GameState state_;
  Rng rng_;

  CardManager* cards_ = nullptr;       // 不拥有，由 B 的 App 层持有
  IRelicService* relics_ = nullptr;    // 不拥有，由 C 的 RunManager/RoomManager 持有
  IBattleObserver* observer_ = nullptr;  // 不拥有

  uint32_t next_event_seq_ = 1;  // 事件序号，从 1 开始
  std::vector<bool> battle_start_done_;  // 每个玩家第一次回合是否已结算战斗开始遗物
};

}  // namespace ccg
