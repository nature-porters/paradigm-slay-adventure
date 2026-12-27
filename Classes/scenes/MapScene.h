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
        // 休息：回血 / 进入商店 二选一
        void ShowRestChoice();
        // 进入商店：跳转到商店场景（商品随机刷新）
        void OpenShop();
        // 宝箱：随机获得一件遗物
        void ResolveTreasureNode();
        // 文本事件：展示选项，点选后结算
        void ShowEventChoice();
        // 本局已结束：用结算背景图 + 文字图片提示
        void ShowRunFinishedOverlay();
        // 事件选择后的结算卷轴；relic_id 非空时关闭卷轴后继续展示遗物。
        void ShowEventResult(const std::string& text, const std::string& relic_id);
        // 获得遗物：展示遗物图标 + 名称 + 描述（代替 MessageBox）
        void ShowRelicObtained(const std::string& relic_id);
        // 通用弹层：标题 + 可选正文/图片 + 一组按钮（label -> 回调）
        void ShowChoiceOverlay(
            const std::string& title,
            const std::string& body,
            const std::vector<std::pair<std::string, std::function<void()>>>& choices,
            const std::string& image_path = "",
            const std::string& event_id = "");
        void CloseOverlay();

        // 背包：展示当前遗物和已解锁卡牌，点击遗物装备/卸下，悬停放大。
        void ShowBag();
        void CloseBag();
        // 背包遗物悬停判定（鼠标移动时调用）。
        void OnBagMouseMove(const cocos2d::Vec2& position);

        // 背包遗物卡（悬停放大用）
        struct BagRelicEntry {
            cocos2d::Node* node = nullptr;  // 卡牌节点
            cocos2d::Vec2 center;
            float base_scale = 1.0f;
            bool hovered = false;
        };

        MapView* map_view_ = nullptr;
        cocos2d::Label* status_label_ = nullptr;
        cocos2d::Node* status_panel_ = nullptr;
        bool status_panel_open_ = false;
        cocos2d::Node* overlay_ = nullptr;  // 非战斗节点弹层
        cocos2d::Node* bag_overlay_ = nullptr;
        std::vector<cocos2d::Label*> bag_relic_status_labels_;
        std::vector<BagRelicEntry> bag_relic_entries_;
        std::string pending_relic_id_;
    };

} // namespace ccg