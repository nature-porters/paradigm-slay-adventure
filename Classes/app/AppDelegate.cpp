#include "AppDelegate.h"
#include "scenes/SceneManager.h"
#include "scenes/MainMenuScene.h"
#include "app/GameContext.h"
#include "scenes/CharacterSelectScene.h"
#include "scenes/MapScene.h"
#include "scenes/BattleScene.h"

USING_NS_CC;

AppDelegate::AppDelegate()
{
}

AppDelegate::~AppDelegate()
{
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

    if (!glview)
    {
        glview = GLViewImpl::createWithRect(
            "Paradigm Slay Adventure",
            Rect(0, 0, 1280, 720)
        );

        director->setOpenGLView(glview);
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

        sceneManager.Register(
        ccg::SceneId::kBattle,
        []() -> cocos2d::Scene* {
            // BattleScene 目前是 Layer，先包一层 Scene；等改成 SceneBase 后删掉。
            auto* scene = cocos2d::Scene::create();
            auto* battle = ccg::BattleScene::Create(
                &ccg::GameContext::Get().battle(), 0);
            battle->SetOnBack([] {
                ccg::SceneManager::Get().GoTo(ccg::SceneId::kMap);
            });
            scene->addChild(battle);
            return scene;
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

    // 启动主菜单
    sceneManager.GoTo(ccg::SceneId::kMainMenu);

    return true;
}

void AppDelegate::applicationDidEnterBackground()
{
    Director::getInstance()->stopAnimation();
}

void AppDelegate::applicationWillEnterForeground()
{
    Director::getInstance()->startAnimation();
}