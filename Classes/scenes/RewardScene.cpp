// =============================================================================
// 文件：Classes/scenes/RewardScene.cpp
// 负责人：C
//
// 战后奖励场景：抽 3 张候选牌展示，点牌写回牌组、点跳过直接回地图。
// =============================================================================
#include "scenes/RewardScene.h"

#include <algorithm>

#include "app/GameContext.h"
#include "scenes/SceneManager.h"
#include "ui/RewardView.h"

USING_NS_CC;

namespace ccg {

bool RewardScene::init() {
  if (!Scene::init()) return false;

  const Size size = Director::getInstance()->getVisibleSize();
  const Vec2 origin = Director::getInstance()->getVisibleOrigin();
  const float centerX = origin.x + size.width / 2;

  // 背景：bg_reward.png 铺满并居中裁切；素材缺失时退回纯色底。
  auto* fallback = LayerColor::create(Color4B(20, 28, 41, 255),
                                      size.width, size.height);
  fallback->setPosition(origin);
  addChild(fallback, -3);

  if (auto* bg = Sprite::create("images/reward/bg_reward.png")) {
    const Size isize = bg->getContentSize();
    if (isize.width > 0.0f && isize.height > 0.0f) {
      bg->setScale(std::max(size.width / isize.width,
                            size.height / isize.height));
    }
    bg->setPosition(origin + Vec2(size.width / 2, size.height / 2));
    addChild(bg, -2);
  }

  // 标题：title_reward.png（512x128），缩放到约 420px 宽；缺失时退回文字。
  if (auto* title = Sprite::create("images/reward/title_reward.png")) {
    const float s = 420.0f / title->getContentSize().width;
    title->setScale(s);
    const float th = title->getContentSize().height * s;
    title->setPosition(Vec2(centerX, origin.y + size.height - 24.0f - th * 0.5f));
    addChild(title, 1);
  } else {
    auto* titleLabel = Label::createWithSystemFont("REWARD", "Arial", 36);
    titleLabel->setColor(Color3B(231, 213, 173));
    titleLabel->setPosition(origin + Vec2(size.width / 2, size.height - 50));
    addChild(titleLabel, 1);
  }

  auto hint = Label::createWithSystemFont(
      "选择一张卡牌加入牌组，或跳过", "Microsoft YaHei", 20);
  hint->setColor(Color3B(200, 205, 220));
  hint->setPosition(origin + Vec2(size.width / 2, size.height - 95));
  addChild(hint, 1);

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
