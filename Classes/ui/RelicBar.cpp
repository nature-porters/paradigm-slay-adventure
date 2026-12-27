// =============================================================================
// 文件：Classes/ui/RelicBar.cpp
// 所有者：A
// =============================================================================
#include "ui/RelicBar.h"

#include <sstream>

namespace ccg {
namespace {

constexpr float kIconGap = 6.0f;

std::string RelicIconPath(const std::string& relic_id) {
  return "images/icons/icon_relic_" + relic_id + ".png";
}

}  // namespace

RelicBar* RelicBar::Create(float icon_scale) {
  auto* node = new (std::nothrow) RelicBar();
  if (node != nullptr && node->init(icon_scale)) {
    node->autorelease();
    return node;
  }
  CC_SAFE_DELETE(node);
  return nullptr;
}

bool RelicBar::init(float icon_scale) {
  if (!cocos2d::Node::init()) {
    return false;
  }
  icon_scale_ = icon_scale;
  setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
  return true;
}

void RelicBar::SetRelics(const std::vector<RelicSnapshot>& relics) {
  std::ostringstream signature;
  for (const auto& relic : relics) {
    signature << relic.def_id << ';';
  }
  const std::string next_signature = signature.str();
  if (next_signature == signature_) {
    return;
  }
  signature_ = next_signature;

  for (auto* icon : icons_) {
    if (icon != nullptr) {
      icon->removeFromParent();
    }
  }
  icons_.clear();

  float x = 0.0f;
  for (const auto& relic : relics) {
    auto* icon = cocos2d::Sprite::create(RelicIconPath(relic.def_id));
    if (icon == nullptr) {
      continue;
    }
    icon->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
    icon->setScale(icon_scale_);
    icon->setPosition(cocos2d::Vec2(x, 0.0f));
    addChild(icon);
    icons_.push_back(icon);
    x += icon->getContentSize().width * icon_scale_ + kIconGap;
  }
  setContentSize(cocos2d::Size(x, 64.0f * icon_scale_));
}

}  // namespace ccg
