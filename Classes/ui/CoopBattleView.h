#include "battle/BattleLog.h"
#pragma once

#include <string>

#include "cocos2d.h"
#include "ui/BattleViewModel.h"

namespace ccg {

    class CharacterView;

    // D 模块：联机战斗专属显示组件。
    // 只读取战斗状态，不直接修改战斗数据。
    class CoopBattleView : public cocos2d::Node {
    public:
        static CoopBattleView* Create(int local_player);

        bool init(int local_player);

        void Update(const BattleViewData& data);

        // 根据房主的权威战斗事件播放队友动画。
        void OnBattleEvent(const BattleEvent& event);

        // 设置队友立绘的位置及显示尺寸。
        void SetCharacterLayout(
            const cocos2d::Vec2& position,
            float max_width,
            float max_height);

        // 设置队友状态面板位置。
        void SetStatusPosition(
            const cocos2d::Vec2& position);

        // 设置回合提示位置。
        void SetTurnPosition(
            const cocos2d::Vec2& position);

    private:
        void BuildStatusPanel();
        void BuildLocalStatusPanel();

        void UpdateLocalStatus(
            const PlayerViewData& player,
            bool active);
        void BuildTurnIndicator();

        void UpdateCharacter(
            const PlayerViewData& teammate);

        void UpdateStatus(
            const PlayerViewData& teammate,
            bool active);

        void UpdateTurn(
            const BattleViewData& data);

        int local_player_ = 0;

        cocos2d::Node* character_root_ = nullptr;
        cocos2d::Node* status_root_ = nullptr;
        cocos2d::Node* local_status_root_ = nullptr;

        cocos2d::Label* local_name_label_ = nullptr;
        cocos2d::Label* local_hp_label_ = nullptr;
        cocos2d::Label* local_block_label_ = nullptr;
        cocos2d::Label* local_energy_label_ = nullptr;

        cocos2d::Sprite* local_hp_fill_ = nullptr;
        cocos2d::DrawNode* local_active_border_ = nullptr;

        float local_hp_fill_full_scale_ = 1.0f;
        cocos2d::Node* turn_root_ = nullptr;

        CharacterView* teammate_view_ = nullptr;

        cocos2d::Label* name_label_ = nullptr;
        cocos2d::Label* hp_label_ = nullptr;
        cocos2d::Label* block_label_ = nullptr;
        cocos2d::Label* energy_label_ = nullptr;
        cocos2d::Label* turn_label_ = nullptr;

        cocos2d::Sprite* hp_fill_ = nullptr;
        float hp_fill_full_scale_ = 1.0f;
        cocos2d::DrawNode* active_border_ = nullptr;

        float character_width_ = 220.0f;
        float character_height_ = 300.0f;

        int previous_hp_ = -1;
        bool previous_alive_ = true;

        std::string teammate_character_;
    };

} // namespace ccg
