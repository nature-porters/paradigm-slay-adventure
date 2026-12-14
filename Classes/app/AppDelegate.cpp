#include "AppDelegate.h"

// 临时：B 的卡牌自测场景。D 的 BattleScene 接入后删掉这一行。
#include "ui/CardDemoScene.h"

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

    // -------------------------------------------------------------------------
    // 临时入口（B，第二周期接入 Cocos 自测用）
    // 启动卡牌自测场景：加载 cards.json / characters.json，演示起手抽牌、
    // 点牌打出、结束回合弃牌重抽、抽牌堆空了自动洗牌。
    // D 的 BattleScene 就绪后：把下面这行换成 BattleScene::createScene()，
    // 并删掉文件顶部的 #include "ui/CardDemoScene.h"。
    // 原来的空场景代码保留在下面注释里，方便一键还原。
    // -------------------------------------------------------------------------
    auto scene = ccg::CardDemoScene::createScene();
    director->runWithScene(scene);

    // auto scene = Scene::create();
    //
    // auto background = LayerColor::create(
    //     Color4B(0, 0, 0, 255)
    // );
    //
    // scene->addChild(background);
    //
    // director->runWithScene(scene);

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