#include "AppDelegate.h"
#include "scenes/SceneManager.h"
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
#include "scenes/LobbyScene.h"
#include "scenes/JoinScene.h"

USING_NS_CC;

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
            return scene;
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
                [scene](float) {
                    auto& manager =
                        ccg::GameContext::Get().room();

                    manager.Tick();

                    const auto result = manager.state().result;

                    // 优先处理正常战斗结算
                    if (result != ccg::BattleResult::kNone)
                    {
                        scene->unschedule("coop_network_tick");

                        // 玩家确认结算后关闭房间，再进结算场景。
                        // 关闭房间会清空状态，先记录本地玩家角色。
                        const auto& coop_state = manager.state();
                        const int local_player = manager.LocalPlayer();
                        for (const auto& player : coop_state.players) {
                            if (player.player_id == local_player) {
                                ccg::ResultScene::SetCharacter(player.character);
                                break;
                            }
                        }
                        ccg::ResultScene::SetCoop(true);
                        ccg::ResultScene::SetVictory(
                            result == ccg::BattleResult::kVictory);

                        // 客机收到最终战斗结果后才关闭连接。
                        // 房主保留网络线程，确保最终消息能够送达。
                        if (!manager.IsHost()) {
                            manager.CloseRoom();
                        }

                        ccg::SceneManager::Get().GoTo(
                            ccg::SceneId::kResult
                        );

                        return;
                    }

                    // 战斗尚未结束时，才判定为异常断线
                    if (manager.room().phase ==
                        ccg::RoomPhase::kClosed)
                    {
                        scene->unschedule("coop_network_tick");

                        manager.CloseRoom();

                        cocos2d::MessageBox(
                            "Connection lost.",
                            "Co-op Disconnected"
                        );

                        ccg::SceneManager::Get().GoTo(
                            ccg::SceneId::kMainMenu
                        );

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