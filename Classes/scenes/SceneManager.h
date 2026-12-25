#pragma once

#include "cocos2d.h"
#include <functional>
#include <map>
#include <vector>

namespace ccg {

    enum class SceneId {
        kMainMenu,
        kModeSelect,
        kCharacterSelect,
        kMap,
        kBattle,
        kReward,
        kShop,
        kResult,
        kLobby,
        kJoin,
        kCoopBattle,
        kCoopAdventure
    };

    class SceneManager {
    public:
        static SceneManager& Get();

        void Register(
            SceneId id,
            std::function<cocos2d::Scene* ()> factory
        );

        void GoTo(SceneId id);
        void Push(SceneId id);
        void Pop();

        SceneId current() const;

    private:
        SceneManager() = default;

        SceneManager(const SceneManager&) = delete;
        SceneManager& operator=(const SceneManager&) = delete;

        std::map<SceneId, std::function<cocos2d::Scene* ()>> factories_;

        std::vector<SceneId> scene_stack_;

        SceneId current_ = SceneId::kMainMenu;
    };

} // namespace ccg