// =============================================================================
// 文件：Classes/ui/BattleHud.cpp
// 所有者：A
// =============================================================================
#include "ui/BattleHud.h"
#include "ui/UiTheme.h"

#include <algorithm>
#include <string>

namespace ccg {
namespace {

const cocos2d::Color3B kTextColor(235, 235, 245);
const cocos2d::Color3B kAccentColor(230, 180, 80);
constexpr int kBodySize = 20;
constexpr int kSmallSize = 16;

cocos2d::Label* MakeLabel(const std::string& text, int size,
                          const cocos2d::Color3B& color) {
  auto* label = cocos2d::Label::createWithSystemFont(
      text, ui_theme::kFont, size);
  label->setColor(color);
  return label;
}

}  // namespace

BattleHud* BattleHud::Create() {
  auto* node = new (std::nothrow) BattleHud();
  if (node != nullptr && node->init()) {
    node->autorelease();
    return node;
  }
  CC_SAFE_DELETE(node);
  return nullptr;
}

bool BattleHud::init() {
  if (!Node::init()) {
    return false;
  }

  round_label_ = MakeLabel("第 1 轮", kBodySize, kAccentColor);
  round_label_->setAnchorPoint(cocos2d::Vec2(0.0f, 1.0f));
  round_label_->setPosition(cocos2d::Vec2(0.0f, 0.0f));
  addChild(round_label_);

  // 血条：blood_bg 是底槽，blood_fill 按当前血量比例横向缩放。
  hp_bar_bg_ = cocos2d::Sprite::create("images/battle/blood_bg.png");
  if (hp_bar_bg_ != nullptr) {
    hp_bar_bg_->setAnchorPoint(cocos2d::Vec2(0.0f, 1.0f));
    hp_bar_bg_->setPosition(cocos2d::Vec2(0.0f, -34.0f));
    hp_bar_bg_->setScale(1.4f);
    addChild(hp_bar_bg_);

    hp_bar_fill_ = cocos2d::Sprite::create("images/battle/blood_fill.png");
    if (hp_bar_fill_ != nullptr) {
      hp_bar_fill_->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
      hp_bar_fill_->setPosition(cocos2d::Vec2(
          0.0f, hp_bar_bg_->getContentSize().height * 0.5f));
      hp_bar_bg_->addChild(hp_bar_fill_);
    }
  }

  hp_label_ = MakeLabel("HP 0/0", kBodySize, kTextColor);
  hp_label_->setAnchorPoint(cocos2d::Vec2(0.0f, 1.0f));
  hp_label_->setPosition(cocos2d::Vec2(300.0f, -34.0f));
  addChild(hp_label_);

  block_label_ = MakeLabel("护盾 0", kSmallSize, kTextColor);
  block_label_->setAnchorPoint(cocos2d::Vec2(0.0f, 1.0f));
  block_label_->setPosition(cocos2d::Vec2(0.0f, -70.0f));
  addChild(block_label_);

  // 能量球：数字叠在球体中央。
  energy_orb_ = cocos2d::Sprite::create("images/battle/energy_orb.png");
  if (energy_orb_ != nullptr) {
    energy_orb_->setScale(0.5f);
    energy_orb_->setPosition(cocos2d::Vec2(470.0f, -22.0f));
    addChild(energy_orb_);
  }

  energy_label_ = MakeLabel("0/0", kBodySize, kAccentColor);
  energy_label_->setPosition(cocos2d::Vec2(470.0f, -22.0f));
  addChild(energy_label_);

  result_label_ = MakeLabel("", 32, kAccentColor);
  const auto visible = cocos2d::Director::getInstance()->getVisibleSize();
  result_label_->setPosition(cocos2d::Vec2(
      visible.width * 0.5f - 40.0f, -visible.height * 0.5f + 40.0f));
  result_label_->setVisible(false);
  addChild(result_label_);

  return true;
}

void BattleHud::Update(const BattleViewData& data, int local_player) {
  round_label_->setString("第 " + std::to_string(data.round) + " 轮 · " +
                          FormatPhase(data.phase));

  const PlayerViewData* local = nullptr;
  for (const auto& player : data.players) {
    if (player.player_id == local_player) {
      local = &player;
      break;
    }
  }

  if (local != nullptr) {
    hp_label_->setString("HP " + std::to_string(local->hp) + "/" +
                         std::to_string(local->max_hp));

    if (hp_bar_fill_ != nullptr && local->max_hp > 0) {
      const float ratio = std::max(
          0.0f, std::min(1.0f, static_cast<float>(local->hp) / local->max_hp));
      hp_bar_fill_->setScaleX(ratio);
    }

    block_label_->setString("护盾 " + std::to_string(local->block));
    energy_label_->setString(std::to_string(local->energy) + "/" +
                             std::to_string(local->max_energy));
  }

  const std::string result = FormatResult(data.result);
  if (!result.empty()) {
    result_label_->setString(result);
    result_label_->setVisible(true);
  } else {
    result_label_->setVisible(false);
  }
}

}  // namespace ccg
