// =============================================================================
// 文件：Classes/scenes/BattleScene.cpp
// 所有者：A
// =============================================================================
#include "network/RoomManager.h"
#include "ui/UiTheme.h"
#include "scenes/BattleScene.h"

#include <algorithm>
#include <cstdio>
#include <new>
#include <string>
#include <utility>
#include <vector>

#include "ui/BattleHud.h"

#include "ui/RelicBar.h"

#include "ui/CoopBattleView.h"

#include "app/GameContext.h"
#include "audio/AudioManager.h"
#include "cards/Card.h"
#include "ui/CardView.h"
#include "ui/CharacterView.h"
#include "ui/CocosGUI.h"
#include "battle/LocalBattleDriver.h"

namespace ccg {
namespace {

const cocos2d::Color3B kTextColor(235, 235, 245);
const cocos2d::Color3B kAccentColor(230, 180, 80);
constexpr int kBodySize = 20;
constexpr int kSmallSize = 16;

// 玩家与敌人立绘统一尺寸：同一高度、同一水平基线。
constexpr float kPortraitHeight = 410.0f;    // 约 512×0.8
constexpr float kPortraitBaseline = 150.0f;  // 立绘底部 y 坐标

// 手牌区水平范围：左侧留出牌堆按钮空间，右侧给结束回合按钮留出距离。
constexpr float kHandLeft = 180.0f;
constexpr float kHandRight = 1040.0f;
constexpr float kHandCenterX = (kHandLeft + kHandRight) * 0.5f;

// 敌人头顶 UI（相对 unit 节点，立绘顶 = kPortraitHeight）：从下往上依次是
// 血条 → 名字/血量 → 意图。血条底边贴着头顶，其余往上排，避免重叠。
constexpr float kEnemyBarBottom = 416.0f;  // 血条底边（立绘顶 + 6）
constexpr float kEnemyNameY = 456.0f;      // 名字 + 血量/护盾文字
constexpr float kEnemyIntentY = 486.0f;    // 意图图标 + 数值

cocos2d::Label* MakeLabel(const std::string& text, int size,
                          const cocos2d::Color3B& color) {
  auto* label = ui_theme::CreateBattleLabel(
      text, ui_theme::kFont, size);
  label->setColor(color);
  return label;
}

// Cocos 3.17 没有 Shake action，用一组净位移为 0 的 MoveBy 模拟受击震动。
void ShakeNode(cocos2d::Node* node, float strength) {
  if (node == nullptr) {
    return;
  }
  auto* shake = cocos2d::Sequence::create(
      cocos2d::MoveBy::create(0.04f, cocos2d::Vec2(strength, 0.0f)),
      cocos2d::MoveBy::create(0.04f, cocos2d::Vec2(-2.0f * strength, 0.0f)),
      cocos2d::MoveBy::create(0.04f, cocos2d::Vec2(2.0f * strength, 0.0f)),
      cocos2d::MoveBy::create(0.04f, cocos2d::Vec2(-strength, 0.0f)),
      nullptr);
  node->runAction(shake);
}

// 敌人 def_id -> 立绘素材路径。素材文件名与敌人定义 id 不完全一致，这里显式映射；
// 没有对应素材时返回的路径加载会失败，调用方退回色块占位。
std::string EnemyPortraitPath(const std::string& def_id) {
  if (def_id == "slime") return "enemies/portrait_green_slime.png";
  if (def_id == "cultist") return "enemies/portrait_cultist.png";
  return "enemies/portrait_" + def_id + ".png";
}

}  // namespace

BattleScene* BattleScene::Create(IBattleDriver* driver, int local_player) {
  auto* scene = new (std::nothrow) BattleScene();
  if (scene != nullptr) {
    scene->driver_ = driver;
    scene->local_player_ = local_player;
    if (scene->init()) {
      scene->autorelease();
      return scene;
    }
  }
  CC_SAFE_DELETE(scene);
  return nullptr;
}

bool BattleScene::init() {
  if (!Layer::init()) {
    return false;
  }
  BuildLayout();
  AudioManager::Get().PlayBattleMusic();

  // 战斗在场景创建之前就 Start 了，这里补挂观察者，才能收到事件和结束回调。
  if (auto* local = dynamic_cast<LocalBattleDriver*>(driver_)) {
      local->SetObserver(this);
  }
  else if (auto* room = dynamic_cast<RoomManager*>(driver_)) {
      room->SetBattleEventHandler(
          [this](const BattleEvent& event)
          {
              OnEvent(event);
          });
      // 进入战斗时忽略大厅阶段遗留的错误文本。
      last_action_error_ = room->LastError();
  }

  scheduleUpdate();  // 不调用这句，update() 永远不会执行
  Refresh();
  last_seq_ = (driver_ != nullptr) ? driver_->state().seq : 0;
  return true;
}

void BattleScene::onExit()
{
    if (auto* room = dynamic_cast<RoomManager*>(driver_))
    {
        room->ClearBattleEventHandler();
    }

    cocos2d::Layer::onExit();
}

void BattleScene::update(float dt) {
  (void)dt;
  if (driver_ == nullptr) {
    return;
  }
  const uint32_t seq = driver_->state().seq;
  if (seq != last_seq_) {
    last_seq_ = seq;
    Refresh();
  }
  // 观察者（IBattleObserver）尚未接到 driver 上时，用轮询兜底检测战斗结束。
  // 等 D 把 BattleScene 作为观察者接入后，这两行可以删掉。
  if (driver_->state().result != BattleResult::kNone && !battle_end_handled_) {
    OnBattleEnd(driver_->state().result);
  }
  // 联机客机的拒绝原因是异步到达的，轮询显示；相同错误只提示一次。
  ShowActionError();
}

void BattleScene::BuildLayout() {
  const cocos2d::Size visible = cocos2d::Director::getInstance()->getVisibleSize();

  // D: Enable the cooperative layout only for two-player battles.
  const bool is_coop =
      driver_ != nullptr &&
      driver_->state().players.size() > 1;

  // 临时调试：打印各分辨率，用于定位命中坐标左偏。
  {
    auto* director = cocos2d::Director::getInstance();
    auto* glview = director->getOpenGLView();
    fprintf(stderr,
            "[BattleScene] visible=%.0fx%.0f win=%.0fx%.0f frame=%.0fx%.0f\n",
            visible.width, visible.height,
            director->getWinSize().width, director->getWinSize().height,
            glview ? glview->getFrameSize().width : 0.0f,
            glview ? glview->getFrameSize().height : 0.0f);
  }

  // 使用正式战斗背景，纯文字版本不再保留纯色底。
  if (auto* background =
          cocos2d::Sprite::create("images/battle/bg_battle.png")) {
    const auto bg_size = background->getContentSize();
    background->setScale(
        std::max(visible.width / bg_size.width,
                 visible.height / bg_size.height));
    background->setPosition(
        cocos2d::Vec2(visible.width * 0.5f, visible.height * 0.5f));
    addChild(background, -2);
  }
  // 轻压暗，保证卡牌、血量和日志文字在背景上仍然清楚。
  auto* shade = cocos2d::LayerColor::create(
      cocos2d::Color4B(0, 0, 0, 90), visible.width, visible.height);
  addChild(shade, -1);

  // 顶部状态栏。
  hud_ = BattleHud::Create();
  hud_->setPosition(cocos2d::Vec2(40.0f, visible.height - 40.0f));
  addChild(hud_, 10);

  // 已装备遗物：放在 HUD 下方，单机和联机都能看到自己的遗物。
  auto* relic_label = MakeLabel("遗物", kSmallSize, kAccentColor);
  relic_label->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
  relic_label->setPosition(cocos2d::Vec2(40.0f, visible.height - 150.0f));
  addChild(relic_label, 10);
  relic_bar_ = RelicBar::Create(0.80f);
  if (relic_bar_ != nullptr) {
    relic_bar_->setPosition(cocos2d::Vec2(82.0f, visible.height - 150.0f));
    addChild(relic_bar_, 10);
  }

  // D: Use the dedicated dual-player HUD in co-op.
  if (is_coop) {
      hud_->setVisible(false);
  }

  // 三个分层节点：玩家、敌人、手牌，刷新时只清自己那层。
  player_layer_ = cocos2d::Node::create();
  addChild(player_layer_, 2);

  enemy_layer_ = cocos2d::Node::create();
  addChild(enemy_layer_, 2);

  // 敌人区只挂一个触摸监听器，统一做命中测试，避免多个监听器互相吞触摸
  // 导致「两只敌人只能点到其中一只」的问题。
  auto* enemy_touch = cocos2d::EventListenerTouchOneByOne::create();
  enemy_touch->setSwallowTouches(true);
  enemy_touch->onTouchBegan = [this](cocos2d::Touch* touch,
                                     cocos2d::Event* /*event*/) {
    pending_enemy_ = kNoEnemy;
    const cocos2d::Vec2 loc = touch->getLocation();
    const cocos2d::Vec2 locView = touch->getLocationInView();
    fprintf(stderr, "[BattleScene] touch loc=(%.1f,%.1f) view=(%.1f,%.1f)\n",
            loc.x, loc.y, locView.x, locView.y);
    // 从最后添加（视觉最上层）往下一只只找，重叠时命中上层那只。
    for (auto it = enemy_hits_.rbegin(); it != enemy_hits_.rend(); ++it) {
      cocos2d::Sprite* portrait = it->second;
      if (portrait == nullptr) {
        continue;
      }
      const cocos2d::Vec2 p = portrait->convertTouchToNodeSpace(touch);
      const cocos2d::Size s = portrait->getContentSize();
      // convertToNodeSpace 的坐标原点是内容左下角，范围 [0, w]×[0, h]。
      const cocos2d::Rect box(0.0f, 0.0f, s.width, s.height);
      const bool inside = box.containsPoint(p);
      fprintf(stderr,
              "[BattleScene]   enemy=%d local=(%.1f,%.1f) box=(-%.0f,0,%.0f,%.0f) in=%d\n",
              it->first, p.x, p.y, s.width * 0.5f, s.width, s.height, inside);
      if (inside) {
        pending_enemy_ = it->first;
        return true;
      }
    }
    return false;
  };
  enemy_touch->onTouchEnded = [this](cocos2d::Touch* /*touch*/,
                                     cocos2d::Event* /*event*/) {
    if (pending_enemy_ != kNoEnemy) {
      OnEnemyClicked(pending_enemy_);
      pending_enemy_ = kNoEnemy;
    }
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(enemy_touch,
                                                           enemy_layer_);

  hand_layer_ = cocos2d::Node::create();
  addChild(hand_layer_, 3);

  // 玩家角色立绘/动画。点自己的立绘可以打出对自己生效的牌。
  character_ = CharacterView::Create(LocalCharacterId());
  if (character_ != nullptr) {
      // D: Reserve space for the teammate in cooperative battles.
      character_->setPosition(
          cocos2d::Vec2(
              visible.width * (is_coop ? 0.19f : 0.24f),
              is_coop ? 215.0f : kPortraitBaseline));

      const cocos2d::Size char_size =
          character_->getContentSize();

      if (is_coop &&
          char_size.width > 0.0f &&
          char_size.height > 0.0f) {

          const float scale = std::min(
              320.0f / char_size.width,
              400.0f / char_size.height);

          character_->setScale(scale);
      }
      else {
          character_->setScale(
              char_size.height > 0.0f
              ? kPortraitHeight / char_size.height
              : 0.8f);
      }
    player_layer_->addChild(character_);

    auto listener = cocos2d::EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = [this](cocos2d::Touch* touch,
                                    cocos2d::Event* /*event*/) {
      if (character_ == nullptr) {
        return false;
      }
      // CharacterView 的立绘锚点在底部中心，实际绘制范围是
      // [-w/2, w/2] × [0, h]，不能直接用 Node 的 (0,0,w,h)。
      const cocos2d::Vec2 p = character_->convertTouchToNodeSpace(touch);
      const cocos2d::Size s = character_->getContentSize();
      const cocos2d::Rect box(-s.width * 0.5f, 0.0f, s.width, s.height);
      return box.containsPoint(p);
    };
    listener->onTouchEnded = [this](cocos2d::Touch* /*touch*/,
                                    cocos2d::Event* /*event*/) {
      OnSelfClicked();
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(listener, character_);
  }

  // D: Create the cooperative presentation component.
  if (is_coop) {
      coop_view_ = CoopBattleView::Create(local_player_);

      if (coop_view_ != nullptr) {
          coop_view_->SetCharacterLayout(
              cocos2d::Vec2(
                  visible.width * 0.42f,
                  215.0f),
              320.0f,
              400.0f);

          coop_view_->SetStatusPosition(
              cocos2d::Vec2(
                  visible.width * 0.42f,
                  visible.height - 70.0f));

          coop_view_->SetTurnPosition(
              cocos2d::Vec2(
                  visible.width * 0.66f,
                  visible.height - 35.0f));

          addChild(coop_view_, 2);
      }
  }

  // 敌人区：在 RebuildEnemies 里按存活敌人数动态排布成右侧站立立绘。

  // 手牌区（底部）。CardView 继承 Node，不是 MenuItem，
  // 必须放在普通 Node 容器中，不能 addChild 到 cocos2d::Menu。
  hand_layer_->setPosition(
      cocos2d::Vec2(kHandCenterX, 110.0f));

  // 手牌堆/弃牌堆按钮（左侧，点击打开牌堆蒙版）。
  auto* draw_pile_item = cocos2d::MenuItemImage::create(
      "images/battle/btn_draw_pile.png",
      "images/battle/btn_draw_pile.png",
      [this](cocos2d::Ref*) { OnDrawPileClicked(); });
  if (draw_pile_item != nullptr) {
    draw_pile_item->setScale(0.15f);
  }
  draw_pile_item->setPosition(cocos2d::Vec2(72.0f, 330.0f));

  auto* discard_pile_item = cocos2d::MenuItemImage::create(
      "images/battle/btn_discard_pile.png",
      "images/battle/btn_discard_pile.png",
      [this](cocos2d::Ref*) { OnDiscardPileClicked(); });
  if (discard_pile_item != nullptr) {
    discard_pile_item->setScale(0.15f);
  }
  discard_pile_item->setPosition(cocos2d::Vec2(72.0f, 270.0f));

  auto* pile_menu = cocos2d::Menu::create(
      draw_pile_item, discard_pile_item, nullptr);
  pile_menu->setPosition(cocos2d::Vec2::ZERO);
  addChild(pile_menu, 6);

  // 结束回合按钮（右下）：使用 images/battle/btn_end_turn.png 图片按钮。
  end_turn_item_ = cocos2d::MenuItemImage::create(
      "images/battle/btn_end_turn.png",
      "images/battle/btn_end_turn.png",
      [this](cocos2d::Ref*) { OnEndTurnClicked(); });
  if (end_turn_item_ != nullptr) {
    end_turn_item_->setScale(0.18f);
  }
  auto* end_menu = cocos2d::Menu::create(end_turn_item_, nullptr);
  end_menu->setPosition(cocos2d::Vec2(visible.width - 110.0f, 60.0f));
  addChild(end_menu, 5);

  // 返回按钮（右上角）：使用返回图标。
  auto* back_item = cocos2d::MenuItemImage::create(
      "images/battle/icon_back.png",
      "images/battle/icon_back.png",
      [this](cocos2d::Ref*) { OnBack(); });
  if (back_item != nullptr) {
    back_item->setScale(0.4f);
  }
  auto* back_menu = cocos2d::Menu::create(back_item, nullptr);
  back_menu->setPosition(cocos2d::Vec2(visible.width - 45.0f,
                                       visible.height - 40.0f));
  addChild(back_menu, 10);

  // 战斗日志按钮：使用图片按钮，打开当前战斗的关键事件记录。
  auto* log_item = cocos2d::MenuItemImage::create(
      "images/battle/icon_log.png",
      "images/battle/icon_log.png",
      [this](cocos2d::Ref*) { ShowLogOverlay(); });
  if (log_item != nullptr) {
    log_item->setScale(0.4f);
  }
  auto* log_menu = cocos2d::Menu::create(log_item, nullptr);
  log_menu->setPosition(cocos2d::Vec2(visible.width - 160.0f,
                                      visible.height - 40.0f));
  addChild(log_menu, 10);
}

void BattleScene::Refresh() {
  if (driver_ == nullptr) {
    return;
  }

  const GameState& state = driver_->state();
  const BattleViewData data = BuildBattleView(state);

  if (hud_ != nullptr) {
    hud_->Update(data, local_player_);
  }

  // D: Refresh the teammate using the synchronized battle snapshot.
  if (coop_view_ != nullptr) {
      coop_view_->Update(data);
  }

  if (character_ != nullptr) {
    const std::string character_id = LocalCharacterId();
    if (character_->character_id() != character_id) {
      character_->SetCharacter(character_id);
    }
  }

  RebuildEnemies(data);
  RebuildHand(data);

  if (end_turn_item_ != nullptr) {
    end_turn_item_->setEnabled(driver_->CanAct());
  }

  if (relic_bar_ != nullptr) {
    for (const auto& player : data.players) {
      if (player.player_id == local_player_) {
        relic_bar_->SetRelics(player.relics);
        break;
      }
    }
  }
}

void BattleScene::RebuildHand(const BattleViewData& data) {
  if (hand_layer_ == nullptr) {
    return;
  }
  hand_layer_->removeAllChildren();

  const PlayerViewData* local = nullptr;
  for (const auto& player : data.players) {
    if (player.player_id == local_player_) {
      local = &player;
      break;
    }
  }
  if (local == nullptr) {
    return;
  }

  const int count = static_cast<int>(local->hand.size());
  // 手牌区限定在 kHandLeft..kHandRight，牌多时缩小间距，
  // 保证整排手牌不越过右边界、不与结束回合按钮重叠。
  const float available = kHandRight - kHandLeft;
  float spacing = 0.0f;
  if (count > 1) {
    spacing = std::min(
        CardView::kWidth + 15.0f,
        (available - CardView::kWidth) / (count - 1));
    if (spacing < 0.0f) {
      spacing = 0.0f;
    }
  }
  const float start_x = -spacing * (count - 1) * 0.5f;

  const auto& cards = GameContext::Get().cards();
  for (int i = 0; i < count; ++i) {
    const CardSnapshot& card = local->hand[i];
    const Card* def = cards.GetPrototype(card.def_id);
    if (def == nullptr) {
      AppendLog("缺少卡牌定义：" + card.def_id);
      continue;
    }

    // 使用 B 的 CardView 显示真实卡面，素材按卡牌 id 自动对应。
    auto* view = CardView::create();
    view->Bind(card, *def);
    view->SetFullCardTexture("cards/art/" + card.def_id + ".png");
    view->SetSelected(selected_card_ == card.instance_id);
    view->SetPlayable(driver_->CanAct() &&
                      local->energy >= card.cost && !def->unplayable());
    view->on_tap = [this](int instance_id) {
      OnCardClicked(instance_id);
    };
    view->setPosition(cocos2d::Vec2(start_x + spacing * i, 0.0f));
    hand_layer_->addChild(view);
  }
}

void BattleScene::RebuildEnemies(const BattleViewData& data) {
  if (enemy_layer_ == nullptr) {
    enemy_hit_prev_ratio_.clear();
    return;
  }
  // D: Preserve defeated enemy portraits for death animations.
  if (coop_view_ != nullptr) {
      for (const auto& hit : enemy_hits_) {
          auto* portrait = hit.second;

          if (portrait == nullptr) {
              continue;
          }

          bool defeated = false;

          for (const auto& enemy : data.enemies) {
              if (enemy.enemy_id == hit.first &&
                  enemy.hp <= 0) {
                  defeated = true;
                  break;
              }
          }

          if (!defeated) {
              continue;
          }

          auto* unit = portrait->getParent();

          if (unit == nullptr) {
              continue;
          }

          const auto position = convertToNodeSpace(
              unit->convertToWorldSpace(
                  portrait->getPosition()));

          const float scale =
              portrait->getScale() * unit->getScale();

          // Move the portrait outside the rebuilt enemy layer.
          portrait->retain();
          portrait->removeFromParent();
          addChild(portrait, 2);
          portrait->release();

          portrait->stopAllActions();
          portrait->setPosition(position);
          portrait->setScale(scale);
          portrait->setCascadeOpacityEnabled(true);

          // Hit flash, followed by falling and fading out.
          portrait->runAction(
              cocos2d::Sequence::create(
                  cocos2d::TintTo::create(
                      0.08f, 255, 80, 80),

                  cocos2d::TintTo::create(
                      0.10f, 255, 255, 255),

                  cocos2d::Spawn::create(
                      cocos2d::RotateBy::create(
                          0.65f, 75.0f),

                      cocos2d::FadeOut::create(
                          0.65f),

                      cocos2d::MoveBy::create(
                          0.65f,
                          cocos2d::Vec2(25.0f, -30.0f)),

                      nullptr),

                  cocos2d::RemoveSelf::create(),
                  nullptr));
      }
  }

  enemy_layer_->removeAllChildren();
  enemy_hits_.clear();

  // 收集存活的敌人。
  std::vector<const EnemyViewData*> alive;
  for (const auto& enemy : data.enemies) {
    if (enemy.hp > 0) {
      alive.push_back(&enemy);
    }
  }
  const int count = static_cast<int>(alive.size());
  if (count == 0) {
    enemy_hit_prev_ratio_.clear();
    return;
  }

  const cocos2d::Size visible =
      cocos2d::Director::getInstance()->getVisibleSize();

  for (int i = 0; i < count; ++i) {
    const EnemyViewData& enemy = *alive[i];

    // 本帧是否被打，以及被打前的血量比例（供血条掉血动画使用）。
    const bool hit = enemy_hit_prev_ratio_.count(enemy.enemy_id) > 0;
    const float prev_ratio =
        hit ? enemy_hit_prev_ratio_[enemy.enemy_id] : -1.0f;

    // 敌人横向居中排布在屏幕右侧，与玩家立绘同一水平基线。
    const bool is_coop = data.players.size() > 1;
    const bool pair_layout = is_coop && count == 2;
    float x = visible.width * 0.78f;
    if (pair_layout) {
      // 队友最右侧在 0.42 * 1280 + 160。为双方立绘及受击晃动留空。
      x = visible.width * (i == 0 ? 0.665f : 0.885f);
    } else if (count > 1) {
      x = visible.width * (0.56f + 0.28f * i / (count - 1));
    }

    auto* unit = cocos2d::Node::create();
    unit->setPosition(
        cocos2d::Vec2(
            x,
            is_coop ? 215.0f : kPortraitBaseline));

    if (is_coop) {
        unit->setScale(0.85f);
    }
    enemy_layer_->addChild(unit);

    // 立绘：与玩家统一高度，锚点底部中心。
    cocos2d::Sprite* portrait =
        cocos2d::Sprite::create(EnemyPortraitPath(enemy.def_id));
    if (portrait == nullptr) {
      // 没有立绘素材时用色块占位，保证仍是同样高度的可点击目标。
      portrait = cocos2d::Sprite::create();
      portrait->setContentSize(cocos2d::Size(300.0f, kPortraitHeight));
      auto* box = cocos2d::LayerColor::create(
          cocos2d::Color4B(110, 90, 130, 255), 300.0f, kPortraitHeight);
      box->setPosition(cocos2d::Vec2(-150.0f, 0.0f));
      portrait->addChild(box);
    }
    portrait->setAnchorPoint(cocos2d::Vec2(0.5f, 0.0f));
    const cocos2d::Size isize = portrait->getContentSize();
    float portrait_scale = isize.height > 0.0f ? kPortraitHeight / isize.height : 1.0f;
    float header_offset = 0.0f;
    if (pair_layout && isize.width > 0.0f && isize.height > 0.0f) {
      // 只缩放立绘，血条、名称和意图整体跟随头顶，保持字号。
      const float slot_width = visible.width * 0.196f;
      portrait_scale = std::min(portrait_scale,
          slot_width / (unit->getScale() * isize.width));
      header_offset = isize.height * portrait_scale - kPortraitHeight;
    }
    portrait->setScale(portrait_scale);
    unit->addChild(portrait);
    enemy_hits_.emplace_back(enemy.enemy_id, portrait);
    fprintf(stderr, "[BattleScene] enemy id=%d x=%.1f\n", enemy.enemy_id, x);

    // 血条：背景槽 + 按比例缩放的填充（复用玩家血条的底槽，填充用敌人蓝条）。
    if (auto* bar_bg = cocos2d::Sprite::create("images/battle/blood_bg.png")) {
      bar_bg->setAnchorPoint(cocos2d::Vec2(0.5f, 0.0f));  // 底部中心
      bar_bg->setPosition(cocos2d::Vec2(0.0f, kEnemyBarBottom + header_offset));
      unit->addChild(bar_bg);

      if (auto* bar_fill =
              cocos2d::Sprite::create("images/battle/enemy_blood_fill.png")) {
        bar_fill->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));  // 左中，从右往左收缩
        bar_fill->setPosition(cocos2d::Vec2(
            0.0f, bar_bg->getContentSize().height * 0.5f));
        const float ratio = std::max(
            0.0f, std::min(1.0f, static_cast<float>(enemy.hp) / enemy.max_hp));
        if (hit) {
          // 受击：血条从受击前比例平滑掉到当前比例。
          bar_fill->setScaleX(prev_ratio);
          bar_fill->runAction(cocos2d::ScaleTo::create(0.25f, ratio, 1.0f));
        } else {
          bar_fill->setScaleX(ratio);
        }
        bar_bg->addChild(bar_fill);
      }
    }

    // 名字 + 血量，放在血条上方。
    std::string hp_text = enemy.name + "  HP " + std::to_string(enemy.hp) +
                          "/" + std::to_string(enemy.max_hp);
    if (enemy.block > 0) {
      hp_text += "  护盾 " + std::to_string(enemy.block);
    }
    auto* hp_label = MakeLabel(hp_text, kSmallSize, kTextColor);
    hp_label->setPosition(cocos2d::Vec2(0.0f, kEnemyNameY + header_offset));
    unit->addChild(hp_label);

    // 意图图标 + 数值文字，放在名字上方。
    std::string intent_icon_path;
    if (enemy.intent.kind == "attack" ||
        enemy.intent.kind == "attack_defend") {
      intent_icon_path = "images/battle/intent_attack.png";
    } else if (enemy.intent.kind == "defend") {
      intent_icon_path = "images/battle/intent_defend.png";
    } else if (enemy.intent.kind == "buff") {
      intent_icon_path = "images/battle/intent_buff.png";
    } else if (enemy.intent.kind == "debuff") {
      intent_icon_path = "images/battle/intent_debuff.png";
    }

    float intent_x = -40.0f;
    if (!intent_icon_path.empty()) {
      if (auto* icon = cocos2d::Sprite::create(intent_icon_path)) {
        icon->setScale(0.55f);
        icon->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
        icon->setPosition(cocos2d::Vec2(-46.0f, kEnemyIntentY + header_offset));
        unit->addChild(icon);
        intent_x = -46.0f + 26.0f;
      }
    }
    auto* intent_label =
        MakeLabel(FormatIntent(enemy.intent), kSmallSize, kTextColor);
    intent_label->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
    intent_label->setPosition(cocos2d::Vec2(intent_x, kEnemyIntentY + header_offset));
    unit->addChild(intent_label);

    // 受击动画：立绘红色闪一下 + 左右晃动（和玩家 PlayHit 一致）。
    if (hit) {
      auto* flash = cocos2d::Sequence::create(
          cocos2d::TintTo::create(0.06f, 255, 80, 80),
          cocos2d::TintTo::create(0.10f, 255, 255, 255),
          nullptr);
      auto* shake = cocos2d::Sequence::create(
          cocos2d::MoveBy::create(0.04f, cocos2d::Vec2(6.0f, 0.0f)),
          cocos2d::MoveBy::create(0.04f, cocos2d::Vec2(-12.0f, 0.0f)),
          cocos2d::MoveBy::create(0.04f, cocos2d::Vec2(6.0f, 0.0f)),
          nullptr);
      portrait->runAction(cocos2d::Spawn::create(flash, shake, nullptr));
    }

    // 命中测试由 BuildLayout 里挂在 enemy_layer_ 上的单一监听器统一处理。
  }

  // 受击动画已经消费完，清空标记。
  enemy_hit_prev_ratio_.clear();
}

const Card* BattleScene::SelectedCardDef() const {
  if (driver_ == nullptr || selected_card_ == kNoCard) {
    return nullptr;
  }
  const GameState& state = driver_->state();
  for (const auto& player : state.players) {
    if (player.player_id != local_player_) {
      continue;
    }
    for (const auto& card : player.hand) {
      if (card.instance_id == selected_card_) {
        return GameContext::Get().cards().GetPrototype(card.def_id);
      }
    }
  }
  return nullptr;
}

void BattleScene::OnCardClicked(int card_instance_id) {
  // 再点一次同一张牌 = 取消选中。
  if (selected_card_ == card_instance_id) {
    selected_card_ = kNoCard;
    Refresh();
    return;
  }
  selected_card_ = card_instance_id;
  Refresh();
}

void BattleScene::OnSelfClicked() {
  if (driver_ == nullptr || selected_card_ == kNoCard) {
    return;
  }
  const Card* def = SelectedCardDef();
  if (def == nullptr) {
    return;
  }
  // 需要敌人目标的牌不在这里结算，避免把攻击牌打到自己身上。
  if (def->target_type() == TargetType::kSingleEnemy ||
      def->target_type() == TargetType::kAllEnemies) {
    return;
  }
  // 对自己生效的牌（self / none / single_ally / all_allies）：
  // 点自己的立绘即出牌，target_player 填本地玩家。
  // 先把选牌清掉再提交：SubmitPlayCard 内部会触发 OnStateChanged → Refresh，
  // 这里不再重复 Refresh，否则会把刚建的受击动画节点立即销毁。
  const int card_instance_id = selected_card_;
  selected_card_ = kNoCard;
  driver_->SubmitPlayCard(card_instance_id, kNoEnemy, local_player_);
  ShowActionError();
}

void BattleScene::OnEnemyClicked(int enemy_id) {
  fprintf(stderr, "[BattleScene] OnEnemyClicked enemy_id=%d\n", enemy_id);  // 临时调试
  if (driver_ == nullptr || selected_card_ == kNoCard) {
    return;
  }
  const Card* def = SelectedCardDef();
  if (def == nullptr) {
    return;
  }
  // 对自己生效的牌不应该点到敌人身上结算。
  if (def->target_type() != TargetType::kSingleEnemy &&
      def->target_type() != TargetType::kAllEnemies) {
    return;
  }
  // 先把选牌清掉再提交：SubmitPlayCard 内部会触发 OnStateChanged → Refresh，
  // 这里不再重复 Refresh，否则会把刚建的受击动画节点立即销毁。
  const int card_instance_id = selected_card_;
  selected_card_ = kNoCard;
  driver_->SubmitPlayCard(card_instance_id, enemy_id, kNoPlayer);
  ShowActionError();
}

void BattleScene::OnEndTurnClicked() {
  if (driver_ != nullptr && driver_->CanAct()) {
    driver_->SubmitEndTurn();
    ShowActionError();
  }
}

void BattleScene::ShowActionError() {
  std::string message;
  if (auto* local = dynamic_cast<LocalBattleDriver*>(driver_)) {
    message = local->last_error();
  } else if (auto* room = dynamic_cast<RoomManager*>(driver_)) {
    message = room->LastError();
  }
  if (message.empty()) {
    last_action_error_.clear();
    return;
  }
  if (message == last_action_error_) {
    return;
  }
  last_action_error_ = message;
  const cocos2d::Size visible =
      cocos2d::Director::getInstance()->getVisibleSize();
  SpawnFloatingText(message,
                    cocos2d::Vec2(visible.width * 0.5f,
                                  visible.height * 0.58f),
                    cocos2d::Color3B(255, 110, 110));
}

void BattleScene::OnBack() {
  // D 的 SceneManager 合并后，用 SetOnBack 设成 Go(kMainMenu)；
  // 没设置时退回上一场景，方便单独调试。
  if (on_back_) {
    on_back_();
    return;
  }
  cocos2d::Director::getInstance()->popScene();
}

void BattleScene::OnDrawPileClicked() {
  ShowPileOverlay(true);
}

void BattleScene::OnDiscardPileClicked() {
  ShowPileOverlay(false);
}

void BattleScene::ClosePileOverlay() {
  if (pile_overlay_ != nullptr) {
    pile_overlay_->removeFromParent();
    pile_overlay_ = nullptr;
  }
}

void BattleScene::ShowLogOverlay() {
  ClosePileOverlay();

  auto* director = cocos2d::Director::getInstance();
  const auto size = director->getVisibleSize();
  const auto origin = director->getVisibleOrigin();

  auto* overlay = cocos2d::LayerColor::create(
      cocos2d::Color4B(0, 0, 0, 210), size.width, size.height);
  overlay->setPosition(origin);
  addChild(overlay, 20);
  pile_overlay_ = overlay;

  auto* title = MakeLabel("战斗日志", 30, kAccentColor);
  title->setPosition(origin + cocos2d::Vec2(
      size.width * 0.5f, size.height * 0.90f));
  overlay->addChild(title);

  std::string text;
  if (auto* local = dynamic_cast<LocalBattleDriver*>(driver_)) {
    text = local->log().ToText();
  } else {
    for (const auto& line : log_lines_) {
      text += line;
      text += '\n';
    }
  }

  // 只显示最后 18 行，避免长战斗把整个屏幕撑满。
  std::vector<std::string> lines;
  std::size_t start = 0;
  while (start < text.size()) {
    const std::size_t end = text.find('\n', start);
    if (end == std::string::npos) {
      if (start < text.size()) {
        lines.push_back(text.substr(start));
      }
      break;
    }
    lines.push_back(text.substr(start, end - start));
    start = end + 1;
  }
  constexpr std::size_t kMaxLines = 18;
  if (lines.size() > kMaxLines) {
    lines.erase(lines.begin(), lines.end() - kMaxLines);
  }
  std::string tail;
  for (const auto& line : lines) {
    tail += line;
    tail += '\n';
  }

  auto* body = MakeLabel(tail, kSmallSize, kTextColor);
  body->setWidth(size.width * 0.78f);
  body->setAlignment(cocos2d::TextHAlignment::LEFT);
  body->setAnchorPoint(cocos2d::Vec2(0.0f, 1.0f));
  body->setPosition(origin + cocos2d::Vec2(
      size.width * 0.11f, size.height * 0.82f));
  overlay->addChild(body);

  auto* close_label = MakeLabel("关闭", kBodySize, kAccentColor);
  auto* close_item = cocos2d::MenuItemLabel::create(
      close_label, [this](cocos2d::Ref*) { ClosePileOverlay(); });
  auto* close_menu = cocos2d::Menu::create(close_item, nullptr);
  close_menu->setPosition(origin + cocos2d::Vec2(
      size.width * 0.5f, size.height * 0.12f));
  overlay->addChild(close_menu);

  auto* swallow = cocos2d::EventListenerTouchOneByOne::create();
  swallow->setSwallowTouches(true);
  swallow->onTouchBegan = [](cocos2d::Touch*, cocos2d::Event*) {
    return true;
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(swallow, overlay);
}

void BattleScene::ShowPileOverlay(bool draw_pile) {
  if (driver_ == nullptr) {
    return;
  }
  ClosePileOverlay();

  const GameState& state = driver_->state();
  const PlayerSnapshot* local = nullptr;
  for (const auto& player : state.players) {
    if (player.player_id == local_player_) {
      local = &player;
      break;
    }
  }
  if (local == nullptr) {
    return;
  }

  const auto& cards = draw_pile ? local->draw_pile : local->discard_pile;
  const cocos2d::Size visible =
      cocos2d::Director::getInstance()->getVisibleSize();
  const cocos2d::Vec2 origin =
      cocos2d::Director::getInstance()->getVisibleOrigin();

  // 深灰色半透明蒙版，下层战斗界面仍隐约可见。
  auto* overlay = cocos2d::LayerColor::create(
      cocos2d::Color4B(30, 30, 30, 200), visible.width, visible.height);
  overlay->setPosition(origin);
  // 牌堆蒙版要盖住暂停/返回层（PauseLayer 在场景 z=9000），
  // 所以挂到场景根节点并放在更高层。
  if (auto* scene_parent = getParent()) {
    scene_parent->addChild(overlay, 10000);
  } else {
    addChild(overlay, 100);
  }
  pile_overlay_ = overlay;

  const std::string title_path = draw_pile
      ? "images/battle/btn_draw_pile.png"
      : "images/battle/btn_discard_pile.png";
  if (auto* title = cocos2d::Sprite::create(title_path)) {
    const auto title_size = title->getContentSize();
    if (title_size.width > 0.0f) {
      title->setScale(300.0f / title_size.width);
    }
    title->setPosition(cocos2d::Vec2(
        origin.x + visible.width * 0.5f,
        origin.y + visible.height - 55.0f));
    overlay->addChild(title, 1);
  }

  auto* close_label = MakeLabel("关闭", kBodySize, kTextColor);
  auto* close_item = cocos2d::MenuItemLabel::create(
      close_label, [this](cocos2d::Ref*) { ClosePileOverlay(); });
  auto* close_menu = cocos2d::Menu::create(close_item, nullptr);
  close_menu->setPosition(cocos2d::Vec2(
      origin.x + visible.width - 80.0f,
      origin.y + visible.height - 50.0f));
  overlay->addChild(close_menu, 2);

  // 卡牌列表：竖直滚动。
  const float scroll_w = visible.width - 160.0f;
  const float scroll_h = visible.height - 170.0f;
  auto* scroll = cocos2d::ui::ScrollView::create();
  scroll->setContentSize(cocos2d::Size(scroll_w, scroll_h));
  scroll->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
  scroll->setPosition(cocos2d::Vec2(origin.x + 80.0f, origin.y + 60.0f));
  scroll->setDirection(cocos2d::ui::ScrollView::Direction::VERTICAL);
  scroll->setBounceEnabled(true);
  scroll->setScrollBarEnabled(true);
  scroll->setScrollBarAutoHideEnabled(false);
  overlay->addChild(scroll, 1);

  const float card_w = 150.0f;
  const float card_h = 200.0f;
  const float gap = 20.0f;
  const float margin = 20.0f;
  const int columns = 5;
  const int count = static_cast<int>(cards.size());
  const int rows = std::max(1, (count + columns - 1) / columns);
  const float content_h =
      margin * 2.0f + rows * card_h + (rows - 1) * gap;
  const float inner_h = std::max(scroll_h, content_h);
  scroll->setInnerContainerSize(cocos2d::Size(scroll_w, inner_h));

  auto* inner = scroll->getInnerContainer();
  if (content_h > scroll_h) {
    auto* hint = MakeLabel("拖动或滚轮向下查看全部卡牌", 16, kTextColor);
    hint->setPosition(cocos2d::Vec2(
        origin.x + visible.width * 0.5f, origin.y + 30.0f));
    overlay->addChild(hint, 1);
  }

  // 鼠标滚轮：向下滚动牌堆列表。
  auto* wheel_listener = cocos2d::EventListenerMouse::create();
  wheel_listener->onMouseScroll = [scroll](cocos2d::Event* event) {
    auto* mouse_event = static_cast<cocos2d::EventMouse*>(event);
    auto* inner_container = scroll->getInnerContainer();
    const float min_y = scroll->getContentSize().height -
                        inner_container->getContentSize().height;
    if (min_y >= 0.0f) {
      return;
    }
    // ScrollView 初始位于顶部（inner y = min_y）；向下滚动需要增大 y。
    float y = inner_container->getPositionY() +
              mouse_event->getScrollY() * 40.0f;
    y = std::max(min_y, std::min(0.0f, y));
    inner_container->setPositionY(y);
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(
      wheel_listener, scroll);

  if (count == 0) {
    auto* empty = MakeLabel("牌堆为空", kBodySize, kTextColor);
    empty->setPosition(cocos2d::Vec2(scroll_w * 0.5f, scroll_h * 0.5f));
    inner->addChild(empty);
  } else {
    const float row_width = columns * card_w + (columns - 1) * gap;
    const float start_x =
        (scroll_w - row_width) * 0.5f + card_w * 0.5f;
    const auto& card_defs = GameContext::Get().cards();

    for (int i = 0; i < count; ++i) {
      const int row = i / columns;
      const int col = i % columns;
      const float x = start_x + col * (card_w + gap);
      const float y =
          inner_h - margin - row * (card_h + gap) - card_h * 0.5f;

      const CardDefId& def_id = cards[i].def_id;
      const Card* def = card_defs.GetPrototype(def_id);
      auto* card = cocos2d::Sprite::create("cards/art/" + def_id + ".png");
      if (card != nullptr) {
        const auto s = card->getContentSize();
        if (s.width > 0.0f && s.height > 0.0f) {
          card->setScale(card_w / s.width);
        }
        card->setPosition(cocos2d::Vec2(x, y));
        inner->addChild(card);
      } else {
        auto* placeholder = cocos2d::LayerColor::create(
            cocos2d::Color4B(60, 60, 60, 255), card_w, card_h);
        placeholder->setPosition(cocos2d::Vec2(x, y));
        inner->addChild(placeholder);
        auto* name = MakeLabel(
            def != nullptr ? def->name() : def_id, 14, kTextColor);
        name->setPosition(cocos2d::Vec2(x, y));
        inner->addChild(name);
      }
    }
  }

  // 蒙版拦截下层点击；子节点（滚动列表、关闭按钮）优先接收触摸。
  auto* swallow = cocos2d::EventListenerTouchOneByOne::create();
  swallow->setSwallowTouches(true);
  swallow->onTouchBegan = [](cocos2d::Touch*, cocos2d::Event*) {
    return true;
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(swallow, overlay);
}

void BattleScene::OnEvent(const BattleEvent& event) {
    if (coop_view_ != nullptr)
    {
        coop_view_->OnBattleEvent(event);
    }

  if (!event.text.empty()) {
    AppendLog(event.text);
  }

  if (event.kind == EventKind::kCardPlayed &&
      event.source_player == local_player_) {
    AudioManager::Get().PlayCard();
  }

  if (event.kind == EventKind::kDamageDealt) {
    if (event.blocked > 0) {
      AudioManager::Get().PlayBlock();
    }
    if (event.hp_loss > 0) {
      AudioManager::Get().PlayHit();
    }

    const cocos2d::Size visible =
        cocos2d::Director::getInstance()->getVisibleSize();

    if (event.target_enemy != kNoEnemy) {
      cocos2d::Vec2 pos(visible.width * 0.78f,
                        kPortraitBaseline + kPortraitHeight * 0.6f);
      for (const auto& hit : enemy_hits_) {
        if (hit.first == event.target_enemy && hit.second != nullptr) {
          pos = hit.second->convertToWorldSpace(cocos2d::Vec2(
              0.0f, hit.second->getContentSize().height * 0.6f));
          break;
        }
      }
      SpawnFloatingText("-" + std::to_string(event.hp_loss), pos,
                        cocos2d::Color3B(255, 110, 110));
      if (enemy_layer_ != nullptr) {
        ShakeNode(enemy_layer_, 8.0f);
      }
    } else if (event.target_player == local_player_) {
      cocos2d::Vec2 pos(visible.width * 0.24f,
                        kPortraitBaseline + kPortraitHeight * 0.6f);
      if (character_ != nullptr) {
        pos = character_->convertToWorldSpace(cocos2d::Vec2(
            0.0f, character_->getContentSize().height * 0.6f));
      }
      SpawnFloatingText("-" + std::to_string(event.hp_loss), pos,
                        cocos2d::Color3B(255, 110, 110));
      if (player_layer_ != nullptr) {
        ShakeNode(player_layer_, 6.0f);
      }
    }
  }

  if (event.kind == EventKind::kBlockGained) {
    AudioManager::Get().PlayBlock();
  }

  // 敌人受击：记录被打前血量比例，RebuildEnemies 重建时据此播放掉血动画。
  // 注意：事件回调发生在 PublishState 之前，driver_->state() 此刻还是受击前的快照。
  if (event.kind == EventKind::kDamageDealt && event.target_enemy != kNoEnemy) {
    float prev_ratio = 1.0f;
    if (driver_ != nullptr) {
      const GameState& state = driver_->state();
      for (const auto& enemy : state.enemies) {
        if (enemy.enemy_id == event.target_enemy) {
          prev_ratio = enemy.max_hp > 0
                           ? static_cast<float>(enemy.hp) /
                                 static_cast<float>(enemy.max_hp)
                           : 1.0f;
          break;
        }
      }
    }
    enemy_hit_prev_ratio_[event.target_enemy] = prev_ratio;
  }

  if (character_ == nullptr) {
    return;
  }

  if (event.kind == EventKind::kCardPlayed &&
      event.source_player == local_player_) {
    character_->PlayAttack();
  } else if (event.kind == EventKind::kDamageDealt &&
             event.target_player == local_player_) {
    character_->PlayHit();
  } else if (event.kind == EventKind::kActorDied &&
             event.target_player == local_player_) {
    character_->PlayDeath();
  }
}

void BattleScene::OnStateChanged(const GameState& state) {
  last_seq_ = state.seq;
  Refresh();
}

void BattleScene::OnBattleEnd(BattleResult result) {
  if (battle_end_handled_) {
    return;
  }
  battle_end_handled_ = true;

  if (result == BattleResult::kVictory) {
    AudioManager::Get().PlayVictory();
  } else if (result == BattleResult::kDefeat) {
    AudioManager::Get().PlayDefeat();
  }

  if (result == BattleResult::kDefeat && character_ != nullptr) {
    character_->PlayDeath();
  }

  AppendLog(FormatResult(result));
  if (end_turn_item_ != nullptr) {
    end_turn_item_->setEnabled(false);
  }
  if (on_battle_end_) {
    on_battle_end_(result);
  }
}

void BattleScene::SetOnBattleEnd(std::function<void(BattleResult)> callback) {
  on_battle_end_ = std::move(callback);
}

void BattleScene::SetOnBack(std::function<void()> callback) {
  on_back_ = std::move(callback);
}

void BattleScene::SpawnFloatingText(const std::string& text,
                                    const cocos2d::Vec2& position,
                                    const cocos2d::Color3B& color) {
  auto* label = MakeLabel(text, 28, color);
  label->setPosition(position);
  label->setScale(0.9f);
  auto* move = cocos2d::MoveBy::create(0.65f, cocos2d::Vec2(0.0f, 64.0f));
  auto* fade = cocos2d::FadeOut::create(0.65f);
  label->runAction(cocos2d::Sequence::create(
      cocos2d::Spawn::create(move, fade, nullptr),
      cocos2d::RemoveSelf::create(), nullptr));
  addChild(label, 30);
}

void BattleScene::AppendLog(const std::string& text) {
  // 战斗日志不再显示在界面上（抽牌、选中提示等文字会干扰画面），
  // 只写到调试输出，排错时仍可在 VS 的输出窗口看到。
  if (!text.empty()) {
    CCLOG("[BattleScene] %s", text.c_str());
    log_lines_.push_back(text);
    if (log_lines_.size() > 200) {
      log_lines_.erase(log_lines_.begin());
    }
  }
}

std::string BattleScene::LocalCharacterId() const {
  if (driver_ != nullptr) {
    const GameState& state = driver_->state();
    for (const auto& player : state.players) {
      if (player.player_id == local_player_ && !player.character.empty()) {
        return player.character;
      }
    }
  }
  return "ironwall";
}

}  // namespace ccg
