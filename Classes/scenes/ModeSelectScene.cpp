#include "scenes/ModeSelectScene.h"
#include "scenes/SceneManager.h"

#include <algorithm>

namespace ccg {

    bool ModeSelectScene::init()
    {
        if (!cocos2d::Scene::init()) {
            return false;
        }

        auto* director = cocos2d::Director::getInstance();
        const auto size = director->getVisibleSize();
        const auto origin = director->getVisibleOrigin();
        const float centerX = origin.x + size.width / 2.0f;

        auto* fallback = cocos2d::LayerColor::create(
            cocos2d::Color4B(20, 28, 41, 255), size.width, size.height
        );
        fallback->setPosition(origin);
        addChild(fallback, -2);

        if (auto* bg = cocos2d::Sprite::create("images/menu/bg_menu.png")) {
            const auto img = bg->getContentSize();
            if (img.width > 0.0f && img.height > 0.0f) {
                const float scale =
                    std::max(size.width / img.width, size.height / img.height);
                bg->setScale(scale);
                bg->setPosition(origin + cocos2d::Vec2(size.width * 0.5f,
                                                       size.height * 0.5f));
                addChild(bg, -1);
            }
        }

        auto* title = cocos2d::Label::createWithSystemFont(
            "SELECT MODE", "Arial", 48
        );
        title->setColor(cocos2d::Color3B(231, 213, 173));
        title->setPosition(centerX, origin.y + size.height * 0.72f);
        addChild(title);

        auto* singleItem = cocos2d::MenuItemLabel::create(
            cocos2d::Label::createWithSystemFont("Single Player", "Arial", 32),
            [this](cocos2d::Ref*) { OnSingle(); }
        );

        auto* coopItem = cocos2d::MenuItemLabel::create(
            cocos2d::Label::createWithSystemFont("Co-op", "Arial", 32),
            [this](cocos2d::Ref*) { OnCoop(); }
        );

        auto* backItem = cocos2d::MenuItemLabel::create(
            cocos2d::Label::createWithSystemFont("Back", "Arial", 28),
            [this](cocos2d::Ref*) { OnBack(); }
        );

        auto* menu = cocos2d::Menu::create(singleItem, coopItem, backItem, nullptr);
        menu->alignItemsVerticallyWithPadding(24.0f);
        menu->setPosition(centerX, origin.y + size.height * 0.42f);
        addChild(menu);

        return true;
    }

    void ModeSelectScene::OnSingle()
    {
        SceneManager::Get().GoTo(SceneId::kCharacterSelect);
    }

    void ModeSelectScene::OnCoop()
    {
        SceneManager::Get().GoTo(SceneId::kLobby);
    }

    void ModeSelectScene::OnBack()
    {
        SceneManager::Get().GoTo(SceneId::kMainMenu);
    }

}  // namespace ccg
