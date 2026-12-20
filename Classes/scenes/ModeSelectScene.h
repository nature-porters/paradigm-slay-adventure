#pragma once

#include "cocos2d.h"

namespace ccg {

    class ModeSelectScene : public cocos2d::Scene {
    public:
        CREATE_FUNC(ModeSelectScene);

        bool init() override;

    private:
        void OnSingle();
        void OnCoop();
        void OnBack();
    };

}  // namespace ccg
