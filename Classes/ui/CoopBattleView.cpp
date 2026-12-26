
#include "ui/CoopBattleView.h"
#include "ui/UiTheme.h"

#include <algorithm>
#include <new>
#include <string>

#include "ui/CharacterView.h"

namespace ccg {

    namespace {

        using namespace cocos2d;

        constexpr float kPanelWidth = 280.0f;
        constexpr float kPanelHeight = 112.0f;
        constexpr float kHealthWidth = 244.0f;

        const Color4B kGold(230, 198, 139, 255);
        const Color4B kText(225, 218, 202, 255);
        const Color4B kMuted(160, 155, 145, 255);

        Label* MakeLabel(
            const std::string& text,
            float size,
            const Color4B& color)
        {
            auto* label = ui_theme::CreateBattleLabel(
                text, ui_theme::kFont, size);

            label->setTextColor(color);
            return label;
        }

        std::string CharacterName(const std::string& id)
        {
            if (id == "ironwall") {
                return "铁壁";
            }

            if (id == "poisonblade") {
                return "毒刃";
            }

            return id;
        }

    } // namespace

    CoopBattleView* CoopBattleView::Create(
        int local_player)
    {
        auto* view =
            new (std::nothrow) CoopBattleView();

        if (view != nullptr &&
            view->init(local_player)) {

            view->autorelease();
            return view;
        }

        CC_SAFE_DELETE(view);
        return nullptr;
    }

    bool CoopBattleView::init(int local_player)
    {
        if (!Node::init()) {
            return false;
        }

        local_player_ = local_player;

        character_root_ = Node::create();
        status_root_ = Node::create();
        turn_root_ = Node::create();

        addChild(character_root_, 0);
        addChild(status_root_, 1);
        addChild(turn_root_, 2);

        BuildStatusPanel();
        BuildLocalStatusPanel();
        BuildTurnIndicator();

        setVisible(false);

        return true;
    }

    void CoopBattleView::BuildStatusPanel()
    {
        // 面板以中心点作为定位基准。
        auto* background = LayerColor::create(
            Color4B(20, 19, 17, 215),
            kPanelWidth,
            kPanelHeight);

        background->setPosition(
            -kPanelWidth / 2.0f,
            -kPanelHeight / 2.0f);

        status_root_->addChild(background, 0);

        // 普通金色边框。
        auto* border = DrawNode::create();

        border->drawRect(
            Vec2(-kPanelWidth / 2.0f,
                -kPanelHeight / 2.0f),

            Vec2(kPanelWidth / 2.0f,
                kPanelHeight / 2.0f),

            Color4F(0.52f, 0.43f, 0.28f, 1.0f));

        status_root_->addChild(border, 1);

        // 当前行动角色的高亮边框。
        active_border_ = DrawNode::create();

        active_border_->drawRect(
            Vec2(-kPanelWidth / 2.0f - 3.0f,
                -kPanelHeight / 2.0f - 3.0f),

            Vec2(kPanelWidth / 2.0f + 3.0f,
                kPanelHeight / 2.0f + 3.0f),

            Color4F(1.0f, 0.81f, 0.40f, 1.0f));

        active_border_->setVisible(false);
        status_root_->addChild(active_border_, 2);

        // 角色名称。
        name_label_ = MakeLabel(
            "队友", 23.0f, kGold);

        name_label_->setPosition(0.0f, 34.0f);
        status_root_->addChild(name_label_, 3);

        // Reuse the existing battle health bar assets.
        auto* hp_background = Sprite::create(
            "images/battle/blood_bg.png");

        if (hp_background != nullptr) {
            hp_background->setAnchorPoint(
                Vec2(0.0f, 0.5f));

            hp_background->setPosition(
                -kHealthWidth / 2.0f, 15.0f);

            const auto size =
                hp_background->getContentSize();

            hp_background->setScaleX(
                kHealthWidth / size.width);

            hp_background->setScaleY(
                18.0f / size.height);

            status_root_->addChild(hp_background, 3);

            hp_fill_ = Sprite::create(
                "images/battle/blood_fill.png");

            if (hp_fill_ != nullptr) {
                hp_fill_->setAnchorPoint(
                    Vec2(0.0f, 0.5f));

                hp_fill_->setPosition(
                    0.0f, size.height * 0.5f);

                hp_fill_full_scale_ =
                    size.width /
                    hp_fill_->getContentSize().width;

                hp_fill_->setScaleX(
                    hp_fill_full_scale_);

                hp_background->addChild(hp_fill_);
            }
        }

        hp_label_ = MakeLabel(
            "HP 0/0", 19.0f, kText);

        hp_label_->setPosition(0.0f, -8.0f);
        status_root_->addChild(hp_label_, 4);

        // 护盾与能量。
        block_label_ = MakeLabel(
            "护盾 0", 17.0f, kText);

        block_label_->setPosition(-70.0f, -35.0f);
        status_root_->addChild(block_label_, 4);

        energy_label_ = MakeLabel(
            "能量 0/0", 17.0f, kText);

        energy_label_->setPosition(65.0f, -35.0f);
        status_root_->addChild(energy_label_, 4);
    }


    void CoopBattleView::BuildLocalStatusPanel()
    {
        // Temporarily redirect the panel builder
        // to create the local player's panel.
        auto* saved_root = status_root_;
        auto* saved_name = name_label_;
        auto* saved_hp = hp_label_;
        auto* saved_block = block_label_;
        auto* saved_energy = energy_label_;
        auto* saved_fill = hp_fill_;
        auto* saved_border = active_border_;

        const float saved_scale =
            hp_fill_full_scale_;

        local_status_root_ = Node::create();
        addChild(local_status_root_, 1);

        status_root_ = local_status_root_;
        hp_fill_ = nullptr;
        hp_fill_full_scale_ = 1.0f;

        BuildStatusPanel();

        local_name_label_ = name_label_;
        local_hp_label_ = hp_label_;
        local_block_label_ = block_label_;
        local_energy_label_ = energy_label_;
        local_hp_fill_ = hp_fill_;
        local_active_border_ = active_border_;

        local_hp_fill_full_scale_ =
            hp_fill_full_scale_;

        // Restore the teammate panel references.
        status_root_ = saved_root;
        name_label_ = saved_name;
        hp_label_ = saved_hp;
        block_label_ = saved_block;
        energy_label_ = saved_energy;
        hp_fill_ = saved_fill;
        active_border_ = saved_border;
        hp_fill_full_scale_ = saved_scale;
    }


    void CoopBattleView::BuildTurnIndicator()
    {
        constexpr float width = 270.0f;
        constexpr float height = 42.0f;

        auto* background = LayerColor::create(
            Color4B(28, 24, 18, 230),
            width,
            height);

        background->setPosition(
            -width / 2.0f,
            -height / 2.0f);

        turn_root_->addChild(background, 0);

        auto* border = DrawNode::create();

        border->drawRect(
            Vec2(-width / 2.0f, -height / 2.0f),
            Vec2(width / 2.0f, height / 2.0f),
            Color4F(0.65f, 0.52f, 0.32f, 1.0f));

        turn_root_->addChild(border, 1);

        turn_label_ = MakeLabel(
            "等待战斗开始", 21.0f, kGold);

        turn_label_->setPosition(Vec2::ZERO);

        turn_root_->addChild(turn_label_, 2);
    }

    void CoopBattleView::SetCharacterLayout(
        const Vec2& position,
        float max_width,
        float max_height)
    {
        character_root_->setPosition(position);

        character_width_ = max_width;
        character_height_ = max_height;

        if (teammate_view_ != nullptr) {
            const auto size =
                teammate_view_->getContentSize();

            if (size.width > 0.0f &&
                size.height > 0.0f) {

                const float scale = std::min(
                    character_width_ / size.width,
                    character_height_ / size.height);

                teammate_view_->setScale(scale);
            }
        }
    }

    void CoopBattleView::SetStatusPosition(
        const Vec2& position)
    {
        status_root_->setPosition(position);

        if (local_status_root_ != nullptr) {
            local_status_root_->setPosition(
                position.x - 295.0f,
                position.y);
        }
    }

    void CoopBattleView::SetTurnPosition(
        const Vec2& position)
    {
        turn_root_->setPosition(position);
    }

    void CoopBattleView::UpdateCharacter(
        const PlayerViewData& teammate)
    {
        // 首次创建，或角色发生变化时更新立绘。
        if (teammate_view_ == nullptr ||
            teammate_character_ != teammate.character) {

            if (teammate_view_ != nullptr) {
                teammate_view_->removeFromParent();
                teammate_view_ = nullptr;
            }

            teammate_character_ = teammate.character;

            teammate_view_ = CharacterView::Create(
                teammate.character);

            if (teammate_view_ == nullptr) {
                return;
            }

            character_root_->addChild(teammate_view_);

            teammate_view_->SetFacingRight(true);

            const auto size =
                teammate_view_->getContentSize();

            if (size.width > 0.0f &&
                size.height > 0.0f) {

                const float scale = std::min(
                    character_width_ / size.width,
                    character_height_ / size.height);

                teammate_view_->setScale(scale);
            }

            previous_hp_ = teammate.hp;
            previous_alive_ = teammate.alive;

            if (!teammate.alive) {
                teammate_view_->PlayDeath();
            }

            return;
        }

        // 动画由权威战斗事件触发，避免重复播放。
        if (!previous_alive_ && teammate.alive) {
            teammate_view_->PlayIdle();
        }

        previous_hp_ = teammate.hp;
        previous_alive_ = teammate.alive;
    }

    void CoopBattleView::OnBattleEvent(
        const BattleEvent& event)
    {
        if (teammate_view_ == nullptr ||
            !isVisible())
        {
            return;
        }

        const int teammate_id =
            local_player_ == 0 ? 1 : 0;

        switch (event.kind)
        {
        case EventKind::kDamageDealt:
            // 队友造成伤害，播放攻击动画。
            if (event.source_player == teammate_id &&
                event.target_enemy != kNoEnemy)
            {
                teammate_view_->PlayAttack();
            }

            // 队友受到攻击，播放受击动画。
            if (event.target_player == teammate_id &&
                (event.hp_loss > 0 || event.blocked > 0))
            {
                teammate_view_->PlayHit();
            }
            break;

        case EventKind::kPoisonTicked:
            if (event.target_player == teammate_id &&
                event.amount > 0)
            {
                teammate_view_->PlayHit();
            }
            break;

        case EventKind::kActorDied:
            if (event.target_player == teammate_id)
            {
                teammate_view_->PlayDeath();
            }
            break;

        default:
            break;
        }
    }

    void CoopBattleView::UpdateStatus(
        const PlayerViewData& teammate,
        bool active)
    {
        std::string name =
            CharacterName(teammate.character) +
            " · 队友";

        if (!teammate.alive) {
            name += "（已倒下）";
        }

        name_label_->setString(name);

        name_label_->setTextColor(
            active ? kGold : kText);

        hp_label_->setString(
            "HP " + std::to_string(teammate.hp) +
            "/" + std::to_string(teammate.max_hp));

        float ratio = 0.0f;

        if (teammate.max_hp > 0) {
            ratio = std::clamp(
                static_cast<float>(teammate.hp) /
                teammate.max_hp,
                0.0f,
                1.0f);
        }

        if (hp_fill_ != nullptr) {
            hp_fill_->setScaleX(
                hp_fill_full_scale_ * ratio);
        }

        block_label_->setString(
            "护盾 " + std::to_string(teammate.block));

        energy_label_->setString(
            "能量 " + std::to_string(teammate.energy) +
            "/" + std::to_string(teammate.max_energy));

        active_border_->setVisible(
            active && teammate.alive);
    }


    void CoopBattleView::UpdateLocalStatus(
        const PlayerViewData& player,
        bool active)
    {
        std::string name =
            CharacterName(player.character) +
            " · 自己";

        if (!player.alive) {
            name += "（已倒下）";
        }

        local_name_label_->setString(name);

        local_name_label_->setTextColor(
            active ? kGold : kText);

        local_hp_label_->setString(
            "HP " + std::to_string(player.hp) +
            "/" + std::to_string(player.max_hp));

        float ratio = 0.0f;

        if (player.max_hp > 0) {
            ratio = std::clamp(
                static_cast<float>(player.hp) /
                player.max_hp,
                0.0f,
                1.0f);
        }

        if (local_hp_fill_ != nullptr) {
            local_hp_fill_->setScaleX(
                local_hp_fill_full_scale_ * ratio);
        }

        local_block_label_->setString(
            "护盾 " + std::to_string(player.block));

        local_energy_label_->setString(
            "能量 " + std::to_string(player.energy) +
            "/" + std::to_string(player.max_energy));

        local_active_border_->setVisible(
            active && player.alive);
    }


    void CoopBattleView::UpdateTurn(
        const BattleViewData& data)
    {
        std::string text;
        Color4B color = kGold;

        if (data.result != BattleResult::kNone) {
            text = "战斗结束";
        }
        else if (data.phase == Phase::kPlayerTurn) {

            if (data.active_player == local_player_) {
                text = "你的回合";
            }
            else {
                text = "队友回合";
                color = Color4B(160, 205, 145, 255);
            }
        }
        else if (data.phase == Phase::kEnemyTurn) {
            text = "敌人回合";
            color = Color4B(220, 120, 105, 255);
        }
        else if (data.phase == Phase::kBattleEnd) {
            text = "战斗结束";
        }
        else {
            text = "等待战斗开始";
            color = kMuted;
        }

        turn_label_->setString(
            "第 " + std::to_string(data.round) +
            " 轮 · " + text);

        turn_label_->setTextColor(color);
    }

    void CoopBattleView::Update(
        const BattleViewData& data)
    {
        const PlayerViewData* teammate = nullptr;

        for (const auto& player : data.players) {
            if (player.player_id != local_player_) {
                teammate = &player;
                break;
            }
        }

        // 单人战斗不显示联机组件。
        if (teammate == nullptr) {
            setVisible(false);
            return;
        }

        setVisible(true);

        const bool teammate_active =
            data.phase == Phase::kPlayerTurn &&
            data.active_player == teammate->player_id &&
            data.result == BattleResult::kNone;

        UpdateCharacter(*teammate);
        UpdateStatus(*teammate, teammate_active);

        for (const auto& player : data.players) {
            if (player.player_id == local_player_) {

                const bool local_active =
                    data.phase == Phase::kPlayerTurn &&
                    data.active_player == local_player_ &&
                    data.result == BattleResult::kNone;

                UpdateLocalStatus(player, local_active);
                break;
            }
        }

        UpdateTurn(data);
    }

} // namespace ccg
