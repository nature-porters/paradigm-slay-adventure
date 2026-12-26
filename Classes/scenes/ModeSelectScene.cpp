#include "scenes/ModeSelectScene.h"
#include "scenes/SceneManager.h"
#include "ui/UiTheme.h"
#include "audio/AudioManager.h"

#include <algorithm>

namespace ccg {

namespace {

cocos2d::MenuItemImage* MakeImageButton(
    const std::string& path,
    const cocos2d::ccMenuCallback& callback) {
    auto* item = cocos2d::MenuItemImage::create(path, path, callback);
    if (item != nullptr) {
        item->setScale(0.34f);
    }
    return item;
}

}  // namespace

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
        AudioManager::Get().PlayMenuMusic();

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

        if (auto* title = cocos2d::Sprite::create(
                "images/menu/title_mode_select.png")) {
            title->setScale(0.55f);
            title->setPosition(centerX, origin.y + size.height * 0.72f);
            addChild(title);
        } else {
            auto* fallback_title = cocos2d::Label::createWithSystemFont(
                "模 式 选 择", ui_theme::kFont, 40
            );
            fallback_title->setColor(cocos2d::Color3B(230, 180, 80));
            fallback_title->setPosition(
                centerX, origin.y + size.height * 0.72f);
            addChild(fallback_title);
        }

        auto* singleItem = MakeImageButton(
            "images/menu/btn_single.png",
            [this](cocos2d::Ref*) { OnSingle(); }
        );
        if (singleItem != nullptr) {
            singleItem->setScale(0.5f);
        }

        auto* coopItem = MakeImageButton(
            "images/menu/btn_coop.png",
            [this](cocos2d::Ref*) { OnCoop(); }
        );
        if (coopItem != nullptr) {
            coopItem->setScale(0.5f);
        }

        auto* backItem = MakeImageButton(
            "images/common/btn_back.png",
            [this](cocos2d::Ref*) { OnBack(); }
        );

        auto* menu = cocos2d::Menu::create(singleItem, coopItem, backItem, nullptr);
        menu->alignItemsVerticallyWithPadding(10.0f);
        menu->setPosition(centerX, origin.y + size.height * 0.40f);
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
