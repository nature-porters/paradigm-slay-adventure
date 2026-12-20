#pragma once

#include "cocos2d.h"
#include "ui/CocosGUI.h"

namespace ccg {

    class JoinScene : public cocos2d::Scene
    {
    public:
        CREATE_FUNC(JoinScene);

        bool init() override;

    private:
        void OnJoin();
        void OnBack();

        void update(float dt) override;

        cocos2d::ui::EditBox* ip_input_ = nullptr;
        cocos2d::ui::EditBox* port_input_ = nullptr;
        cocos2d::ui::EditBox* nickname_input_ = nullptr;

        cocos2d::Label* status_label_ = nullptr;

        bool joining_ = false;
    };

} // namespace ccg