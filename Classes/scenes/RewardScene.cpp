// =============================================================================
// 文件：Classes/scenes/RewardScene.cpp
// 负责人：C
//
// 战后奖励场景：抽 3 张候选牌展示，点牌写回牌组、点跳过直接回地图。
// =============================================================================
#include "scenes/RewardScene.h"

#include "app/GameContext.h"
#include "scenes/SceneManager.h"
#include "ui/RewardView.h"

USING_NS_CC;

namespace ccg {

bool RewardScene::init() {
  if (!Scene::init()) return false;

  const Size size = Director::getInstance()->getVisibleSize();
  const Vec2 origin = Director::getInstance()->getVisibleOrigin();

  auto background = LayerColor::create(Color4B(20, 28, 41, 255));
  addChild(background, -1);

  auto title = Label::createWithSystemFont("REWARD", "Arial", 36);
  title->setColor(Color3B(231, 213, 173));
  title->setPosition(origin + Vec2(size.width / 2, size.height - 50));
  addChild(title);

  auto hint = Label::createWithSystemFont(
      "选择一张卡牌加入牌组，或跳过", "Microsoft YaHei", 20);
  hint->setPosition(origin + Vec2(size.width / 2, size.height - 95));
  addChild(hint);

  // 抽取三张候选牌（随机源 = seed + floor，同种子同层一致）。
  auto& run = GameContext::Get().run();
  choices_ = run.RollCardChoices(3);

  view_ = RewardView::create();
  view_->SetCardManager(&GameContext::Get().cards());
  view_->setPosition(origin + Vec2(size.width / 2, size.height / 2));
  view_->on_card_picked = [this](const CardDefId& card) { OnCardPicked(card); };
  view_->on_skip = [this]() { OnSkip(); };
  view_->ShowCards(choices_);
  addChild(view_);

  return true;
}

void RewardScene::OnCardPicked(const CardDefId& card) {
  GameContext::Get().run().ApplyCardReward(card);
  GameContext::Get().SaveRun();
  SceneManager::Get().GoTo(SceneId::kMap);
}

void RewardScene::OnSkip() {
  GameContext::Get().SaveRun();
  SceneManager::Get().GoTo(SceneId::kMap);
}

}  // namespace ccg
