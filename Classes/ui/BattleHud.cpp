// =============================================================================
// 文件：Classes/ui/BattleHud.cpp
// 所有者：A
// =============================================================================
#include "ui/BattleHud.h"

#include <string>

namespace ccg {
namespace {

const cocos2d::Color3B kTextColor(235, 235, 245);
const cocos2d::Color3B kAccentColor(230, 180, 80);
const cocos2d::Color3B kDangerColor(210, 70, 70);
constexpr int kBodySize = 20;
constexpr int kSmallSize = 16;

cocos2d::Label* MakeLabel(const std::string& text, int size,
                          const cocos2d::Color3B& color) {
  auto* label = cocos2d::Label::createWithSystemFont(
      text, "Microsoft YaHei", size);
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

  hp_label_ = MakeLabel("HP 0/0", kBodySize, kTextColor);
  hp_label_->setAnchorPoint(cocos2d::Vec2(0.0f, 1.0f));
  hp_label_->setPosition(cocos2d::Vec2(0.0f, -30.0f));
  addChild(hp_label_);

  block_label_ = MakeLabel("护盾 0", kSmallSize, kTextColor);
  block_label_->setAnchorPoint(cocos2d::Vec2(0.0f, 1.0f));
  block_label_->setPosition(cocos2d::Vec2(120.0f, -32.0f));
  addChild(block_label_);

  energy_label_ = MakeLabel("能量 0/0", kBodySize, kAccentColor);
  energy_label_->setAnchorPoint(cocos2d::Vec2(0.0f, 1.0f));
  energy_label_->setPosition(cocos2d::Vec2(0.0f, -60.0f));
  addChild(energy_label_);

  intent_label_ = MakeLabel("意图：--", kSmallSize, kDangerColor);
  intent_label_->setAnchorPoint(cocos2d::Vec2(1.0f, 1.0f));
  intent_label_->setPosition(cocos2d::Vec2(0.0f, 0.0f));
  addChild(intent_label_);

  result_label_ = MakeLabel("", 32, kAccentColor);
  result_label_->setPosition(cocos2d::Vec2(0.0f, 0.0f));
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
    block_label_->setString("护盾 " + std::to_string(local->block));
    energy_label_->setString("能量 " + std::to_string(local->energy) + "/" +
                             std::to_string(local->max_energy));
  }

  std::string intent_text = "意图：--";
  for (const auto& enemy : data.enemies) {
    if (enemy.hp > 0) {
      intent_text = enemy.name + " 意图：" + FormatIntent(enemy.intent);
      break;
    }
  }
  intent_label_->setString(intent_text);

  const std::string result = FormatResult(data.result);
  if (!result.empty()) {
    result_label_->setString(result);
    result_label_->setVisible(true);
  } else {
    result_label_->setVisible(false);
  }
}

}  // namespace ccg
