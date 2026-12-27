#pragma once

#include <string>
#include "cocos2d.h"

namespace ccg {

    class ResultScene : public cocos2d::Scene {
    public:
        CREATE_FUNC(ResultScene);

        static void SetVictory(bool victory);
        static void SetCharacter(const std::string& character);
        static void SetCoop(bool coop);

        bool init() override;

    private:
        static bool victory_;
        static std::string character_;
        static bool coop_;

        cocos2d::MenuItem* back_item_ = nullptr;
        cocos2d::Label* sync_label_ = nullptr;
        cocos2d::Label* back_label_ = nullptr;

        float wait_elapsed_ = 0.0f;
        bool waiting_finished_ = false;

        static constexpr float kSyncTimeout = 10.0f;

        void OnBack();
        void update(float dt) override;
        void FinishWaiting(bool timed_out);
    };

} // namespace ccg