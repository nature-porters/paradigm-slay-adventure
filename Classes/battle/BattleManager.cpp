// =============================================================================
// 文件：Classes/battle/BattleManager.cpp
// 模块：battle（战斗门面）
// 所有者：A
//
// 整场战斗的唯一入口。所有状态变化都必须经过这里，顺序固定：
//   校验 -> 结算 -> 发事件 -> 重建快照 -> 通知观察者
//
// 复杂规则（中毒穿盾、护盾清空时机、遗物触发点）在对应函数里都有说明，
// 统一口径见 docs/09-规则裁决.md。
// =============================================================================
#include "battle/BattleManager.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "battle/StatusEffect.h"
#include "cards/Card.h"
#include "cards/CardManager.h"
#include "cards/Character.h"
#include "cards/DeckManager.h"

namespace ccg {
namespace {

// 计算一张手牌的实际费用：定义费用 + 本场修正，最低 0。
int ActualCost(const Card& card, const CardInstance& instance) {
  const int cost = card.cost() + instance.cost_delta;
  return cost < 0 ? 0 : cost;
}

// 把敌人意图转成快照结构，供 UI 显示。
IntentSnapshot ToSnapshot(const Intent& intent) {
  IntentSnapshot snapshot;
  snapshot.kind = intent.kind;
  snapshot.damage = intent.damage;
  snapshot.hits = intent.hits;
  snapshot.block = intent.block;
  snapshot.status = intent.status;
  snapshot.stacks = intent.stacks;
  snapshot.target_player = intent.target_player;
  snapshot.label = intent.label;
  return snapshot;
}

}  // namespace

BattleManager::BattleManager() : turns_(*this) {}

BattleManager::~BattleManager() = default;

// -----------------------------------------------------------------------------
// 开局
// -----------------------------------------------------------------------------
void BattleManager::StartBattle(const BattleConfig& config, CardManager* cards,
                                IRelicService* relics,
                                IBattleObserver* observer) {
  cards_ = cards;
  relics_ = relics;
  observer_ = observer;

  players_.clear();
  enemies_.clear();
  ai_.clear();
  enemy_defs_.clear();
  decks_.clear();
  log_.Clear();
  state_ = GameState{};
  next_event_seq_ = 1;
  rng_.Reseed(config.seed);

  // 1. 玩家：每人一个牌堆 + 一个 Player。
  for (const PlayerSetup& setup : config.players) {
    CharacterDef character;
    character.id = setup.character;
    character.name = setup.character;
    character.max_hp = setup.max_hp;
    character.max_energy = setup.max_energy;
    character.retain_block = setup.retain_block;

    auto deck = std::make_unique<DeckManager>();
    if (cards_ != nullptr) {
      deck->Init(setup.deck, *cards_, rng_);
    }
    decks_.push_back(std::move(deck));

    auto player =
        std::make_unique<Player>(setup.player_id, character, decks_.back().get());
    if (setup.hp >= 0) {
      player->SetHp(setup.hp);
    }
    for (const RelicDefId& relic : setup.relics) {
      RelicSnapshot snapshot;
      snapshot.def_id = relic;
      snapshot.counter = 0;
      player->relics()->push_back(snapshot);
    }
    players_.push_back(std::move(player));
  }

  // 2. 敌人：拷贝一份 EnemyDef 自己持有。
  //    Enemy 内部存的是 EnemyDef 的引用，所以定义的生命周期必须覆盖整场战斗；
  //    用 unique_ptr 保证即使 vector 扩容，对象地址也不会变。
  for (const EnemySetup& setup : config.enemies) {
    if (setup.def == nullptr) {
      continue;  // 配置缺失，跳过；正常流程不应发生
    }
    auto def = std::make_unique<EnemyDef>(*setup.def);
    if (setup.max_hp > 0) {
      def->max_hp = setup.max_hp;
    }

    auto enemy = std::make_unique<Enemy>(setup.enemy_id, *def);
    auto ai = std::make_unique<EnemyAI>(*def);

    enemy_defs_.push_back(std::move(def));
    enemies_.push_back(std::move(enemy));
    ai_.push_back(std::move(ai));
  }

  state_.seq = 0;
  state_.round = 0;
  state_.phase = Phase::kBattleStart;
  state_.active_player = kNoPlayer;

  BattleEvent started;
  started.kind = EventKind::kBattleStarted;
  started.text = "战斗开始";
  Emit(started);

  battle_start_done_.assign(players_.size(), false);

  // 战斗开始遗物改到每个玩家第一次回合的抽牌后、回合开始遗物前结算，
  // 避免“开局能量”被 BeginPlayerTurn 的 ResetEnergy 覆盖。
  turns_.StartBattle();
  RefreshIntents();
  CheckBattleEnd();

  ++state_.seq;
  PublishState();
}

// -----------------------------------------------------------------------------
// 出牌
// -----------------------------------------------------------------------------
PlayCardResult BattleManager::PlayCard(const PlayCardRequest& request) {
  PlayCardResult result;
  result.seq = state_.seq;

  RejectReason reason = RejectReason::kNone;
  if (!ValidatePlay(request, &reason)) {
    result.ok = false;
    result.reason = reason;
    result.message = ToString(reason);
    return result;
  }

  Player* player = FindPlayer(request.player_id);
  DeckManager* deck = player->deck();

  CardInstance instance;
  deck->FindInHand(request.card_instance_id, &instance);
  const Card* card = cards_->GetPrototype(instance.def_id);
  const int cost = ActualCost(*card, instance);

  // 扣费与移出都不在这里做：先结算效果，再按类型进堆。
  // 这样"能力牌打出后消失"和"消耗牌进消耗堆"能共用同一段逻辑。
  player->SpendEnergy(cost);

  BattleEvent spent;
  spent.kind = EventKind::kEnergySpent;
  spent.source_player = player->id();
  spent.amount = cost;
  spent.text = "消耗 " + std::to_string(cost) + " 点能量";
  Emit(spent);

  BattleEvent played;
  played.kind = EventKind::kCardPlayed;
  played.source_player = player->id();
  played.card_def = card->def_id();
  played.text = "打出 " + card->name();
  Emit(played);

  CardTarget target;
  target.enemy_id = request.target_enemy_id;
  target.player_id = request.target_player_id == kNoPlayer
                         ? player->id()
                         : request.target_player_id;
  card->Apply(*this, player->id(), target);

  if (card->type() == CardType::kPower) {
    // 能力牌：本场持续，不进入任何牌堆。
    deck->RemoveFromHand(instance.instance_id);
  } else if (card->exhausts()) {
    if (deck->Exhaust(instance.instance_id)) {
      BattleEvent exhausted;
      exhausted.kind = EventKind::kCardExhausted;
      exhausted.source_player = player->id();
      exhausted.card_def = card->def_id();
      exhausted.text = card->name() + " 被消耗";
      Emit(exhausted);
    }
  } else {
    if (deck->Discard(instance.instance_id)) {
      BattleEvent discarded;
      discarded.kind = EventKind::kCardDiscarded;
      discarded.source_player = player->id();
      discarded.card_def = card->def_id();
      discarded.text = card->name() + " 进入弃牌堆";
      Emit(discarded);
    }
  }

  RefreshIntents();
  if (relics_ != nullptr) {
    relics_->OnTrigger(RelicTrigger::kCardPlayed, *this, player->id());
  }
  CheckBattleEnd();

  ++state_.seq;
  PublishState();

  result.ok = true;
  result.seq = state_.seq;
  return result;
}

bool BattleManager::EndTurn(int player_id) {
  if (IsOver() || !turns_.IsPlayerTurn(player_id)) {
    return false;
  }

  turns_.EndPlayerTurn(player_id);
  ++state_.seq;
  PublishState();
  return true;
}

// -----------------------------------------------------------------------------
// BattleContext：卡牌与遗物能对战斗做的事
// -----------------------------------------------------------------------------
void BattleManager::DealDamageToEnemy(int player_id, int enemy_id, int amount,
                                      int times) {
  fprintf(stderr, "[BattleManager] DealDamageToEnemy enemy_id=%d\n", enemy_id);  // 临时调试
  Player* player = FindPlayer(player_id);
  Enemy* enemy = FindEnemy(enemy_id);
  if (enemy == nullptr || !enemy->alive()) {
    return;
  }

  const int strength = player == nullptr ? 0 : player->Status("strength");
  const bool weak = player != nullptr && player->Status("weak") > 0;

  for (int hit = 0; hit < times && enemy->alive(); ++hit) {
    // 先算出最终伤害（含力量/虚弱），再交给 Enemy 扣盾扣血。
    // Enemy::TakeDamage 内部会再走一次 ResolveDamage，但传入的是最终值，
    // 力量/虚弱参数为 0，所以结果与预览一致。
    const DamageResult preview =
        ResolveDamage(amount, strength, weak, enemy->block());
    if (preview.final_damage <= 0) {
      continue;
    }
    const DamageResult dealt = enemy->TakeDamage(preview.final_damage, false);

    BattleEvent event;
    event.kind = EventKind::kDamageDealt;
    event.source_player = player_id;
    event.target_enemy = enemy_id;
    event.amount = dealt.final_damage;
    event.blocked = dealt.blocked;
    event.hp_loss = dealt.hp_loss;
    event.text = "对 " + enemy->name() + " 造成 " +
                 std::to_string(dealt.final_damage) + " 点伤害";
    Emit(event);

    if (!enemy->alive()) {
      BattleEvent died;
      died.kind = EventKind::kActorDied;
      died.target_enemy = enemy_id;
      died.text = enemy->name() + " 被击败";
      Emit(died);

      if (relics_ != nullptr) {
        relics_->OnTrigger(RelicTrigger::kEnemyKilled, *this, player_id);
      }
    }
  }

  RefreshIntents();
  CheckBattleEnd();
}

void BattleManager::DealDamageToPlayer(int enemy_id, int player_id, int amount,
                                       int times) {
  Player* player = FindPlayer(player_id);
  if (player == nullptr || !player->alive()) {
    return;
  }

  for (int hit = 0; hit < times && player->alive(); ++hit) {
    const DamageResult dealt = player->TakeDamage(amount, false);

    BattleEvent event;
    event.kind = EventKind::kDamageDealt;
    event.source_enemy = enemy_id;
    event.target_player = player_id;
    event.amount = dealt.final_damage;
    event.blocked = dealt.blocked;
    event.hp_loss = dealt.hp_loss;
    event.text = "玩家 " + std::to_string(player_id) + " 受到 " +
                 std::to_string(dealt.final_damage) + " 点伤害";
    Emit(event);

    if (!player->alive()) {
      BattleEvent died;
      died.kind = EventKind::kActorDied;
      died.target_player = player_id;
      died.text = "玩家 " + std::to_string(player_id) + " 倒下";
      Emit(died);
    }
  }

  CheckBattleEnd();
}

void BattleManager::GainBlock(int player_id, int amount) {
  Player* player = FindPlayer(player_id);
  if (player == nullptr || amount <= 0) {
    return;
  }
  player->GainBlock(amount);

  BattleEvent event;
  event.kind = EventKind::kBlockGained;
  event.target_player = player_id;
  event.amount = amount;
  event.text = "玩家 " + std::to_string(player_id) + " 获得 " +
               std::to_string(amount) + " 点护盾";
  Emit(event);
}

void BattleManager::HealPlayer(int player_id, int amount) {
  Player* player = FindPlayer(player_id);
  if (player == nullptr || amount <= 0) {
    return;
  }

  const int before = player->hp();
  player->Heal(amount);
  const int healed = player->hp() - before;
  if (healed <= 0) {
    return;
  }

  BattleEvent event;
  event.kind = EventKind::kHealed;
  event.target_player = player_id;
  event.amount = healed;
  event.text = "玩家 " + std::to_string(player_id) + " 回复 " +
               std::to_string(healed) + " 点生命";
  Emit(event);
}

void BattleManager::ApplyStatusToEnemy(int enemy_id, const StatusId& id,
                                       int stacks) {
  Enemy* enemy = FindEnemy(enemy_id);
  if (enemy == nullptr || stacks <= 0) {
    return;
  }
  enemy->AddStatus(id, stacks);

  BattleEvent event;
  event.kind = EventKind::kStatusApplied;
  event.target_enemy = enemy_id;
  event.status = id;
  event.amount = stacks;
  event.text = enemy->name() + " 获得 " + std::to_string(stacks) + " 层" + id;
  Emit(event);
}

void BattleManager::ApplyStatusToPlayer(int player_id, const StatusId& id,
                                        int stacks) {
  Player* player = FindPlayer(player_id);
  if (player == nullptr || stacks <= 0) {
    return;
  }
  player->AddStatus(id, stacks);

  BattleEvent event;
  event.kind = EventKind::kStatusApplied;
  event.target_player = player_id;
  event.status = id;
  event.amount = stacks;
  event.text = "玩家 " + std::to_string(player_id) + " 获得 " +
               std::to_string(stacks) + " 层" + id;
  Emit(event);
}

int BattleManager::ConsumeStatusFromEnemy(int enemy_id, const StatusId& id) {
  Enemy* enemy = FindEnemy(enemy_id);
  if (enemy == nullptr) {
    return 0;
  }

  const int stacks = enemy->Status(id);
  if (stacks <= 0) {
    return 0;
  }

  enemy->SetStatus(id, 0);

  BattleEvent event;
  event.kind = EventKind::kStatusRemoved;
  event.target_enemy = enemy_id;
  event.status = id;
  event.amount = stacks;
  event.text = enemy->name() + " 的 " + std::to_string(stacks) + " 层" + id +
               " 被消耗";
  Emit(event);
  return stacks;
}

void BattleManager::DrawCards(int player_id, int count) {
  Player* player = FindPlayer(player_id);
  if (player == nullptr || player->deck() == nullptr || count <= 0) {
    return;
  }
  DeckManager* deck = player->deck();

  // 抽牌堆空、弃牌堆非空时，Draw 内部会先洗牌。
  // 这里提前发一条 kShuffle，让日志能看出"洗牌发生了"。
  if (deck->draw_count() == 0 && deck->discard_count() > 0) {
    const int shuffled = deck->discard_count();
    deck->ShuffleDiscardIntoDraw();

    BattleEvent event;
    event.kind = EventKind::kShuffle;
    event.target_player = player_id;
    event.amount = shuffled;
    event.text = "弃牌堆的 " + std::to_string(shuffled) + " 张牌洗回抽牌堆";
    Emit(event);
  }

  // 记录抽牌前的手牌，抽完后对比，新增的就是这次抽到的。
  std::vector<int> before;
  for (const CardInstance& instance : deck->hand()) {
    before.push_back(instance.instance_id);
  }

  const bool drew_all = deck->Draw(count);

  for (const CardInstance& instance : deck->hand()) {
    const bool is_new =
        std::find(before.begin(), before.end(), instance.instance_id) ==
        before.end();
    if (!is_new) {
      continue;
    }
    BattleEvent event;
    event.kind = EventKind::kCardDrawn;
    event.target_player = player_id;
    event.card_def = instance.def_id;
    event.text = "抽到 " + instance.def_id;
    Emit(event);
  }

  if (!drew_all) {
    BattleEvent event;
    event.kind = EventKind::kDrawFailed;
    event.target_player = player_id;
    event.text = "抽牌中止（牌堆已空或手牌已满）";
    Emit(event);
  }
}

void BattleManager::GainEnergy(int player_id, int amount) {
  Player* player = FindPlayer(player_id);
  if (player == nullptr || amount <= 0) {
    return;
  }
  player->GainEnergy(amount);

  BattleEvent event;
  event.kind = EventKind::kEnergyGained;
  event.target_player = player_id;
  event.amount = amount;
  event.text = "玩家 " + std::to_string(player_id) + " 获得 " +
               std::to_string(amount) + " 点能量";
  Emit(event);
}

int BattleManager::PlayerBlock(int player_id) const {
  for (const auto& player : players_) {
    if (player->id() == player_id) {
      return player->block();
    }
  }
  return 0;
}

int BattleManager::PlayerStatus(int player_id, const StatusId& id) const {
  for (const auto& player : players_) {
    if (player->id() == player_id) {
      return player->Status(id);
    }
  }
  return 0;
}

// -----------------------------------------------------------------------------
// 回合内部动作（TurnManager 通过 friend 调用）
// -----------------------------------------------------------------------------
void BattleManager::BeginRoundInternal() {
  BattleEvent event;
  event.kind = EventKind::kRoundStarted;
  event.text = "第 " + std::to_string(turns_.round()) + " 轮开始";
  Emit(event);
}

void BattleManager::BeginPlayerTurnInternal(int player_id) {
  Player* player = FindPlayer(player_id);
  if (player == nullptr || !player->alive()) {
    return;
  }

  // 顺序固定：清盾 -> 回能 -> 抽牌 -> 回合开始遗物（见 docs/09）。
  const int block_before = player->block();
  if (player->ClearBlock()) {
    BattleEvent cleared;
    cleared.kind = EventKind::kBlockCleared;
    cleared.target_player = player_id;
    cleared.amount = block_before;
    cleared.text = "清空 " + std::to_string(block_before) + " 点护盾";
    Emit(cleared);
  }

  player->ResetEnergy();

  BattleEvent turn_started;
  turn_started.kind = EventKind::kTurnStarted;
  turn_started.source_player = player_id;
  turn_started.text = "玩家 " + std::to_string(player_id) + " 的回合开始";
  Emit(turn_started);

  DrawCards(player_id, kDrawPerTurn);

  // 战斗开始遗物：每个玩家第一次回合抽完起手后触发一次，
  // 此时能量已回满，像铁之心的 +1 能量不会被覆盖。
  if (turns_.round() == 1 && player_id >= 0 &&
      player_id < static_cast<int>(battle_start_done_.size()) &&
      !battle_start_done_[player_id]) {
    battle_start_done_[player_id] = true;
    if (relics_ != nullptr) {
      relics_->OnTrigger(RelicTrigger::kBattleStart, *this, player_id);
    }
  }

  if (relics_ != nullptr) {
    relics_->OnTrigger(RelicTrigger::kTurnStart, *this, player_id);
  }

  RefreshIntents();
}

void BattleManager::EndPlayerTurnInternal(int player_id) {
  Player* player = FindPlayer(player_id);
  if (player == nullptr) {
    return;
  }

  // 1. 弃掉手牌。
  DeckManager* deck = player->deck();
  if (deck != nullptr) {
    const std::vector<CardInstance> hand = deck->hand();
    deck->DiscardHand();
    for (const CardInstance& instance : hand) {
      BattleEvent event;
      event.kind = EventKind::kCardDiscarded;
      event.source_player = player_id;
      event.card_def = instance.def_id;
      event.text = "弃掉 " + instance.def_id;
      Emit(event);
    }
  }

  // 2. 回合结束遗物：在中毒之前结算。
  if (relics_ != nullptr) {
    relics_->OnTrigger(RelicTrigger::kTurnEnd, *this, player_id);
  }

  // 3. 中毒：穿盾扣血。层数 -1 由后面的 DecayStatusesAtTurnEnd 统一处理，
  //    这里再减一次会变成每回合掉两层。
  const int poison = player->Status("poison");
  if (poison > 0) {
    player->TakeDamage(poison, true);
    BattleEvent tick;
    tick.kind = EventKind::kPoisonTicked;
    tick.target_player = player_id;
    tick.amount = poison;
    tick.text = "中毒发作，失去 " + std::to_string(poison) + " 点生命";
    Emit(tick);

    if (!player->alive()) {
      BattleEvent died;
      died.kind = EventKind::kActorDied;
      died.target_player = player_id;
      died.text = "玩家 " + std::to_string(player_id) + " 倒下";
      Emit(died);
    }
  }

  player->DecayStatusesAtTurnEnd();

  BattleEvent ended;
  ended.kind = EventKind::kTurnEnded;
  ended.source_player = player_id;
  ended.text = "玩家 " + std::to_string(player_id) + " 的回合结束";
  Emit(ended);

  CheckBattleEnd();
}

void BattleManager::BeginEnemyTurnInternal(int enemy_id) {
  Enemy* enemy = FindEnemy(enemy_id);
  if (enemy == nullptr || !enemy->alive()) {
    return;
  }

  const int block_before = enemy->block();
  if (enemy->ClearBlock()) {
    BattleEvent cleared;
    cleared.kind = EventKind::kBlockCleared;
    cleared.target_enemy = enemy_id;
    cleared.amount = block_before;
    cleared.text = enemy->name() + " 清空护盾";
    Emit(cleared);
  }

  const Intent intent = enemy->intent();

  // 目标可能在玩家回合内死亡，这里重新选一个存活目标。
  int target = intent.target_player;
  const Player* target_player = FindPlayer(target);
  if (target == kNoPlayer || target_player == nullptr ||
      !target_player->alive()) {
    int best_id = kNoPlayer;
    int best_hp = 0;
    for (const auto& player : players_) {
      if (!player->alive()) {
        continue;
      }
      if (best_id == kNoPlayer || player->hp() < best_hp) {
        best_id = player->id();
        best_hp = player->hp();
      }
    }
    target = best_id;
  }

  BattleEvent acted;
  acted.kind = EventKind::kEnemyActed;
  acted.source_enemy = enemy_id;
  acted.target_player = target;
  acted.text = enemy->name() + "：" + intent.Describe();
  Emit(acted);

  if (target != kNoPlayer && intent.damage > 0) {
    DealDamageToPlayer(enemy_id, target, intent.damage, intent.hits);
  }
  if (IsOver()) {
    return;
  }

  if (intent.block > 0) {
    enemy->GainBlock(intent.block);
    BattleEvent event;
    event.kind = EventKind::kBlockGained;
    event.target_enemy = enemy_id;
    event.amount = intent.block;
    event.text = enemy->name() + " 获得 " + std::to_string(intent.block) +
                 " 点护盾";
    Emit(event);
  }

  if (target != kNoPlayer && !intent.status.empty() && intent.stacks > 0) {
    ApplyStatusToPlayer(target, intent.status, intent.stacks);
  }

  // 敌人自己的中毒在它的回合结束时结算；层数 -1 同样交给 Decay。
  const int poison = enemy->Status("poison");
  if (poison > 0) {
    enemy->TakeDamage(poison, true);
    BattleEvent tick;
    tick.kind = EventKind::kPoisonTicked;
    tick.target_enemy = enemy_id;
    tick.amount = poison;
    tick.text = enemy->name() + " 的中毒发作";
    Emit(tick);

    if (!enemy->alive()) {
      BattleEvent died;
      died.kind = EventKind::kActorDied;
      died.target_enemy = enemy_id;
      died.text = enemy->name() + " 被毒死";
      Emit(died);
    }
  }

  enemy->DecayStatusesAtTurnEnd();

  BattleEvent ended;
  ended.kind = EventKind::kTurnEnded;
  ended.source_enemy = enemy_id;
  ended.text = enemy->name() + " 的回合结束";
  Emit(ended);

  RefreshIntents();
  CheckBattleEnd();
}

// -----------------------------------------------------------------------------
// 校验
// -----------------------------------------------------------------------------
bool BattleManager::ValidatePlay(const PlayCardRequest& request,
                                 RejectReason* out_reason) const {
  const auto fail = [out_reason](RejectReason reason) {
    if (out_reason != nullptr) {
      *out_reason = reason;
    }
    return false;
  };

  if (IsOver()) {
    return fail(RejectReason::kBattleOver);
  }
  if (request.expected_seq != state_.seq) {
    return fail(RejectReason::kStaleSeq);
  }
  if (turns_.phase() != Phase::kPlayerTurn ||
      turns_.active_player() != request.player_id) {
    return fail(RejectReason::kNotYourTurn);
  }

  const Player* player = nullptr;
  for (const auto& candidate : players_) {
    if (candidate->id() == request.player_id) {
      player = candidate.get();
    }
  }
  if (player == nullptr || !player->alive()) {
    return fail(RejectReason::kNotYourTurn);
  }

  CardInstance instance;
  if (!player->deck()->FindInHand(request.card_instance_id, &instance)) {
    // 区分"不在手牌"和"在队友手里"，提示更准确。
    for (const auto& other : players_) {
      if (other->id() == player->id()) {
        continue;
      }
      CardInstance other_instance;
      if (other->deck()->FindInHand(request.card_instance_id,
                                    &other_instance)) {
        return fail(RejectReason::kNotYourCard);
      }
    }
    return fail(RejectReason::kCardNotInHand);
  }

  const Card* card =
      cards_ == nullptr ? nullptr : cards_->GetPrototype(instance.def_id);
  if (card == nullptr) {
    return fail(RejectReason::kUnknownCard);
  }
  if (card->unplayable()) {
    return fail(RejectReason::kCardUnplayable);
  }
  if (player->energy() < ActualCost(*card, instance)) {
    return fail(RejectReason::kNotEnoughEnergy);
  }

  switch (card->target_type()) {
    case TargetType::kSingleEnemy: {
      const Enemy* enemy = nullptr;
      for (const auto& candidate : enemies_) {
        if (candidate->id() == request.target_enemy_id) {
          enemy = candidate.get();
        }
      }
      if (enemy == nullptr || !enemy->alive()) {
        return fail(RejectReason::kInvalidTarget);
      }
      break;
    }
    case TargetType::kSingleAlly: {
      const int target_id = request.target_player_id == kNoPlayer
                                ? request.player_id
                                : request.target_player_id;
      const Player* ally = nullptr;
      for (const auto& candidate : players_) {
        if (candidate->id() == target_id) {
          ally = candidate.get();
        }
      }
      if (ally == nullptr || !ally->alive()) {
        return fail(RejectReason::kInvalidTarget);
      }
      break;
    }
    default:
      break;
  }

  if (out_reason != nullptr) {
    *out_reason = RejectReason::kNone;
  }
  return true;
}

// -----------------------------------------------------------------------------
// 意图与胜负
// -----------------------------------------------------------------------------
void BattleManager::RefreshIntents() {
  if (enemies_.empty()) {
    return;
  }

  // 用一份临时快照做决策，避免读到上一轮的旧数值。
  const GameState snapshot = BuildSnapshot();

  for (std::size_t i = 0; i < enemies_.size(); ++i) {
    Enemy* enemy = enemies_[i].get();
    if (!enemy->alive()) {
      continue;
    }

    const Intent next = ai_[i]->Decide(*enemy, snapshot);
    if (next == enemy->intent()) {
      continue;
    }

    enemy->SetIntent(next);

    BattleEvent event;
    event.kind = EventKind::kEnemyIntentChanged;
    event.target_enemy = enemy->id();
    event.text = enemy->name() + " 的意图变为：" + next.Describe();
    Emit(event);
  }
}

void BattleManager::CheckBattleEnd() {
  if (state_.result != BattleResult::kNone) {
    return;
  }

  bool all_enemies_dead = true;
  for (const auto& enemy : enemies_) {
    if (enemy->alive()) {
      all_enemies_dead = false;
      break;
    }
  }

  bool all_players_dead = true;
  for (const auto& player : players_) {
    if (player->alive()) {
      all_players_dead = false;
      break;
    }
  }

  if (!all_enemies_dead && !all_players_dead) {
    return;
  }

  state_.result =
      all_enemies_dead ? BattleResult::kVictory : BattleResult::kDefeat;
  state_.phase = Phase::kBattleEnd;

  BattleEvent event;
  event.kind = EventKind::kBattleEnded;
  event.text = all_enemies_dead ? "战斗胜利" : "战斗失败";
  Emit(event);

  if (relics_ != nullptr) {
    for (const auto& player : players_) {
      relics_->OnTrigger(RelicTrigger::kBattleEnd, *this, player->id());
    }
  }

  // 战利品袋等“战斗结束回血”遗物会改玩家 HP，先刷新内部快照，
  // 让 OnBattleEnd 回调读到最新血量；这里不通知 OnStateChanged，
  // 避免联机房主在 seq 递增前提前结算，最终状态由外层 PublishState 发送。
  state_ = BuildSnapshot();

  if (observer_ != nullptr) {
    observer_->OnBattleEnd(state_.result);
  }
}

// -----------------------------------------------------------------------------
// 事件与快照
// -----------------------------------------------------------------------------
void BattleManager::Emit(BattleEvent event) {
  event.seq = next_event_seq_++;
  if (event.round == 0) {
    event.round = turns_.round();
  }
  log_.Append(event);
  if (observer_ != nullptr) {
    observer_->OnEvent(event);
  }
}

void BattleManager::PublishState() {
  state_ = BuildSnapshot();
  if (observer_ != nullptr) {
    observer_->OnStateChanged(state_);
  }
}

GameState BattleManager::BuildSnapshot() const {
  GameState snapshot;
  snapshot.seq = state_.seq;
  snapshot.round = turns_.round();
  snapshot.active_player = turns_.active_player();
  snapshot.result = state_.result;
  snapshot.phase =
      state_.result == BattleResult::kNone ? turns_.phase() : Phase::kBattleEnd;

  for (const auto& player : players_) {
    PlayerSnapshot info;
    info.player_id = player->id();
    info.character = player->character();
    info.hp = player->hp();
    info.max_hp = player->max_hp();
    info.block = player->block();
    info.energy = player->energy();
    info.max_energy = player->max_energy();
    info.alive = player->alive();
    info.ready = true;
    info.connected = true;

    const DeckManager* deck = player->deck();
    if (deck != nullptr) {
      info.draw_count = deck->draw_count();
      info.discard_count = deck->discard_count();
      info.exhaust_count = deck->exhaust_count();

      const auto make_card = [this](const CardInstance& instance) {
        CardSnapshot card;
        card.instance_id = instance.instance_id;
        card.def_id = instance.def_id;
        const Card* prototype =
            cards_ == nullptr ? nullptr : cards_->GetPrototype(instance.def_id);
        card.cost = prototype == nullptr
                        ? 0
                        : ActualCost(*prototype, instance);
        return card;
      };

      for (const CardInstance& instance : deck->hand()) {
        info.hand.push_back(make_card(instance));
      }
      for (const CardInstance& instance : deck->draw_pile()) {
        info.draw_pile.push_back(make_card(instance));
      }
      for (const CardInstance& instance : deck->discard_pile()) {
        info.discard_pile.push_back(make_card(instance));
      }
    }

    // relics() 有 const/非 const 两个重载；这里显式按 const 访问，
    // 避免拿到指针后无法用范围 for。
    const Player& const_player = *player;
    for (const RelicSnapshot& relic : const_player.relics()) {
      info.relics.push_back(relic);
    }
    for (const auto& entry : const_player.statuses()) {
      StatusSnapshot status;
      status.id = entry.first;
      status.stacks = entry.second;
      info.statuses.push_back(status);
    }
    snapshot.players.push_back(info);
  }

  for (const auto& enemy : enemies_) {
    EnemySnapshot info;
    info.enemy_id = enemy->id();
    info.def_id = enemy->def_id();
    info.name = enemy->name();
    info.hp = enemy->hp();
    info.max_hp = enemy->max_hp();
    info.block = enemy->block();
    info.intent = ToSnapshot(enemy->intent());

    for (const auto& entry : enemy->statuses()) {
      StatusSnapshot status;
      status.id = entry.first;
      status.stacks = entry.second;
      info.statuses.push_back(status);
    }
    snapshot.enemies.push_back(info);
  }

  return snapshot;
}

// -----------------------------------------------------------------------------
// 查询
// -----------------------------------------------------------------------------
int BattleManager::FirstAlivePlayer() const {
  for (const auto& player : players_) {
    if (player->alive()) {
      return player->id();
    }
  }
  return kNoPlayer;
}

int BattleManager::NextAlivePlayer(int after) const {
  bool found = false;
  for (const auto& player : players_) {
    if (found && player->alive()) {
      return player->id();
    }
    if (player->id() == after) {
      found = true;
    }
  }
  return kNoPlayer;
}

std::vector<int> BattleManager::AliveEnemyIds() const {
  std::vector<int> ids;
  for (const auto& enemy : enemies_) {
    if (enemy->alive()) {
      ids.push_back(enemy->id());
    }
  }
  return ids;
}

Player* BattleManager::FindPlayer(int player_id) {
  for (auto& player : players_) {
    if (player->id() == player_id) {
      return player.get();
    }
  }
  return nullptr;
}

Enemy* BattleManager::FindEnemy(int enemy_id) {
  for (auto& enemy : enemies_) {
    if (enemy->id() == enemy_id) {
      return enemy.get();
    }
  }
  return nullptr;
}

}  // namespace ccg
