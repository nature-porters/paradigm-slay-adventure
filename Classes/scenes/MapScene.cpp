#include "scenes/MapScene.h"
#include "ui/UiTheme.h"
#include "scenes/SceneManager.h"
#include "app/GameContext.h"
#include "audio/AudioManager.h"
#include "ui/CocosGUI.h"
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
        addChild(status_panel, 2);
        status_panel_ = status_panel;

        // 侧栏打开且触摸落在侧栏范围内时拦截，避免点穿到背包按钮或地图节点；
        // 侧栏收起时不能吞掉整屏触摸，否则下方按钮会全部失效。
        auto* panel_swallow = cocos2d::EventListenerTouchOneByOne::create();
        panel_swallow->setSwallowTouches(true);
        panel_swallow->onTouchBegan =
            [this](cocos2d::Touch* touch, cocos2d::Event*) {
                if (!status_panel_open_ || status_panel_ == nullptr) {
                    return false;
                }
                const cocos2d::Vec2 p =
                    status_panel_->convertTouchToNodeSpace(touch);
                const cocos2d::Size panel_size =
                    status_panel_->getContentSize();
                return p.x >= 0.0f && p.x <= panel_size.width &&
                       p.y >= 0.0f && p.y <= panel_size.height;
            };
        _eventDispatcher->addEventListenerWithSceneGraphPriority(
            panel_swallow, status_panel);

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

        // 背包按钮：位于角色状态按钮下方，层级低于状态侧栏。
        auto* bag_item = cocos2d::MenuItemImage::create(
            "maps/btn_bag.png",
            "maps/btn_bag.png",
            [this](cocos2d::Ref*) {
                ShowBag();
            }
        );
        if (bag_item != nullptr) {
            bag_item->setScale(0.7f);
        }
        auto* bag_menu = cocos2d::Menu::create(bag_item, nullptr);
        bag_menu->setPosition(
            origin.x + 130.0f,
            origin.y + 570.0f
        );
        addChild(bag_menu, 1);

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

        // 本局已结束：点击地图节点时用结算背景图 + 文字图片提示。
        if (runManager.finished()) {
            ShowRunFinishedOverlay();
            return;
        }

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
                "",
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
        auto& ctx = GameContext::Get();
        const EventDef* ev = ctx.run().CurrentEvent();

        // 事件定义缺失/未知：兜底给一个“继续前进”。
        if (ev == nullptr) {
            ShowChoiceOverlay(
                "……",
                "",
                {
                    {
                        "继续前进",
                        [this]() {
                            auto& c = GameContext::Get();
                            c.SaveRun();
                            CloseOverlay();
                            RefreshMap();
                            RefreshStatus();
                        }
                    },
                }
            );
            return;
        }

        // 按条件筛出可选选项，每个选项对应一个结算回调。
        std::vector<std::pair<std::string, std::function<void()>>> choices;
        for (int i : ctx.run().CurrentEventOptions()) {
            const auto& opt = ev->options[static_cast<size_t>(i)];
            choices.push_back({
                opt.text,
                [this, i]() {
                    auto& c = GameContext::Get();
                    const EventResult res = c.run().ApplyCurrentEvent(i);
                    c.SaveRun();
                    CloseOverlay();
                    RefreshMap();
                    RefreshStatus();
                    if (!res.text.empty()) {
                        ShowEventResult(res.text, res.relic_id);
                    } else if (!res.relic_id.empty()) {
                        ShowRelicObtained(res.relic_id);
                    }
                }
            });
        }

        // 随机事件弹窗使用图片：优先 images/events/<event_id>.png，
        // 没有专用图时退回随机事件节点图。
        std::string image_path = "images/events/" + ev->id + ".png";
        if (!cocos2d::FileUtils::getInstance()->isFileExist(image_path)) {
            image_path = "maps/random_node.png";
        }

        ShowChoiceOverlay(ev->title, ev->body, choices, image_path, ev->id);
    }

    void MapScene::ShowEventResult(
        const std::string& text,
        const std::string& relic_id)
    {
        CloseOverlay();
        pending_relic_id_ = relic_id;

        auto* director = cocos2d::Director::getInstance();
        const auto size = director->getVisibleSize();
        const auto origin = director->getVisibleOrigin();

        // 结算时蒙版上只有一张卷轴。
        auto* overlay = cocos2d::LayerColor::create(
            cocos2d::Color4B(45, 45, 45, 235), size.width, size.height);
        overlay->setPosition(origin);
        addChild(overlay, 30);
        overlay_ = overlay;

        if (auto* scroll = cocos2d::Sprite::create(
                "images/events/panel_result_scroll.png")) {
            const float max_width = size.width * 0.66f;
            const float max_height = size.height * 0.82f;
            const float scale = std::min(
                max_width / scroll->getContentSize().width,
                max_height / scroll->getContentSize().height);
            scroll->setScale(scale);
            // 压低卷轴整体明度，避免在灰色蒙版上过亮。
            scroll->setColor(cocos2d::Color3B(190, 180, 165));
            scroll->setPosition(origin + cocos2d::Vec2(
                size.width * 0.5f, size.height * 0.5f));
            overlay->addChild(scroll);
        }

        auto* result_label = cocos2d::Label::createWithSystemFont(
            text, ui_theme::kFont, 28);
        result_label->setColor(cocos2d::Color3B(55, 38, 24));
        result_label->setWidth(size.width * 0.5f);
        result_label->setAlignment(cocos2d::TextHAlignment::CENTER);
        result_label->setPosition(origin + cocos2d::Vec2(
            size.width * 0.5f, size.height * 0.53f));
        overlay->addChild(result_label);

        auto* cont_label = cocos2d::Label::createWithSystemFont(
            "继续", ui_theme::kFont, 26);
        cont_label->setColor(cocos2d::Color3B(70, 45, 25));
        auto* cont_item = cocos2d::MenuItemLabel::create(
            cont_label,
            [this](cocos2d::Ref*) {
                const std::string pending = pending_relic_id_;
                pending_relic_id_.clear();
                CloseOverlay();
                if (!pending.empty()) {
                    ShowRelicObtained(pending);
                }
            });
        auto* menu = cocos2d::Menu::create(cont_item, nullptr);
        menu->setPosition(origin + cocos2d::Vec2(
            size.width * 0.5f, size.height * 0.30f));
        overlay->addChild(menu);

        // 拦截下层地图点击。
        auto* swallow = cocos2d::EventListenerTouchOneByOne::create();
        swallow->setSwallowTouches(true);
        swallow->onTouchBegan = [](cocos2d::Touch*, cocos2d::Event*) {
            return true;
        };
        _eventDispatcher->addEventListenerWithSceneGraphPriority(
            swallow, overlay);
    }

    void MapScene::ShowRunFinishedOverlay()
    {
        CloseOverlay();

        auto& context = GameContext::Get();
        const auto& state = context.run().run();

        auto* director = cocos2d::Director::getInstance();
        const auto size = director->getVisibleSize();
        const auto origin = director->getVisibleOrigin();
        const float centerX = origin.x + size.width * 0.5f;
        const float centerY = origin.y + size.height * 0.5f;

        auto* overlay = cocos2d::LayerColor::create(
            cocos2d::Color4B(0, 0, 0, 220), size.width, size.height);
        overlay->setPosition(origin);
        addChild(overlay, 20);
        overlay_ = overlay;

        const std::string background =
            std::string("images/result/result_") +
            (state.victory ? "victory_" : "defeat_") +
            (state.character.empty() ? "ironwall" : state.character) + ".png";
        if (auto* bg = cocos2d::Sprite::create(background)) {
            const auto img = bg->getContentSize();
            bg->setScale(std::max(size.width / img.width,
                                  size.height / img.height));
            bg->setPosition(centerX, centerY);
            overlay->addChild(bg, 0);
        }

        if (auto* text = cocos2d::Sprite::create(
                "images/common/run_finished_text.png")) {
            const auto img = text->getContentSize();
            const float scale = std::min(
                size.width * 0.62f / img.width,
                size.height * 0.40f / img.height);
            text->setScale(scale);
            text->setPosition(centerX, centerY + 30.0f);
            overlay->addChild(text, 1);
        }

        auto* back_label = ui_theme::CreateLabel(
            "返回主菜单", ui_theme::kFont, 30);
        back_label->setColor(ui_theme::kAccent);
        auto* back_item = cocos2d::MenuItemLabel::create(
            back_label,
            [](cocos2d::Ref*) {
                SceneManager::Get().GoTo(SceneId::kMainMenu);
            });
        auto* menu = cocos2d::Menu::create(back_item, nullptr);
        menu->setPosition(centerX, origin.y + 80.0f);
        overlay->addChild(menu, 2);

        auto* blocker = cocos2d::EventListenerTouchOneByOne::create();
        blocker->setSwallowTouches(true);
        blocker->onTouchBegan = [](cocos2d::Touch*, cocos2d::Event*) {
            return true;
        };
        overlay->getEventDispatcher()
            ->addEventListenerWithSceneGraphPriority(blocker, overlay);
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
        const std::string& body,
        const std::vector<std::pair<std::string, std::function<void()>>>& choices,
        const std::string& image_path,
        const std::string& event_id)
    {
        CloseOverlay();

        auto* director = cocos2d::Director::getInstance();
        const auto size = director->getVisibleSize();
        const auto origin = director->getVisibleOrigin();
        const bool is_event = !event_id.empty();

        auto* overlay = cocos2d::LayerColor::create(
            is_event
                ? cocos2d::Color4B(45, 45, 45, 235)
                : cocos2d::Color4B(0, 0, 0, 170),
            size.width, size.height);
        overlay->setPosition(origin);
        addChild(overlay, 20);
        overlay_ = overlay;

        // 事件标题：优先使用 title_<event_id>.png，找不到时退回文字。
        bool has_title_image = false;
        if (is_event) {
            const std::string title_path =
                "images/events/title_" + event_id + ".png";
            if (cocos2d::FileUtils::getInstance()->isFileExist(title_path)) {
                if (auto* title_sprite = cocos2d::Sprite::create(title_path)) {
                    const float max_width = size.width * 0.22f;
                    const float max_height = size.height * 0.09f;
                    const float scale = std::min(
                        max_width / title_sprite->getContentSize().width,
                        max_height / title_sprite->getContentSize().height);
                    title_sprite->setScale(scale);
                    title_sprite->setPosition(origin + cocos2d::Vec2(
                        size.width * 0.5f, size.height * 0.935f));
                    overlay->addChild(title_sprite);
                    has_title_image = true;
                }
            }
        }

        bool has_image = false;
        if (!image_path.empty()) {
            if (auto* image = cocos2d::Sprite::create(image_path)) {
                const float max_width =
                    size.width * (is_event ? 0.32f : 0.35f);
                const float max_height =
                    size.height * (is_event ? 0.32f : 0.35f);
                const float scale = std::min(
                    max_width / image->getContentSize().width,
                    max_height / image->getContentSize().height);
                image->setScale(scale);
                image->setPosition(origin + cocos2d::Vec2(
                    size.width * 0.5f,
                    size.height * (is_event ? 0.68f : 0.58f)));
                overlay->addChild(image);
                has_image = true;
            }
        }

        if (!has_title_image) {
            auto* title_label = cocos2d::Label::createWithSystemFont(
                title, ui_theme::kFont, 32);
            title_label->setColor(cocos2d::Color3B(230, 180, 80));
            title_label->setPosition(
                origin + cocos2d::Vec2(
                    size.width * 0.5f,
                    size.height * (is_event
                        ? 0.935f
                        : (has_image ? 0.82f : 0.74f))));
            overlay->addChild(title_label);
        }

        // 事件弹窗用图片代替正文；非事件弹层仍显示正文。
        if (!is_event && !has_image && !body.empty()) {
            auto* body_label = cocos2d::Label::createWithSystemFont(
                body, ui_theme::kFont, 20);
            body_label->setColor(cocos2d::Color3B(235, 235, 245));
            body_label->setWidth(size.width * 0.62f);
            body_label->setAlignment(cocos2d::TextHAlignment::CENTER);
            body_label->setPosition(
                origin + cocos2d::Vec2(size.width * 0.5f, size.height * 0.58f));
            overlay->addChild(body_label);
        }

        // 事件正文卷轴：放在事件图画和第一个选项之间，略微遮住图画底部。
        if (is_event && !body.empty()) {
            const float body_y = origin.y + size.height * 0.464f;
            if (auto* scroll = cocos2d::Sprite::create(
                    "images/events/panel_event_body_scroll.png")) {
                const float max_width = 350.0f;
                const float max_height = 140.0f;
                const float scale = std::min(
                    max_width / scroll->getContentSize().width,
                    max_height / scroll->getContentSize().height);
                scroll->setScale(scale);
                scroll->setColor(cocos2d::Color3B(190, 180, 165));
                scroll->setPosition(origin + cocos2d::Vec2(
                    size.width * 0.5f, body_y));
                overlay->addChild(scroll, 2);
            }

            auto* body_label = cocos2d::Label::createWithSystemFont(
                body, ui_theme::kFont, 19);
            body_label->setColor(cocos2d::Color3B(55, 38, 24));
            body_label->setWidth(280.0f);
            body_label->setAlignment(cocos2d::TextHAlignment::CENTER);
            body_label->setPosition(origin + cocos2d::Vec2(
                size.width * 0.5f, body_y));
            overlay->addChild(body_label, 3);
        }

        // 事件选项使用图片按钮；非事件弹层继续使用文字按钮。
        bool use_event_buttons = false;
        if (is_event) {
            const auto* file_utils = cocos2d::FileUtils::getInstance();
            use_event_buttons =
                file_utils->isFileExist("images/events/btn_option.png") &&
                file_utils->isFileExist("images/events/btn_leave.png");
        }

        if (use_event_buttons) {
            const float button_h = 72.0f;
            const float padding = 10.0f;
            const int count = static_cast<int>(choices.size());
            const float total_h = count > 0
                ? count * button_h + (count - 1) * padding
                : 0.0f;
            const float options_center_y = origin.y + size.height * 0.178f;
            const float first_y =
                options_center_y + total_h * 0.5f - button_h * 0.5f;

            auto* menu = cocos2d::Menu::create();
            menu->setPosition(origin + cocos2d::Vec2(
                size.width * 0.5f, options_center_y));

            for (size_t i = 0; i < choices.size(); ++i) {
                const auto& entry = choices[i];
                const bool is_leave = (entry.first == "离开");
                const std::string normal_path = is_leave
                    ? "images/events/btn_leave.png"
                    : "images/events/btn_option.png";
                const std::string selected_path = is_leave
                    ? "images/events/btn_leave.png"
                    : "images/events/btn_option_hanging.png";
                auto* item = cocos2d::MenuItemImage::create(
                    normal_path, selected_path,
                    [entry](cocos2d::Ref*) { entry.second(); });
                if (item == nullptr) {
                    continue;
                }
                const auto item_size = item->getContentSize();
                if (item_size.height > 0.0f) {
                    item->setScale(button_h / item_size.height);
                }
                const float y = first_y - i * (button_h + padding);
                item->setPosition(cocos2d::Vec2(
                    0.0f, y - options_center_y));
                menu->addChild(item);

                auto* label = cocos2d::Label::createWithSystemFont(
                    entry.first, ui_theme::kFont, 19);
                label->setColor(is_leave
                    ? cocos2d::Color3B(230, 180, 80)
                    : cocos2d::Color3B(235, 235, 245));
                label->setWidth(
                    item_size.width * item->getScale() * 0.95f);
                label->setAlignment(cocos2d::TextHAlignment::CENTER);
                label->setPosition(origin + cocos2d::Vec2(
                    size.width * 0.5f, y));
                overlay->addChild(label, 2);
            }
            overlay->addChild(menu);
        } else {
            auto* menu = cocos2d::Menu::create();
            for (const auto& entry : choices) {
                auto* label = cocos2d::Label::createWithSystemFont(
                    entry.first, ui_theme::kFont, 22);
                auto* item = cocos2d::MenuItemLabel::create(
                    label,
                    [entry](cocos2d::Ref*) { entry.second(); });
                menu->addChild(item);
            }
            menu->alignItemsVerticallyWithPadding(16.0f);
            menu->setPosition(
                origin + cocos2d::Vec2(
                    size.width * 0.5f,
                    size.height * (has_image ? 0.30f : 0.34f)));
            overlay->addChild(menu);
        }

        // 拦截下层地图点击。
        auto* swallow = cocos2d::EventListenerTouchOneByOne::create();
        swallow->setSwallowTouches(true);
        swallow->onTouchBegan = [](cocos2d::Touch*, cocos2d::Event*) {
            return true;
        };
        _eventDispatcher->addEventListenerWithSceneGraphPriority(
            swallow, overlay);
    }

    void MapScene::CloseOverlay()
    {
        if (overlay_ != nullptr) {
            overlay_->removeFromParent();
            overlay_ = nullptr;
        }
        pending_relic_id_.clear();
    }

    void MapScene::ShowBag()
    {
        CloseBag();

        auto* director = cocos2d::Director::getInstance();
        const auto size = director->getVisibleSize();
        const auto origin = director->getVisibleOrigin();

        // 全屏灰色蒙版。
        auto* overlay = cocos2d::LayerColor::create(
            cocos2d::Color4B(70, 70, 70, 230), size.width, size.height);
        overlay->setPosition(origin);
        addChild(overlay, 50);
        bag_overlay_ = overlay;

        auto* title = cocos2d::Label::createWithSystemFont(
            "背包", ui_theme::kFont, 34);
        title->setColor(cocos2d::Color3B(230, 180, 80));
        title->setPosition(
            origin.x + size.width * 0.5f,
            origin.y + size.height - 45.0f);
        overlay->addChild(title, 2);

        auto* close_label = cocos2d::Label::createWithSystemFont(
            "关闭", ui_theme::kFont, 22);
        close_label->setColor(cocos2d::Color3B(235, 235, 245));
        auto* close_item = cocos2d::MenuItemLabel::create(
            close_label, [this](cocos2d::Ref*) { CloseBag(); });
        auto* close_menu = cocos2d::Menu::create(close_item, nullptr);
        close_menu->setPosition(
            origin.x + size.width - 80.0f,
            origin.y + size.height - 45.0f);
        overlay->addChild(close_menu, 2);

        auto* relic_header = cocos2d::Label::createWithSystemFont(
            "遗物", ui_theme::kFont, 28);
        relic_header->setColor(cocos2d::Color3B(230, 180, 80));
        relic_header->setPosition(
            origin.x + 340.0f,
            origin.y + size.height - 95.0f);
        overlay->addChild(relic_header, 2);

        auto* card_header = cocos2d::Label::createWithSystemFont(
            "已解锁卡牌", ui_theme::kFont, 28);
        card_header->setColor(cocos2d::Color3B(230, 180, 80));
        card_header->setPosition(
            origin.x + 960.0f,
            origin.y + size.height - 95.0f);
        overlay->addChild(card_header, 2);

        auto* divider = cocos2d::LayerColor::create(
            cocos2d::Color4B(211, 174, 107, 180),
            2.0f, size.height - 180.0f);
        divider->setPosition(
            origin.x + size.width * 0.5f, origin.y + 80.0f);
        overlay->addChild(divider, 1);

        const auto& state = GameContext::Get().run().run();

        // 左栏：当前遗物。
        const float relic_left = origin.x + 80.0f;
        const float relic_right = origin.x + size.width * 0.5f - 40.0f;
        const float relic_cell_w = (relic_right - relic_left) / 3.0f;
        const float relic_card_width = 140.0f;
        const float relic_start_y = origin.y + size.height - 205.0f;
        const float relic_row_gap = 230.0f;

        if (state.relics.empty()) {
            auto* empty = cocos2d::Label::createWithSystemFont(
                "暂无遗物", ui_theme::kFont, 20);
            empty->setPosition(origin.x + 340.0f, origin.y + 300.0f);
            overlay->addChild(empty, 2);
        }

        for (size_t i = 0; i < state.relics.size(); ++i) {
            const int row = static_cast<int>(i) / 3;
            const int col = static_cast<int>(i) % 3;
            const float x = relic_left + relic_cell_w * (col + 0.5f);
            const float y = relic_start_y - row * relic_row_gap;

            const std::string relic_id = state.relics[i];
            const std::string card_path =
                "cards/art/relic_" + relic_id + ".png";

            auto* card_item = cocos2d::MenuItemImage::create(
                card_path, card_path,
                [this, i, relic_id](cocos2d::Ref*) {
                    // 点击：装备/卸下切换，并刷新“已装备”标签。
                    auto& ctx = GameContext::Get();
                    const bool was_equipped = ctx.run().IsRelicEquipped(relic_id);
                    if (was_equipped) {
                        ctx.run().UnequipRelic(relic_id);
                    } else {
                        ctx.run().EquipRelic(relic_id);
                    }
                    ctx.SaveRun();
                    if (i < bag_relic_status_labels_.size() &&
                        bag_relic_status_labels_[i] != nullptr) {
                        bag_relic_status_labels_[i]->setString(
                            was_equipped ? "" : "已装备");
                    }
                });
            if (card_item != nullptr) {
                const auto card_size = card_item->getContentSize();
                if (card_size.width > 0.0f) {
                    card_item->setScale(relic_card_width / card_size.width);
                }
                card_item->setPosition(cocos2d::Vec2(x, y));
            }
            auto* menu = cocos2d::Menu::create(card_item, nullptr);
            menu->setPosition(cocos2d::Vec2::ZERO);
            overlay->addChild(menu, 2);

            // 记录卡牌位置与基础缩放，供悬停放大。
            BagRelicEntry entry;
            entry.node = card_item;
            entry.center = cocos2d::Vec2(x, y);
            entry.base_scale =
                (card_item != nullptr) ? card_item->getScale() : 1.0f;
            bag_relic_entries_.push_back(entry);

            auto* status_label = cocos2d::Label::createWithSystemFont(
                GameContext::Get().run().IsRelicEquipped(relic_id)
                    ? "已装备" : "",
                ui_theme::kFont, 16);
            status_label->setColor(cocos2d::Color3B(230, 180, 80));
            status_label->setPosition(cocos2d::Vec2(x, y - 111.0f));
            overlay->addChild(status_label, 2);
            bag_relic_status_labels_.push_back(status_label);
        }

        // 鼠标移动：悬停遗物卡牌时略微放大。
        auto* bag_mouse = cocos2d::EventListenerMouse::create();
        bag_mouse->onMouseMove = [this, overlay](cocos2d::Event* event) {
            auto* mouse = static_cast<cocos2d::EventMouse*>(event);
            const cocos2d::Vec2 p =
                overlay->convertToNodeSpace(mouse->getLocationInView());
            OnBagMouseMove(p);
        };
        _eventDispatcher->addEventListenerWithSceneGraphPriority(
            bag_mouse, overlay);

        // 右栏：已解锁卡牌，支持滚动。
        const float cards_x = origin.x + size.width * 0.5f + 30.0f;
        const float cards_y = origin.y + 80.0f;
        const float cards_w = size.width * 0.5f - 60.0f;
        const float cards_h = size.height - 190.0f;

        auto* scroll = cocos2d::ui::ScrollView::create();
        scroll->setContentSize(cocos2d::Size(cards_w, cards_h));
        scroll->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
        scroll->setPosition(cocos2d::Vec2(cards_x, cards_y));
        scroll->setDirection(cocos2d::ui::ScrollView::Direction::VERTICAL);
        scroll->setBounceEnabled(true);
        scroll->setScrollBarEnabled(true);
        scroll->setScrollBarAutoHideEnabled(false);
        overlay->addChild(scroll, 1);

        const float card_w = 120.0f;
        const float card_h = 160.0f;
        const float gap = 18.0f;
        const int cols = 4;

        // 背包只展示当前拥有的卡牌种类，每种卡牌显示一张素材图。
        std::vector<std::string> unique_cards;
        for (const auto& card_id : state.deck) {
            if (std::find(unique_cards.begin(), unique_cards.end(), card_id) ==
                unique_cards.end()) {
                unique_cards.push_back(card_id);
            }
        }
        const int count = static_cast<int>(unique_cards.size());
        const int rows = std::max(1, (count + cols - 1) / cols);
        const float content_h = std::max(
            cards_h, 60.0f + rows * card_h + (rows - 1) * gap);
        scroll->setInnerContainerSize(cocos2d::Size(cards_w, content_h));
        auto* inner = scroll->getInnerContainer();

        if (count == 0) {
            auto* empty = cocos2d::Label::createWithSystemFont(
                "暂无卡牌", ui_theme::kFont, 20);
            empty->setPosition(cocos2d::Vec2(
                cards_w * 0.5f, cards_h * 0.5f));
            inner->addChild(empty);
        } else {
            const float row_width =
                cols * card_w + (cols - 1) * gap;
            const float start_x =
                (cards_w - row_width) * 0.5f + card_w * 0.5f;
            for (int i = 0; i < count; ++i) {
                const int row = i / cols;
                const int col = i % cols;
                const float x = start_x + col * (card_w + gap);
                const float y = content_h - 30.0f - row * (card_h + gap)
                                - card_h * 0.5f;
                const std::string& def_id = unique_cards[i];
                auto* card = cocos2d::Sprite::create(
                    "cards/art/" + def_id + ".png");
                if (card != nullptr) {
                    const auto card_size = card->getContentSize();
                    if (card_size.width > 0.0f) {
                        card->setScale(card_w / card_size.width);
                    }
                    card->setPosition(cocos2d::Vec2(x, y));
                    inner->addChild(card);
                } else {
                    auto* placeholder = cocos2d::LayerColor::create(
                        cocos2d::Color4B(60, 60, 60, 255),
                        card_w, card_h);
                    placeholder->setPosition(cocos2d::Vec2(x, y));
                    inner->addChild(placeholder);
                }
            }
        }

        // 鼠标滚轮滚动卡牌栏。
        auto* wheel_listener = cocos2d::EventListenerMouse::create();
        wheel_listener->onMouseScroll = [scroll](cocos2d::Event* event) {
            auto* mouse_event = static_cast<cocos2d::EventMouse*>(event);
            auto* inner_container = scroll->getInnerContainer();
            const float min_y = scroll->getContentSize().height -
                                inner_container->getContentSize().height;
            if (min_y >= 0.0f) {
                return;
            }
            float y = inner_container->getPositionY() +
                      mouse_event->getScrollY() * 40.0f;
            y = std::max(min_y, std::min(0.0f, y));
            inner_container->setPositionY(y);
        };
        _eventDispatcher->addEventListenerWithSceneGraphPriority(
            wheel_listener, scroll);

        // 拦截下层地图和按钮点击。
        auto* swallow = cocos2d::EventListenerTouchOneByOne::create();
        swallow->setSwallowTouches(true);
        swallow->onTouchBegan = [](cocos2d::Touch*, cocos2d::Event*) {
            return true;
        };
        _eventDispatcher->addEventListenerWithSceneGraphPriority(
            swallow, overlay);
    }

    void MapScene::CloseBag()
    {
        if (bag_overlay_ != nullptr) {
            bag_overlay_->removeFromParent();
            bag_overlay_ = nullptr;
        }
        bag_relic_status_labels_.clear();
        bag_relic_entries_.clear();
    }

    void MapScene::OnBagMouseMove(const cocos2d::Vec2& position)
    {
        for (auto& e : bag_relic_entries_) {
            if (e.node == nullptr) {
                continue;
            }
            const float dx = position.x - e.center.x;
            const float dy = position.y - e.center.y;
            const bool inside = dx >= -75.0f && dx <= 75.0f &&
                                dy >= -110.0f && dy <= 110.0f;
            if (inside == e.hovered) {
                continue;
            }
            e.hovered = inside;
            e.node->stopAllActions();
            const float target = inside ? e.base_scale * 1.12f : e.base_scale;
            e.node->runAction(cocos2d::ScaleTo::create(0.1f, target));
        }
    }

    void MapScene::OnBack()
    {
        SceneManager::Get().GoTo(
            SceneId::kMainMenu
        );
    }

} // namespace ccg