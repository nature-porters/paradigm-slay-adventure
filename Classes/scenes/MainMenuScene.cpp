#include "scenes/MainMenuScene.h"
#include "scenes/SceneManager.h"

namespace ccg {

    bool MainMenuScene::init()
    {
        if (!cocos2d::Scene::init()) {
            return false;
        }

        auto* director = cocos2d::Director::getInstance();

        const auto size = director->getVisibleSize();
        const auto origin = director->getVisibleOrigin();

        const float centerX = origin.x + size.width / 2.0f;

        // 背景
        auto* background = cocos2d::LayerColor::create(
            cocos2d::Color4B(20, 28, 41, 255)
        );
        addChild(background, -1);

        // 游戏标题
        auto* title = cocos2d::Label::createWithSystemFont(
            "SLAY ADVENTURE", "Arial", 48
        );

        title->setColor(cocos2d::Color3B(231, 213, 173));
        title->setPosition(
            centerX,
            origin.y + size.height * 0.78f
        );
        addChild(title);

        // 副标题
        auto* subtitle = cocos2d::Label::createWithSystemFont(
            "PARADIGM PROJECT", "Arial", 18
        );

        subtitle->setColor(cocos2d::Color3B(156, 166, 183));
        subtitle->setPosition(
            centerX,
            origin.y + size.height * 0.70f
        );
        addChild(subtitle);

        // 单人游戏按钮
        auto* singleLabel = cocos2d::Label::createWithSystemFont(
            "Single Player", "Arial", 30
        );

        auto* singleItem = cocos2d::MenuItemLabel::create(
            singleLabel,
            [this](cocos2d::Ref*) {
                OnSingle();
            }
        );

        // 联机游戏按钮
        auto* coopLabel = cocos2d::Label::createWithSystemFont(
            "Co-op", "Arial", 30
        );

        auto* coopItem = cocos2d::MenuItemLabel::create(
            coopLabel,
            [this](cocos2d::Ref*) {
                OnCoop();
            }
        );

        // 退出游戏按钮
        auto* quitLabel = cocos2d::Label::createWithSystemFont(
            "Quit", "Arial", 30
        );

        auto* quitItem = cocos2d::MenuItemLabel::create(
            quitLabel,
            [this](cocos2d::Ref*) {
                OnQuit();
            }
        );

        // 将三个按钮组成菜单
        auto* menu = cocos2d::Menu::create(
            singleItem,
            coopItem,
            quitItem,
            nullptr
        );

        menu->alignItemsVerticallyWithPadding(25.0f);

        menu->setPosition(
            centerX,
            origin.y + size.height * 0.40f
        );

        addChild(menu);

        return true;
    }

    void MainMenuScene::OnSingle()
    {
        SceneManager::Get().GoTo(SceneId::kCharacterSelect);
    }

    void MainMenuScene::OnCoop()
    {
        SceneManager::Get().GoTo(SceneId::kLobby);
    }

    void MainMenuScene::OnQuit()
    {
        cocos2d::Director::getInstance()->end();
    }

} // namespace ccg