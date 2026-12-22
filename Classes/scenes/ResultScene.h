#pragma once

#include <string>
#include "cocos2d.h"

namespace ccg {

    class ResultScene : public cocos2d::Scene {
    public:
        CREATE_FUNC(ResultScene);

        static void SetVictory(bool victory);
        static void SetCharacter(const std::string& character);

        // 设置是否为联机结算
        static void SetCoop(bool coop);

        bool init() override;

    private:
        static bool victory_;
        static std::string character_;
        static bool coop_;

        cocos2d::MenuItem* back_item_ = nullptr;

        void OnBack();
        void update(float dt) override;
    };

} // namespace ccg