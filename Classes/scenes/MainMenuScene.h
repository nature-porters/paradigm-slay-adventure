#pragma once

#include <string>

#include "cocos2d.h"

namespace ccg {

    class MainMenuScene : public cocos2d::Scene {
    public:
        CREATE_FUNC(MainMenuScene);

        bool init() override;

    private:
        void OnSingle();
        void OnContinue();
        void OnSettings();
        void OnQuit();
        void ShowRestartReminder();
        void ShowRunFinishedPopup();
    };

} // namespace ccg
