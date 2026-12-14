#pragma once

#include "cocos2d.h"
#include "common/Types.h"

namespace ccg {

    class CharacterSelectScene : public cocos2d::Scene {
    public:
        CREATE_FUNC(CharacterSelectScene);

        bool init() override;

    private:
        void OnCharacterPicked(const CharacterId& id);
        void OnBack();
    };

} // namespace ccg