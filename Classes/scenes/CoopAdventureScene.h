#pragma once

#include "cocos2d.h"
#include "scenes/CoopFlow.h"

namespace ccg {

// Inter-battle UI. The host and guest both render only confirmed snapshots.
class CoopAdventureScene final : public cocos2d::Scene {
public:
    CREATE_FUNC(CoopAdventureScene);
    bool init() override;

private:
    void update(float dt) override;
    void Render(const CoopRunState& run);
    void ShowReward(const CoopRunState& run);
    void ShowMap(const CoopRunState& run);
    void ShowNode(const CoopRunState& run);
    void Leave();

    cocos2d::Node* page_ = nullptr;
    CoopRunState shown_;
    float sync_wait_ = 0;
    bool dirty_ = true;
    bool confirming_ = false;
    bool choosing_ = false;
    bool leaving_ = false;
    std::string feedback_;
    std::string notice_;
};

} // namespace ccg
