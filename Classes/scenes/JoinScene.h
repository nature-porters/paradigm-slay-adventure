#pragma once

#include "cocos2d.h"
#include "ui/CocosGUI.h"
#include "network/LanDiscovery.h"

#include <chrono>
#include <vector>

namespace ccg {

    class JoinScene : public cocos2d::Scene
    {
    public:
        CREATE_FUNC(JoinScene);

        bool init() override;
        void onExit() override;

    private:
        enum class ConnectionMode
        {
            kLan,
            kDirect,
            kRelay
        };

        void OnJoin();
        void OnBack();

        // 连接模式切换
        void OnSwitchMode();
        void RefreshMode();

        // 局域网搜索
        void StartLanSearch();
        void OnRefreshLan();
        void RefreshLanRooms();
        void OnJoinLanRoom(const LanRoomInfo& room);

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

        // 输入区域
        cocos2d::Node* code_group_ = nullptr;
        cocos2d::Node* ip_group_ = nullptr;
        cocos2d::Node* port_group_ = nullptr;

        // 局域网房间列表
        cocos2d::Node* lan_group_ = nullptr;
        cocos2d::ui::ListView* lan_list_ = nullptr;
        cocos2d::Label* lan_count_label_ = nullptr;
        cocos2d::MenuItemLabel* refresh_item_ = nullptr;

        std::vector<LanRoomInfo> displayed_rooms_;

        float lan_refresh_elapsed_ = 0.0f;

        // 界面提示
        cocos2d::Label* hint_label_ = nullptr;
        cocos2d::Label* mode_label_ = nullptr;
        cocos2d::Label* status_label_ = nullptr;

        // 操作按钮
        cocos2d::MenuItemLabel* mode_item_ = nullptr;
        cocos2d::MenuItemImage* join_item_ = nullptr;

        // 默认使用局域网自动发现
        ConnectionMode connection_mode_ =
            ConnectionMode::kLan;

        // 异步连接状态
        bool joining_ = false;

        // 连接超时检测
        std::chrono::steady_clock::time_point
            join_started_{};
    };

} // namespace ccg