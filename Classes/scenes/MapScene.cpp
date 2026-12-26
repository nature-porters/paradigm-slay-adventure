#include "scenes/MapScene.h"
#include "ui/UiTheme.h"
#include "scenes/SceneManager.h"
#include "app/GameContext.h"
#include "audio/AudioManager.h"
#include "ui/MapView.h"
#include "ui/RelicView.h"

#include <algorithm>
#include <string>

#include "adventure/EventManager.h"   // EventOutcome
#include "adventure/RelicManager.h"  // RelicDef（遗物名称/描述）
#include "cards/Character.h"         // CharacterDef（角色中文名）

namespace ccg {

    bool MapScene::init()
    {
        if (!cocos2d::Scene::init()) {
            return false;
        }

        auto* director = cocos2d::Director::getInstance();

        const auto size = director->getVisibleSize();
        const auto origin = director->getVisibleOrigin();
        AudioManager::Get().PlayMenuMusic();

        // 背景：bg_map.png 铺满并居中裁切；素材缺失时退回纯色底。
        auto* fallback = cocos2d::LayerColor::create(
            cocos2d::Color4B(20, 28, 41, 255), size.width, size.height);
        fallback->setPosition(origin);
        addChild(fallback, -3);

        if (auto* bg = cocos2d::Sprite::create("maps/bg_map.png")) {
            const auto isize = bg->getContentSize();
            if (isize.width > 0.0f && isize.height > 0.0f) {
                bg->setScale(std::max(size.width / isize.width,
                                      size.height / isize.height));
            }
            bg->setPosition(
                origin + cocos2d::Vec2(size.width * 0.5f, size.height * 0.5f));
            addChild(bg, -2);
        }

        // 地图标题（素材）
        if (auto* title = cocos2d::Sprite::create(
                "maps/title_adventure_map.png")) {
            title->setScale(0.55f);
            title->setPosition(
                origin.x + size.width / 2.0f,
                origin.y + size.height - 55.0f
            );
            addChild(title);
        } else {
            auto* fallback_title = cocos2d::Label::createWithSystemFont(
                "ADVENTURE MAP", ui_theme::kFont, ui_theme::kTitleSize
            );
            fallback_title->setColor(cocos2d::Color3B(230, 180, 80));
            fallback_title->setPosition(
                origin.x + size.width / 2.0f,
                origin.y + size.height - 55.0f
            );
            addChild(fallback_title);
        }

        // 角色状态侧边蒙版：初始收起，点击按钮后从左侧滑出。
        const float status_panel_w = 300.0f;
        const float status_panel_h = 660.0f;
        const float status_panel_x = origin.x - status_panel_w;
        const float status_panel_y =
            origin.y + size.height - status_panel_h - 10.0f;

        auto* status_panel = cocos2d::LayerColor::create(
            cocos2d::Color4B(70, 70, 70, 220),
            status_panel_w, status_panel_h);
        status_panel->setPosition(status_panel_x, status_panel_y);
        addChild(status_panel, 1);
        status_panel_ = status_panel;

        // 细金边，和整体暗黑奇幻风格统一。
        auto* right_edge = cocos2d::LayerColor::create(
            cocos2d::Color4B(211, 174, 107, 255), 2.0f, status_panel_h);
        right_edge->setPosition(status_panel_w - 2.0f, 0.0f);
        status_panel->addChild(right_edge);
        auto* top_edge = cocos2d::LayerColor::create(
            cocos2d::Color4B(211, 174, 107, 255), status_panel_w, 2.0f);
        top_edge->setPosition(0.0f, status_panel_h - 2.0f);
        status_panel->addChild(top_edge);
        auto* bottom_edge = cocos2d::LayerColor::create(
            cocos2d::Color4B(211, 174, 107, 255), status_panel_w, 2.0f);
        bottom_edge->setPosition(0.0f, 0.0f);
        status_panel->addChild(bottom_edge);

        // 角色立绘：裁剪后的完整立绘，宽度与角色状态按钮一致。
        // 顶部放在按钮下方，避免头部和按钮重叠。
        const auto& run_state = GameContext::Get().run().run();
        if (auto* portrait = cocos2d::Sprite::create(
                "characters/portrait_" + run_state.character + "_status.png")) {
            const auto portrait_size = portrait->getContentSize();
            if (portrait_size.width > 0.0f) {
                portrait->setScale(216.0f / portrait_size.width);
            }
            portrait->setAnchorPoint(cocos2d::Vec2(0.5f, 1.0f));
            portrait->setPosition(
                cocos2d::Vec2(status_panel_w * 0.5f, 571.5f));
            status_panel->addChild(portrait);
        }

        status_label_ = cocos2d::Label::createWithSystemFont(
            "", ui_theme::kFont, 20);
        status_label_->setAnchorPoint(cocos2d::Vec2(0.5f, 1.0f));
        status_label_->setWidth(260.0f);
        status_label_->setAlignment(cocos2d::TextHAlignment::CENTER);
        status_label_->setColor(cocos2d::Color3B(235, 235, 245));
        status_label_->setPosition(
            cocos2d::Vec2(status_panel_w * 0.5f, 220.0f));
        status_panel->addChild(status_label_);

        // “角色状态”按钮：保持在蒙版之上，点击滑出/收起。
        auto* status_item = cocos2d::MenuItemImage::create(
            "maps/btn_character_status.png",
            "maps/btn_character_status.png",
            [this, origin, status_panel_w](cocos2d::Ref*) {
                status_panel_open_ = !status_panel_open_;
                if (status_panel_ == nullptr) {
                    return;
                }
                status_panel_->stopAllActions();
                const float target_x = status_panel_open_
                    ? origin.x
                    : origin.x - status_panel_w;
                status_panel_->runAction(cocos2d::MoveTo::create(
                    0.18f,
                    cocos2d::Vec2(target_x, status_panel_->getPositionY())));
            });
        if (status_item != nullptr) {
            status_item->setScale(0.7f);
        }
        auto* status_menu = cocos2d::Menu::create(status_item, nullptr);
        status_menu->setPosition(
            origin.x + 130.0f,
            origin.y + size.height - 55.0f);
        addChild(status_menu, 3);

        // 使用 C 模块提供的地图组件
        map_view_ = MapView::create();

        if (!map_view_) {
            return false;
        }

        map_view_->on_node_selected = [this](int id) {
            OnNodeSelected(id);
            };

        addChild(map_view_);

        // 返回按钮：使用地图专用图片按钮。
        auto* backItem = cocos2d::MenuItemImage::create(
            "maps/btn_back.png",
            "maps/btn_back.png",
            [this](cocos2d::Ref*) {
                OnBack();
            }
        );
        if (backItem != nullptr) {
            backItem->setScale(0.5f);
        }

        auto* menu = cocos2d::Menu::create(
            backItem, nullptr
        );

        menu->setPosition(
            origin.x + size.width - 110.0f,
            origin.y + 55.0f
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
            // 起始节点本身就是走过的节点：离开后要和其它已访问节点一样置灰。
            view.visited = node.visited || node.id == map.start_node();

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
        const CharacterDef* character =
            GameContext::Get().characters().Get(state.character);
        const std::string character_name =
            (character != nullptr) ? character->name : state.character;

        std::string text =
            "角色：" + character_name +
            "\n生命：" + std::to_string(state.hp) +
            " / " + std::to_string(state.max_hp) +
            "\n能量：" + std::to_string(state.max_energy) +
            "\n层数：" + std::to_string(state.floor) +
            "\n金币：" + std::to_string(state.gold) +
            "\n牌组：" + std::to_string(state.deck.size()) +
            "\n遗物：" + std::to_string(state.relics.size());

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

        // 3. 进入节点（推进当前节点、层数、标记已访问）
        std::string error;

        if (!runManager.EnterNode(node_id, &error)) {
            cocos2d::MessageBox(
                error.c_str(),
                "Enter Node Failed"
            );
            return;
        }

        // 4. 按节点类型分派：战斗类进战斗，非战斗类就地结算。
        switch (node->type) {
            case NodeType::kBattle:
            case NodeType::kElite:
            case NodeType::kBoss:
                // 初始化真实战斗
                if (!context.StartLocalBattle(&error)) {
                    RefreshMap();
                    RefreshStatus();

                    cocos2d::MessageBox(
                        error.c_str(),
                        "Battle Initialization Failed"
                    );
                    return;
                }

                // 跳转到战斗场景
                SceneManager::Get().GoTo(
                    SceneId::kBattle
                );
                break;

            case NodeType::kRest:
                ShowRestChoice();
                break;

            case NodeType::kTreasure:
                ResolveTreasureNode();
                break;

            case NodeType::kEvent:
                ShowEventChoice();
                break;
        }
    }

    void MapScene::ShowRestChoice()
    {
        auto heal = [this]() {
            auto& ctx = GameContext::Get();
            ctx.run().ResolveRest(0);
            ctx.SaveRun();
            CloseOverlay();
            RefreshMap();
            RefreshStatus();
        };
        auto shop = [this]() { OpenShop(); };

        // 素材缺失时退回原来的文字弹层。
        auto* file_utils = cocos2d::FileUtils::getInstance();
        if (!file_utils->isFileExist("images/rest/title_rest.png") ||
            !file_utils->isFileExist("images/rest/title_rest_hint.png") ||
            !file_utils->isFileExist("images/rest/btn_rest_heal.png") ||
            !file_utils->isFileExist("images/rest/btn_rest_shop.png")) {
            ShowChoiceOverlay(
                "休息：选择一项",
                {
                    {"回血（回复 30% 最大生命）", heal},
                    {"进入商店", shop},
                }
            );
            return;
        }

        CloseOverlay();

        auto* director = cocos2d::Director::getInstance();
        const auto size = director->getVisibleSize();
        const auto origin = director->getVisibleOrigin();

        auto* overlay = cocos2d::LayerColor::create(
            cocos2d::Color4B(0, 0, 0, 180), size.width, size.height);
        overlay->setPosition(origin);
        addChild(overlay, 20);
        overlay_ = overlay;

        // 篝火背景。
        if (auto* bg = cocos2d::Sprite::create("images/rest/bg_rest.png")) {
            const auto bg_size = bg->getContentSize();
            if (bg_size.width > 0.0f && bg_size.height > 0.0f) {
                bg->setScale(std::max(size.width / bg_size.width,
                                      size.height / bg_size.height));
            }
            bg->setPosition(
                origin.x + size.width * 0.5f,
                origin.y + size.height * 0.5f);
            overlay->addChild(bg, -2);
        }

        if (auto* title = cocos2d::Sprite::create(
                "images/rest/title_rest.png")) {
            title->setScale(0.6f);
            title->setPosition(
                origin.x + size.width * 0.5f,
                origin.y + size.height * 0.72f);
            overlay->addChild(title, 2);
        }

        if (auto* hint = cocos2d::Sprite::create(
                "images/rest/title_rest_hint.png")) {
            hint->setScale(0.6f);
            hint->setPosition(
                origin.x + size.width * 0.5f,
                origin.y + size.height * 0.61f);
            overlay->addChild(hint, 2);
        }

        auto* heal_item = cocos2d::MenuItemImage::create(
            "images/rest/btn_rest_heal.png",
            "images/rest/btn_rest_heal.png",
            [heal](cocos2d::Ref*) { heal(); });
        if (heal_item != nullptr) {
            heal_item->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
            const float item_height = heal_item->getContentSize().height;
            if (item_height > 0.0f) {
                heal_item->setScale(56.0f / item_height);
            }
        }
        heal_item->setPosition(cocos2d::Vec2(
            origin.x + 360.0f, origin.y + 340.0f));

        auto* shop_item = cocos2d::MenuItemImage::create(
            "images/rest/btn_rest_shop.png",
            "images/rest/btn_rest_shop.png",
            [shop](cocos2d::Ref*) { shop(); });
        if (shop_item != nullptr) {
            shop_item->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
            const float item_height = shop_item->getContentSize().height;
            if (item_height > 0.0f) {
                shop_item->setScale(56.0f / item_height);
            }
        }
        shop_item->setPosition(cocos2d::Vec2(
            origin.x + 360.0f, origin.y + 260.0f));

        auto* menu = cocos2d::Menu::create(
            heal_item, shop_item, nullptr);
        menu->setPosition(cocos2d::Vec2::ZERO);
        overlay->addChild(menu, 2);

        // 拦截下层地图点击。
        auto* swallow = cocos2d::EventListenerTouchOneByOne::create();
        swallow->setSwallowTouches(true);
        swallow->onTouchBegan = [](cocos2d::Touch*, cocos2d::Event*) {
            return true;
        };
        _eventDispatcher->addEventListenerWithSceneGraphPriority(
            swallow, overlay);
    }

    void MapScene::OpenShop()
    {
        // 保存进入休息节点的进度，再跳转商店场景。
        auto& ctx = GameContext::Get();
        ctx.SaveRun();
        SceneManager::Get().GoTo(SceneId::kShop);
    }

    void MapScene::ResolveTreasureNode()
    {
        auto& context = GameContext::Get();

        const EventOutcome outcome = context.run().ResolveTreasure();

        context.SaveRun();
        RefreshMap();
        RefreshStatus();

        if (outcome == EventOutcome::kGainedRelic &&
            !context.run().run().relics.empty()) {
            // 拿到遗物：展示遗物素材图，而不是弹窗。
            ShowRelicObtained(context.run().run().relics.back());
        } else {
            cocos2d::MessageBox("没有新的遗物可以获得。", "宝箱");
        }
    }

    void MapScene::ShowEventChoice()
    {
        ShowChoiceOverlay(
            "矿工拦住了你：付出 10 点生命，换一件遗物？",
            {
                {
                    "换取遗物（-10 生命）",
                    [this]() {
                        auto& ctx = GameContext::Get();
                        // 记录结算前的遗物数：结算后变多说明真拿到了遗物，
                        // 用素材图展示；否则退回文字提示。
                        const size_t before = ctx.run().run().relics.size();
                        const std::string result = ctx.run().ResolveEvent(0, 0);
                        const bool gained = ctx.run().run().relics.size() > before;
                        ctx.SaveRun();
                        RefreshMap();
                        RefreshStatus();
                        if (gained) {
                            ShowRelicObtained(ctx.run().run().relics.back());
                        } else {
                            CloseOverlay();
                            cocos2d::MessageBox(result.c_str(), "事件");
                        }
                    }
                },
                {
                    "离开",
                    [this]() {
                        auto& ctx = GameContext::Get();
                        const std::string result = ctx.run().ResolveEvent(0, 1);
                        ctx.SaveRun();
                        CloseOverlay();
                        RefreshMap();
                        RefreshStatus();
                        cocos2d::MessageBox(result.c_str(), "事件");
                    }
                },
            }
        );
    }

    void MapScene::ShowRelicObtained(const std::string& relic_id)
    {
        auto& ctx = GameContext::Get();
        const RelicDef* def = ctx.relics().Get(relic_id);
        const std::string name = (def != nullptr) ? def->name : relic_id;
        const std::string text = (def != nullptr) ? def->text : "";

        // 复用非战斗节点弹层：深色遮罩 + 居中的遗物展示。
        CloseOverlay();

        auto* director = cocos2d::Director::getInstance();
        const auto size = director->getVisibleSize();
        const auto origin = director->getVisibleOrigin();

        auto* overlay = cocos2d::LayerColor::create(
            cocos2d::Color4B(0, 0, 0, 170), size.width, size.height);
        overlay->setPosition(origin);
        addChild(overlay, 20);
        overlay_ = overlay;

        auto* view = RelicView::create();
        view->setPosition(
            origin + cocos2d::Vec2(size.width * 0.5f, size.height * 0.5f));
        view->on_continue = [this]() {
            CloseOverlay();
        };
        view->Show(relic_id, name, text);
        overlay->addChild(view);
    }

    void MapScene::ShowChoiceOverlay(
        const std::string& title,
        const std::vector<std::pair<std::string, std::function<void()>>>& choices)
    {
        CloseOverlay();

        auto* director = cocos2d::Director::getInstance();
        const auto size = director->getVisibleSize();
        const auto origin = director->getVisibleOrigin();

        auto* overlay = cocos2d::LayerColor::create(
            cocos2d::Color4B(0, 0, 0, 170), size.width, size.height);
        overlay->setPosition(origin);
        addChild(overlay, 20);
        overlay_ = overlay;

        auto* title_label = cocos2d::Label::createWithSystemFont(
            title, ui_theme::kFont, 30);
        title_label->setColor(cocos2d::Color3B(230, 180, 80));
        title_label->setPosition(
            origin + cocos2d::Vec2(size.width * 0.5f, size.height * 0.62f));
        overlay->addChild(title_label);

        auto* menu = cocos2d::Menu::create();
        for (const auto& entry : choices) {
            auto* label = cocos2d::Label::createWithSystemFont(
                entry.first, ui_theme::kFont, 22);
            auto* item = cocos2d::MenuItemLabel::create(
                label,
                [entry](cocos2d::Ref*) { entry.second(); }
            );
            menu->addChild(item);
        }

        menu->alignItemsVerticallyWithPadding(16.0f);
        menu->setPosition(
            origin + cocos2d::Vec2(size.width * 0.5f, size.height * 0.42f));
        overlay->addChild(menu);
    }

    void MapScene::CloseOverlay()
    {
        if (overlay_ != nullptr) {
            overlay_->removeFromParent();
            overlay_ = nullptr;
        }
    }

    void MapScene::OnBack()
    {
        SceneManager::Get().GoTo(
            SceneId::kMainMenu
        );
    }

} // namespace ccg