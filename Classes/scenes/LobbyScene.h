#pragma once

#include "cocos2d.h"

namespace ccg {

    class LobbyScene : public cocos2d::Scene
    {
    public:
        CREATE_FUNC(LobbyScene);

        bool init() override;

    private:
        void OnCreateRoom();
        void OnJoinRoom();
        void OnBack();

        // 切换房间创建模式
        void OnSwitchMode();
        void RefreshMode();

        // 切换随机/固定地图
        void OnToggleRandomMap();

        // 角色选择
        void OnSelectIronwall();
        void OnSelectPoisonblade();

        // 准备与开始游戏
        void OnToggleReady();
        void OnStartGame();

        // 刷新房间及按钮状态
        void RefreshRoomInfo();
        void RefreshButtons();

        void update(float dt) override;

        // 房间信息
        cocos2d::Label* room_label_ = nullptr;
        cocos2d::Label* player1_label_ = nullptr;
        cocos2d::Label* player2_label_ = nullptr;
        cocos2d::Label* status_label_ = nullptr;

        // 房间操作按钮
        cocos2d::MenuItemImage* create_item_ = nullptr;
        cocos2d::MenuItemImage* join_item_ = nullptr;

        // 角色选择按钮
        cocos2d::MenuItemImage* ironwall_item_ = nullptr;
        cocos2d::MenuItemImage* poisonblade_item_ = nullptr;

        // 准备与开始按钮
        cocos2d::MenuItemImage* ready_item_ = nullptr;
        cocos2d::Label* ready_label_ = nullptr;
        cocos2d::Label* ironwall_name_ = nullptr;
        cocos2d::Label* poisonblade_name_ = nullptr;
        cocos2d::MenuItemImage* start_item_ = nullptr;

        // 联机模式切换
        cocos2d::MenuItemLabel* mode_item_ = nullptr;
        cocos2d::Label* mode_label_ = nullptr;

        // 地图模式切换
        cocos2d::MenuItemLabel* map_item_ = nullptr;
        cocos2d::Label* map_label_ = nullptr;
        bool random_map_ = false;

        // 联机模式
        enum class ConnectionMode
        {
            kLan,
            kDirect
        };

        // 默认使用局域网自动发现
        ConnectionMode connection_mode_ = ConnectionMode::kLan;
    };

} // namespace ccg