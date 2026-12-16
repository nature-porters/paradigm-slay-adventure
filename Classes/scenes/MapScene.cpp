#include "scenes/MapScene.h"
#include "scenes/SceneManager.h"
#include "app/GameContext.h"
#include "ui/MapView.h"

#include <string>

namespace ccg {

    bool MapScene::init()
    {
        if (!cocos2d::Scene::init()) {
            return false;
        }

        auto* director = cocos2d::Director::getInstance();

        const auto size = director->getVisibleSize();
        const auto origin = director->getVisibleOrigin();

        // 背景
        auto* background = cocos2d::LayerColor::create(
            cocos2d::Color4B(20, 28, 41, 255)
        );

        addChild(background, -1);

        // 地图标题
        auto* title = cocos2d::Label::createWithSystemFont(
            "ADVENTURE MAP", "Arial", 32
        );

        title->setColor(
            cocos2d::Color3B(231, 213, 173)
        );

        title->setPosition(
            origin.x + size.width / 2.0f,
            origin.y + size.height - 35.0f
        );

        addChild(title);

        // 当前冒险状态
        status_label_ = cocos2d::Label::createWithSystemFont(
            "", "Arial", 22
        );

        status_label_->setAnchorPoint(
            cocos2d::Vec2(0.0f, 1.0f)
        );

        status_label_->setPosition(
            origin.x + 30.0f,
            origin.y + size.height - 90.0f
        );

        addChild(status_label_);

        // 使用 C 模块提供的地图组件
        map_view_ = MapView::create();

        if (!map_view_) {
            return false;
        }

        map_view_->on_node_selected = [this](int id) {
            OnNodeSelected(id);
            };

        addChild(map_view_);

        // 返回按钮
        auto* backLabel = cocos2d::Label::createWithSystemFont(
            "Back to Menu", "Arial", 24
        );

        auto* backItem = cocos2d::MenuItemLabel::create(
            backLabel,
            [this](cocos2d::Ref*) {
                OnBack();
            }
        );

        auto* menu = cocos2d::Menu::create(
            backItem, nullptr
        );

        menu->setPosition(
            origin.x + size.width - 120.0f,
            origin.y + 40.0f
        );

        addChild(menu, 2);

        RefreshMap();
        RefreshStatus();

        return true;
    }

    MapGraphView MapScene::BuildGraph() const
    {
        MapGraphView graph;

        const auto& runManager = GameContext::Get().run();
        const auto& map = runManager.map();

        // 转换所有地图节点
        for (const auto& node : map.nodes()) {

            MapGraphView::NodeView view;

            view.id = node.id;
            view.row = node.row;
            view.type = node.type;
            view.visited = node.visited;

            graph.nodes.push_back(view);

            // 转换节点之间的连线
            for (int nextId : node.next) {
                graph.edges.emplace_back(
                    node.id, nextId
                );
            }
        }

        return graph;
    }

    void MapScene::RefreshMap()
    {
        auto& runManager = GameContext::Get().run();

        map_view_->Bind(
            BuildGraph(),
            runManager.run().current_node
        );

        map_view_->SetReachable(
            runManager.ReachableNodes()
        );
    }

    void MapScene::RefreshStatus()
    {
        const auto& state = GameContext::Get().run().run();

        std::string text =
            "Character: " + state.character +
            "\nHP: " + std::to_string(state.hp) +
            " / " + std::to_string(state.max_hp) +
            "\nEnergy: " + std::to_string(state.max_energy) +
            "\nFloor: " + std::to_string(state.floor) +
            "\nCards: " + std::to_string(state.deck.size()) +
            "\nRelics: " + std::to_string(state.relics.size());

        status_label_->setString(text);
    }

    void MapScene::OnNodeSelected(int node_id)
    {
        auto& context = GameContext::Get();
        auto& runManager = context.run();

        // 1. 检查节点是否可达
        const auto reachable = runManager.ReachableNodes();

        bool canReach = false;

        for (int id : reachable) {
            if (id == node_id) {
                canReach = true;
                break;
            }
        }

        if (!canReach) {
            return;
        }

        // 2. 获取地图节点
        const auto* node = runManager.map().Get(node_id);

        if (node == nullptr) {
            return;
        }

        // 3. 当前阶段只接入战斗类节点
        if (!node->IsCombat()) {
            cocos2d::MessageBox(
                "This node type is not implemented yet.",
                "Notice"
            );
            return;
        }

        // 4. 进入地图节点
        std::string error;

        if (!runManager.EnterNode(node_id, &error)) {
            cocos2d::MessageBox(
                error.c_str(),
                "Enter Node Failed"
            );
            return;
        }

        // 5. 初始化真实战斗
        if (!context.StartLocalBattle(&error)) {
            RefreshMap();
            RefreshStatus();

            cocos2d::MessageBox(
                error.c_str(),
                "Battle Initialization Failed"
            );
            return;
        }

        // 6. 跳转到战斗场景
        SceneManager::Get().GoTo(
            SceneId::kBattle
        );
    }

    void MapScene::OnBack()
    {
        SceneManager::Get().GoTo(
            SceneId::kMainMenu
        );
    }

} // namespace ccg