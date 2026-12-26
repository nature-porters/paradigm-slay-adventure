#pragma once

#include "cocos2d.h"
#include "ui/UiTheme.h"
#include "app/GameContext.h"
#include "scenes/SceneManager.h"

namespace ccg {

// 与 BattleScene 同级，避免冻结网络轮询和自身按钮。
class PauseLayer final : public cocos2d::Layer {
public:
    static void Attach(cocos2d::Scene* scene, cocos2d::Node* battle, bool coop) {
        auto* layer = new PauseLayer();
        if (!layer->init()) {
            delete layer;
            return;
        }
        layer->autorelease();
        layer->battle_ = battle;
        layer->coop_ = coop;
        layer->Build();
        scene->addChild(layer, 9000);
    }

private:
    cocos2d::Node* battle_ = nullptr; // 与暂停层由同一场景持有
    cocos2d::LayerColor* shade_ = nullptr;
    cocos2d::Menu* entry_ = nullptr;
    bool coop_ = false;
    bool leaving_ = false;

    static void Freeze(cocos2d::Node* node, bool frozen) {
        if (frozen) node->pause();
        else node->resume();
        for (auto* child : node->getChildren()) Freeze(child, frozen);
    }

    bool Active() const {
        auto& ctx = GameContext::Get();
        if (leaving_ || !isRunning()) return false;
        if (!coop_) return ctx.battle().state().result == BattleResult::kNone;
        return ctx.room().IsConnected() &&
               ctx.room().room().phase == RoomPhase::kInBattle &&
               ctx.room().state().result == BattleResult::kNone;
    }

    void Toggle() {
        if (!Active()) return;
        bool opening = !shade_->isVisible();
        Freeze(battle_, opening);
        shade_->setVisible(opening);
        entry_->setVisible(!opening);
    }

    void Restart() {
        if (!Active() || coop_ || !shade_->isVisible()) return;
        std::string error;
        // 从进入本节点时的冒险数据重新建战，不重复进入节点或结算奖励。
        if (!GameContext::Get().StartLocalBattle(&error)) {
            cocos2d::MessageBox(error.c_str(), "Restart failed");
            return;
        }
        leaving_ = true;
        SceneManager::Get().GoTo(SceneId::kBattle);
    }

    void Leave() {
        if (!Active() || !shade_->isVisible()) return;
        leaving_ = true;
        auto& ctx = GameContext::Get();
        if (coop_) {
            getParent()->unschedule("coop_network_tick");
            ctx.room().CloseRoom();
        } else {
            ctx.run().AbortNode();
            if (!ctx.SaveRun()) {
                cocos2d::MessageBox("进度保存失败，将返回地图。", "Save failed");
                SceneManager::Get().GoTo(SceneId::kMap);
                return;
            }
        }
        SceneManager::Get().GoTo(SceneId::kMainMenu);
    }

    void Build() {
        using namespace cocos2d;
        auto* director = Director::getInstance();
        const auto size = director->getVisibleSize();
        const auto origin = director->getVisibleOrigin();
        setPosition(origin);
        auto text = [](const char* s, float font) {
            auto* label = ui_theme::CreateBattleLabel(s, ui_theme::kFont, font);
            label->setTextColor(Color4B(245, 215, 159, 255));
            return label;
        };
        auto toggle = [this](Ref*) { Toggle(); };
        auto* pause_item = MenuItemImage::create(
            "images/battle/icon_pause.png",
            "images/battle/icon_pause.png",
            toggle);
        if (pause_item != nullptr) {
            pause_item->setScale(0.4f);
        }
        entry_ = Menu::create(pause_item, nullptr);
        entry_->setPosition(size.width - 102, size.height - 40);
        addChild(entry_);

        shade_ = LayerColor::create(Color4B(0, 0, 0, 166), size.width, size.height);
        addChild(shade_, 1);
        auto* panel = LayerColor::create(Color4B(29, 25, 29, 250), 540, 358);
        panel->setPosition(size.width / 2 - 270, size.height / 2 - 179);
        shade_->addChild(panel);
        for (float y : {0.f, 356.f}) {
            auto* line = LayerColor::create(Color4B(211, 174, 107, 255), 540, 2);
            line->setPosition(0, y);
            panel->addChild(line);
        }
        auto* title = text(coop_ ? "本地暂停" : "战斗暂停", 34);
        title->setPosition(270, 303);
        panel->addChild(title);
        auto* hint = text(coop_ ? "联机仍在继续，返回主菜单会断开双方连接"
                                : "重开将恢复本场初始状态，返回主菜单将回退本节点", 17);
        hint->setPosition(270, 48);
        panel->addChild(hint);
        auto* menu = Menu::create();
        menu->setPosition(Vec2::ZERO);
        panel->addChild(menu);
        auto button = [&](const char* s, float y, const std::function<void(Ref*)>& cb) {
            auto* item = MenuItemLabel::create(text(s, 25), cb);
            item->setPosition(270, y);
            menu->addChild(item);
        };
        button("继续战斗", coop_ ? 218 : 235, toggle);
        if (!coop_) button("重开本场", 177, [this](Ref*) { Restart(); });
        button("返回主菜单", coop_ ? 137 : 119, [this](Ref*) { Leave(); });
        shade_->setVisible(false);

        auto* keyboard = EventListenerKeyboard::create();
        keyboard->onKeyReleased = [this](EventKeyboard::KeyCode key, Event*) {
            if (key == EventKeyboard::KeyCode::KEY_ESCAPE) Toggle();
        };
        getEventDispatcher()->addEventListenerWithSceneGraphPriority(keyboard, this);
    }
};

} // namespace ccg
