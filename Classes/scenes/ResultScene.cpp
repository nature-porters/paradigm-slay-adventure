#include "scenes/ResultScene.h"
#include "scenes/SceneManager.h"

#include <algorithm>

namespace ccg {

    bool ResultScene::victory_ = false;

    void ResultScene::SetVictory(bool victory)
    {
        victory_ = victory;
    }

    bool ResultScene::init()
    {
        if (!cocos2d::Scene::init()) {
            return false;
        }

        auto* director = cocos2d::Director::getInstance();
        const auto size = director->getVisibleSize();
        const auto origin = director->getVisibleOrigin();
        const float centerX = origin.x + size.width / 2.0f;
        const float centerY = origin.y + size.height / 2.0f;

        auto* fallback = cocos2d::LayerColor::create(
            cocos2d::Color4B(20, 28, 41, 255), size.width, size.height
        );
        fallback->setPosition(origin);
        addChild(fallback, -2);

        const std::string path = victory_
            ? "images/result/result_victory.png"
            : "images/result/result_defeat.png";

        if (auto* image = cocos2d::Sprite::create(path)) {
            const auto imgSize = image->getContentSize();
            if (imgSize.width > 0.0f && imgSize.height > 0.0f) {
                const float scale = std::min(
                    size.width * 0.72f / imgSize.width,
                    size.height * 0.72f / imgSize.height
                );
                image->setScale(scale);
            }
            image->setPosition(centerX, centerY + size.height * 0.04f);
            addChild(image, 0);
        } else {
            auto* label = cocos2d::Label::createWithSystemFont(
                victory_ ? "VICTORY" : "DEFEAT", "Arial", 64
            );
            label->setColor(victory_
                ? cocos2d::Color3B(231, 213, 173)
                : cocos2d::Color3B(220, 120, 120));
            label->setPosition(centerX, centerY + size.height * 0.04f);
            addChild(label, 0);
        }

        auto* backItem = cocos2d::MenuItemImage::create(
            "images/common/btn_back.png",
            "images/common/btn_back.png",
            [this](cocos2d::Ref*) { OnBack(); }
        );
        if (backItem != nullptr) {
            backItem->setScale(0.28f);
        }

        auto* menu = cocos2d::Menu::create(backItem, nullptr);
        menu->setPosition(centerX, origin.y + 70.0f);
        addChild(menu, 2);

        return true;
    }

    void ResultScene::OnBack()
    {
        SceneManager::Get().GoTo(SceneId::kMainMenu);
    }

}  // namespace ccg
