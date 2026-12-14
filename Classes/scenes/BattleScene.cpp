#include "scenes/BattleScene.h"
#include "scenes/SceneManager.h"
#include "app/GameContext.h"

#include <algorithm>
#include <sstream>

USING_NS_CC;

namespace ccg {

    namespace {

        // 当前阶段为单机模式，本地玩家编号为 0
        constexpr int kLocalPlayer = 0;

        // 根据玩家编号查找状态快照
        const PlayerSnapshot* FindPlayer(
            const GameState& state, int id)
        {
            for (const auto& player : state.players) {
                if (player.player_id == id) {
                    return &player;
                }
            }

            return nullptr;
        }

        // 根据实例编号查找手牌
        const CardSnapshot* FindCard(
            const PlayerSnapshot& player, int instance_id)
        {
            for (const auto& card : player.hand) {
                if (card.instance_id == instance_id) {
                    return &card;
                }
            }

            return nullptr;
        }

        // 创建通用文字
        Label* MakeLabel(
            const std::string& text,
            float font_size,
            const Color3B& color = Color3B::WHITE)
        {
            auto* label = Label::createWithSystemFont(
                text, "Arial", font_size
            );

            label->setColor(color);
            return label;
        }

        // 创建矩形背景
        LayerColor* MakePanel(
            float width, float height,
            const Color4B& color)
        {
            return LayerColor::create(
                color, width, height
            );
        }

        // 将状态列表转换为文字
        std::string StatusText(
            const std::vector<StatusSnapshot>& statuses)
        {
            std::string text;

            for (const auto& status : statuses) {
                if (!text.empty()) {
                    text += "  ";
                }

                text += status.id + ": "
                    + std::to_string(status.stacks);
            }

            return text.empty() ? "None" : text;
        }

    } // namespace


    bool BattleScene::init()
    {
        if (!Scene::init()) {
            return false;
        }

        driver_ = &GameContext::Get().battle();

        const auto size =
            Director::getInstance()->getVisibleSize();

        const auto origin =
            Director::getInstance()->getVisibleOrigin();

        // 背景
        auto* background = LayerColor::create(
            Color4B(20, 28, 41, 255)
        );

        addChild(background, -1);

        // 顶部回合信息
        round_label_ = MakeLabel(
            "BATTLE", 30,
            Color3B(231, 213, 173)
        );

        round_label_->setPosition(
            origin.x + size.width / 2,
            origin.y + size.height - 40
        );

        addChild(round_label_);

        // 操作提示
        hint_label_ = MakeLabel(
            "Select a card to play.", 20
        );

        hint_label_->setPosition(
            origin.x + size.width / 2,
            origin.y + 265
        );

        addChild(hint_label_);

        // 创建三个显示区域
        player_layer_ = Node::create();
        enemy_layer_ = Node::create();
        hand_layer_ = Node::create();

        addChild(player_layer_);
        addChild(enemy_layer_);
        addChild(hand_layer_);

        // 结束回合按钮
        auto* endLabel = MakeLabel(
            "End Turn", 26,
            Color3B(231, 213, 173)
        );

        end_turn_item_ = MenuItemLabel::create(
            endLabel,
            [this](Ref*) {
                OnEndTurn();
            }
        );

        // 返回主菜单按钮
        auto* backLabel = MakeLabel(
            "Back to Menu", 20
        );

        auto* backItem = MenuItemLabel::create(
            backLabel,
            [this](Ref*) {
                OnBack();
            }
        );

        auto* menu = Menu::create(
            end_turn_item_,
            backItem,
            nullptr
        );

        menu->setPosition(Vec2::ZERO);

        end_turn_item_->setPosition(
            origin.x + size.width - 100,
            origin.y + 125
        );

        backItem->setPosition(
            origin.x + 100,
            origin.y + size.height - 40
        );

        addChild(menu, 2);

        // 首次渲染
        Refresh();

        // 每帧检查战斗状态
        scheduleUpdate();

        return true;
    }


    void BattleScene::update(float dt)
    {
        (void)dt;

        if (driver_ == nullptr) {
            return;
        }

        const auto& state = driver_->state();

        // 状态版本变化后重新绘制
        if (state.seq != last_seq_) {
            selected_card_ = kNoCard;
            Refresh();
        }

        // 战斗结束只处理一次
        if (state.result != BattleResult::kNone
            && !battle_end_handled_) {

            HandleBattleEnd(state.result);
        }
    }


    void BattleScene::Refresh()
    {
        if (driver_ == nullptr) {
            return;
        }

        const auto& state = driver_->state();

        last_seq_ = state.seq;

        std::string title =
            "BATTLE  |  ROUND "
            + std::to_string(state.round);

        if (state.result == BattleResult::kVictory) {
            title += "  |  VICTORY";
        }
        else if (state.result == BattleResult::kDefeat) {
            title += "  |  DEFEAT";
        }
        else if (driver_->CanAct()) {
            title += "  |  YOUR TURN";
        }
        else {
            title += "  |  WAITING";
        }

        round_label_->setString(title);

        RenderPlayers();
        RenderEnemies();
        RenderHand();

        end_turn_item_->setEnabled(
            driver_->CanAct()
        );
    }


    void BattleScene::RenderPlayers()
    {
        player_layer_->removeAllChildren();

        const auto& state = driver_->state();

        const auto origin =
            Director::getInstance()->getVisibleOrigin();

        const auto size =
            Director::getInstance()->getVisibleSize();

        int index = 0;

        for (const auto& player : state.players) {

            const float x = origin.x + 35;
            const float y = origin.y
                + size.height - 340 - index * 220;

            auto* panel = MakePanel(
                270, 250,
                Color4B(36, 52, 73, 255)
            );

            panel->setPosition(x, y);
            player_layer_->addChild(panel);

            std::string name = player.character;

            const auto* def =
                GameContext::Get().characters().Get(
                    player.character
                );

            if (def != nullptr) {
                name = def->name;
            }

            auto* nameLabel = MakeLabel(
                name, 28,
                Color3B(231, 213, 173)
            );

            nameLabel->setPosition(135, 220);
            panel->addChild(nameLabel);

            // 生命值
            auto* hpLabel = MakeLabel(
                "HP: " + std::to_string(player.hp)
                + " / " + std::to_string(player.max_hp),
                22
            );

            hpLabel->setPosition(135, 180);
            panel->addChild(hpLabel);

            // 生命条背景
            auto* hpBackground = MakePanel(
                220, 12,
                Color4B(70, 80, 95, 255)
            );

            hpBackground->setPosition(25, 150);
            panel->addChild(hpBackground);

            float ratio = 0.0f;

            if (player.max_hp > 0) {
                ratio = static_cast<float>(player.hp)
                    / player.max_hp;
            }

            ratio = std::clamp(ratio, 0.0f, 1.0f);

            auto* hpBar = MakePanel(
                220 * ratio, 12,
                Color4B(75, 175, 110, 255)
            );

            hpBar->setPosition(25, 150);
            panel->addChild(hpBar);

            auto* blockLabel = MakeLabel(
                "Block: " + std::to_string(player.block),
                22,
                Color3B(130, 190, 240)
            );

            blockLabel->setPosition(135, 120);
            panel->addChild(blockLabel);

            auto* energyLabel = MakeLabel(
                "Energy: "
                + std::to_string(player.energy)
                + " / "
                + std::to_string(player.max_energy),
                22,
                Color3B(240, 205, 100)
            );

            energyLabel->setPosition(135, 85);
            panel->addChild(energyLabel);

            auto* statusLabel = MakeLabel(
                "Status: " + StatusText(player.statuses),
                15
            );

            statusLabel->setPosition(135, 48);
            panel->addChild(statusLabel);

            auto* relicLabel = MakeLabel(
                "Relics: "
                + std::to_string(player.relics.size()),
                15
            );

            relicLabel->setPosition(135, 20);
            panel->addChild(relicLabel);

            ++index;
        }
    }


    void BattleScene::RenderEnemies()
    {
        enemy_layer_->removeAllChildren();

        const auto& state = driver_->state();

        const auto size =
            Director::getInstance()->getVisibleSize();

        const auto origin =
            Director::getInstance()->getVisibleOrigin();

        const int count =
            static_cast<int>(state.enemies.size());

        if (count == 0) {
            return;
        }

        const float areaWidth = size.width - 350.0f;

        const float panelWidth = std::min(
            250.0f,
            (areaWidth - 20.0f * (count + 1)) / count
        );

        const float panelHeight = 250.0f;

        const float totalWidth =
            count * panelWidth + (count - 1) * 20.0f;

        const float startX =
            origin.x + 330
            + (areaWidth - totalWidth) / 2;

        for (int i = 0; i < count; ++i) {

            const auto& enemy = state.enemies[i];

            const float x =
                startX + i * (panelWidth + 20);

            const float y =
                origin.y + size.height - 340;

            const bool alive = enemy.hp > 0;

            auto* panel = MakePanel(
                panelWidth,
                panelHeight,
                alive
                ? Color4B(65, 42, 52, 255)
                : Color4B(55, 55, 55, 255)
            );

            panel->setPosition(x, y);
            enemy_layer_->addChild(panel);

            auto* nameLabel = MakeLabel(
                enemy.name.empty()
                ? enemy.def_id : enemy.name,
                24,
                Color3B(240, 200, 200)
            );

            nameLabel->setPosition(
                panelWidth / 2, 220
            );

            panel->addChild(nameLabel);

            auto* hpLabel = MakeLabel(
                "HP: " + std::to_string(enemy.hp)
                + " / " + std::to_string(enemy.max_hp),
                20
            );

            hpLabel->setPosition(
                panelWidth / 2, 180
            );

            panel->addChild(hpLabel);

            auto* hpBackground = MakePanel(
                panelWidth - 30, 12,
                Color4B(90, 70, 75, 255)
            );

            hpBackground->setPosition(15, 150);
            panel->addChild(hpBackground);

            float ratio = 0.0f;

            if (enemy.max_hp > 0) {
                ratio = static_cast<float>(enemy.hp)
                    / enemy.max_hp;
            }

            ratio = std::clamp(ratio, 0.0f, 1.0f);

            auto* hpBar = MakePanel(
                (panelWidth - 30) * ratio,
                12,
                Color4B(195, 75, 75, 255)
            );

            hpBar->setPosition(15, 150);
            panel->addChild(hpBar);

            auto* blockLabel = MakeLabel(
                "Block: " + std::to_string(enemy.block),
                18
            );

            blockLabel->setPosition(
                panelWidth / 2, 125
            );

            panel->addChild(blockLabel);

            // 显示敌人行动意图
            std::string intentText =
                "Intent: " + enemy.intent.kind;

            if (enemy.intent.damage > 0) {
                intentText += "\nDamage: "
                    + std::to_string(enemy.intent.damage)
                    + " x "
                    + std::to_string(enemy.intent.hits);
            }

            if (enemy.intent.block > 0) {
                intentText += "\nBlock: "
                    + std::to_string(enemy.intent.block);
            }

            if (!enemy.intent.status.empty()) {
                intentText += "\n"
                    + enemy.intent.status + ": "
                    + std::to_string(enemy.intent.stacks);
            }

            auto* intentLabel = MakeLabel(
                alive ? intentText : "Defeated",
                16,
                Color3B(245, 170, 110)
            );

            intentLabel->setPosition(
                panelWidth / 2, 85
            );

            panel->addChild(intentLabel);

            auto* statusLabel = MakeLabel(
                StatusText(enemy.statuses), 14
            );

            statusLabel->setPosition(
                panelWidth / 2, 40
            );

            panel->addChild(statusLabel);

            // 选择敌人作为攻击目标
            auto* targetLabel = MakeLabel(
                alive ? "Select Target" : "Dead",
                16,
                Color3B(231, 213, 173)
            );

            auto* targetItem = MenuItemLabel::create(
                targetLabel,
                [this, id = enemy.enemy_id](Ref*) {
                    OnEnemySelected(id);
                }
            );

            targetItem->setEnabled(alive);

            auto* menu = Menu::create(
                targetItem, nullptr
            );

            menu->setPosition(
                panelWidth / 2, 15
            );

            panel->addChild(menu);
        }
    }


    void BattleScene::RenderHand()
    {
        hand_layer_->removeAllChildren();

        const auto& state = driver_->state();

        const auto* player =
            FindPlayer(state, kLocalPlayer);

        if (player == nullptr) {
            return;
        }

        const auto size =
            Director::getInstance()->getVisibleSize();

        const auto origin =
            Director::getInstance()->getVisibleOrigin();

        const int count =
            static_cast<int>(player->hand.size());

        // 显示抽牌堆、弃牌堆和消耗堆数量
        auto* deckLabel = MakeLabel(
            "Draw: " + std::to_string(player->draw_count)
            + "    Discard: "
            + std::to_string(player->discard_count)
            + "    Exhaust: "
            + std::to_string(player->exhaust_count),
            16
        );

        deckLabel->setPosition(
            origin.x + 220,
            origin.y + 20
        );

        hand_layer_->addChild(deckLabel);

        if (count == 0) {
            return;
        }

        const float availableWidth =
            size.width - 230.0f;

        const float gap = 8.0f;

        const float cardWidth = std::min(
            175.0f,
            (availableWidth - gap * (count - 1)) / count
        );

        const float cardHeight = 190.0f;

        const float totalWidth =
            count * cardWidth + (count - 1) * gap;

        const float startX =
            origin.x + (availableWidth - totalWidth) / 2
            + 15;

        for (int i = 0; i < count; ++i) {

            const auto& snapshot = player->hand[i];

            const auto* card =
                GameContext::Get().cards().GetPrototype(
                    snapshot.def_id
                );

            const bool selected =
                snapshot.instance_id == selected_card_;

            const bool playable =
                card != nullptr
                && !card->unplayable()
                && snapshot.cost <= player->energy
                && driver_->CanAct();

            Color4B color(42, 55, 75, 255);

            if (selected) {
                color = Color4B(105, 90, 48, 255);
            }
            else if (!playable) {
                color = Color4B(55, 55, 60, 255);
            }

            auto* panel = MakePanel(
                cardWidth, cardHeight, color
            );

            // 选中的卡牌稍微抬高
            panel->setPosition(
                startX + i * (cardWidth + gap),
                origin.y + 45 + (selected ? 12 : 0)
            );

            hand_layer_->addChild(panel);

            auto* costLabel = MakeLabel(
                "Cost: " + std::to_string(snapshot.cost),
                16,
                Color3B(240, 205, 100)
            );

            costLabel->setPosition(
                cardWidth / 2, cardHeight - 20
            );

            panel->addChild(costLabel);

            const std::string name =
                card != nullptr
                ? card->name()
                : snapshot.def_id;

            auto* nameLabel = MakeLabel(
                name, 20
            );

            nameLabel->setDimensions(
                cardWidth - 10, 45
            );

            nameLabel->setAlignment(
                TextHAlignment::CENTER,
                TextVAlignment::CENTER
            );

            nameLabel->setPosition(
                cardWidth / 2, cardHeight - 55
            );

            panel->addChild(nameLabel);

            const std::string description =
                card != nullptr
                ? card->Describe()
                : "Unknown card";

            auto* descriptionLabel = MakeLabel(
                description, 13
            );

            descriptionLabel->setDimensions(
                cardWidth - 12, 75
            );

            descriptionLabel->setAlignment(
                TextHAlignment::CENTER,
                TextVAlignment::CENTER
            );

            descriptionLabel->setPosition(
                cardWidth / 2, 78
            );

            panel->addChild(descriptionLabel);

            auto* playLabel = MakeLabel(
                selected ? "Selected" : "Play",
                17,
                Color3B(231, 213, 173)
            );

            auto* playItem = MenuItemLabel::create(
                playLabel,
                [this, id = snapshot.instance_id](Ref*) {
                    OnCardSelected(id);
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


    void BattleScene::OnCardSelected(int instance_id)
    {
        if (!driver_->CanAct()) {
            return;
        }

        const auto* player = FindPlayer(
            driver_->state(), kLocalPlayer
        );

        if (player == nullptr) {
            return;
        }

        const auto* snapshot =
            FindCard(*player, instance_id);

        if (snapshot == nullptr) {
            return;
        }

        const auto* card =
            GameContext::Get().cards().GetPrototype(
                snapshot->def_id
            );

        if (card == nullptr || card->unplayable()) {
            hint_label_->setString(
                "This card cannot be played."
            );
            return;
        }

        if (snapshot->cost > player->energy) {
            hint_label_->setString(
                "Not enough energy."
            );
            return;
        }

        // 单体攻击需要先选中卡牌，再选择敌人
        if (card->target_type() == TargetType::kSingleEnemy) {

            if (selected_card_ == instance_id) {
                selected_card_ = kNoCard;

                hint_label_->setString(
                    "Selection cancelled."
                );
            }
            else {
                selected_card_ = instance_id;

                hint_label_->setString(
                    "Select an enemy."
                );
            }

            // 延迟刷新，避免在按钮回调中删除按钮
            scheduleOnce(
                [this](float) {
                    Refresh();
                },
                0.0f,
                "battle_refresh"
            );

            return;
        }

        int targetPlayer = kNoPlayer;

        // 单机模式中，自己是唯一可选队友
        if (card->target_type() == TargetType::kSelf
            || card->target_type() == TargetType::kSingleAlly) {

            targetPlayer = kLocalPlayer;
        }

        // 无目标、全体敌人、全体队友不需要额外选择
        const uint32_t oldSeq = driver_->state().seq;

        driver_->SubmitPlayCard(
            instance_id,
            kNoEnemy,
            targetPlayer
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


    void BattleScene::OnEnemySelected(int enemy_id)
    {
        if (!driver_->CanAct()) {
            return;
        }

        if (selected_card_ == kNoCard) {
            hint_label_->setString(
                "Select an attack card first."
            );

            return;
        }

        const auto& state = driver_->state();

        bool validTarget = false;

        for (const auto& enemy : state.enemies) {
            if (enemy.enemy_id == enemy_id
                && enemy.hp > 0) {

                validTarget = true;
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
    }


    void BattleScene::OnBack()
    {
        SceneManager::Get().GoTo(
            SceneId::kMainMenu
        );
    }

} // namespace ccg