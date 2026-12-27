#include "AppDelegate.h"
#include "ui/UiTheme.h"
#include "scenes/SceneManager.h"
#include "scenes/CoopAdventureScene.h"
#include "scenes/CoopFlow.h"
#include "audio/AudioManager.h"
#include "scenes/MainMenuScene.h"
#include "scenes/ModeSelectScene.h"
#include "app/GameContext.h"
#include "scenes/CharacterSelectScene.h"
#include "scenes/MapScene.h"
#include "scenes/RewardScene.h"
#include "scenes/ShopScene.h"
#include "scenes/ResultScene.h"
#include "scenes/BattleScene.h"
#include "scenes/PauseLayer.h"
#include "scenes/LobbyScene.h"
#include "scenes/JoinScene.h"

#ifdef _WIN32
#include <windows.h>
#endif

USING_NS_CC;


namespace {

    // 断线弹窗节点标识，防止重复创建。
    constexpr int kDisconnectDialogTag = 92001;

    // 创建弹窗文字。
    Label* CreateDialogText(
        const std::string& text,
        float font_size,
        const Color4B& color)
    {
        auto* label = ccg::ui_theme::CreateLabel(
            text, ccg::ui_theme::kFont, font_size);

        label->setTextColor(color);

        return label;
    }

    // 显示游戏内联机断线弹窗。
    void ShowCoopDisconnectDialog(Scene* scene, bool timeout)
    {
        if (scene == nullptr ||
            scene->getChildByTag(kDisconnectDialogTag) != nullptr) {
            return;
        }

        auto* director = Director::getInstance();

        const auto size = director->getVisibleSize();
        const auto origin = director->getVisibleOrigin();

        const float center_x =
            origin.x + size.width / 2.0f;

        const float center_y =
            origin.y + size.height / 2.0f;

        // 全屏半透明遮罩。
        auto* overlay = LayerColor::create(
            Color4B(0, 0, 0, 175),
            size.width,
            size.height);

        overlay->setPosition(origin);
        overlay->setTag(kDisconnectDialogTag);

        scene->addChild(overlay, 10000);

        const float local_x = size.width / 2.0f;
        const float local_y = size.height / 2.0f;

        // 拦截触摸及鼠标转换的触摸事件。
        // 返回按钮的事件优先级高于遮罩。
        auto* blocker = EventListenerTouchOneByOne::create();

        blocker->setSwallowTouches(true);

        blocker->onTouchBegan =
            [](Touch*, Event*) {
            return true;
            };

        overlay->getEventDispatcher()
            ->addEventListenerWithSceneGraphPriority(
                blocker, overlay);

        // 金色装饰面板。
        const float panel_width = 620.0f;
        const float panel_height = 370.0f;

        auto* panel = Sprite::create(
            "images/lobby/panel_room.png");

        if (panel != nullptr) {
            const auto panel_size =
                panel->getContentSize();

            if (panel_size.width > 0.0f &&
                panel_size.height > 0.0f) {

                panel->setScaleX(
                    panel_width / panel_size.width);

                panel->setScaleY(
                    panel_height / panel_size.height);
            }

            panel->setPosition(local_x, local_y);

            overlay->addChild(panel, 1);
        }
        else {
            auto* fallback = LayerColor::create(
                Color4B(25, 22, 19, 255),
                panel_width,
                panel_height);

            fallback->setPosition(
                local_x - panel_width / 2.0f,
                local_y - panel_height / 2.0f);

            overlay->addChild(fallback, 1);
        }

        // 英文副标题。
        auto* subtitle = ccg::ui_theme::CreateLabel(
            "CONNECTION LOST", ccg::ui_theme::kFont, 22);

        subtitle->setTextColor(
            Color4B(180, 157, 115, 255));

        subtitle->setPosition(
            local_x, local_y + 96.0f);

        overlay->addChild(subtitle, 2);

        // 中文标题。
        auto* title = CreateDialogText(
            timeout ? "战后同步超时" : "联机连接已断开",
            38.0f,
            Color4B(230, 198, 139, 255));

        title->setPosition(
            local_x, local_y + 62.0f);

        overlay->addChild(title, 2);

        // 金色分隔线。
        auto* line = LayerColor::create(
            Color4B(145, 118, 73, 180),
            460.0f,
            2.0f);

        line->setPosition(
            local_x - 230.0f,
            local_y + 22.0f);

        overlay->addChild(line, 2);

        // 断线说明。
        auto* description = CreateDialogText(
            timeout ? "未收到完整的冒险结算数据" : "队友已离开或网络连接中断",
            25.0f,
            Color4B(220, 213, 198, 255));

        description->setPosition(
            local_x, local_y - 12.0f);

        overlay->addChild(description, 2);

        auto* detail = CreateDialogText(
            "本次合作战斗已结束",
            21.0f,
            Color4B(177, 166, 145, 255));

        detail->setPosition(
            local_x, local_y - 50.0f);

        overlay->addChild(detail, 2);

        // 返回主菜单。
        const auto on_back = [](Ref*) {
            ccg::GameContext::Get().room().CloseRoom();

            ccg::SceneManager::Get().GoTo(
                ccg::SceneId::kMainMenu);
            };

        MenuItem* back_item = nullptr;

        const std::string button_path =
            "images/lobby/btn_normal.png";

        if (FileUtils::getInstance()->isFileExist(
            button_path)) {

            auto* item = MenuItemImage::create(
                button_path,
                button_path,
                on_back);

            if (item != nullptr) {
                const auto item_size =
                    item->getContentSize();

                if (item_size.width > 0.0f &&
                    item_size.height > 0.0f) {

                    const float sx =
                        260.0f / item_size.width;

                    const float sy =
                        66.0f / item_size.height;

                    item->setScaleX(sx);
                    item->setScaleY(sy);

                    auto* label = CreateDialogText(
                        "返回主菜单",
                        26.0f,
                        Color4B(230, 198, 139, 255));

                    label->setScaleX(1.0f / sx);
                    label->setScaleY(1.0f / sy);

                    label->setPosition(
                        item_size.width / 2.0f,
                        item_size.height / 2.0f);

                    item->addChild(label, 1);

                    back_item = item;
                }
            }
        }

        // 图片不可用时，使用文字按钮。
        if (back_item == nullptr) {
            auto* label = CreateDialogText(
                "返回主菜单",
                28.0f,
                Color4B(230, 198, 139, 255));

            back_item = MenuItemLabel::create(
                label, on_back);
        }

        auto* menu = Menu::create(
            back_item, nullptr);

        menu->setPosition(
            local_x, local_y - 112.0f);

        overlay->addChild(menu, 3);

        // 保持背景半透明，弹窗内容完全不透明。
        overlay->setCascadeOpacityEnabled(false);
        overlay->setOpacity(175);
    }

} // namespace


AppDelegate::AppDelegate()
{
}

AppDelegate::~AppDelegate()
{
    ccg::AudioManager::Get().StopMusic();
}

void AppDelegate::initGLContextAttrs()
{
    GLContextAttrs attrs = { 8, 8, 8, 8, 24, 8 };
    GLView::setGLContextAttrs(attrs);
}

bool AppDelegate::applicationDidFinishLaunching()
{
    auto director = Director::getInstance();
    auto glview = director->getOpenGLView();
    GLViewImpl* glview_impl = nullptr;

    if (!glview)
    {
        // 可拖动边框调整大小的普通窗口（resizable = true）。
        // 初始尺寸在下面根据显示器分辨率计算，默认先建一个 16:9 的窗口。
        glview_impl = GLViewImpl::createWithRect(
            "Paradigm Slay Adventure",
            Rect(0, 0, 1600, 900),
            1.0f,
            true
        );
        glview = glview_impl;

        director->setOpenGLView(glview);
    }

    if (glview_impl != nullptr)
    {
        // 初始窗口取显示器分辨率的 80%，保持 16:9，避免高 DPI 屏幕下窗口过小。
        const Size monitor = glview_impl->getMonitorSize();
        if (monitor.width > 0.0f && monitor.height > 0.0f)
        {
            float w = monitor.width * 0.8f;
            float h = w * 9.0f / 16.0f;
            if (h > monitor.height * 0.85f)
            {
                h = monitor.height * 0.85f;
                w = h * 16.0f / 9.0f;
            }
            glview->setFrameSize(w, h);
        }

        // 防止窗口被拖得过小，导致界面完全看不清。
        glfwSetWindowSizeLimits(
            glview_impl->getWindow(),
            960, 540,
            GLFW_DONT_CARE, GLFW_DONT_CARE
        );
    }

    glview->setDesignResolutionSize(
        1280, 720, ResolutionPolicy::SHOW_ALL
    );

    director->setDisplayStats(false);
    director->setAnimationInterval(1.0 / 60.0);

    FileUtils::getInstance()->addSearchPath("Resources");

#ifdef _WIN32
    // 注册资源包里的霞鹜文楷，EditBox 的 setFontName("LXGW WenKai") 才能用。
    const std::string font_path = FileUtils::getInstance()->fullPathForFilename(
        "fonts/LXGWWenKai-Regular.ttf");
    if (!font_path.empty()) {
        const int wide_len = MultiByteToWideChar(
            CP_UTF8, 0, font_path.c_str(), -1, nullptr, 0);
        if (wide_len > 0) {
            std::wstring wide_path(static_cast<size_t>(wide_len), L'\0');
            MultiByteToWideChar(CP_UTF8, 0, font_path.c_str(), -1,
                                &wide_path[0], wide_len);
            AddFontResourceExW(wide_path.c_str(), FR_PRIVATE, nullptr);
        }
    }
#endif

    // 初始化游戏数据
    std::string error;

    if (!ccg::GameContext::Get().Initialize(&error))
    {
        cocos2d::MessageBox(
            error.c_str(),
            "Game Initialization Failed"
        );

        return false;
    }

    // 获取场景管理器
    auto& sceneManager = ccg::SceneManager::Get();

    // 注册主菜单场景
    sceneManager.Register(
        ccg::SceneId::kMainMenu,
        []() -> cocos2d::Scene* {
            return ccg::MainMenuScene::create();
        }
    );

    // 注册模式选择场景（开始游戏 -> 单人/联机）
    sceneManager.Register(
        ccg::SceneId::kModeSelect,
        []() -> cocos2d::Scene* {
            return ccg::ModeSelectScene::create();
        }
    );

    sceneManager.Register(
        ccg::SceneId::kBattle,
        []() -> cocos2d::Scene* {
            auto* scene = cocos2d::Scene::create();
            auto* battle = ccg::BattleScene::Create(
                &ccg::GameContext::Get().battle(), 0);
            if (battle == nullptr) {
                return scene;
            }

            battle->SetOnBack([]() {
                // 中止战斗：撤销进入本节点，回到上一个节点，避免「返回」就解锁下一节点。
                auto& context = ccg::GameContext::Get();
                context.run().AbortNode();
                context.SaveRun();
                ccg::SceneManager::Get().GoTo(ccg::SceneId::kMap);
            });

            battle->SetOnBattleEnd([](ccg::BattleResult result) {
                auto& context = ccg::GameContext::Get();
                auto& run = context.run();

                // 把战斗结果回写进冒险状态（血量 / 胜负）。
                const auto& state = context.battle().state();
                int remaining_hp = 0;
                for (const auto& player : state.players) {
                    if (player.player_id == 0) {
                        remaining_hp = player.hp;
                        break;
                    }
                }
                run.ApplyBattleResult(result, remaining_hp);

                // 战斗结算后存档，主菜单“继续”能恢复到最新进度。
                context.SaveRun();

                // 胜利且尚未通关 -> 进奖励三选一；否则进结算。
                if (result == ccg::BattleResult::kVictory && !run.finished()) {
                    ccg::SceneManager::Get().GoTo(ccg::SceneId::kReward);
                } else {
                    ccg::ResultScene::SetCharacter(run.run().character);
                    ccg::ResultScene::SetCoop(false);
                    ccg::ResultScene::SetVictory(
                        result == ccg::BattleResult::kVictory);
                    ccg::SceneManager::Get().GoTo(ccg::SceneId::kResult);
                }
            });

            scene->addChild(battle);
            ccg::PauseLayer::Attach(scene, battle, false);
            return scene;
        }
    );

    sceneManager.Register(
        ccg::SceneId::kCoopAdventure,
        []() -> cocos2d::Scene* {
            return ccg::CoopAdventureScene::create();
        }
    );

    // 注册联机战斗场景
    sceneManager.Register(
        ccg::SceneId::kCoopBattle,
        []() -> cocos2d::Scene* {
            auto* scene = cocos2d::Scene::create();

            auto& room = ccg::GameContext::Get().room();

            auto* battle = ccg::BattleScene::Create(
                &room,
                room.LocalPlayer()
            );

            if (battle == nullptr) {
                return scene;
            }

            // 1. 战斗期间持续处理网络消息
            scene->schedule(
                [scene, result_elapsed = 0.0f](float dt) mutable {
                    auto& manager =
                        ccg::GameContext::Get().room();

                    manager.Tick();

                    const auto& run = manager.coop_state();
                    const auto destination = ccg::CoopDestination(
                        manager.room().phase, run, manager.state());
                    if (manager.state().result != ccg::BattleResult::kNone ||
                        run.phase != ccg::CoopRunPhase::kBattle) {
                        result_elapsed += dt;
                    }
                    if (destination == ccg::CoopScreen::Adventure ||
                        destination == ccg::CoopScreen::Result) {
                        if (result_elapsed < 1.2f) return;
                        scene->unschedule("coop_network_tick");
                        if (destination == ccg::CoopScreen::Adventure) {
                            ccg::SceneManager::Get().GoTo(ccg::SceneId::kCoopAdventure);
                            return;
                        }
                        // ResultScene handles the final disconnect handshake.
                        ccg::ResultScene::SetCharacter(
                            run.players[manager.LocalPlayer()].character);
                        ccg::ResultScene::SetCoop(true);
                        ccg::ResultScene::SetVictory(run.victory);
                        ccg::SceneManager::Get().GoTo(ccg::SceneId::kResult);
                        return;
                    }

                    if (destination == ccg::CoopScreen::Disconnected ||
                        result_elapsed >= 10.0f)
                    {
                        // 停止网络轮询，防止重复弹窗。
                        scene->unschedule("coop_network_tick");

                        // 暂停战斗界面的更新和输入。
                        for (auto* child : scene->getChildren()) {
                            child->pause();

                            scene->getEventDispatcher()
                                ->pauseEventListenersForTarget(child, true);
                        }

                        // 显示游戏内断线弹窗。
                        ShowCoopDisconnectDialog(scene, destination != ccg::CoopScreen::Disconnected);

                        return;
                    }
                },
                0.0f,
                "coop_network_tick"
            );

            // 2. 玩家主动退出战斗
            battle->SetOnBack([scene]() {
                // 主动退出时，先停止网络轮询
                scene->unschedule("coop_network_tick");

                ccg::GameContext::Get().room().CloseRoom();

                ccg::SceneManager::Get().GoTo(
                    ccg::SceneId::kMainMenu
                );
                });

            scene->addChild(battle);
            ccg::PauseLayer::Attach(scene, battle, true);

            return scene;
        }
    );
    
    // 注册联机大厅场景
    sceneManager.Register(
        ccg::SceneId::kLobby,
        []() -> cocos2d::Scene* {
            return ccg::LobbyScene::create();
        }
    );

    // 注册加入房间场景
    sceneManager.Register(
        ccg::SceneId::kJoin,
        []() -> cocos2d::Scene* {
            return ccg::JoinScene::create();
        }
    );

    // 注册角色选择场景
    sceneManager.Register(
        ccg::SceneId::kCharacterSelect,
        []() -> cocos2d::Scene* {
            return ccg::CharacterSelectScene::create();
        }
    );

    // 注册地图场景
    sceneManager.Register(
        ccg::SceneId::kMap,
        []() -> cocos2d::Scene* {
            return ccg::MapScene::create();
        }
    );

    // 注册奖励场景
    sceneManager.Register(
        ccg::SceneId::kReward,
        []() -> cocos2d::Scene* {
            return ccg::RewardScene::create();
        }
    );

    // 注册商店场景（休息节点进入）
    sceneManager.Register(
        ccg::SceneId::kShop,
        []() -> cocos2d::Scene* {
            return ccg::ShopScene::create();
        }
    );

    // 注册结算场景
    sceneManager.Register(
        ccg::SceneId::kResult,
        []() -> cocos2d::Scene* {
            return ccg::ResultScene::create();
        }
    );

    // 启动主菜单
    sceneManager.GoTo(ccg::SceneId::kMainMenu);

    return true;
}

void AppDelegate::applicationDidEnterBackground()
{
    Director::getInstance()->stopAnimation();
    ccg::AudioManager::Get().PauseMusic();
}

void AppDelegate::applicationWillEnterForeground()
{
    Director::getInstance()->startAnimation();
    ccg::AudioManager::Get().ResumeMusic();
}