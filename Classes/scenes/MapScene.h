#pragma once

#include <functional>
#include <string>
#include <utility>
#include <vector>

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

        // ---- 非战斗节点 ----
        // 休息：回血 / 删牌二选一
        void ShowRestChoice();
        // 删牌：列出牌组，点一张删掉
        void ShowRestCardPicker();
        // 宝箱：随机获得一件遗物
        void ResolveTreasureNode();
        // 文本事件：展示选项，点选后结算
        void ShowEventChoice();
        // 获得遗物：展示遗物图标 + 名称 + 描述（代替 MessageBox）
        void ShowRelicObtained(const std::string& relic_id);
        // 通用弹层：标题 + 一组按钮（label -> 回调）
        void ShowChoiceOverlay(
            const std::string& title,
            const std::vector<std::pair<std::string, std::function<void()>>>& choices);
        void CloseOverlay();

        MapView* map_view_ = nullptr;
        cocos2d::Label* status_label_ = nullptr;
        cocos2d::Node* overlay_ = nullptr;  // 非战斗节点弹层
    };

} // namespace ccg