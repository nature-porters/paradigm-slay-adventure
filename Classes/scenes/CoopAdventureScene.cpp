#include "scenes/CoopAdventureScene.h"
#include "ui/UiTheme.h"

#include <algorithm>
#include <functional>
#include "app/GameContext.h"
#include "scenes/SceneManager.h"
#include "ui/MapView.h"
#include "ui/RewardView.h"

USING_NS_CC;

namespace ccg {
namespace {
const Color4B gold(244, 205, 138, 255);
const Color4B ivory(252, 242, 222, 255);
const Color4B jade(158, 226, 189, 255);
const Color4B ink(20, 18, 25, 228);

RoomManager& Room() { return GameContext::Get().room(); }

void RectFill(Node* root, float x, float y, float w, float h, Color4B color) {
    auto* strip = LayerColor::create(color, w, h);
    strip->setPosition(x - w * .5f, y - h * .5f);
    root->addChild(strip);
}

Label* Text(Node* root, const std::string& value, float x, float y, float size,
            Color4B color = ivory, float width = 760) {
    auto* label = ui_theme::CreateLabel(value, ui_theme::kFont, size);
    label->setTextColor(color);
    label->setPosition(x, y);
    if (label->getContentSize().width > width)
        label->setScale(width / label->getContentSize().width);
    root->addChild(label);
    return label;
}

void Button(Node* root, const std::string& title, float x, float y,
            const std::function<void()>& click, float width = 216) {
    // Use a full-width hit area even for a short label.
    auto* face = LayerColor::create(Color4B(89, 38, 35, 255), width, 48);
    face->ignoreAnchorPointForPosition(false);
    face->setAnchorPoint(Vec2::ZERO);
    RectFill(face, width / 2, 47, width, 2, gold);
    RectFill(face, width / 2, 1, width, 2, gold);
    Text(face, title, width / 2, 24, 21, ivory, width - 14);
    auto* item = MenuItemSprite::create(face, nullptr, [click](Ref*) { click(); });
    item->setPosition(x, y);
    auto* menu = Menu::create(item, nullptr);
    menu->setPosition(Vec2::ZERO);
    root->addChild(menu, 5);
}

void Background(Node* root, const std::string& path) {
    const bool found = FileUtils::getInstance()->isFileExist(path);
    if (auto* bg = Sprite::create(found ? path : "images/lobby/bg_lobby.png")) {
        const auto size = bg->getContentSize();
        bg->setScale(std::max(1280.f / size.width, 720.f / size.height));
        bg->setPosition(640, 360);
        root->addChild(bg);
    }
    RectFill(root, 640, 360, 1280, 720, Color4B(13, 10, 20, 55));
}

std::string NameOf(const CoopPlayerRunState& p) {
    const auto* def = GameContext::Get().characters().Get(p.character);
    return def ? def->name : p.character;
}

std::string RelicName(const RelicDefId& id) {
    const auto* def = GameContext::Get().relics().Get(id);
    return def ? def->name : id;
}

void PlayerPanel(Node* root, const CoopPlayerRunState& p, float x) {
    const bool me = Room().LocalPlayer() == p.player_id;
    RectFill(root, x, 360, 284, 350, ink);
    RectFill(root, x, 534, 284, 2, me ? jade : gold);
    std::string role = p.player_id == 0 ? "房主" : "客机";
    Text(root, role + (me ? "  /  我" : "  /  队友"), x, 503, 18, me ? jade : gold);
    Text(root, NameOf(p), x, 461, 31, ivory, 252);
    Text(root, "生命   " + std::to_string(p.hp) + " / " + std::to_string(p.max_hp),
         x, 413, 21);
    RectFill(root, x, 387, 216, 7, Color4B(73, 59, 57, 255));
    if (p.hp > 0 && p.max_hp > 0) {
        const float w = 216.f * p.hp / p.max_hp;
        RectFill(root, x - 108 + w / 2, 387, w, 7, Color4B(207, 86, 72, 255));
    }
    Text(root, "金币 " + std::to_string(p.gold) + "      牌组 " +
         std::to_string(p.deck.size()), x, 348, 20, gold, 254);
    RectFill(root, x, 320, 216, 1, Color4B(145, 118, 73, 190));
    Text(root, "遗物  ·  " + std::to_string(p.relics.size()), x, 295, 17, gold);
    std::string line;
    for (size_t i = 0; i < p.relics.size(); ++i) {
        if (!line.empty()) line += "    ";
        line += RelicName(p.relics[i]);
        if (i % 2 == 1 || i + 1 == p.relics.size()) {
            Text(root, line, x, 264 - 27.f * (i / 2), 17, ivory, 254);
            line.clear();
        }
    }
}

std::string Outcome(const CoopRunState& before, const CoopRunState& after) {
    std::string note;
    for (int i = 0; i < 2; ++i) {
        const auto& p = after.players[i];
        const auto& old = before.players[i];
        if (i) note += "      /      ";
        note += NameOf(p);
        const int delta = p.hp - old.hp;
        if (delta) note += "  生命 " + std::string(delta > 0 ? "+" : "") + std::to_string(delta);
        if (p.relics.size() > old.relics.size()) note += "  获得" + RelicName(p.relics.back());
        else if (!delta) note += "  状态未变";
    }
    return note;
}
} // namespace

bool CoopAdventureScene::init() {
    if (!Scene::init()) return false;
    shown_ = Room().coop_state();
    scheduleUpdate();
    return true;
}

void CoopAdventureScene::Leave() {
    if (leaving_) return;
    leaving_ = true;
    unscheduleUpdate();
    Room().CloseRoom();
    SceneManager::Get().GoTo(SceneId::kMainMenu);
}

void CoopAdventureScene::update(float dt) {
    auto& room = Room();
    room.Tick();
    const auto& run = room.coop_state();
    const auto dest = CoopDestination(room.room().phase, run, room.state());
    if (dest == CoopScreen::Wait) sync_wait_ += dt;
    else sync_wait_ = 0;
    const bool timeout = sync_wait_ >= 10.f;
    if (timeout || dest == CoopScreen::Disconnected || !room.IsConnected()) {
        unscheduleUpdate();
        removeAllChildren();
        Background(this, "images/lobby/bg_lobby.png");
        RectFill(this, 640, 360, 640, 260, ink);
        Text(this, timeout ? "战斗同步超时" : "联机连接已断开", 640, 420, 34, gold);
        Text(this, timeout ? "未收到下一场战斗数据" : "队友已离开或网络连接中断", 640, 362, 22);
        Button(this, "返回主菜单", 640, 290, [this] { Leave(); });
        return;
    }
    if (dest == CoopScreen::Battle && run.battle_epoch > shown_.battle_epoch) {
        leaving_ = true;
        unscheduleUpdate();
        SceneManager::Get().GoTo(SceneId::kCoopBattle);
        return;
    }
    // Keep the previous epoch until both the new run and battle are present.
    if (dest != CoopScreen::Adventure) {
        if (page_) {
            page_->removeFromParent();
            page_ = nullptr;
            dirty_ = true;
            Background(this, "images/lobby/bg_lobby.png");
            Text(this, "正在同步下一场战斗…", 640, 360, 28, ivory);
        }
        return;
    }
    const bool canPick = room.CanChooseReward();
    if (!dirty_ && shown_.revision == run.revision && choosing_ == canPick) return;
    if (shown_.revision != run.revision) {
        notice_ = run.phase == CoopRunPhase::kMap &&
            (shown_.phase != CoopRunPhase::kReward || run.map.floor > shown_.map.floor)
            ? Outcome(shown_, run) : "";
        feedback_.clear();
    }
    if (!choosing_ && canPick && shown_.revision == run.revision && page_)
        feedback_ = room.LastError();
    choosing_ = canPick;
    shown_ = run;
    dirty_ = false;
    // Rebuild outside input callbacks, after the network queue has drained.
    if (page_) page_->removeFromParent();
    page_ = Node::create();
    addChild(page_);
    Render(shown_);
}

void CoopAdventureScene::Render(const CoopRunState& run) {
    const bool reward = run.phase == CoopRunPhase::kReward;
    Background(page_, reward ? "images/reward/bg_reward.png" : "maps/bg_map.png");
    if (confirming_) {
        RectFill(page_, 640, 360, 660, 268, ink);
        Text(page_, "离开双人冒险？", 640, 425, 32, gold);
        Text(page_, "离开将断开连接，双方本局进度都会丢失。", 640, 363, 21);
        Button(page_, "继续冒险", 514, 287, [this] { confirming_ = false; dirty_ = true; });
        Button(page_, "确认离开", 766, 287, [this] { Leave(); });
        return;
    }
    RectFill(page_, 640, 675, 1280, 90, ink);
    RectFill(page_, 640, 630, 1280, 2, gold);
    RectFill(page_, 640, 36, 1280, 72, ink);
    Button(page_, "离开", 1180, 36, [this] { confirming_ = true; dirty_ = true; }, 138);
    if (reward) {
        ShowReward(run);
    } else {
        Text(page_, "双 人 冒 险", 640, 677, 32, gold);
        Text(page_, "第 " + std::to_string(run.map.floor + 1) + " / " +
             std::to_string(run.map.rows) + " 层", 166, 675, 22);
        Text(page_, Room().IsHost() ? "房主视角" : "队友视角", 1114, 675, 20);
        PlayerPanel(page_, run.players[0], 187);
        PlayerPanel(page_, run.players[1], 1093);
        if (run.phase == CoopRunPhase::kMap) ShowMap(run);
        else ShowNode(run);
    }
    if (!feedback_.empty()) {
        RectFill(page_, 600, 36, 965, 68, ink);
        Text(page_, feedback_, 600, 36, 20, Color4B(255, 167, 140, 255), 940);
    }
}

void CoopAdventureScene::ShowReward(const CoopRunState& run) {
    auto& room = Room();
    const int local = room.LocalPlayer();
    Text(page_, "战 后 奖 励", 640, 675, 32, gold);
    for (int i = 0; i < 2; ++i) {
        const auto& p = run.players[i];
        const float x = i ? 1060.f : 220.f;
        Text(page_, NameOf(p) + (i == local ? "  ·  我" : "  ·  队友"), x, 693, 21);
        Text(page_, p.reward_completed ? "已确认" : "选择中", x, 659, 18,
             p.reward_completed ? jade : gold);
    }
    if (choosing_) {
        auto* view = RewardView::create();
        view->SetCardManager(&GameContext::Get().cards());
        view->setPosition(640, 338);
        view->on_card_picked = [this](const CardDefId& card) {
            if (!Room().CanChooseReward()) return;
            if (!Room().SubmitChooseReward(card)) feedback_ = Room().LastError();
            dirty_ = true;
        };
        view->on_skip = [this] {
            if (!Room().CanChooseReward()) return;
            if (!Room().SubmitSkipReward()) feedback_ = Room().LastError();
            dirty_ = true;
        };
        view->ShowCards(run.players[local].reward_choices);
        page_->addChild(view);
    } else {
        RectFill(page_, 640, 360, 620, 200, ink);
        const bool done = room.LocalRewardCompleted();
        Text(page_, done ? "已确认奖励" : "正在提交选择", 640, 393, 32, gold);
        Text(page_, done ? "等待队友完成选择" : "等待房主确认", 640, 330, 23);
    }
    Text(page_, "各自选牌或跳过，双方确认后进入地图", 640, 36, 20);
}

void CoopAdventureScene::ShowMap(const CoopRunState& run) {
    MapGraphView graph;
    for (const auto& n : run.map.nodes) {
        graph.nodes.push_back({n.id, n.row, n.type, n.visited});
        for (int next : n.next) graph.edges.emplace_back(n.id, next);
    }
    auto* map = MapView::create();
    map->setPosition(0, 51);
    map->Bind(graph, run.map.current_node);
    map->SetReachable(run.map.reachable);
    if (Room().CanSelectNode()) {
        map->on_node_selected = [this, rev = run.revision](int node) {
            if (!Room().CanSelectNode() || Room().coop_state().revision != rev) return;
            if (!Room().SubmitSelectNode(node)) feedback_ = Room().LastError();
            dirty_ = true;
        };
    }
    page_->addChild(map);
    const auto hint = Room().IsHost() ? "点击高亮节点，带队前进" : "等待房主选择下一站";
    Text(page_, hint, 620, notice_.empty() ? 36 : 51, 20);
    if (!notice_.empty()) Text(page_, notice_, 620, 18, 17, jade, 915);
}

void CoopAdventureScene::ShowNode(const CoopRunState& run) {
    const bool rest = run.phase == CoopRunPhase::kRest;
    const bool event = run.phase == CoopRunPhase::kEvent;
    RectFill(page_, 640, 360, 546, 320, ink);
    RectFill(page_, 640, 519, 546, 2, gold);

    if (event) {
        // 数据驱动事件：标题/正文/选项都来自房主下发的快照。
        Text(page_, run.event.title.empty() ? "随机事件" : run.event.title,
             640, 454, 34, gold);
        Text(page_, run.event.body, 640, 380, 22, ivory, 510);
        if (Room().CanResolveNode()) {
            auto submit = [this, rev = run.revision](int choice) {
                if (!Room().CanResolveNode() || Room().coop_state().revision != rev) return;
                if (!Room().SubmitResolveNode(rev, choice)) feedback_ = Room().LastError();
                dirty_ = true;
            };
            const size_t n = run.event.options.size();
            const float start_y = 300.0f;
            const float gap = 48.0f;
            for (size_t i = 0; i < n && i < 4; ++i) {
                Button(page_, run.event.options[i], 640,
                       start_y - static_cast<float>(i) * gap,
                       [submit, choice = static_cast<int>(i)] { submit(choice); });
            }
        } else {
            Text(page_, "等待房主确认", 640, 261, 22, jade);
        }
        Text(page_, "房主的选择对两名玩家同时生效", 640, 36, 20);
        return;
    }

    Text(page_, rest ? "篝火休整" : "遗物宝箱", 640, 454, 34, gold);
    Text(page_, rest ? "两人各恢复最大生命的 30%" :
                 "两人各尝试获得一件未拥有的遗物", 640, 382, 22, ivory, 510);
    Text(page_, rest ? "恢复后不会超过生命上限" :
                 "已收集全部遗物的玩家不会重复获得", 640, 336, 18, gold);
    if (Room().CanResolveNode()) {
        auto submit = [this, rev = run.revision](int choice) {
            if (!Room().CanResolveNode() || Room().coop_state().revision != rev) return;
            if (!Room().SubmitResolveNode(rev, choice)) feedback_ = Room().LastError();
            dirty_ = true;
        };
        Button(page_, rest ? "一起休息" : "打开宝箱", 640, 261, [submit] { submit(-1); });
    } else {
        Text(page_, "等待房主确认", 640, 261, 22, jade);
    }
    Text(page_, "房主的选择对两名玩家同时生效", 640, 36, 20);
}
} // namespace ccg
