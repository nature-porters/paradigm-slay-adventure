#include "scenes/CharacterSelectScene.h"
#include "ui/UiTheme.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>

#include "app/GameContext.h"
#include "audio/AudioManager.h"
#include "cards/Character.h"
#include "scenes/SceneManager.h"

namespace ccg {

namespace {

// 英雄卡牌显示尺寸：3:4，和 1024x1365 的素材比例一致。
constexpr float kCardWidth = 260.0f;
constexpr float kCardHeight = 260.0f * 1365.0f / 1024.0f;
constexpr float kFlipTime = 0.12f;
constexpr float kTitleWidth = 500.0f;

}  // namespace

bool CharacterSelectScene::init() {
    if (!cocos2d::Scene::init()) {
        return false;
    }

    auto* director = cocos2d::Director::getInstance();
    const auto size = director->getVisibleSize();
    const auto origin = director->getVisibleOrigin();
    const float centerX = origin.x + size.width / 2.0f;
    AudioManager::Get().PlayMenuMusic();

    // 选择英雄整体背景。
    if (auto* background =
            cocos2d::Sprite::create("images/select/bg_character_select.png")) {
        const auto bgSize = background->getContentSize();
        if (bgSize.width > 0.0f && bgSize.height > 0.0f) {
            background->setScale(
                std::max(size.width / bgSize.width, size.height / bgSize.height));
        }
        background->setPosition(centerX, origin.y + size.height / 2.0f);
        addChild(background, -2);
    } else {
        auto* fallback = cocos2d::LayerColor::create(
            cocos2d::Color4B(20, 28, 41, 255), size.width, size.height);
        fallback->setPosition(origin);
        addChild(fallback, -2);
    }

    // “请选择你的英雄”标题素材。
    if (auto* title =
            cocos2d::Sprite::create("images/select/title_select_hero.png")) {
        const float scale = kTitleWidth / title->getContentSize().width;
        title->setScale(scale);
        const float titleHeight = title->getContentSize().height * scale;
        title->setPosition(
            centerX, origin.y + size.height - 18.0f - titleHeight * 0.5f);
        addChild(title, 1);
    } else {
        auto* titleLabel = ui_theme::CreateLabel(
            "请选择你的英雄", ui_theme::kFont, 40);
        titleLabel->setColor(cocos2d::Color3B(230, 180, 80));
        titleLabel->setPosition(centerX, origin.y + size.height - 70.0f);
        addChild(titleLabel, 1);
    }

    auto* menu = cocos2d::Menu::create();
    menu->setPosition(cocos2d::Vec2::ZERO);
    addChild(menu, 3);

    // 根据角色数据库生成两张英雄卡牌。
    const auto& database = GameContext::Get().characters();
    const auto ids = database.ids();
    const int count = static_cast<int>(ids.size());
    cards_.reserve(count);

    for (int i = 0; i < count; ++i) {
        const auto* character = database.Get(ids[i]);
        if (character == nullptr) {
            continue;
        }

        const float x = origin.x + size.width *
            (static_cast<float>(i) + 1.0f) /
            (static_cast<float>(count) + 1.0f);
        const float y = origin.y + size.height * 0.42f;

        auto card = std::unique_ptr<HeroCard>(new HeroCard());
        card->center = cocos2d::Vec2(x, y);

        card->node = cocos2d::Node::create();
        card->node->setPosition(x, y);
        addChild(card->node, 2);

        // 正面：英雄形象。
        card->front = cocos2d::Sprite::create(
            "characters/hero_" + ids[i] + ".png");
        if (card->front != nullptr) {
            const auto s = card->front->getContentSize();
            if (s.width > 0.0f && s.height > 0.0f) {
                card->front->setScale(kCardWidth / s.width);
            }
            card->node->addChild(card->front);
        }

        // 背面：属性与技能信息。
        card->back = cocos2d::Sprite::create(
            "characters/hero_back_" + ids[i] + ".png");
        if (card->back != nullptr) {
            const auto s = card->back->getContentSize();
            if (s.width > 0.0f && s.height > 0.0f) {
                card->back->setScale(kCardWidth / s.width);
            }
            card->back->setVisible(false);
            card->node->addChild(card->back);
        }

        cards_.push_back(std::move(card));

        // 选择角色按钮：优先使用图片素材，找不到时退回文字。
        cocos2d::MenuItem* selectItem = nullptr;
        if (cocos2d::FileUtils::getInstance()->isFileExist(
                "images/select/btn_select.png")) {
            selectItem = cocos2d::MenuItemImage::create(
                "images/select/btn_select.png",
                "images/select/btn_select.png",
                [this, id = ids[i]](cocos2d::Ref*) {
                    OnCharacterPicked(id);
                });
            if (selectItem != nullptr) {
                selectItem->setScale(0.44f);
            }
        }
        if (selectItem == nullptr) {
            auto* selectLabel =
                ui_theme::CreateLabel("Select", ui_theme::kFont, 22);
            selectLabel->setColor(cocos2d::Color3B(230, 180, 80));
            selectItem = cocos2d::MenuItemLabel::create(
                selectLabel,
                [this, id = ids[i]](cocos2d::Ref*) {
                    OnCharacterPicked(id);
                });
        }
        selectItem->setPosition(cocos2d::Vec2(x, origin.y + 68.0f));
        menu->addChild(selectItem);
    }

    // 地图模式按钮：右上角，一张无字按钮图 + 动态文字。
    {
        const float button_scale = 0.55f;
        const float button_x = origin.x + size.width - 140.0f;
        const float button_y = origin.y + size.height - 64.0f;

        auto* mapLabel = ui_theme::CreateLabel(
            random_map_ ? "地图：随机" : "地图：固定",
            ui_theme::kFont, 22);
        mapLabel->setColor(random_map_
            ? cocos2d::Color3B(230, 180, 80)
            : cocos2d::Color3B(235, 235, 245));
        mapLabel->setPosition(cocos2d::Vec2(
            button_x + 16.0f, button_y));
        addChild(mapLabel, 4);

        auto* mapButton = cocos2d::MenuItemImage::create(
            "images/select/btn_which_map.png",
            "images/select/btn_which_map.png",
            [this, mapLabel](cocos2d::Ref*) {
                random_map_ = !random_map_;
                mapLabel->setString(
                    random_map_ ? "地图：随机" : "地图：固定");
                mapLabel->setColor(random_map_
                    ? cocos2d::Color3B(230, 180, 80)
                    : cocos2d::Color3B(235, 235, 245));
            });
        if (mapButton != nullptr) {
            mapButton->setScale(button_scale);
            mapButton->setPosition(cocos2d::Vec2(button_x, button_y));
            menu->addChild(mapButton);
        }
    }

    // 鼠标移动：进入卡面区域时翻到卡背，移出时翻回正面。
    auto* mouseListener = cocos2d::EventListenerMouse::create();
    mouseListener->onMouseMove = [this](cocos2d::Event* event) {
        auto* mouse = static_cast<cocos2d::EventMouse*>(event);
        OnMouseMove(mouse->getLocationInView());
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(mouseListener, this);

    // 返回按钮。
    cocos2d::MenuItem* backItem = nullptr;
    if (cocos2d::FileUtils::getInstance()->isFileExist(
            "images/common/btn_back.png")) {
        backItem = cocos2d::MenuItemImage::create(
            "images/common/btn_back.png",
            "images/common/btn_back.png",
            [this](cocos2d::Ref*) { OnBack(); });
        if (backItem != nullptr) {
            backItem->setScale(0.44f);
        }
    }
    if (backItem == nullptr) {
        auto* backLabel =
            ui_theme::CreateLabel("Back", ui_theme::kFont, 22);
        backItem = cocos2d::MenuItemLabel::create(
            backLabel, [this](cocos2d::Ref*) { OnBack(); });
    }
    auto* backMenu = cocos2d::Menu::create(backItem, nullptr);
    backMenu->setPosition(
        cocos2d::Vec2(origin.x + 110.0f, origin.y + 58.0f));
    addChild(backMenu, 3);

    return true;
}

void CharacterSelectScene::OnMouseMove(const cocos2d::Vec2& position) {
    for (auto& card : cards_) {
        if (!card) {
            continue;
        }
        const bool inside =
            std::fabs(position.x - card->center.x) <= kCardWidth * 0.5f &&
            std::fabs(position.y - card->center.y) <= kCardHeight * 0.5f;
        if (inside != card->hovered) {
            card->hovered = inside;
            if (!card->animating) {
                FlipCard(card.get(), inside);
            }
        }
    }
}

void CharacterSelectScene::FlipCard(HeroCard* card, bool show_back) {
    if (card == nullptr || card->node == nullptr || card->animating) {
        return;
    }
    if (show_back && card->back == nullptr) {
        return;
    }
    if (!show_back && card->front == nullptr) {
        return;
    }
    if (card->flipped == show_back) {
        return;
    }

    card->animating = true;
    card->flipped = show_back;

    auto* front = card->front;
    auto* back = card->back;
    auto swap = cocos2d::CallFunc::create([front, back, show_back]() {
        if (front != nullptr) {
            front->setVisible(!show_back);
        }
        if (back != nullptr) {
            back->setVisible(show_back);
        }
    });

    auto* done = cocos2d::CallFunc::create([this, card]() {
        card->animating = false;
        // 动画期间鼠标状态可能又变了，结束后补一次。
        if (card->hovered != card->flipped) {
            FlipCard(card, card->hovered);
        }
    });

    card->node->runAction(cocos2d::Sequence::create(
        cocos2d::ScaleTo::create(kFlipTime, 0.0f, 1.0f),
        swap,
        cocos2d::ScaleTo::create(kFlipTime, 1.0f, 1.0f),
        done,
        nullptr));
}

void CharacterSelectScene::OnCharacterPicked(const CharacterId& id) {
    // 使用当前时间生成随机种子。
    const auto seed = static_cast<uint64_t>(
        std::chrono::system_clock::now().time_since_epoch().count());

    std::string error;

    auto& context = GameContext::Get();

    if (!context.StartNewRun(id, seed, &error, random_map_)) {
        cocos2d::MessageBox(error.c_str(), "Start New Run Failed");
        return;
    }

    // 输出开局数据，方便开发阶段验证。
    const auto& run = context.run().run();

    CCLOG("New run started: %s", run.character.c_str());
    CCLOG("HP: %d / %d", run.hp, run.max_hp);
    CCLOG("Energy: %d", run.max_energy);
    CCLOG("Deck size: %d", static_cast<int>(run.deck.size()));
    CCLOG("Current node: %d", run.current_node);

    // 开局即存一次，主菜单的“继续”可以接着玩。
    context.SaveRun();

    SceneManager::Get().GoTo(SceneId::kMap);
}

void CharacterSelectScene::OnBack() {
    SceneManager::Get().GoTo(SceneId::kMainMenu);
}

} // namespace ccg
