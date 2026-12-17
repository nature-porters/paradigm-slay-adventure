
#include "scenes/CharacterSelectScene.h"
#include "scenes/SceneManager.h"
#include "app/GameContext.h"
#include "ui/CharacterView.h"

#include <chrono>
#include <string>

namespace ccg {

    bool CharacterSelectScene::init()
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

        // 标题
        auto* title = cocos2d::Label::createWithSystemFont(
            "SELECT YOUR CHARACTER", "Arial", 42
        );

        title->setColor(cocos2d::Color3B(231, 213, 173));

        title->setPosition(
            centerX,
            origin.y + size.height * 0.85f
        );

        addChild(title);

        // 获取真实角色数据库
        const auto& database = GameContext::Get().characters();
        const auto ids = database.ids();

        auto* menu = cocos2d::Menu::create();
        menu->setPosition(cocos2d::Vec2::ZERO);
        addChild(menu);

        // 根据数据库生成角色选择按钮
        for (size_t i = 0; i < ids.size(); ++i) {

            const auto& id = ids[i];
            const auto* character = database.Get(id);

            if (character == nullptr) {
                continue;
            }

            const float x = origin.x + size.width *
                (static_cast<float>(i) + 1.0f) /
                (static_cast<float>(ids.size()) + 1.0f);

            std::string name = character->id;
            std::string mechanic = "";

            if (id == "ironwall") {
                name = "IRONWALL";
                mechanic = "Retain block between turns";
            }
            else if (id == "poisonblade") {
                name = "POISONBLADE";
                mechanic = "Poison and detonation";
            }

            // 角色立绘：由 CharacterView 按 portrait_<角色id>.png 加载。
            auto* portrait = CharacterView::Create(id);
            if (portrait != nullptr) {
                portrait->setScale(150.0f / 512.0f);
                portrait->setPosition(
                    x, origin.y + size.height * 0.53f
                );
                addChild(portrait);
            }

            // 角色名称
            auto* nameLabel = cocos2d::Label::createWithSystemFont(
                name, "Arial", 36
            );

            nameLabel->setColor(
                cocos2d::Color3B(231, 213, 173)
            );

            nameLabel->setPosition(
                x, origin.y + size.height * 0.49f
            );

            addChild(nameLabel);

            // 角色真实属性
            std::string stats =
                "HP: " + std::to_string(character->max_hp) +
                "\nEnergy: " +
                std::to_string(character->max_energy) +
                "\nStarting Cards: " +
                std::to_string(character->starting_deck.size());

            auto* statsLabel = cocos2d::Label::createWithSystemFont(
                stats, "Arial", 25
            );

            statsLabel->setPosition(
                x, origin.y + size.height * 0.36f
            );

            addChild(statsLabel);

            // 角色专属机制
            auto* mechanicLabel =
                cocos2d::Label::createWithSystemFont(
                    mechanic, "Arial", 20
                );

            mechanicLabel->setColor(
                cocos2d::Color3B(156, 180, 183)
            );

            mechanicLabel->setPosition(
                x, origin.y + size.height * 0.23f
            );

            addChild(mechanicLabel);

            // 选择角色按钮
            auto* selectLabel =
                cocos2d::Label::createWithSystemFont(
                    "Select", "Arial", 30
                );

            auto* selectItem = cocos2d::MenuItemLabel::create(
                selectLabel,
                [this, id](cocos2d::Ref*) {
                    OnCharacterPicked(id);
                }
            );

            selectItem->setPosition(
                x, origin.y + size.height * 0.10f
            );

            menu->addChild(selectItem);
        }

        // 返回主菜单
        auto* backLabel = cocos2d::Label::createWithSystemFont(
            "Back", "Arial", 26
        );

        auto* backItem = cocos2d::MenuItemLabel::create(
            backLabel,
            [this](cocos2d::Ref*) {
                OnBack();
            }
        );

        backItem->setPosition(
            centerX,
            origin.y + size.height * 0.08f
        );

        menu->addChild(backItem);

        return true;
    }

    void CharacterSelectScene::OnCharacterPicked(
        const CharacterId& id)
    {
        // 使用当前时间生成随机种子
        const auto seed = static_cast<uint64_t>(
            std::chrono::system_clock::now()
            .time_since_epoch().count()
            );

        std::string error;

        auto& context = GameContext::Get();

        if (!context.StartNewRun(id, seed, &error)) {

            cocos2d::MessageBox(
                error.c_str(),
                "Start New Run Failed"
            );

            return;
        }

        // 输出开局数据，方便开发阶段验证
        const auto& run = context.run().run();

        CCLOG("New run started: %s", run.character.c_str());
        CCLOG("HP: %d / %d", run.hp, run.max_hp);
        CCLOG("Energy: %d", run.max_energy);
        CCLOG("Deck size: %d", static_cast<int>(run.deck.size()));
        CCLOG("Current node: %d", run.current_node);

        // 开局即存一次，主菜单的“继续”可以接着玩。
        context.SaveRun();

        // 地图场景完成后接入正式跳转
        SceneManager::Get().GoTo(SceneId::kMap);
    }

    void CharacterSelectScene::OnBack()
    {
        SceneManager::Get().GoTo(SceneId::kMainMenu);
    }

} // namespace ccg
