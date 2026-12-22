#include "scenes/ResultScene.h"

#include <algorithm>
#include <string>

#include "app/GameContext.h"
#include "audio/AudioManager.h"
#include "scenes/SceneManager.h"

namespace ccg {

namespace {

// 单机取当前冒险角色；联机取本地玩家角色；都取不到时默认铁壁。
std::string CurrentCharacterId() {
    auto& context = GameContext::Get();

    const std::string& run_character = context.run().run().character;
    if (!run_character.empty()) {
        return run_character;
    }

    const auto& room = context.room();
    const auto& state = room.state();
    const int local = room.LocalPlayer();
    for (const auto& player : state.players) {
        if (player.player_id == local && !player.character.empty()) {
            return player.character;
        }
    }
    return "ironwall";
}

}  // namespace

    bool ResultScene::victory_ = false;
    std::string ResultScene::character_;

    bool ResultScene::coop_ = false;

    void ResultScene::SetCoop(bool coop)
    {
        coop_ = coop;
    }

    void ResultScene::SetVictory(bool victory)
    {
        victory_ = victory;
    }

    void ResultScene::SetCharacter(const std::string& character)
    {
        character_ = character;
    }

    bool ResultScene::init()
    {
        if (!cocos2d::Scene::init()) {
            return false;
        }

        AudioManager::Get().StopMusic();
        auto* director = cocos2d::Director::getInstance();
        const auto size = director->getVisibleSize();
        const auto origin = director->getVisibleOrigin();
        const float centerX = origin.x + size.width / 2.0f;
        const float centerY = origin.y + size.height / 2.0f;

        // 角色不同、胜负不同，使用对应的结算背景。
        const std::string character =
            character_.empty() ? CurrentCharacterId() : character_;
        const std::string path =
            std::string("images/result/result_") +
            (victory_ ? "victory_" : "defeat_") +
            character + ".png";

        // 兜底纯色底。
        auto* fallback = cocos2d::LayerColor::create(
            cocos2d::Color4B(20, 28, 41, 255), size.width, size.height
        );
        fallback->setPosition(origin);
        addChild(fallback, -2);

        if (auto* image = cocos2d::Sprite::create(path)) {
            const auto imgSize = image->getContentSize();
            if (imgSize.width > 0.0f && imgSize.height > 0.0f) {
                // 结算背景铺满整个窗口。
                image->setScale(
                    std::max(size.width / imgSize.width,
                             size.height / imgSize.height));
            }
            image->setPosition(centerX, centerY);
            addChild(image, 0);
        }

        // 右下角返回按钮：胜利用金色按钮，失败用岩石按钮。
        cocos2d::MenuItem* backItem = nullptr;
        const std::string button_path = victory_
            ? "images/result/btn_back_map_victory.png"
            : "images/result/btn_back_map_defeat.png";
        if (!coop_ &&
            cocos2d::FileUtils::getInstance()->isFileExist(button_path)) {
            backItem = cocos2d::MenuItemImage::create(
                button_path,
                button_path,
                [this](cocos2d::Ref*) { OnBack(); }
            );
        }
        if (backItem == nullptr) {
            auto* backLabel =
                cocos2d::Label::createWithSystemFont("BACK TO MENU", "Arial", 28);
            backItem = cocos2d::MenuItemLabel::create(
                backLabel,
                [this](cocos2d::Ref*) { OnBack(); }
            );
        }

        // 按钮宽度统一到约 240 像素，放在右下角。
        const float target_width = 240.0f;
        const float scale = target_width / backItem->getContentSize().width;
        backItem->setScale(scale);
        const float half_w = backItem->getContentSize().width * scale * 0.5f;
        const float half_h = backItem->getContentSize().height * scale * 0.5f;

        auto* menu = cocos2d::Menu::create(backItem, nullptr);
        menu->setPosition(
            origin.x + size.width - half_w - 40.0f,
            origin.y + half_h + 40.0f
        );
        addChild(menu, 2);

        back_item_ = backItem;

        if (coop_) {
            scheduleUpdate();
            update(0.0f);
        }

        return true;
    }

    void ResultScene::OnBack()
    {
        if (coop_) {
            auto& room = GameContext::Get().room();

            // 等待客机接收结算结果并关闭连接
            if (room.IsHost() && room.IsConnected()) {
                return;
            }

            unscheduleUpdate();
            room.CloseRoom();

            coop_ = false;

            SceneManager::Get().GoTo(SceneId::kMainMenu);
            return;
        }

        // 保留单人模式原有逻辑
        SceneManager::Get().GoTo(SceneId::kMap);
    }

    void ResultScene::update(float dt)
    {
        (void)dt;

        if (!coop_) {
            return;
        }

        auto& room = GameContext::Get().room();

        room.Tick();

        const bool waiting =
            room.IsHost() && room.IsConnected();

        if (back_item_ != nullptr) {
            back_item_->setEnabled(!waiting);
            back_item_->setOpacity(waiting ? 120 : 255);
        }

        if (!waiting) {
            room.CloseRoom();
            unscheduleUpdate();
        }
    }

}  // namespace ccg
