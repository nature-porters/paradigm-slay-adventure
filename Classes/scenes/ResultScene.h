#pragma once

#include <string>

#include "cocos2d.h"

namespace ccg {

    class ResultScene : public cocos2d::Scene {
    public:
        CREATE_FUNC(ResultScene);

        // 进场景前设置本局结果和角色；单机和联机共用。
        static void SetVictory(bool victory);
        static void SetCharacter(const std::string& character);

        bool init() override;

    private:
        static bool victory_;
        static std::string character_;

        void OnBack();
    };

}  // namespace ccg
