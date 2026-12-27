// =============================================================================
// 文件：Classes/scenes/BattleScene.h
// 所有者：A
//
// 战斗主界面：玩家区、敌人区、手牌区、日志区、结束回合。
//
// 说明：
//   1. 这个类只认 IBattleDriver，不关心单机还是联机；
//   2. 所有改状态的操作都走 driver_->SubmitPlayCard / SubmitEndTurn；
//   3. 刷新只读 driver_->state()，不直接改 Player/Enemy；
//   4. 等 D 的 SceneBase 合并后，把基类从 cocos2d::Layer 改成 SceneBase 即可。
// =============================================================================
#pragma once

#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "cocos2d.h"

#include "battle/BattleManager.h"
#include "ui/BattleViewModel.h"

namespace ccg {

class BattleHud;
class CharacterView;
class Card;
class CoopBattleView;
class RelicBar;

class BattleScene : public cocos2d::Layer, public IBattleObserver {
 public:
  static BattleScene* Create(IBattleDriver* driver, int local_player);

  bool init() override;
  void onExit() override;
  void update(float dt) override;

  // 从 driver_->state() 重新生成界面。
  void Refresh();

  // 手牌/敌人点击。
  void OnCardClicked(int card_instance_id);
  void OnEnemyClicked(int enemy_id);
  void OnSelfClicked();
  void OnEndTurnClicked();
  void OnBack();

  // 牌堆按钮与蒙版界面。
  void OnDrawPileClicked();
  void OnDiscardPileClicked();
  void ShowPileOverlay(bool draw_pile);
  void ClosePileOverlay();
  void ShowLogOverlay();

  // 战斗结束回调，D 的 SceneManager 或 C 的 RewardScene 可以接。
  void SetOnBattleEnd(std::function<void(BattleResult)> callback);

  // 返回按钮回调；不设置时默认 popScene。
  void SetOnBack(std::function<void()> callback);

  // ---- IBattleObserver ----
  void OnEvent(const BattleEvent& event) override;
  void OnStateChanged(const GameState& state) override;
  void OnBattleEnd(BattleResult result) override;

 private:
  void BuildLayout();
  void RebuildHand(const BattleViewData& data);
  void RebuildEnemies(const BattleViewData& data);
  void AppendLog(const std::string& text);
  void ShowActionError();
  void SpawnFloatingText(const std::string& text,
                         const cocos2d::Vec2& position,
                         const cocos2d::Color3B& color);
  const Card* SelectedCardDef() const;
  std::string LocalCharacterId() const;

  IBattleDriver* driver_ = nullptr;
  int local_player_ = 0;

  BattleHud* hud_ = nullptr;
  CharacterView* character_ = nullptr;
  RelicBar* relic_bar_ = nullptr;

  // D: Co-op battle presentation.
  CoopBattleView* coop_view_ = nullptr;
  cocos2d::Node* player_layer_ = nullptr;
  cocos2d::Node* enemy_layer_ = nullptr;
  cocos2d::Node* hand_layer_ = nullptr;
  cocos2d::MenuItem* end_turn_item_ = nullptr;
  cocos2d::Node* pile_overlay_ = nullptr;

  // 敌人点选命中：(enemy_id, 立绘 Sprite)，RebuildEnemies 时重建。
  std::vector<std::pair<int, cocos2d::Sprite*>> enemy_hits_;
  int pending_enemy_ = kNoEnemy;  // 触摸开始命中的敌人，结束时结算

  // 受击动画：被打的敌人 id -> 受击前血量比例。OnEvent 记录，RebuildEnemies 消费后清空。
  std::map<int, float> enemy_hit_prev_ratio_;

  int selected_card_ = kNoCard;
  uint32_t last_seq_ = 0;
  bool battle_end_handled_ = false;
  std::string last_action_error_;
  std::vector<std::string> log_lines_;
  std::function<void(BattleResult)> on_battle_end_;
  std::function<void()> on_back_;
};

}  // namespace ccg
