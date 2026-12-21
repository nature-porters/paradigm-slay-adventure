#pragma once

#include "cocos2d.h"
#include "ui/CocosGUI.h"

#include <chrono>

namespace ccg {

    class JoinScene : public cocos2d::Scene
    {
    public:
        CREATE_FUNC(JoinScene);

        bool init() override;

    private:
        void OnJoin();
        void OnBack();

        // 切换连接模式
        void OnSwitchMode();
        void RefreshMode();

        // 统一处理连接状态
        void SetJoining(bool joining);

        void update(float dt) override;

        // 房间号输入框
        cocos2d::ui::EditBox* code_input_ = nullptr;

        // IP 直连输入框
        cocos2d::ui::EditBox* ip_input_ = nullptr;
        cocos2d::ui::EditBox* port_input_ = nullptr;

        // 公共昵称输入框
        cocos2d::ui::EditBox* nickname_input_ = nullptr;

        // 输入框对应的标签及背景
        cocos2d::Node* code_group_ = nullptr;
        cocos2d::Node* ip_group_ = nullptr;
        cocos2d::Node* port_group_ = nullptr;

        // 界面提示
        cocos2d::Label* hint_label_ = nullptr;
        cocos2d::Label* mode_label_ = nullptr;
        cocos2d::Label* status_label_ = nullptr;

        // 操作按钮
        cocos2d::MenuItemLabel* mode_item_ = nullptr;
        cocos2d::MenuItemImage* join_item_ = nullptr;

        // 默认使用房间号联机
        bool relay_mode_ = true;

        // 异步连接状态
        bool joining_ = false;

        // 连接超时检测
        std::chrono::steady_clock::time_point
            join_started_{};
    };

} // namespace ccg