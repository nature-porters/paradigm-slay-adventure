#pragma once

#include "cocos2d.h"
#include "ui/MapGraphView.h"

namespace ccg {

    class MapView;

    class MapScene : public cocos2d::Scene {
    public:
        CREATE_FUNC(MapScene);

        bool init() override;

    private:
        // 将逻辑层地图转换为 UI 所需的数据
        MapGraphView BuildGraph() const;

        // 刷新地图及可达节点
        void RefreshMap();

        // 处理节点选择
        void OnNodeSelected(int nodeId);

        // 返回主菜单
        void OnBack();

        // 更新冒险状态信息
        void RefreshStatus();

        MapView* map_view_ = nullptr;
        cocos2d::Label* status_label_ = nullptr;
    };

} // namespace ccg