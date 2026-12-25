// =============================================================================
// 文件：Classes/scenes/RewardScene.cpp
// 负责人：C
//
// 战后奖励场景：抽 3 张候选牌展示，点牌写回牌组、点跳过直接回地图。
// =============================================================================
#include "scenes/RewardScene.h"
#include "ui/UiTheme.h"

#include <algorithm>
#include <string>

#include "app/GameContext.h"
#include "audio/AudioManager.h"
#include "scenes/SceneManager.h"
#include "ui/RewardView.h"

USING_NS_CC;

namespace ccg {

namespace {

// 图片素材加载失败时退回文字，保证场景仍可用。
Sprite* CreateScaledSprite(const std::string& path, float width) {
  auto* sprite = Sprite::create(path);
  if (sprite == nullptr) {
    return nullptr;
  }
  const auto img = sprite->getContentSize();
  if (img.width <= 0.0f || img.height <= 0.0f) {
    return nullptr;
  }
  sprite->setScale(width / img.width);
  return sprite;
}

}  // namespace

bool RewardScene::init() {
  if (!Scene::init()) return false;

  AudioManager::Get().PlayMenuMusic();
  const Size size = Director::getInstance()->getVisibleSize();
  const Vec2 origin = Director::getInstance()->getVisibleOrigin();
  const float centerX = origin.x + size.width / 2.0f;

  // 奖励界面背景。
  if (auto* background = Sprite::create("images/reward/bg_reward.png")) {
    const auto img = background->getContentSize();
    if (img.width > 0.0f && img.height > 0.0f) {
      background->setScale(
          std::max(size.width / img.width, size.height / img.height));
    }
    background->setPosition(centerX, origin.y + size.height / 2.0f);
    addChild(background, -2);
  } else {
    auto fallback = LayerColor::create(Color4B(20, 28, 41, 255));
    fallback->setPosition(origin);
    addChild(fallback, -2);
  }

  // 标题 REWARD。
  float title_bottom = origin.y + size.height;
  if (auto* title = CreateScaledSprite("images/reward/title_reward.png", 280.0f)) {
    const float h = title->getContentSize().height * title->getScaleY();
    title->setPosition(centerX, origin.y + size.height - 5.0f - h * 0.5f);
    title_bottom = title->getPositionY() - h * 0.5f;
    addChild(title, 1);
  } else {
    auto* titleLabel = Label::createWithSystemFont("REWARD", ui_theme::kFont, 40);
    titleLabel->setColor(Color3B(230, 180, 80));
    titleLabel->setPosition(centerX, origin.y + size.height - 50.0f);
    title_bottom = origin.y + size.height - 70.0f;
    addChild(titleLabel, 1);
  }

  // 提示文字：选择一张卡牌加入牌组，或跳过。
  if (auto* hint =
          CreateScaledSprite("images/reward/title_reward_hint.png", 440.0f)) {
    const float h = hint->getContentSize().height * hint->getScaleY();
    hint->setPosition(centerX, title_bottom - 8.0f - h * 0.5f);
    addChild(hint, 1);
  } else {
    auto* hintLabel = Label::createWithSystemFont(
        "选择一张卡牌加入牌组，或跳过", ui_theme::kFont, 22);
    hintLabel->setPosition(centerX, title_bottom - 30.0f);
    addChild(hintLabel, 1);
  }

  // 抽取三张候选牌（随机源 = seed + floor，同种子同层一致）。
  auto& run = GameContext::Get().run();
  choices_ = run.RollCardChoices(3);

  view_ = RewardView::create();
  view_->SetCardManager(&GameContext::Get().cards());
  view_->setPosition(origin + Vec2(size.width / 2, size.height * 0.355f));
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
