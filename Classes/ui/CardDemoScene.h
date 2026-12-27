// =============================================================================
// 文件：Classes/ui/CardDemoScene.h
// 模块：ui（卡牌界面）
// 所有者：B
// 消费者：AppDelegate（临时入口）、B 自己验收用
//
// 这是什么：
//   B 的卡牌自测场景。它不参与正式流程，只做一件事——证明卡牌模块
//   （cards.json / characters.json → CardManager / CharacterDatabase /
//   DeckManager → CardView）在 Cocos 里能真的跑起来：
//
//     加载 14 张卡 + 2 个角色 → 铁壁起手抽 5 张 → 点牌打出（扣能量、进弃牌堆）
//     → 结束回合（弃手牌、能量回满、再抽 5 张）→ 抽牌堆空了自动洗弃牌堆
//
// 为什么放在 ui/ 而不是 cards/：
//   cards/ 是不依赖引擎的纯逻辑，要能编进 game_logic 静态库；
//   这个场景 #include "cocos2d.h"，只能跟着 Cocos 可执行目标编。
//
// 正式接入后：D 的 BattleScene 用 CardView + GameState 自己画手牌，
// 本场景可以删掉（或者留着当回归演示）。
// =============================================================================
#pragma once

#include <string>
#include <vector>

#include "cards/CardManager.h"
#include "cards/Character.h"
#include "cards/DeckManager.h"
#include "cocos2d.h"
#include "common/Rng.h"
#include "common/Types.h"

namespace ccg {

class Card;
class CardView;

class CardDemoScene : public cocos2d::Scene {
 public:
  static cocos2d::Scene* createScene();
  bool init() override;

 private:
  // ---- 启动 ----
  bool LoadContent();   // 找资源、加载 cards.json / characters.json、建牌堆
  void BuildUi();       // 标题、HUD、日志、按钮
  void BuildHandArea(); // 手牌层

  // ---- 交互 ----
  void RefreshHand();                 // 按 deck_.hand() 重建 CardView
  void OnCardTapped(int instance_id); // 点了一张手牌
  void OnDrawOne(cocos2d::Ref* sender);
  void OnEndTurn(cocos2d::Ref* sender);
  void OnQuit(cocos2d::Ref* sender);

  // ---- 辅助 ----
  void UpdateHud();
  void Log(const std::string& line);
  // 自测用：把当前画面存成 png，方便截图交作业。
  // 参数是 cocos 定时器要求的 float（秒），用不上。
  void SaveScreenshot(float dt = 0.0f);

  // 自测用：把"加载了几张卡、手里几张、建了几个 CardView"写进
  // card_demo_selftest.log（当前工作目录）。跑完直接看文件就能确认
  // 逻辑层真的在引擎里跑起来了，不用靠肉眼。
  void WriteSelfTest(const char* tag);
  const Card* Prototype(const CardDefId& id) const;
  CardView* FindView(int instance_id) const;

  // ---- 数据（B 的模块）----
  CardManager cards_;
  CharacterDatabase characters_;
  DeckManager deck_;
  Rng rng_{20261214};  // 固定种子：同样的操作每次洗牌结果一致，方便复现

  CharacterId character_id_ = "ironwall";
  int energy_ = kBaseEnergy;
  int max_energy_ = kBaseEnergy;
  bool input_locked_ = false;  // 动画期间屏蔽重复点击
  bool bg_loaded_ = false;     // 自测用：背景素材是否加载成功

  // ---- 界面 ----
  cocos2d::Node* hand_layer_ = nullptr;
  cocos2d::Label* hud_label_ = nullptr;
  cocos2d::Label* log_label_ = nullptr;
  cocos2d::Label* hint_label_ = nullptr;
  std::vector<CardView*> hand_views_;
  std::vector<std::string> log_lines_;
};

}  // namespace ccg
