#pragma once

#include "cocos2d.h"

namespace ccg {

    class ResultScene : public cocos2d::Scene {
    public:
        CREATE_FUNC(ResultScene);

        // 进场景前设置本局结果；单机和联机共用。
        static void SetVictory(bool victory);

        bool init() override;

    private:
        static bool victory_;

        void OnBack();
    };

}  // namespace ccg
