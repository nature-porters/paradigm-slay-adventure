#include "scenes/MainMenuScene.h"
#include "app/GameContext.h"
#include "audio/AudioManager.h"
#include "scenes/SceneManager.h"
#include "ui/UiTheme.h"

#include <algorithm>
#include <functional>
#include <memory>
#include <string>

namespace ccg {

namespace {

// 背景图按“铺满窗口、居中裁切”的方式缩放。
void AddCoverBackground(cocos2d::Node* parent, const std::string& path,
                        const cocos2d::Size& size,
                        const cocos2d::Vec2& origin) {
  auto* sprite = cocos2d::Sprite::create(path);
  if (sprite == nullptr) {
    return;
  }
  const auto img = sprite->getContentSize();
  if (img.width <= 0.0f || img.height <= 0.0f) {
    return;
  }
  const float scale =
      std::max(size.width / img.width, size.height / img.height);
  sprite->setScale(scale);
  sprite->setPosition(
      origin + cocos2d::Vec2(size.width * 0.5f, size.height * 0.5f));
  parent->addChild(sprite, -2);
}

cocos2d::MenuItemImage* MakeImageButton(const std::string& path,
                                        const cocos2d::ccMenuCallback& callback) {
  auto* item = cocos2d::MenuItemImage::create(path, path, callback);
  if (item != nullptr) {
    item->setScale(0.5f);
  }
  return item;
}

// 设置页用的横向音量滑杆：点击/拖动轨道即可调节 0..1。
class VolumeSlider : public cocos2d::Node {
 public:
  static VolumeSlider* Create(
      float value, const std::function<void(float)>& on_change) {
    auto* node = new (std::nothrow) VolumeSlider();
    if (node != nullptr && node->initWithValue(value, on_change)) {
      node->autorelease();
      return node;
    }
    CC_SAFE_DELETE(node);
    return nullptr;
  }

  // 设置页统一触摸监听会用这两个方法判断点中了哪条滑杆。
  bool ContainsTouch(cocos2d::Touch* touch) const {
    const cocos2d::Vec2 p = convertTouchToNodeSpace(touch);
    return p.x >= 0.0f && p.x <= kWidth &&
           p.y >= 0.0f && p.y <= 40.0f;
  }

  void SetFromTouch(cocos2d::Touch* touch) { UpdateFromTouch(touch); }

 private:
  static constexpr float kWidth = 320.0f;

  bool initWithValue(float value,
                     const std::function<void(float)>& on_change) {
    if (!cocos2d::Node::init()) {
      return false;
    }
    on_change_ = on_change;
    setContentSize(cocos2d::Size(kWidth, 40.0f));
    setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));

    track_ = cocos2d::LayerColor::create(
        cocos2d::Color4B(80, 90, 105, 255), kWidth, 8.0f);
    track_->setIgnoreAnchorPointForPosition(false);
    track_->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    track_->setPosition(cocos2d::Vec2(0.0f, 16.0f));
    addChild(track_);

    fill_ = cocos2d::LayerColor::create(
        cocos2d::Color4B(230, 180, 80, 255), kWidth * value, 8.0f);
    fill_->setIgnoreAnchorPointForPosition(false);
    fill_->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    fill_->setPosition(cocos2d::Vec2(0.0f, 16.0f));
    addChild(fill_);

    thumb_ = cocos2d::Sprite::create("images/battle/energy_orb.png");
    if (thumb_ != nullptr) {
      thumb_->setScale(0.35f);
    } else {
      thumb_ = cocos2d::LayerColor::create(
          cocos2d::Color4B(255, 240, 200, 255), 20.0f, 20.0f);
    }
    thumb_->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
    addChild(thumb_);
    SetValue(value);
    return true;
  }

  void SetValue(float value) {
    value_ = std::max(0.0f, std::min(1.0f, value));
    if (fill_ != nullptr) {
      fill_->setContentSize(cocos2d::Size(kWidth * value_, 8.0f));
    }
    if (thumb_ != nullptr) {
      thumb_->setPosition(
          cocos2d::Vec2(kWidth * value_, 20.0f));
    }
  }

  void UpdateFromTouch(cocos2d::Touch* touch) {
    const cocos2d::Vec2 p = convertTouchToNodeSpace(touch);
    const float value = p.x / kWidth;
    SetValue(value);
    if (on_change_) {
      on_change_(value_);
    }
  }

  cocos2d::LayerColor* track_ = nullptr;
  cocos2d::LayerColor* fill_ = nullptr;
  cocos2d::Node* thumb_ = nullptr;
  std::function<void(float)> on_change_;
  float value_ = 0.0f;
};

}  // namespace

    bool MainMenuScene::init()
    {
        if (!cocos2d::Scene::init()) {
            return false;
        }

        auto* director = cocos2d::Director::getInstance();

        const auto size = director->getVisibleSize();
        const auto origin = director->getVisibleOrigin();

        const float centerX = origin.x + size.width / 2.0f;

        // 背景图；加载失败时退回纯色底。
        auto* fallback = cocos2d::LayerColor::create(
            cocos2d::Color4B(20, 28, 41, 255), size.width, size.height);
        fallback->setPosition(origin);
        addChild(fallback, -3);
        AddCoverBackground(this, "images/menu/bg_menu.png", size, origin);
        AudioManager::Get().PlayMenuMusic();

        // 压一层暗色，保证按钮和文字在背景上清晰。
        auto* shade = cocos2d::LayerColor::create(
            cocos2d::Color4B(0, 0, 0, 80), size.width, size.height);
        shade->setPosition(origin);
        addChild(shade, -1);

        // 游戏 logo。
        if (auto* logo = cocos2d::Sprite::create("images/common/logo.png")) {
            logo->setScale(0.55f);
            logo->setPosition(
                centerX,
                origin.y + size.height * 0.78f
            );
            addChild(logo, 1);
        }

        // 四个图片按钮。
        auto* newItem = MakeImageButton(
            "images/menu/btn_new_game.png",
            [this](cocos2d::Ref*) { OnSingle(); }
        );

        auto* continueItem = MakeImageButton(
            "images/menu/btn_continue.png",
            [this](cocos2d::Ref*) { OnContinue(); }
        );

        auto* settingsItem = MakeImageButton(
            "images/menu/btn_settings.png",
            [this](cocos2d::Ref*) { OnSettings(); }
        );

        auto* quitItem = MakeImageButton(
            "images/menu/btn_quit.png",
            [this](cocos2d::Ref*) { OnQuit(); }
        );

        auto* menu = cocos2d::Menu::create(
            newItem, continueItem, settingsItem, quitItem, nullptr
        );

        menu->alignItemsVerticallyWithPadding(12.0f);

        menu->setPosition(
            centerX,
            origin.y + size.height * 0.293f
        );

        addChild(menu, 2);

        return true;
    }

    void MainMenuScene::OnSingle()
    {
        auto& context = GameContext::Get();

        // 有“进行中”的存档（已推进至少一层、且未通关）时，先确认是否重新开始。
        if (context.LoadRun()) {
            const auto& state = context.run().run();
            if (!state.finished && state.floor > 0) {
                ShowRestartReminder();
                return;
            }
        }

        SceneManager::Get().GoTo(SceneId::kModeSelect);
    }

    void MainMenuScene::ShowRestartReminder()
    {
        auto* director = cocos2d::Director::getInstance();

        const auto size = director->getVisibleSize();
        const auto origin = director->getVisibleOrigin();

        const float centerX = origin.x + size.width / 2.0f;
        const float centerY = origin.y + size.height / 2.0f;

        // 全屏半透明遮罩，拦截下层点击。
        auto* overlay = cocos2d::LayerColor::create(
            cocos2d::Color4B(0, 0, 0, 160), size.width, size.height);
        overlay->setPosition(origin);
        addChild(overlay, 100);

        auto* blocker = cocos2d::EventListenerTouchOneByOne::create();
        blocker->setSwallowTouches(true);
        blocker->onTouchBegan = [](cocos2d::Touch*, cocos2d::Event*) {
            return true;
        };
        overlay->getEventDispatcher()
            ->addEventListenerWithSceneGraphPriority(blocker, overlay);

        // 重新开始提示贴图。
        float reminderBottom = centerY;
        if (auto* reminder = cocos2d::Sprite::create(
                "images/common/restart_reminder.png")) {
            const auto img = reminder->getContentSize();
            const float scale = 480.0f / img.width;
            reminder->setScale(scale);
            const float h = img.height * scale;
            reminder->setPosition(centerX, centerY + 35.0f);
            reminderBottom = reminder->getPositionY() - h * 0.5f;
            overlay->addChild(reminder, 1);
        }

        // 确定 / 取消按钮。
        const auto on_confirm = [this, overlay](cocos2d::Ref*) {
            overlay->removeFromParent();
            SceneManager::Get().GoTo(SceneId::kModeSelect);
        };
        const auto on_cancel = [overlay](cocos2d::Ref*) {
            overlay->removeFromParent();
        };

        cocos2d::MenuItem* confirmItem = cocos2d::MenuItemImage::create(
            "images/common/comfirm.png",
            "images/common/comfirm.png",
            on_confirm);
        cocos2d::MenuItem* cancelItem = cocos2d::MenuItemImage::create(
            "images/common/cancle.png",
            "images/common/cancle.png",
            on_cancel);

        constexpr float kButtonScale = 0.125f;
        if (confirmItem != nullptr) {
            confirmItem->setScale(kButtonScale);
        }
        if (cancelItem != nullptr) {
            cancelItem->setScale(kButtonScale);
        }

        // 素材缺失时退回文字按钮。
        if (confirmItem == nullptr) {
            auto* label = ui_theme::CreateLabel(
                "确定", ui_theme::kFont, ui_theme::kBodySize);
            confirmItem = cocos2d::MenuItemLabel::create(label, on_confirm);
        }
        if (cancelItem == nullptr) {
            auto* label = ui_theme::CreateLabel(
                "取消", ui_theme::kFont, ui_theme::kBodySize);
            cancelItem = cocos2d::MenuItemLabel::create(label, on_cancel);
        }

        auto* menu = cocos2d::Menu::create(
            confirmItem, cancelItem, nullptr);
        menu->alignItemsHorizontallyWithPadding(24.0f);
        menu->setPosition(centerX, reminderBottom - 55.0f);
        overlay->addChild(menu, 2);
    }

    void MainMenuScene::OnContinue()
    {
        auto& context = GameContext::Get();

        if (!context.LoadRun()) {
            cocos2d::MessageBox(
                "没有可继续的存档",
                "Continue"
            );
            return;
        }

        // 已通关/已失败的存档不能再继续；用文字图片弹窗。
        if (context.run().finished()) {
            ShowRunFinishedPopup();
            return;
        }

        SceneManager::Get().GoTo(SceneId::kMap);
    }

    void MainMenuScene::ShowRunFinishedPopup()
    {
        if (getChildByName("run_finished_layer") != nullptr) {
            return;
        }

        auto* director = cocos2d::Director::getInstance();
        const auto size = director->getVisibleSize();
        const auto origin = director->getVisibleOrigin();
        const float centerX = origin.x + size.width / 2.0f;
        const float centerY = origin.y + size.height / 2.0f;

        auto* overlay = cocos2d::LayerColor::create(
            cocos2d::Color4B(0, 0, 0, 190), size.width, size.height);
        overlay->setPosition(origin);
        overlay->setName("run_finished_layer");
        addChild(overlay, 100);

        auto* blocker = cocos2d::EventListenerTouchOneByOne::create();
        blocker->setSwallowTouches(true);
        blocker->onTouchBegan = [](cocos2d::Touch*, cocos2d::Event*) {
            return true;
        };
        overlay->getEventDispatcher()
            ->addEventListenerWithSceneGraphPriority(blocker, overlay);

        auto* picture = cocos2d::Sprite::create(
            "images/common/run_finished_text.png");
        if (picture == nullptr) {
            picture = cocos2d::Sprite::create(
                "images/events/panel_result_scroll.png");
        }
        if (picture != nullptr) {
            const auto img = picture->getContentSize();
            const float scale = std::min(
                size.width * 0.60f / img.width,
                size.height * 0.40f / img.height);
            picture->setScale(scale);
            picture->setPosition(centerX, centerY + 80.0f);
            overlay->addChild(picture, 1);
        }

        const auto on_new_game = [this, overlay](cocos2d::Ref*) {
            overlay->removeFromParent();
            SceneManager::Get().GoTo(SceneId::kModeSelect);
        };
        const auto on_close = [overlay](cocos2d::Ref*) {
            overlay->removeFromParent();
        };

        auto* new_game_label = ui_theme::CreateLabel(
            "开始新游戏", ui_theme::kFont, 32);
        new_game_label->setColor(ui_theme::kAccent);
        auto* new_game_item = cocos2d::MenuItemLabel::create(
            new_game_label, on_new_game);
        auto* close_label = ui_theme::CreateLabel(
            "返回", ui_theme::kFont, 32);
        close_label->setColor(ui_theme::kText);
        auto* close_item = cocos2d::MenuItemLabel::create(
            close_label, on_close);

        auto* menu = cocos2d::Menu::create(
            new_game_item, close_item, nullptr);
        menu->alignItemsHorizontallyWithPadding(48.0f);
        menu->setPosition(centerX, centerY - 70.0f);
        overlay->addChild(menu, 2);
    }

    void MainMenuScene::OnSettings()
    {
        if (getChildByName("settings_layer") != nullptr) {
            return;
        }

        auto* director = cocos2d::Director::getInstance();

        const auto size = director->getVisibleSize();
        const auto origin = director->getVisibleOrigin();

        auto* layer = cocos2d::LayerColor::create(
            cocos2d::Color4B(0, 0, 0, 180), size.width, size.height);
        layer->setPosition(origin);
        layer->setName("settings_layer");
        addChild(layer, 20);

        auto* title = ui_theme::CreateLabel(
            "设置", ui_theme::kFont, ui_theme::kHeadingSize
        );
        title->setColor(ui_theme::kAccent);
        title->setPosition(
            origin + cocos2d::Vec2(size.width * 0.5f, size.height * 0.74f)
        );
        layer->addChild(title);

        auto* statsLabel = ui_theme::CreateLabel(
            std::string("显示帧率：") +
                (director->isDisplayStats() ? "开" : "关"),
            ui_theme::kFont, ui_theme::kBodySize
        );
        statsLabel->setColor(ui_theme::kText);

        auto* statsItem = cocos2d::MenuItemLabel::create(
            statsLabel,
            [statsLabel](cocos2d::Ref*) {
                auto* d = cocos2d::Director::getInstance();
                d->setDisplayStats(!d->isDisplayStats());
                statsLabel->setString(
                    std::string("显示帧率：") +
                    (d->isDisplayStats() ? "开" : "关")
                );
            }
        );

        auto* closeLabel = ui_theme::CreateLabel(
            "关闭", ui_theme::kFont, ui_theme::kBodySize
        );
        closeLabel->setColor(ui_theme::kText);

        auto* closeItem = cocos2d::MenuItemLabel::create(
            closeLabel,
            [layer](cocos2d::Ref*) {
                layer->removeFromParent();
            }
        );

        auto* musicTitle = ui_theme::CreateLabel(
            "音乐音量", ui_theme::kFont, ui_theme::kBodySize
        );
        musicTitle->setColor(ui_theme::kText);
        musicTitle->setAnchorPoint(cocos2d::Vec2(1.0f, 0.5f));
        musicTitle->setPosition(origin + cocos2d::Vec2(
            size.width * 0.5f - 200.0f, size.height * 0.61f));
        layer->addChild(musicTitle);

        auto* musicPercent = ui_theme::CreateLabel(
            std::to_string(static_cast<int>(
                AudioManager::Get().music_volume() * 100.0f)) + "%",
            ui_theme::kFont, ui_theme::kBodySize
        );
        musicPercent->setColor(ui_theme::kAccent);
        musicPercent->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
        musicPercent->setPosition(origin + cocos2d::Vec2(
            size.width * 0.5f + 200.0f, size.height * 0.61f));
        layer->addChild(musicPercent);

        VolumeSlider* musicSlider = VolumeSlider::Create(
            AudioManager::Get().music_volume(),
            [musicPercent](float value) {
                AudioManager::Get().SetMusicVolume(value);
                musicPercent->setString(
                    std::to_string(static_cast<int>(value * 100.0f)) + "%");
            });
        if (musicSlider != nullptr) {
            const float y = origin.y + size.height * 0.62f;
            musicTitle->setPosition(
                origin + cocos2d::Vec2(size.width * 0.5f - 200.0f, y));
            musicPercent->setPosition(
                origin + cocos2d::Vec2(size.width * 0.5f + 200.0f, y));
            musicSlider->setPosition(
                origin + cocos2d::Vec2(size.width * 0.5f, y));
            layer->addChild(musicSlider, 30);
        }

        auto* sfxTitle = ui_theme::CreateLabel(
            "音效音量", ui_theme::kFont, ui_theme::kBodySize
        );
        sfxTitle->setColor(ui_theme::kText);
        sfxTitle->setAnchorPoint(cocos2d::Vec2(1.0f, 0.5f));
        sfxTitle->setPosition(origin + cocos2d::Vec2(
            size.width * 0.5f - 200.0f, size.height * 0.48f));
        layer->addChild(sfxTitle);

        auto* sfxPercent = ui_theme::CreateLabel(
            std::to_string(static_cast<int>(
                AudioManager::Get().sfx_volume() * 100.0f)) + "%",
            ui_theme::kFont, ui_theme::kBodySize
        );
        sfxPercent->setColor(ui_theme::kAccent);
        sfxPercent->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
        sfxPercent->setPosition(origin + cocos2d::Vec2(
            size.width * 0.5f + 200.0f, size.height * 0.48f));
        layer->addChild(sfxPercent);

        VolumeSlider* sfxSlider = VolumeSlider::Create(
            AudioManager::Get().sfx_volume(),
            [sfxPercent](float value) {
                AudioManager::Get().SetSfxVolume(value);
                sfxPercent->setString(
                    std::to_string(static_cast<int>(value * 100.0f)) + "%");
            });
        if (sfxSlider != nullptr) {
            const float y = origin.y + size.height * 0.49f;
            sfxTitle->setPosition(
                origin + cocos2d::Vec2(size.width * 0.5f - 200.0f, y));
            sfxPercent->setPosition(
                origin + cocos2d::Vec2(size.width * 0.5f + 200.0f, y));
            sfxSlider->setPosition(
                origin + cocos2d::Vec2(size.width * 0.5f, y));
            layer->addChild(sfxSlider, 30);
        }

        // 两条滑杆共用一个触摸监听：先判断落在哪条轨道，再更新哪条。
        auto active_slider = std::make_shared<VolumeSlider*>(nullptr);
        auto* slider_touch = cocos2d::EventListenerTouchOneByOne::create();
        slider_touch->setSwallowTouches(true);
        slider_touch->onTouchBegan =
            [musicSlider, sfxSlider, active_slider](
                cocos2d::Touch* touch, cocos2d::Event*) {
                if (musicSlider != nullptr &&
                    musicSlider->ContainsTouch(touch)) {
                    *active_slider = musicSlider;
                    musicSlider->SetFromTouch(touch);
                    return true;
                }
                if (sfxSlider != nullptr && sfxSlider->ContainsTouch(touch)) {
                    *active_slider = sfxSlider;
                    sfxSlider->SetFromTouch(touch);
                    return true;
                }
                return false;
            };
        slider_touch->onTouchMoved =
            [active_slider](cocos2d::Touch* touch, cocos2d::Event*) {
                if (*active_slider != nullptr) {
                    (*active_slider)->SetFromTouch(touch);
                }
            };
        slider_touch->onTouchEnded =
            [active_slider](cocos2d::Touch*, cocos2d::Event*) {
                *active_slider = nullptr;
            };

        // 透明全屏命中层：只处理两条滑杆，其他位置放行给菜单。
        auto* slider_hit = cocos2d::LayerColor::create(
            cocos2d::Color4B(0, 0, 0, 0), size.width, size.height);
        slider_hit->setPosition(origin);
        layer->addChild(slider_hit, 25);
        slider_hit->getEventDispatcher()->addEventListenerWithSceneGraphPriority(
            slider_touch, slider_hit);

        auto* menu = cocos2d::Menu::create(
            statsItem, closeItem, nullptr
        );

        menu->alignItemsVerticallyWithPadding(28.0f);

        menu->setPosition(
            origin + cocos2d::Vec2(size.width * 0.5f, size.height * 0.26f)
        );

        layer->addChild(menu);
    }

    void MainMenuScene::OnQuit()
    {
        cocos2d::Director::getInstance()->end();
    }

} // namespace ccg
