#pragma once

#include <memory>
#include <vector>

#include "cocos2d.h"
#include "common/Types.h"

namespace ccg {

    class CharacterSelectScene : public cocos2d::Scene {
    public:
        CREATE_FUNC(CharacterSelectScene);

        bool init() override;

    private:
        struct HeroCard {
            cocos2d::Node* node = nullptr;
            cocos2d::Sprite* front = nullptr;
            cocos2d::Sprite* back = nullptr;
            cocos2d::Vec2 center;
            bool hovered = false;
            bool flipped = false;
            bool animating = false;
        };

        void OnCharacterPicked(const CharacterId& id);
        void OnBack();
        void OnMouseMove(const cocos2d::Vec2& position);
        void FlipCard(HeroCard* card, bool show_back);

        std::vector<std::unique_ptr<HeroCard>> cards_;
        bool random_map_ = false;  // 随机地图开关（默认固定地图）
    };

} // namespace ccg
