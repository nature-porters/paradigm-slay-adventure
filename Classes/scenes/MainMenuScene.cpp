#include "scenes/MainMenuScene.h"
#include "app/GameContext.h"
#include "audio/AudioManager.h"
#include "scenes/SceneManager.h"

#include <algorithm>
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
    item->setScale(0.34f);
  }
  return item;
}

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
            logo->setScale(0.32f);
            logo->setPosition(
                centerX,
                origin.y + size.height * 0.76f
            );
            addChild(logo, 1);
        }

        // 副标题。
        auto* subtitle = cocos2d::Label::createWithSystemFont(
            "PARADIGM PROJECT", "Arial", 22
        );
        subtitle->setColor(cocos2d::Color3B(156, 166, 183));
        subtitle->setPosition(
            centerX,
            origin.y + size.height * 0.60f
        );
        addChild(subtitle, 1);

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

        menu->alignItemsVerticallyWithPadding(6.0f);

        menu->setPosition(
            centerX,
            origin.y + size.height * 0.30f
        );

        addChild(menu, 2);

        return true;
    }

    void MainMenuScene::OnSingle()
    {
        SceneManager::Get().GoTo(SceneId::kModeSelect);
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

        SceneManager::Get().GoTo(SceneId::kMap);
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

        auto* title = cocos2d::Label::createWithSystemFont(
            "设置", "Microsoft YaHei", 32
        );
        title->setPosition(
            origin + cocos2d::Vec2(size.width * 0.5f, size.height * 0.62f)
        );
        layer->addChild(title);

        auto* statsLabel = cocos2d::Label::createWithSystemFont(
            std::string("显示帧率：") +
                (director->isDisplayStats() ? "开" : "关"),
            "Microsoft YaHei", 26
        );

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

        auto* closeLabel = cocos2d::Label::createWithSystemFont(
            "关闭", "Microsoft YaHei", 26
        );

        auto* closeItem = cocos2d::MenuItemLabel::create(
            closeLabel,
            [layer](cocos2d::Ref*) {
                layer->removeFromParent();
            }
        );

        auto* musicLabel = cocos2d::Label::createWithSystemFont(
            std::string("音乐：") +
                (AudioManager::Get().music_enabled() ? "开" : "关"),
            "Microsoft YaHei", 26
        );
        auto* musicItem = cocos2d::MenuItemLabel::create(
            musicLabel,
            [musicLabel](cocos2d::Ref*) {
                auto& audio = AudioManager::Get();
                audio.SetMusicEnabled(!audio.music_enabled());
                musicLabel->setString(
                    std::string("音乐：") +
                    (audio.music_enabled() ? "开" : "关"));
                if (audio.music_enabled()) {
                    audio.PlayMenuMusic();
                }
            }
        );

        auto* sfxLabel = cocos2d::Label::createWithSystemFont(
            std::string("音效：") +
                (AudioManager::Get().sfx_enabled() ? "开" : "关"),
            "Microsoft YaHei", 26
        );
        auto* sfxItem = cocos2d::MenuItemLabel::create(
            sfxLabel,
            [sfxLabel](cocos2d::Ref*) {
                auto& audio = AudioManager::Get();
                audio.SetSfxEnabled(!audio.sfx_enabled());
                sfxLabel->setString(
                    std::string("音效：") +
                    (audio.sfx_enabled() ? "开" : "关"));
            }
        );

        auto* menu = cocos2d::Menu::create(
            statsItem, musicItem, sfxItem, closeItem, nullptr
        );

        menu->alignItemsVerticallyWithPadding(28.0f);

        menu->setPosition(
            origin + cocos2d::Vec2(size.width * 0.5f, size.height * 0.42f)
        );

        layer->addChild(menu);
    }

    void MainMenuScene::OnQuit()
    {
        cocos2d::Director::getInstance()->end();
    }

} // namespace ccg
