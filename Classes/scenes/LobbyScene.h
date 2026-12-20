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
        cocos2d::MenuItemLabel* create_item_ = nullptr;
        cocos2d::MenuItemLabel* join_item_ = nullptr;

        // 角色选择按钮
        cocos2d::MenuItemLabel* ironwall_item_ = nullptr;
        cocos2d::MenuItemLabel* poisonblade_item_ = nullptr;

        // 准备与开始按钮
        cocos2d::MenuItemLabel* ready_item_ = nullptr;
        cocos2d::MenuItemLabel* start_item_ = nullptr;

        cocos2d::Label* ready_label_ = nullptr;
    };

} // namespace ccg