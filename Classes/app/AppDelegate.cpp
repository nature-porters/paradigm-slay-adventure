#include "AppDelegate.h"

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

    auto scene = Scene::create();

    auto background = LayerColor::create(
        Color4B(0, 0, 0, 255)
    );

    scene->addChild(background);

    director->runWithScene(scene);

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