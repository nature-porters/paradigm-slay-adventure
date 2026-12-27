#include "scenes/LobbyScene.h"
#include "scenes/SceneManager.h"
#include "ui/UiTheme.h"
#include "app/GameContext.h"
#include "audio/AudioManager.h"

#include <string>

USING_NS_CC;

namespace ccg {

namespace {

MenuItemImage* MakeImageButton(const std::string& path,
                               const ccMenuCallback& callback) {
    auto* item = MenuItemImage::create(path, path, callback);
    if (item != nullptr) {
        const auto buttonSize = item->getContentSize();

        item->setScale(
            160.0f / buttonSize.width
        );
    }
    return item;
}

MenuItemImage* MakeCharacterCard(
    const std::string& path,
    const ccMenuCallback& callback)
{
    auto* item = MenuItemImage::create(
        path, path, path, callback
    );

    if (item != nullptr) {
        const auto cardSize = item->getContentSize();

        // 统一卡片高度，保持原始宽高比例
        item->setScale(
            200.0f / cardSize.height
        );

        // 不可选状态使用灰暗效果
        if (item->getDisabledImage() != nullptr) {
            item->getDisabledImage()->setColor(
                Color3B(110, 110, 110)
            );
        }
    }

    return item;
}

void RefreshCharacterCardVisual(
    MenuItemImage* item,
    bool selectedByMe,
    bool selectedByOther)
{
    if (item == nullptr) {
        return;
    }

    auto* disabledImage = item->getDisabledImage();

    if (disabledImage != nullptr) {
        disabledImage->setColor(
            selectedByMe
            ? Color3B::WHITE
            : Color3B(110, 110, 110)
        );
    }

    constexpr int kHighlightTag = 9001;

    auto* highlight =
        item->getChildByTag(kHighlightTag);

    const bool showHighlight =
        selectedByMe && !selectedByOther;

    // 已创建的光效直接复用
    if (highlight != nullptr) {
        highlight->setVisible(showHighlight);
        return;
    }

    if (!showHighlight) {
        return;
    }

    const auto size = item->getContentSize();
    const float scale = item->getScale();

    auto* glow = DrawNode::create();

    // 绘制一层矩形光效
    auto drawBorder = [&](float width, float alpha) {
        const float radius = width / scale;

        const Color4F color(
            0.85f, 0.67f, 0.40f, alpha
        );

        glow->drawSegment(
            Vec2(0, 0),
            Vec2(size.width, 0),
            radius, color
        );

        glow->drawSegment(
            Vec2(size.width, 0),
            Vec2(size.width, size.height),
            radius, color
        );

        glow->drawSegment(
            Vec2(size.width, size.height),
            Vec2(0, size.height),
            radius, color
        );

        glow->drawSegment(
            Vec2(0, size.height),
            Vec2(0, 0),
            radius, color
        );
        };

    // 多层低透明度光效，模拟柔和光晕
    drawBorder(7.0f, 0.025f);
    drawBorder(5.0f, 0.045f);
    drawBorder(3.0f, 0.08f);
    drawBorder(1.5f, 0.18f);

    // 最内层细金线
    drawBorder(0.55f, 0.85f);

    item->addChild(glow, 10, kHighlightTag);
}

}  // namespace

    bool LobbyScene::init()
    {
        if (!Scene::init()) {
            return false;
        }

        AudioManager::Get().PlayMenuMusic();
        const auto size =
            Director::getInstance()->getVisibleSize();

        const auto origin =
            Director::getInstance()->getVisibleOrigin();

        const float cx = origin.x + size.width / 2;
        const float cy = origin.y + size.height / 2;

        // 1. 大厅背景
        auto background = Sprite::create(
            "images/lobby/bg_lobby.png"
        );

        if (background != nullptr) {
            const auto bgSize = background->getContentSize();

            const float scaleX = size.width / bgSize.width;
            const float scaleY = size.height / bgSize.height;

            // 等比例缩放，确保背景覆盖整个窗口
            const float scale =
                scaleX > scaleY ? scaleX : scaleY;

            background->setScale(scale);
            background->setPosition(cx, cy);

            addChild(background, -2);
        }
        else {
            // 图片加载失败时使用备用背景
            auto fallback = LayerColor::create(
                Color4B(24, 19, 18, 255),
                size.width,
                size.height
            );

            fallback->setPosition(origin);
            addChild(fallback, -2);
        }

        // 半透明暗色遮罩，提高前景文字可读性
        auto overlay = LayerColor::create(
            Color4B(8, 6, 5, 85),
            size.width,
            size.height
        );

        overlay->setPosition(origin);
        addChild(overlay, -1);

        // 2. 大厅标题
        if (auto* title = Sprite::create(
                "images/lobby/title_lobby.png")) {
            title->setScale(0.55f);
            title->setPosition(
                cx, origin.y + size.height - 65
            );
            addChild(title);
        } else {
            auto* fallback_title = Label::createWithSystemFont(
                "联 机 大 厅",
                ui_theme::kFont,
                40
            );
            fallback_title->setColor(Color3B(230, 180, 80));
            fallback_title->enableShadow(
                Color4B(0, 0, 0, 200),
                Size(2, -2),
                2
            );
            fallback_title->setPosition(
                cx, origin.y + size.height - 65
            );
            addChild(fallback_title);
        }

        // 3. 房间信息
        room_label_ = Label::createWithSystemFont(
            "尚未创建房间", ui_theme::kFont, 22
        );

        room_label_->setColor(Color3B(230, 180, 80));

        room_label_->setPosition(
            cx, origin.y + size.height - 130
        );

        addChild(room_label_);

        // 4. 玩家信息面板
        const float player1X =
            origin.x + size.width * 0.25f;

        const float player2X =
            origin.x + size.width * 0.75f;

        const float playerY =
            origin.y + size.height * 0.64f;

        // 创建统一风格的玩家信息面板
        auto createPlayerPanel = [&](float x, float y) {
            auto panel = Sprite::create(
                "images/lobby/panel_room.png"
            );

            const float panelWidth = 480.0f;
            const float panelHeight = 190.0f;

            if (panel != nullptr) {
                const auto panelSize = panel->getContentSize();

                panel->setScaleX(
                    panelWidth / panelSize.width
                );

                panel->setScaleY(
                    panelHeight / panelSize.height
                );

                panel->setPosition(x, y);
                addChild(panel);
            }
            else {
                // 素材加载失败时的备用面板
                auto fallback = LayerColor::create(
                    Color4B(30, 24, 21, 230),
                    panelWidth,
                    panelHeight
                );

                fallback->setPosition(
                    x - panelWidth / 2,
                    y - panelHeight / 2
                );

                addChild(fallback);
            }
            };

        createPlayerPanel(player1X, playerY);
        createPlayerPanel(player2X, playerY);

        player1_label_ = Label::createWithSystemFont(
            "Player 1: Empty", ui_theme::kFont, 22
        );

        player1_label_->setPosition(
            player1X, playerY - 8
        );

        player1_label_->setColor(
            Color3B(230, 180, 80)
        );

        addChild(player1_label_);

        player2_label_ = Label::createWithSystemFont(
            "Player 2: Empty", ui_theme::kFont, 22
        );

        player2_label_->setPosition(
            player2X, playerY - 8
        );

        player2_label_->setColor(
            Color3B(230, 180, 80)
        );

        addChild(player2_label_);

        // 5. 状态提示
        status_label_ = Label::createWithSystemFont(
            "Create or join a room", ui_theme::kFont, 22
        );

        status_label_->setColor(
            Color3B(170, 178, 195)
        );

        status_label_->setPosition(
            cx, origin.y + size.height * 0.44f
        );
        addChild(status_label_);

        // 6. 创建房间按钮
        create_item_ = MakeImageButton(
            "images/lobby/btn_create_room.png",
            [this](Ref*) { OnCreateRoom(); }
        );

        create_item_->setScale(0.5f);
        create_item_->setPosition(
            cx - 101.0f, origin.y + 220.0f
        );

        // 7. 加入房间按钮
        join_item_ = MakeImageButton(
            "images/lobby/btn_join_room.png",
            [this](Ref*) { OnJoinRoom(); }
        );

        join_item_->setScale(0.5f);
        join_item_->setPosition(
            cx + 101.0f, origin.y + 220.0f
        );

        // 8. 铁壁职业卡片
        ironwall_item_ = MakeCharacterCard(
            "characters/hero_ironwall.png",
            [this](Ref*) { OnSelectIronwall(); }
        );

        ironwall_item_->setPosition(
            player1X, origin.y + 220
        );

        // 9. 毒刃职业卡片
        poisonblade_item_ = MakeCharacterCard(
            "characters/hero_poisonblade.png",
            [this](Ref*) { OnSelectPoisonblade(); }
        );

        poisonblade_item_->setPosition(
            player2X, origin.y + 220
        );

        // 职业名称
        ironwall_name_ = Label::createWithSystemFont(
            "铁壁 · 防御",
            ui_theme::kFont,
            22
        );

        poisonblade_name_ = Label::createWithSystemFont(
            "毒刃 · 中毒",
            ui_theme::kFont,
            22
        );

        ironwall_name_->setColor(
            Color3B(230, 180, 80)
        );

        poisonblade_name_->setColor(
            Color3B(230, 180, 80)
        );

        ironwall_name_->setPosition(
            ironwall_item_->getPositionX(),
            ironwall_item_->getPositionY()
            - ironwall_item_->getContentSize().height
            * ironwall_item_->getScaleY() / 2.0f
            - 18.0f
        );

        poisonblade_name_->setPosition(
            poisonblade_item_->getPositionX(),
            poisonblade_item_->getPositionY()
            - poisonblade_item_->getContentSize().height
            * poisonblade_item_->getScaleY() / 2.0f
            - 18.0f
        );

        addChild(ironwall_name_, 5);
        addChild(poisonblade_name_, 5);

        // 10. 准备 / 取消准备按钮
        ready_item_ = MenuItemImage::create(
            "images/lobby/btn_normal.png",
            "images/lobby/btn_normal.png",
            "images/lobby/btn_normal.png",
            [this](Ref*) { OnToggleReady(); }
        );

        const auto readySize =
            ready_item_->getContentSize();

        ready_item_->setScale(
            160.0f / readySize.width
        );

        ready_item_->setPosition(
            cx, origin.y + 250.0f
        );

        // 按钮文字
        ready_label_ = Label::createWithSystemFont(
            "准备",
            ui_theme::kFont,
            22.0f / ready_item_->getScale()
        );

        ready_label_->setPosition(
            readySize.width / 2.0f,
            readySize.height / 2.0f
        );

        ready_label_->setColor(
            Color3B(230, 180, 80)
        );

        ready_item_->addChild(ready_label_, 5);

        // 11. 开始游戏按钮
        start_item_ = MakeImageButton(
            "images/lobby/btn_start_game.png",
            [this](Ref*) { OnStartGame(); }
        );

        start_item_->setPosition(
            cx + 210, cy - 165
        );

        start_item_->setScale(
            190.0f / start_item_->getContentSize().width
        );

        // 12. 返回按钮
        auto backItem = MakeImageButton(
            "images/common/btn_back.png",
            [this](Ref*) { OnBack(); }
        );

        backItem->setPosition(
            cx, origin.y + 55
        );

        backItem->setScale(
            110.0f / backItem->getContentSize().width
        );

        // 联机模式切换按钮
        mode_label_ = Label::createWithSystemFont(
            "切换至 IP 直连模式",
            ui_theme::kFont,
            22
        );

        mode_label_->setColor(
            Color3B(230, 180, 80)
        );

        mode_item_ = MenuItemLabel::create(
            mode_label_,
            [this](Ref*) { OnSwitchMode(); }
        );

        mode_item_->setPosition(
            cx, cy - 215
        );

        // 地图模式切换按钮（固定/随机，房主生效）
        map_label_ = Label::createWithSystemFont(
            "地图：固定",
            ui_theme::kFont,
            22
        );
        map_label_->setColor(
            Color3B(230, 180, 80)
        );
        map_item_ = MenuItemLabel::create(
            map_label_,
            [this](Ref*) { OnToggleRandomMap(); }
        );
        map_item_->setPosition(
            cx, cy - 250
        );

        // 13. 添加所有按钮
        auto menu = Menu::create(
            create_item_,
            join_item_,
            ironwall_item_,
            poisonblade_item_,
            ready_item_,
            start_item_,
            mode_item_,
            map_item_,
            backItem,
            nullptr
        );

        menu->setPosition(Vec2::ZERO);
        addChild(menu);

        // 每帧处理网络消息
        scheduleUpdate();

        RefreshRoomInfo();
        RefreshButtons();

        return true;
    }

    void LobbyScene::OnCreateRoom()
    {
        auto& manager = GameContext::Get().room();

        if (manager.room().phase == RoomPhase::kClosed) {
            manager.CloseRoom();
        }

        if (!manager.room().players.empty()) {
            MessageBox(
                "你已经在房间中。",
                "房间提示"
            );
            return;
        }

        std::string error;
        bool success = false;

        switch (connection_mode_) {
        case ConnectionMode::kLan:
            success = manager.CreateLanRoom(
                "Host",
                &error
            );
            break;

        case ConnectionMode::kDirect:
            success = manager.CreateRoom(
                "Host",
                &error
            );
            break;
        }

        if (!success) {
            MessageBox(
                error.c_str(),
                "创建房间失败"
            );
            return;
        }

        RefreshRoomInfo();
        RefreshButtons();
    }

    void LobbyScene::OnSwitchMode()
    {
        auto& manager = GameContext::Get().room();

        if (manager.room().phase != RoomPhase::kClosed) {
            return;
        }

        manager.CloseRoom();

        connection_mode_ =
            connection_mode_ == ConnectionMode::kLan
            ? ConnectionMode::kDirect
            : ConnectionMode::kLan;

        RefreshRoomInfo();
        RefreshButtons();
    }

    void LobbyScene::OnToggleRandomMap()
    {
        auto& manager = GameContext::Get().room();
        if (!manager.IsHost()) {
            return;
        }
        manager.SetRandomMap(!manager.room().random_map);
    }

    void LobbyScene::RefreshMode()
    {
        auto& manager = GameContext::Get().room();

        const bool inRoom =
            manager.room().phase != RoomPhase::kClosed;

        mode_item_->setVisible(!inRoom);
        mode_item_->setEnabled(!inRoom);

        mode_label_->setString(
            connection_mode_ == ConnectionMode::kLan
            ? "高级选项：IP 直连"
            : "返回局域网联机"
        );
    }

    void LobbyScene::OnJoinRoom()
    {
        auto& manager = GameContext::Get().room();

        // 清理已经关闭的房间
        if (manager.room().phase == RoomPhase::kClosed) {
            manager.CloseRoom();
        }

        if (!manager.room().players.empty()) {
            MessageBox(
                "You are already in a room.",
                "Room"
            );
            return;
        }

        SceneManager::Get().GoTo(
            SceneId::kJoin
        );
    }

    void LobbyScene::OnBack()
    {
        GameContext::Get().room().CloseRoom();

        SceneManager::Get().GoTo(
            SceneId::kMainMenu
        );
    }

    void LobbyScene::OnSelectIronwall()
    {
        auto& manager = GameContext::Get().room();

        manager.SetCharacter("ironwall");

        RefreshRoomInfo();
        RefreshButtons();
    }

    void LobbyScene::OnSelectPoisonblade()
    {
        auto& manager = GameContext::Get().room();

        manager.SetCharacter("poisonblade");

        RefreshRoomInfo();
        RefreshButtons();
    }

    void LobbyScene::OnToggleReady()
    {
        auto& manager = GameContext::Get().room();

        for (const auto& player :
            manager.room().players) {

            if (player.id != manager.LocalPlayer()) {
                continue;
            }

            if (player.character.empty()) {
                MessageBox(
                    "Please select a character first.",
                    "Ready"
                );
                return;
            }

            // 切换准备状态
            manager.SetReady(!player.ready);

            RefreshRoomInfo();
            RefreshButtons();

            return;
        }
    }

    void LobbyScene::OnStartGame()
    {
        auto& manager = GameContext::Get().room();

        if (!manager.IsHost()) {
            return;
        }

        if (!manager.CanStartGame()) {
            return;
        }

        // 地图模式已由房主在切换按钮时写入 room_.random_map，StartGame 内部会读取。
        manager.StartGame();

        RefreshRoomInfo();
        RefreshButtons();
    }

    void LobbyScene::RefreshRoomInfo()
    {
        auto& manager = GameContext::Get().room();
        const auto& room = manager.room();

        // 房间编号及本地身份
        if (room.phase == RoomPhase::kClosed ||
            room.players.empty()) {

            room_label_->setString("尚未创建房间");
        }
        else {
            std::string text = "房间号：" + room.code;

            text += manager.IsHost()
                ? "    |    房主"
                : "    |    队员";

            if (manager.IsHost() &&
                connection_mode_ == ConnectionMode::kDirect) {

                text += "    |    端口：";
                text += std::to_string(manager.LocalPort());
            }

            room_label_->setString(text);
        }

        // 重置玩家显示
        player1_label_->setString(
            "等待玩家一加入"
        );

        player2_label_->setString(
            "等待玩家二加入"
        );

        player1_label_->setColor(Color3B(230, 180, 80));
        player2_label_->setColor(Color3B(230, 180, 80));

        // 根据真实房间状态刷新
        for (const auto& player : room.players) {

            std::string text =
                player.id == 0 ? "玩家一" : "玩家二";

            if (player.id == manager.LocalPlayer()) {
                text += "（你）";
            }

            text += "\n昵称：";

            if (player.nickname == "Host") {
                text += "房主";
            }
            else if (player.nickname == "Guest") {
                text += "队员";
            }
            else {
                text += player.nickname;
            }

            text += "\n角色：";

            if (player.character == "ironwall") {
                text += "铁壁";
            }
            else if (player.character == "poisonblade") {
                text += "毒刃";
            }
            else {
                text += "尚未选择";
            }

            text += "\n状态：";
            text += player.ready
                ? "已准备"
                : "未准备";

            text += "\n连接：";
            text += player.connected
                ? "已连接"
                : "已断开";

            auto color = Color3B(230, 180, 80);

            if (!player.connected) {
                color = Color3B(255, 110, 110);
            }
            else if (player.ready) {
                color = Color3B(130, 215, 165);
            }

            if (player.id == 0) {
                player1_label_->setString(text);
                player1_label_->setColor(color);
            }
            else if (player.id == 1) {
                player2_label_->setString(text);
                player2_label_->setColor(color);
            }
        }

        // 检查双方是否准备完成
        bool allReady = room.players.size() == 2;

        for (const auto& player : room.players) {
            if (!player.ready ||
                !player.connected ||
                player.character.empty()) {

                allReady = false;
            }
        }

        // 更新状态提示
        // 更新状态提示
        status_label_->setColor(
            Color3B(230, 180, 80)
        );

        if (!manager.LastError().empty()) {

            status_label_->setString(
                manager.LastError()
            );

            status_label_->setColor(
                Color3B(255, 110, 110)
            );
        }
        else if (room.players.empty()) {

            status_label_->setString(
                connection_mode_ == ConnectionMode::kLan
                ? "局域网联机 · 自动发现附近房间"
                : "当前模式：IP 直连"
            );
        }
        else if (room.players.size() < 2) {

            status_label_->setString(
                manager.IsLanHosting()
                ? "房间已开放，好友可通过局域网搜索加入"
                : "正在等待另一位玩家加入……"
            );
        }
        else if (allReady) {

            status_label_->setString(
                manager.IsHost()
                ? "双方已准备就绪，可以开始冒险"
                : "双方已准备就绪，等待房主开始"
            );

            status_label_->setColor(
                Color3B(130, 215, 165)
            );
        }
        else {

            status_label_->setString(
                "请选择你的角色，并确认准备"
            );
        }
    }

    void LobbyScene::RefreshButtons()
    {
        auto& manager = GameContext::Get().room();
        const auto& room = manager.room();

        const bool inRoom =
            room.phase != RoomPhase::kClosed &&
            !room.players.empty();

        bool localConnected = false;

        bool localReady = false;

        std::string localCharacter;
        std::string otherCharacter;

        for (const auto& player : room.players) {

            if (player.id == manager.LocalPlayer()) {
                localConnected = player.connected;
                localReady = player.ready;
                localCharacter = player.character;
            }
            else {
                otherCharacter = player.character;
            }
        }

        const bool canOperate =
            inRoom &&
            room.phase == RoomPhase::kLobby &&
            localConnected &&
            (manager.IsHost() || manager.IsConnected());

        // 未加入房间时显示创建和加入按钮
        create_item_->setVisible(!inRoom);
        create_item_->setEnabled(!inRoom);

        join_item_->setVisible(!inRoom);
        join_item_->setEnabled(!inRoom);

        // 地图模式按钮：只在房间里显示；房主可改，访客只看房主的选择。
        map_item_->setVisible(inRoom);
        map_item_->setEnabled(inRoom && manager.IsHost());
        map_label_->setString(
            room.random_map ? "地图：随机" : "地图：固定"
        );

        // 加入房间后显示角色选择按钮
        ironwall_item_->setVisible(inRoom);
        poisonblade_item_->setVisible(inRoom);

        ironwall_name_->setVisible(inRoom);
        poisonblade_name_->setVisible(inRoom);

        // 禁止选择其他玩家已经选择的角色
        ironwall_item_->setEnabled(
            canOperate &&
            otherCharacter != "ironwall" &&
            localCharacter != "ironwall"
        );

        poisonblade_item_->setEnabled(
            canOperate &&
            otherCharacter != "poisonblade" &&
            localCharacter != "poisonblade"
        );

        RefreshCharacterCardVisual(
            ironwall_item_,
            localCharacter == "ironwall",
            otherCharacter == "ironwall"
        );

        RefreshCharacterCardVisual(
            poisonblade_item_,
            localCharacter == "poisonblade",
            otherCharacter == "poisonblade"
        );

        // 准备按钮
        ready_item_->setVisible(inRoom);

        ready_item_->setEnabled(
            canOperate && !localCharacter.empty()
        );

        // 根据真实准备状态更新按钮文字
        ready_label_->setString(
            localReady ? "取消准备" : "准备"
        );

        const bool readyEnabled =
            canOperate && !localCharacter.empty();

        const Color3B buttonColor =
            !readyEnabled
            ? Color3B(100, 100, 100)
            : localReady
            ? Color3B(130, 215, 165)
            : Color3B::WHITE;

        ready_item_->getNormalImage()->setColor(
            buttonColor
        );

        ready_item_->getSelectedImage()->setColor(
            buttonColor
        );

        ready_item_->getDisabledImage()->setColor(
            Color3B(100, 100, 100)
        );

        ready_label_->setColor(
            !readyEnabled
            ? Color3B(170, 178, 195)
            : localReady
            ? Color3B(130, 215, 165)
            : Color3B(230, 180, 80)
        );

        // 根据本地玩家身份调整准备按钮位置
        const auto size =
            Director::getInstance()->getVisibleSize();

        const auto origin =
            Director::getInstance()->getVisibleOrigin();

        const float centerX =
            origin.x + size.width / 2.0f;

        ready_item_->setPosition(
            centerX,
            origin.y + (manager.IsHost() ? 250.0f : 220.0f)
        );

        start_item_->setPosition(
            centerX,
            origin.y + 175.0f
        );

        // 只有房主能够看到开始游戏按钮
        start_item_->setVisible(
            inRoom && manager.IsHost()
        );

        start_item_->setEnabled(
            canOperate&&
            manager.IsHost() &&
            manager.CanStartGame()
        );

        start_item_->getNormalImage()->setColor(
            start_item_->isEnabled()
            ? Color3B::WHITE
            : Color3B(100, 100, 100)
        );

        if (start_item_->getDisabledImage() != nullptr) {
            start_item_->getDisabledImage()->setColor(
                Color3B(100, 100, 100)
            );
        }

        RefreshMode();
    }

    void LobbyScene::update(float dt)
    {
        (void)dt;

        auto& manager = GameContext::Get().room();

        // 每帧处理网络消息
        manager.Tick();

        const auto& state = manager.state();

        // 等待完整战斗快照，再进入联机战斗场景
        if (manager.IsConnected() &&
            manager.room().phase == RoomPhase::kInBattle &&
            state.players.size() == 2 &&
            !state.enemies.empty())
        {
            unscheduleUpdate();

            SceneManager::Get().GoTo(
                SceneId::kCoopBattle
            );

            return;
        }

        RefreshRoomInfo();
        RefreshButtons();
    }

} // namespace ccg