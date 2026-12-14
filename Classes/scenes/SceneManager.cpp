#include "scenes/SceneManager.h"

#include <utility>

namespace ccg {

    SceneManager& SceneManager::Get()
    {
        static SceneManager instance;
        return instance;
    }

    void SceneManager::Register(
        SceneId id,
        std::function<cocos2d::Scene* ()> factory)
    {
        factories_[id] = std::move(factory);
    }

    void SceneManager::GoTo(SceneId id)
    {
        auto it = factories_.find(id);

        if (it == factories_.end() || !it->second) {
            CCLOG("SceneManager: scene not registered.");
            return;
        }

        auto* scene = it->second();

        if (scene == nullptr) {
            CCLOG("SceneManager: failed to create scene.");
            return;
        }

        auto* director = cocos2d::Director::getInstance();

        if (director->getRunningScene() == nullptr) {
            director->runWithScene(scene);
        }
        else {
            director->replaceScene(scene);
        }

        current_ = id;
    }

    void SceneManager::Push(SceneId id)
    {
        auto it = factories_.find(id);

        if (it == factories_.end() || !it->second) {
            CCLOG("SceneManager: scene not registered.");
            return;
        }

        auto* director = cocos2d::Director::getInstance();

        if (director->getRunningScene() == nullptr) {
            GoTo(id);
            return;
        }

        auto* scene = it->second();

        if (scene == nullptr) {
            CCLOG("SceneManager: failed to create scene.");
            return;
        }

        scene_stack_.push_back(current_);

        director->pushScene(scene);

        current_ = id;
    }

    void SceneManager::Pop()
    {
        if (scene_stack_.empty()) {
            CCLOG("SceneManager: scene stack is empty.");
            return;
        }

        cocos2d::Director::getInstance()->popScene();

        current_ = scene_stack_.back();
        scene_stack_.pop_back();
    }

    SceneId SceneManager::current() const
    {
        return current_;
    }

} // namespace ccg