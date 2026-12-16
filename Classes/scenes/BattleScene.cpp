// =============================================================================
// 文件：Classes/scenes/BattleScene.cpp
// 所有者：A
// =============================================================================
#include "scenes/BattleScene.h"
#include "scenes/SceneManager.h"
#include "app/GameContext.h"

#include <new>
#include <string>
#include <utility>

#include "ui/BattleHud.h"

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

                text += status.id + ": "
                    + std::to_string(status.stacks);
            }
  CC_SAFE_DELETE(scene);
  return nullptr;
        }

bool BattleScene::init() {
  if (!Layer::init()) {
            return false;
        }
  BuildLayout();
  Refresh();
  return true;
}

void BattleScene::BuildLayout() {
  const cocos2d::Size visible = cocos2d::Director::getInstance()->getVisibleSize();

  auto* background = cocos2d::LayerColor::create(
      cocos2d::Color4B(24, 24, 32, 255), visible.width, visible.height);
        addChild(background, -1);

  // 顶部状态栏。
  hud_ = BattleHud::Create();
  hud_->setPosition(cocos2d::Vec2(40.0f, visible.height - 40.0f));
  addChild(hud_, 10);

  // 敌人区（右侧）。
  auto* enemy_panel = cocos2d::LayerColor::create(
      cocos2d::Color4B(kPanelColor), 360.0f, 260.0f);
  enemy_panel->setPosition(cocos2d::Vec2(visible.width - 400.0f,
                                         visible.height - 340.0f));
  addChild(enemy_panel, 1);

  enemy_menu_ = cocos2d::Menu::create();
  enemy_menu_->setPosition(cocos2d::Vec2(visible.width - 380.0f,
                                         visible.height - 100.0f));
  addChild(enemy_menu_, 5);

  // 手牌区（底部）。
  hand_menu_ = cocos2d::Menu::create();
  hand_menu_->setPosition(cocos2d::Vec2(visible.width * 0.5f, 110.0f));
  addChild(hand_menu_, 5);

  // 日志区（左下）。
  log_label_ = MakeLabel("", kSmallSize, kTextColor);
  log_label_->setAnchorPoint(cocos2d::Vec2(0.0f, 1.0f));
  log_label_->setPosition(cocos2d::Vec2(40.0f, 300.0f));
  log_label_->setDimensions(520.0f, 180.0f);
  log_label_->setHorizontalAlignment(cocos2d::TextHAlignment::LEFT);
  log_label_->setVerticalAlignment(cocos2d::TextVAlignment::TOP);
  addChild(log_label_, 5);

  // 结束回合按钮（右下）。
  auto* end_label = MakeLabel("结束回合", kBodySize, kAccentColor);
  end_turn_item_ = cocos2d::MenuItemLabel::create(
      end_label, [this](cocos2d::Ref*) { OnEndTurnClicked(); });
  auto* end_menu = cocos2d::Menu::create(end_turn_item_, nullptr);
  end_menu->setPosition(cocos2d::Vec2(visible.width - 130.0f, 60.0f));
  addChild(end_menu, 5);
            }
        );

void BattleScene::Refresh() {
        if (driver_ == nullptr) {
            return;
        }

  const GameState& state = driver_->state();
  const BattleViewData data = BuildBattleView(state);

  if (hud_ != nullptr) {
    hud_->Update(data, local_player_);
        }

  RebuildEnemies(data);
  RebuildHand(data);

  if (end_turn_item_ != nullptr) {
    end_turn_item_->setEnabled(driver_->CanAct());
        }
    }

void BattleScene::RebuildHand(const BattleViewData& data) {
  if (hand_menu_ == nullptr) {
            return;
        }
  hand_menu_->removeAllChildren();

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
  const float spacing = 130.0f;
  const float start_x = -spacing * (count - 1) * 0.5f;

        for (int i = 0; i < count; ++i) {
    const CardSnapshot& card = local->hand[i];
    const std::string text = card.def_id + " (" + std::to_string(card.cost) + ")";
    auto* item = cocos2d::MenuItemLabel::create(
        MakeLabel(text, kSmallSize, kTextColor),
        [this, card](cocos2d::Ref*) { OnCardClicked(card.instance_id); });
    item->setPosition(cocos2d::Vec2(start_x + spacing * i, 0.0f));
    hand_menu_->addChild(item);
            }

            if (enemy.intent.block > 0) {
                intentText += "\nBlock: "
                    + std::to_string(enemy.intent.block);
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
    y -= 40.0f;
                }
            );

            playItem->setEnabled(playable);

            auto* menu = Menu::create(
                playItem, nullptr
            );

            menu->setPosition(
                cardWidth / 2, 20
            );

            panel->addChild(menu);
        }
    }

void BattleScene::OnCardClicked(int card_instance_id) {
  selected_card_ = card_instance_id;
  AppendLog("选中手牌 #" + std::to_string(card_instance_id));
        }

void BattleScene::OnEnemyClicked(int enemy_id) {
  if (driver_ == nullptr || selected_card_ == kNoCard) {
    AppendLog("先选一张牌，再点敌人");
            return;
        }
  driver_->SubmitPlayCard(selected_card_, enemy_id, kNoPlayer);
  selected_card_ = kNoCard;
        }

void BattleScene::OnEndTurnClicked() {
  if (driver_ != nullptr && driver_->CanAct()) {
    driver_->SubmitEndTurn();
        }

        if (snapshot->cost > player->energy) {
            hint_label_->setString(
                "Not enough energy."
            );
            return;
        }

void BattleScene::OnEvent(const BattleEvent& event) {
  if (!event.text.empty()) {
    AppendLog(event.text);
            }
            else {
                selected_card_ = instance_id;

                hint_label_->setString(
                    "Select an enemy."
                );
            }

void BattleScene::OnStateChanged(const GameState& state) {
  (void)state;
                    Refresh();
                },
                0.0f,
                "battle_refresh"
            );

            return;
        }

void BattleScene::OnBattleEnd(BattleResult result) {
  AppendLog(FormatResult(result));
  if (end_turn_item_ != nullptr) {
    end_turn_item_->setEnabled(false);
        }
  if (on_battle_end_) {
    on_battle_end_(result);
        }
        else {
            hint_label_->setString("Card rejected.");
        }

void BattleScene::SetOnBattleEnd(std::function<void(BattleResult)> callback) {
  on_battle_end_ = std::move(callback);
    }

void BattleScene::AppendLog(const std::string& text) {
  if (log_label_ == nullptr || text.empty()) {
            return;
        }

  log_text_ += text + "\n";

  int lines = 0;
  size_t cut = 0;
  for (size_t i = 0; i < log_text_.size(); ++i) {
    if (log_text_[i] == '\n') {
      ++lines;
      if (lines > 8) {
        cut = i + 1;
                break;
            }
        }

        if (!validTarget) {
            return;
        }

        const uint32_t oldSeq = state.seq;

        driver_->SubmitPlayCard(
            selected_card_,
            enemy_id,
            kNoPlayer
        );

        selected_card_ = kNoCard;

        if (driver_->state().seq != oldSeq) {
            hint_label_->setString("Card played.");
        }
        else {
            hint_label_->setString("Card rejected.");
        }

        scheduleOnce(
            [this](float) {
                Refresh();
            },
            0.0f,
            "battle_refresh"
        );
    }


    void BattleScene::OnEndTurn()
    {
        if (!driver_->CanAct()) {
            return;
        }

        selected_card_ = kNoCard;

        driver_->SubmitEndTurn();

        hint_label_->setString(
            "Turn ended."
        );

        scheduleOnce(
            [this](float) {
                Refresh();
            },
            0.0f,
            "battle_refresh"
        );
    }


    void BattleScene::HandleBattleEnd(BattleResult result)
    {
        battle_end_handled_ = true;
        selected_card_ = kNoCard;

        const auto* player = FindPlayer(
            driver_->state(), kLocalPlayer
        );

        const int remainingHp =
            player != nullptr ? player->hp : 0;

        // 将真实战斗结果写回冒险状态
        GameContext::Get().run().ApplyBattleResult(
            result,
            remainingHp
        );

        Refresh();

        if (result == BattleResult::kVictory) {

            hint_label_->setString(
                "Victory! All enemies defeated."
            );

            MessageBox(
                "You won the battle!",
                "Victory"
            );
        }
        else {

            hint_label_->setString(
                "Defeat! Your adventure has ended."
            );

            MessageBox(
                "You lost the battle.",
                "Defeat"
            );
        }
  if (cut > 0) {
    log_text_ = log_text_.substr(cut);
    }
  log_label_->setString(log_text_);
    }

}  // namespace ccg
