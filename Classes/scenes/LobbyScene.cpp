#include "scenes/LobbyScene.h"
#include "scenes/SceneManager.h"
#include "app/GameContext.h"
#include "network/RelayConfig.h"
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
        auto title = Label::createWithSystemFont(
            "联 机 大 厅",
            "Microsoft YaHei",
            44
        );

        title->setColor(Color3B(231, 213, 173));

        title->enableShadow(
            Color4B(0, 0, 0, 200),
            Size(2, -2),
            2
        );

        title->setPosition(
            cx, origin.y + size.height - 65
        );

        addChild(title);

        // 3. 房间信息
        room_label_ = Label::createWithSystemFont(
            "尚未创建房间", "Microsoft YaHei", 26
        );

        room_label_->setColor(Color3B(231, 213, 173));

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
            "Player 1: Empty", "Microsoft YaHei", 20
        );

        player1_label_->setPosition(
            player1X, playerY - 8
        );

        player1_label_->setColor(
            Color3B(231, 213, 173)
        );

        addChild(player1_label_);

        player2_label_ = Label::createWithSystemFont(
            "Player 2: Empty", "Microsoft YaHei", 20
        );

        player2_label_->setPosition(
            player2X, playerY - 8
        );

        player2_label_->setColor(
            Color3B(231, 213, 173)
        );

        addChild(player2_label_);

        // 5. 状态提示
        status_label_ = Label::createWithSystemFont(
            "Create or join a room", "Microsoft YaHei", 22
        );

        status_label_->setColor(
            Color3B(180, 190, 205)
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

        create_item_->setPosition(
            cx, cy - 95
        );

        // 7. 加入房间按钮
        join_item_ = MakeImageButton(
            "images/lobby/btn_join_room.png",
            [this](Ref*) { OnJoinRoom(); }
        );

        join_item_->setPosition(
            cx, cy - 155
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
            "Microsoft YaHei",
            22
        );

        poisonblade_name_ = Label::createWithSystemFont(
            "毒刃 · 中毒",
            "Microsoft YaHei",
            22
        );

        ironwall_name_->setColor(
            Color3B(218, 190, 140)
        );

        poisonblade_name_->setColor(
            Color3B(218, 190, 140)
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
            "Microsoft YaHei",
            22.0f / ready_item_->getScale()
        );

        ready_label_->setPosition(
            readySize.width / 2.0f,
            readySize.height / 2.0f
        );

        ready_label_->setColor(
            Color3B(231, 213, 173)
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
            "Microsoft YaHei",
            22
        );

        mode_label_->setColor(
            Color3B(231, 213, 173)
        );

        mode_item_ = MenuItemLabel::create(
            mode_label_,
            [this](Ref*) { OnSwitchMode(); }
        );

        mode_item_->setPosition(
            cx, cy - 215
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
                "You are already in a room.",
                "Room"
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

        case ConnectionMode::kRelay:
            success = manager.CreateRelayRoom(
                relay_config::kServerIp,
                relay_config::kServerPort,
                "Host",
                &error
            );
            break;
        }

        if (!success) {
            MessageBox(
                error.c_str(),
                "Create Room Failed"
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

        switch (connection_mode_) {
        case ConnectionMode::kLan:
            connection_mode_ = ConnectionMode::kDirect;
            break;

        case ConnectionMode::kDirect:
            connection_mode_ = ConnectionMode::kRelay;
            break;

        case ConnectionMode::kRelay:
            connection_mode_ = ConnectionMode::kLan;
            break;
        }

        RefreshRoomInfo();
        RefreshButtons();
    }

    void LobbyScene::RefreshMode()
    {
        auto& manager = GameContext::Get().room();

        const bool inRoom =
            manager.room().phase != RoomPhase::kClosed;

        mode_item_->setVisible(!inRoom);
        mode_item_->setEnabled(!inRoom);

        switch (connection_mode_) {
        case ConnectionMode::kLan:
            mode_label_->setString("高级选项：IP 直连");
            break;

        case ConnectionMode::kDirect:
            mode_label_->setString("高级选项：房间号联机");
            break;

        case ConnectionMode::kRelay:
            mode_label_->setString("返回局域网联机");
            break;
        }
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

        // 调用房间管理器的开始游戏接口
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
        else if (manager.IsRelayMode()) {

            std::string text = "房间号：";

            if (room.code.empty()) {
                text += "------";
            }
            else {
                text += room.code;
            }

            text += manager.IsHost()
                ? "    |    房主"
                : "    |    队员";

            room_label_->setString(text);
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

        player1_label_->setColor(Color3B(231, 213, 173));
        player2_label_->setColor(Color3B(231, 213, 173));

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

            auto color = Color3B(231, 213, 173);

            if (!player.connected) {
                color = Color3B(220, 120, 120);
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
        status_label_->setColor(
            Color3B(200, 190, 170)
        );

        if (!manager.LastError().empty()) {

            status_label_->setString(
                manager.LastError()
            );

            status_label_->setColor(
                Color3B(240, 130, 130)
            );
        }
        else if (manager.IsRelayMode() &&
            manager.GetRelayState() ==
            NetworkManager::RelayState::kConnecting) {

            status_label_->setString(
                "正在连接联机服务器……"
            );
        }
        else if (manager.IsRelayMode() &&
            manager.GetRelayState() ==
            NetworkManager::RelayState::kWaitingForGuest) {

            status_label_->setString(
                "将房间号分享给好友，邀请好友加入"
            );
        }
        else if (manager.IsRelayMode() &&
            manager.GetRelayState() ==
            NetworkManager::RelayState::kPairing) {

            status_label_->setString(
                "正在建立玩家连接……"
            );
        }
        else if (room.players.empty()) {

            switch (connection_mode_) {
            case ConnectionMode::kLan:
                status_label_->setString(
                    "局域网联机 · 自动发现附近房间"
                );
                break;

            case ConnectionMode::kDirect:
                status_label_->setString(
                    "当前模式：IP 直连"
                );
                break;

            case ConnectionMode::kRelay:
                status_label_->setString(
                    "当前模式：房间号联机"
                );
                break;
            }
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

        const bool relayReady =
            !manager.IsRelayMode() ||
            manager.GetRelayState() ==
            NetworkManager::RelayState::kWaitingForGuest ||
            manager.GetRelayState() ==
            NetworkManager::RelayState::kConnected;

        const bool canOperate =
            inRoom &&
            room.phase == RoomPhase::kLobby &&
            localConnected &&
            relayReady &&
            (manager.IsHost() || manager.IsConnected());

        // 未加入房间时显示创建和加入按钮
        create_item_->setVisible(!inRoom);
        create_item_->setEnabled(!inRoom);

        join_item_->setVisible(!inRoom);
        join_item_->setEnabled(!inRoom);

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
            ? Color3B(150, 210, 160)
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
            ? Color3B(130, 130, 130)
            : localReady
            ? Color3B(205, 235, 195)
            : Color3B(231, 213, 173)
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