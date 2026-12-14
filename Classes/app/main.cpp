#include "AppDelegate.h"
#include <Windows.h>

int WINAPI WinMain(
    HINSTANCE hInstance,
    HINSTANCE hPrevInstance,
    LPSTR lpCmdLine,
    int nCmdShow)
{
    AppDelegate app;

    return cocos2d::Application::getInstance()->run();
}