#pragma once

#include "cocos2d.h"
#include "common/Interfaces.h"
#include "common/Types.h"

namespace ccg {

    class BattleScene : public cocos2d::Scene {
    public:
        CREATE_FUNC(BattleScene);

        bool init() override;
        void update(float dt) override;

    private:
        // 战斗界面刷新
        void Refresh();
        void RenderPlayers();
        void RenderEnemies();
        void RenderHand();

        // 玩家操作
        void OnCardSelected(int instance_id);
        void OnEnemySelected(int enemy_id);
        void OnEndTurn();
        void OnBack();

        // 战斗结束处理
        void HandleBattleEnd(BattleResult result);

        // 战斗驱动
        IBattleDriver* driver_ = nullptr;

        // 各个界面区域
        cocos2d::Node* player_layer_ = nullptr;
        cocos2d::Node* enemy_layer_ = nullptr;
        cocos2d::Node* hand_layer_ = nullptr;

        cocos2d::Label* round_label_ = nullptr;
        cocos2d::Label* hint_label_ = nullptr;
        cocos2d::MenuItemLabel* end_turn_item_ = nullptr;

        // 当前选中的卡牌
        int selected_card_ = kNoCard;

        // 状态版本，用于判断是否需要刷新
        uint32_t last_seq_ = 0;

        bool battle_end_handled_ = false;
    };

} // namespace ccg