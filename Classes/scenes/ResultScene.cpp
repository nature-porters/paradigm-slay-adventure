
#include "scenes/ResultScene.h"
#include "ui/UiTheme.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "app/GameContext.h"
#include "audio/AudioManager.h"
#include "scenes/SceneManager.h"

namespace ccg {

    namespace {

        using namespace cocos2d;

        constexpr const char* kChineseFont = ui_theme::kFont;

        std::string CurrentCharacterId(bool coop)
        {
            auto& context = GameContext::Get();

            if (coop) {
                const auto& room = context.room();

                for (const auto& player : room.state().players) {
                    if (player.player_id == room.LocalPlayer() &&
                        !player.character.empty()) {
                        return player.character;
                    }
                }
            }
            else {
                const auto& character = context.run().run().character;

                if (!character.empty()) {
                    return character;
                }
            }

            return "ironwall";
        }

        // 创建统一风格的中文文字。
        Label* CreateText(
            const std::string& text,
            float font_size,
            const Color3B& color)
        {
            auto* label = Label::createWithSystemFont(
                text, kChineseFont, font_size);

            label->setTextColor(
                Color4B(color.r, color.g, color.b, 255));

            return label;
        }

        // 将图片缩放至指定尺寸。
        void FitSprite(Sprite* sprite, float width, float height)
        {
            const auto size = sprite->getContentSize();

            if (size.width > 0.0f && size.height > 0.0f) {
                sprite->setScaleX(width / size.width);
                sprite->setScaleY(height / size.height);
            }
        }

    } // namespace

    bool ResultScene::victory_ = false;
    std::string ResultScene::character_;
    bool ResultScene::coop_ = false;

    void ResultScene::SetVictory(bool victory)
    {
        victory_ = victory;
    }

    void ResultScene::SetCharacter(const std::string& character)
    {
        character_ = character;
    }

    void ResultScene::SetCoop(bool coop)
    {
        coop_ = coop;
    }

    bool ResultScene::init()
    {
        if (!cocos2d::Scene::init()) {
            return false;
        }

        AudioManager::Get().StopMusic();

        auto* director = Director::getInstance();

        const auto size = director->getVisibleSize();
        const auto origin = director->getVisibleOrigin();

        const float centerX = origin.x + size.width / 2.0f;
        const float centerY = origin.y + size.height / 2.0f;

        const std::string character = character_.empty()
            ? CurrentCharacterId(coop_)
            : character_;

        const std::string path =
            std::string("images/result/result_") +
            (victory_ ? "victory_" : "defeat_") +
            character + ".png";

        // 背景兜底。
        auto* fallback = LayerColor::create(
            Color4B(20, 28, 41, 255),
            size.width,
            size.height);

        fallback->setPosition(origin);
        addChild(fallback, -2);

        // 保留原有角色结算美术。
        if (auto* image = Sprite::create(path)) {
            const auto imgSize = image->getContentSize();

            if (imgSize.width > 0.0f &&
                imgSize.height > 0.0f) {
                image->setScale(
                    std::max(
                        size.width / imgSize.width,
                        size.height / imgSize.height));
            }

            image->setPosition(centerX, centerY);
            addChild(image, 0);
        }

        // 单人模式：保留原有结算按钮及布局。
        if (!coop_) {
            MenuItem* backItem = nullptr;

            const std::string button_path = victory_
                ? "images/result/btn_back_map_victory.png"
                : "images/result/btn_back_map_defeat.png";

            if (FileUtils::getInstance()->isFileExist(
                button_path)) {
                backItem = MenuItemImage::create(
                    button_path,
                    button_path,
                    [this](Ref*) { OnBack(); });
            }

            if (backItem == nullptr) {
                auto* label = Label::createWithSystemFont(
                    "BACK TO MENU", ui_theme::kFont, 22);

                backItem = MenuItemLabel::create(
                    label,
                    [this](Ref*) { OnBack(); });
            }

            const float target_width = 240.0f;
            const float item_width =
                backItem->getContentSize().width;

            const float scale = item_width > 0.0f
                ? target_width / item_width
                : 1.0f;

            backItem->setScale(scale);

            const float half_w =
                backItem->getContentSize().width *
                scale * 0.5f;

            const float half_h =
                backItem->getContentSize().height *
                scale * 0.5f;

            auto* menu = Menu::create(backItem, nullptr);

            menu->setPosition(
                origin.x + size.width - half_w - 40.0f,
                origin.y + half_h + 40.0f);

            addChild(menu, 2);

            back_item_ = backItem;

            return true;
        }

        // ==========================================
        // 联机结算界面
        // ==========================================

        const Color3B gold(226, 194, 132);
        const Color3B light(218, 211, 194);

        const Color3B result_color = victory_
            ? Color3B(230, 180, 80)
            : Color3B(255, 110, 110);

        // 轻微压暗背景，突出结算信息。
        auto* shade = LayerColor::create(
            Color4B(0, 0, 0, 55),
            size.width,
            size.height);

        shade->setPosition(origin);
        addChild(shade, 1);

        // 右侧结算面板。
        const float panel_width = 420.0f;
        const float panel_height = 300.0f;

        const float panel_x =
            origin.x + size.width - panel_width / 2.0f - 65.0f;

        const float panel_y = centerY;

        if (auto* panel =
            Sprite::create("images/lobby/panel_room.png")) {
            FitSprite(panel, panel_width, panel_height);
            panel->setPosition(panel_x, panel_y);
            addChild(panel, 2);
        }
        else {
            auto* panel_bg = LayerColor::create(
                Color4B(25, 22, 19, 230),
                panel_width,
                panel_height);

            panel_bg->setPosition(
                panel_x - panel_width / 2.0f,
                panel_y - panel_height / 2.0f);

            addChild(panel_bg, 2);
        }

        // 英文副标题。
        auto* subtitle = Label::createWithSystemFont(
            "CO-OP RESULT", ui_theme::kFont, 18);

        subtitle->setTextColor(
            Color4B(180, 157, 115, 255));

        subtitle->setPosition(panel_x, panel_y + 83.0f);
        addChild(subtitle, 3);

        // 中文结算标题。
        auto* title = CreateText(
            victory_ ? "双 人 通 关" : "联 机 失 败",
            42.0f,
            result_color);

        title->setPosition(panel_x, panel_y + 45.0f);
        addChild(title, 3);

        // 分隔线。
        auto* line = LayerColor::create(
            Color4B(145, 118, 73, 180),
            300.0f,
            2.0f);

        line->setPosition(panel_x - 150.0f, panel_y + 5.0f);
        addChild(line, 3);

        auto* description = CreateText(
            victory_ ? "已击败最终首领" : "本次挑战结束",
            26.0f,
            light);

        description->setPosition(panel_x, panel_y - 32.0f);
        addChild(description, 3);

        auto* mode_label = CreateText(
            "双人合作模式",
            19.0f,
            gold);

        mode_label->setPosition(panel_x, panel_y - 70.0f);
        addChild(mode_label, 3);

        // 同步状态提示。
        sync_label_ = CreateText(
            "正在同步结算结果...",
            18.0f,
            light);

        sync_label_->setPosition(panel_x, panel_y - 98.0f);
        addChild(sync_label_, 3);

        // ==========================================
        // 联机返回主菜单按钮
        // ==========================================

        const float button_width = 260.0f;
        const float button_height = 66.0f;

        MenuItem* backItem = nullptr;

        const std::string button_path =
            "images/lobby/btn_normal.png";

        if (FileUtils::getInstance()->isFileExist(
            button_path)) {

            auto* item = MenuItemImage::create(
                button_path,
                button_path,
                [this](Ref*) { OnBack(); });

            const auto item_size = item->getContentSize();

            if (item_size.width > 0.0f &&
                item_size.height > 0.0f) {

                const float sx =
                    button_width / item_size.width;

                const float sy =
                    button_height / item_size.height;

                item->setScaleX(sx);
                item->setScaleY(sy);

                back_label_ = CreateText(
                    "返回主菜单", 25.0f, gold);

                // 抵消按钮图片缩放，保持文字比例。
                back_label_->setScaleX(1.0f / sx);
                back_label_->setScaleY(1.0f / sy);

                back_label_->setPosition(
                    item_size.width / 2.0f,
                    item_size.height / 2.0f);

                item->addChild(back_label_, 1);
            }

            backItem = item;
        }

        if (backItem == nullptr) {
            back_label_ = CreateText(
                "返回主菜单", 28.0f, gold);

            backItem = MenuItemLabel::create(
                back_label_,
                [this](Ref*) { OnBack(); });
        }

        auto* menu = Menu::create(backItem, nullptr);

        menu->setPosition(
            panel_x,
            panel_y - panel_height / 2.0f - 65.0f);

        addChild(menu, 4);

        back_item_ = backItem;

        // 初始化结算等待状态。
        wait_elapsed_ = 0.0f;
        waiting_finished_ = false;

        scheduleUpdate();
        update(0.0f);

        return true;
    }

    void ResultScene::FinishWaiting(bool timed_out)
    {
        if (waiting_finished_) {
            return;
        }

        waiting_finished_ = true;

        auto& room = GameContext::Get().room();

        room.CloseRoom();
        unscheduleUpdate();

        if (back_item_ != nullptr) {
            back_item_->setEnabled(true);
            back_item_->setOpacity(255);
        }

        if (back_label_ != nullptr) {
            back_label_->setOpacity(255);
        }

        if (sync_label_ != nullptr) {
            if (timed_out) {
                sync_label_->setString(
                    "同步等待超时，可安全返回");

                sync_label_->setTextColor(
                    Color4B(224, 173, 101, 255));
            }
            else {
                sync_label_->setString("联机结算已结束");

                sync_label_->setTextColor(
                    Color4B(157, 204, 143, 255));
            }
        }
    }

    void ResultScene::OnBack()
    {
        if (coop_) {
            if (!waiting_finished_) {
                return;
            }

            unscheduleUpdate();

            GameContext::Get().room().CloseRoom();

            coop_ = false;

            SceneManager::Get().GoTo(SceneId::kMainMenu);
            return;
        }

        // 保留单人模式原有跳转逻辑。
        SceneManager::Get().GoTo(SceneId::kMap);
    }

    void ResultScene::update(float dt)
    {
        if (!coop_ || waiting_finished_) {
            return;
        }

        auto& room = GameContext::Get().room();

        room.Tick();

        const bool waiting =
            room.IsHost() && room.IsConnected();

        // 客机已断开，结束等待。
        if (!waiting) {
            FinishWaiting(false);
            return;
        }

        wait_elapsed_ += std::max(0.0f, dt);

        // 防止异常连接导致房主永久等待。
        if (wait_elapsed_ >= kSyncTimeout) {
            FinishWaiting(true);
            return;
        }

        if (back_item_ != nullptr) {
            back_item_->setEnabled(false);
            back_item_->setOpacity(120);
        }

        if (back_label_ != nullptr) {
            back_label_->setOpacity(150);
        }

        if (sync_label_ != nullptr) {
            const int remaining = static_cast<int>(
                std::ceil(kSyncTimeout - wait_elapsed_));

            sync_label_->setString(
                "正在同步结算结果 (" +
                std::to_string(remaining) +
                "s)");
        }
    }

} // namespace ccg
