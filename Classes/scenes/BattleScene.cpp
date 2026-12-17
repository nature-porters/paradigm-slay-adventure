// =============================================================================
// 文件：Classes/scenes/BattleScene.cpp
// 所有者：A
// =============================================================================
#include "scenes/BattleScene.h"

#include <algorithm>
#include <new>
#include <string>
#include <utility>

#include "ui/BattleHud.h"

#include "app/GameContext.h"
#include "cards/Card.h"
#include "ui/CardView.h"
#include "ui/CharacterView.h"
#include "battle/LocalBattleDriver.h"

namespace ccg {
namespace {

const cocos2d::Color3B kTextColor(235, 235, 245);
const cocos2d::Color3B kAccentColor(230, 180, 80);
const cocos2d::Color3B kPanelColor(38, 38, 52);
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

  // 战斗在场景创建之前就 Start 了，这里补挂观察者，才能收到事件和结束回调。
  if (auto* local = dynamic_cast<LocalBattleDriver*>(driver_)) {
    local->SetObserver(this);
  }

  scheduleUpdate();  // 不调用这句，update() 永远不会执行
  Refresh();
  last_seq_ = (driver_ != nullptr) ? driver_->state().seq : 0;
  return true;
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
}

void BattleScene::BuildLayout() {
  const cocos2d::Size visible = cocos2d::Director::getInstance()->getVisibleSize();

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

  // 三个分层节点：玩家、敌人、手牌，刷新时只清自己那层。
  player_layer_ = cocos2d::Node::create();
  addChild(player_layer_, 2);

  enemy_layer_ = cocos2d::Node::create();
  addChild(enemy_layer_, 2);

  hand_layer_ = cocos2d::Node::create();
  addChild(hand_layer_, 3);

  // 玩家角色立绘/动画。点自己的立绘可以打出对自己生效的牌。
  character_ = CharacterView::Create(LocalCharacterId());
  if (character_ != nullptr) {
    character_->setPosition(cocos2d::Vec2(visible.width * 0.24f, 150.0f));
    character_->setScale(0.8f);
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

  // 敌人区（右侧）。
  auto* enemy_panel = cocos2d::LayerColor::create(
      cocos2d::Color4B(kPanelColor), 360.0f, 260.0f);
  enemy_panel->setPosition(cocos2d::Vec2(visible.width - 400.0f,
                                         visible.height - 340.0f));
  addChild(enemy_panel, 1);

  enemy_menu_ = cocos2d::Menu::create();
  enemy_menu_->setPosition(cocos2d::Vec2(visible.width - 380.0f,
                                         visible.height - 100.0f));
  enemy_layer_->addChild(enemy_menu_, 5);

  // 手牌区（底部）。CardView 继承 Node，不是 MenuItem，
  // 必须放在普通 Node 容器中，不能 addChild 到 cocos2d::Menu。
  hand_layer_->setPosition(
      cocos2d::Vec2(visible.width * 0.5f, 110.0f));

  // 结束回合按钮（右下）：使用 images/battle/btn_end_turn.png 图片按钮。
  end_turn_item_ = cocos2d::MenuItemImage::create(
      "images/battle/btn_end_turn.png",
      "images/battle/btn_end_turn.png",
      [this](cocos2d::Ref*) { OnEndTurnClicked(); });
  if (end_turn_item_ != nullptr) {
    end_turn_item_->setScale(0.22f);
  }
  auto* end_menu = cocos2d::Menu::create(end_turn_item_, nullptr);
  end_menu->setPosition(cocos2d::Vec2(visible.width - 130.0f, 60.0f));
  addChild(end_menu, 5);

  // 返回按钮（右上角）。
  auto* back_label = MakeLabel("返回", kBodySize, kTextColor);
  auto* back_item = cocos2d::MenuItemLabel::create(
      back_label, [this](cocos2d::Ref*) { OnBack(); });
  auto* back_menu = cocos2d::Menu::create(back_item, nullptr);
  back_menu->setPosition(cocos2d::Vec2(visible.width - 60.0f,
                                       visible.height - 40.0f));
  addChild(back_menu, 10);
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
  // 卡牌放大后手牌可能超出屏幕宽度：牌多时自动缩小间距（允许轻微重叠）。
  const float available = 1240.0f;
  const float spacing = std::min(
      CardView::kWidth + 15.0f,
      available / std::max(1, count));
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
  if (enemy_menu_ == nullptr) {
    return;
  }
  enemy_menu_->removeAllChildren();

  float y = 0.0f;
  for (const auto& enemy : data.enemies) {
    if (enemy.hp <= 0) {
      continue;
    }
    std::string text = enemy.name + "  HP " + std::to_string(enemy.hp) + "/" +
                       std::to_string(enemy.max_hp);
    if (enemy.block > 0) {
      text += "  护盾 " + std::to_string(enemy.block);
    }
    auto* item = cocos2d::MenuItemLabel::create(
        MakeLabel(text, kSmallSize, kTextColor),
        [this, enemy](cocos2d::Ref*) { OnEnemyClicked(enemy.enemy_id); });
    item->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
    item->setPosition(cocos2d::Vec2(0.0f, y));
    enemy_menu_->addChild(item);

    // 目前只有 slime / cultist 的素材 id 与敌人定义完全一致；
    // 其余敌人不乱配图，仍显示文字，等对应立绘后再补。
    std::string portrait_path;
    if (enemy.def_id == "slime") {
      portrait_path = "enemies/portrait_green_slime.png";
    } else if (enemy.def_id == "cultist") {
      portrait_path = "enemies/portrait_cultist.png";
    }
    if (!portrait_path.empty()) {
      if (auto* portrait = cocos2d::Sprite::create(portrait_path)) {
        portrait->setScale(90.0f / portrait->getContentSize().width);
        portrait->setPosition(cocos2d::Vec2(50.0f, 58.0f));
        item->addChild(portrait);
      }
    }

    // 意图图标 + 数值文字（images/battle/intent_*.png）。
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
    const float text_width = item->getContentSize().width;
    if (!intent_icon_path.empty()) {
      if (auto* icon = cocos2d::Sprite::create(intent_icon_path)) {
        icon->setScale(0.55f);
        icon->setPosition(cocos2d::Vec2(text_width + 30.0f, 0.0f));
        item->addChild(icon);
      }
    }
    auto* intent_label =
        MakeLabel(FormatIntent(enemy.intent), kSmallSize, kTextColor);
    intent_label->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
    intent_label->setPosition(cocos2d::Vec2(text_width + 56.0f, 0.0f));
    item->addChild(intent_label);

    y -= 130.0f;
  }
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
  driver_->SubmitPlayCard(selected_card_, kNoEnemy, local_player_);
  selected_card_ = kNoCard;
  Refresh();
}

void BattleScene::OnEnemyClicked(int enemy_id) {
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
  driver_->SubmitPlayCard(selected_card_, enemy_id, kNoPlayer);
  selected_card_ = kNoCard;
  Refresh();
}

void BattleScene::OnEndTurnClicked() {
  if (driver_ != nullptr && driver_->CanAct()) {
    driver_->SubmitEndTurn();
  }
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

void BattleScene::OnEvent(const BattleEvent& event) {
  if (!event.text.empty()) {
    AppendLog(event.text);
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

void BattleScene::AppendLog(const std::string& text) {
  // 战斗日志不再显示在界面上（抽牌、选中提示等文字会干扰画面），
  // 只写到调试输出，排错时仍可在 VS 的输出窗口看到。
  if (!text.empty()) {
    CCLOG("[BattleScene] %s", text.c_str());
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
