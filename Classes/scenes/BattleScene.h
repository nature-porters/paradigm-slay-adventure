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
#include <string>

#include "cocos2d.h"

#include "battle/BattleManager.h"
#include "ui/BattleViewModel.h"

namespace ccg {

class BattleHud;
class CharacterView;

class BattleScene : public cocos2d::Layer, public IBattleObserver {
 public:
  static BattleScene* Create(IBattleDriver* driver, int local_player);

  bool init() override;
  void update(float dt) override;

  // 从 driver_->state() 重新生成界面。
  void Refresh();

  // 手牌/敌人点击。
  void OnCardClicked(int card_instance_id);
  void OnEnemyClicked(int enemy_id);
  void OnEndTurnClicked();
  void OnBack();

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
  std::string LocalCharacterId() const;

  IBattleDriver* driver_ = nullptr;
  int local_player_ = 0;

  BattleHud* hud_ = nullptr;
  CharacterView* character_ = nullptr;
  cocos2d::Node* player_layer_ = nullptr;
  cocos2d::Node* enemy_layer_ = nullptr;
  cocos2d::Node* hand_layer_ = nullptr;
  cocos2d::Menu* hand_menu_ = nullptr;
  cocos2d::Menu* enemy_menu_ = nullptr;
  cocos2d::MenuItemLabel* end_turn_item_ = nullptr;
  cocos2d::Label* log_label_ = nullptr;

  int selected_card_ = kNoCard;
  uint32_t last_seq_ = 0;
  bool battle_end_handled_ = false;
  std::string log_text_;
  std::function<void(BattleResult)> on_battle_end_;
  std::function<void()> on_back_;
};

}  // namespace ccg
