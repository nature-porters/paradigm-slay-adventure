#include "scenes/LobbyScene.h"
#include "scenes/SceneManager.h"
#include "app/GameContext.h"

#include <string>

USING_NS_CC;

namespace ccg {

    bool LobbyScene::init()
    {
        if (!Scene::init()) {
            return false;
        }

        const auto size =
            Director::getInstance()->getVisibleSize();

        const auto origin =
            Director::getInstance()->getVisibleOrigin();

        const float cx = origin.x + size.width / 2;
        const float cy = origin.y + size.height / 2;

        // 1. 背景
        auto background = LayerColor::create(
            Color4B(20, 28, 41, 255)
        );
        addChild(background);

        // 2. 标题
        auto title = Label::createWithSystemFont(
            "CO-OP LOBBY", "Arial", 48
        );

        title->setColor(Color3B(231, 213, 173));
        title->setPosition(
            cx, origin.y + size.height - 65
        );
        addChild(title);

        // 3. 房间信息
        room_label_ = Label::createWithSystemFont(
            "Room: Not created", "Arial", 26
        );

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

        auto panel1 = LayerColor::create(
            Color4B(38, 51, 69, 255),
            480, 190
        );

        panel1->setPosition(
            player1X - 240, playerY - 95
        );
        addChild(panel1);

        auto panel2 = LayerColor::create(
            Color4B(38, 51, 69, 255),
            480, 190
        );

        panel2->setPosition(
            player2X - 240, playerY - 95
        );
        addChild(panel2);

        player1_label_ = Label::createWithSystemFont(
            "Player 1: Empty", "Arial", 24
        );

        player1_label_->setPosition(
            player1X, playerY
        );
        addChild(player1_label_);

        player2_label_ = Label::createWithSystemFont(
            "Player 2: Empty", "Arial", 24
        );

        player2_label_->setPosition(
            player2X, playerY
        );
        addChild(player2_label_);

        // 5. 状态提示
        status_label_ = Label::createWithSystemFont(
            "Create or join a room", "Arial", 22
        );

        status_label_->setColor(
            Color3B(180, 190, 205)
        );

        status_label_->setPosition(
            cx, origin.y + size.height * 0.44f
        );
        addChild(status_label_);

        // 6. 创建房间按钮
        create_item_ = MenuItemLabel::create(
            Label::createWithSystemFont(
                "Create Room", "Arial", 30
            ),
            [this](Ref*) {
                OnCreateRoom();
            }
        );

        create_item_->setPosition(
            cx, cy - 95
        );

        // 7. 加入房间按钮
        join_item_ = MenuItemLabel::create(
            Label::createWithSystemFont(
                "Join Room", "Arial", 30
            ),
            [this](Ref*) {
                OnJoinRoom();
            }
        );

        join_item_->setPosition(
            cx, cy - 155
        );

        // 8. Ironwall 角色选择按钮
        ironwall_item_ = MenuItemLabel::create(
            Label::createWithSystemFont(
                "Select Ironwall", "Arial", 28
            ),
            [this](Ref*) {
                OnSelectIronwall();
            }
        );

        ironwall_item_->setPosition(
            cx - 210, cy - 95
        );

        // 9. Poisonblade 角色选择按钮
        poisonblade_item_ = MenuItemLabel::create(
            Label::createWithSystemFont(
                "Select Poisonblade", "Arial", 28
            ),
            [this](Ref*) {
                OnSelectPoisonblade();
            }
        );

        poisonblade_item_->setPosition(
            cx + 210, cy - 95
        );

        // 10. 准备按钮
        ready_label_ = Label::createWithSystemFont(
            "Ready", "Arial", 30
        );

        ready_item_ = MenuItemLabel::create(
            ready_label_,
            [this](Ref*) {
                OnToggleReady();
            }
        );

        ready_item_->setPosition(
            cx - 210, cy - 165
        );

        // 11. 开始游戏按钮
        start_item_ = MenuItemLabel::create(
            Label::createWithSystemFont(
                "Start Game", "Arial", 30
            ),
            [this](Ref*) {
                OnStartGame();
            }
        );

        start_item_->setPosition(
            cx + 210, cy - 165
        );

        // 12. 返回按钮
        auto backItem = MenuItemLabel::create(
            Label::createWithSystemFont(
                "Back", "Arial", 26
            ),
            [this](Ref*) {
                OnBack();
            }
        );

        backItem->setPosition(
            cx, origin.y + 55
        );

        // 13. 添加所有按钮
        auto menu = Menu::create(
            create_item_,
            join_item_,
            ironwall_item_,
            poisonblade_item_,
            ready_item_,
            start_item_,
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

        if (!manager.room().players.empty()) {
            MessageBox(
                "You are already in a room.",
                "Room"
            );
            return;
        }

        std::string error;

        if (!manager.CreateRoom("Host", &error)) {
            MessageBox(
                error.c_str(),
                "Create Room Failed"
            );
            return;
        }

        RefreshRoomInfo();
        RefreshButtons();
    }

    void LobbyScene::OnJoinRoom()
    {
        auto& manager = GameContext::Get().room();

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
        if (room.players.empty()) {
            room_label_->setString(
                "Room: Not created"
            );
        }
        else {
            std::string text =
                "Room Code: " + room.code;

            if (manager.IsHost()) {
                text += "    Port: ";
                text += std::to_string(
                    manager.LocalPort()
                );
                text += "    [HOST]";
            }
            else {
                text += "    [CLIENT]";
            }

            room_label_->setString(text);
        }

        // 重置玩家显示
        player1_label_->setString(
            "Player 1: Empty"
        );

        player2_label_->setString(
            "Player 2: Empty"
        );

        player1_label_->setColor(Color3B::WHITE);
        player2_label_->setColor(Color3B::WHITE);

        // 根据真实房间状态刷新
        for (const auto& player : room.players) {

            std::string text =
                "Player " +
                std::to_string(player.id + 1);

            if (player.id == manager.LocalPlayer()) {
                text += " (You)";
            }

            text += "\nName: " + player.nickname;

            text += "\nCharacter: ";

            if (player.character == "ironwall") {
                text += "Ironwall";
            }
            else if (
                player.character == "poisonblade"
                ) {
                text += "Poisonblade";
            }
            else {
                text += "Not selected";
            }

            text += "\nStatus: ";
            text += player.ready
                ? "Ready"
                : "Not Ready";

            text += "\nConnection: ";
            text += player.connected
                ? "Connected"
                : "Disconnected";

            auto color = Color3B::WHITE;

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
            Color3B(180, 190, 205)
        );

        if (!manager.LastError().empty()) {

            status_label_->setString(
                manager.LastError()
            );

            status_label_->setColor(
                Color3B(240, 130, 130)
            );
        }
        else if (room.players.empty()) {

            status_label_->setString(
                "Create or join a room"
            );
        }
        else if (room.players.size() < 2) {

            status_label_->setString(
                "Waiting for another player..."
            );
        }
        else if (allReady) {

            status_label_->setString(
                manager.IsHost()
                ? "All players ready. You can start!"
                : "All players ready. Waiting for host..."
            );

            status_label_->setColor(
                Color3B(130, 215, 165)
            );
        }
        else {

            status_label_->setString(
                "Choose your character and get ready"
            );
        }
    }

    void LobbyScene::RefreshButtons()
    {
        auto& manager = GameContext::Get().room();
        const auto& room = manager.room();

        const bool inRoom = !room.players.empty();

        bool localReady = false;
        bool localConnected = false;

        std::string localCharacter;
        std::string otherCharacter;

        for (const auto& player : room.players) {

            if (player.id == manager.LocalPlayer()) {
                localReady = player.ready;
                localConnected = player.connected;
                localCharacter = player.character;
            }
            else {
                otherCharacter = player.character;
            }
        }

        const bool canOperate =
            inRoom &&
            localConnected &&
            (manager.IsHost() || manager.IsConnected());

        // 未加入房间时显示创建和加入按钮
        create_item_->setVisible(!inRoom);
        create_item_->setEnabled(!inRoom);

        join_item_->setVisible(!inRoom);
        join_item_->setEnabled(!inRoom);

        // 加入房间后显示角色选择按钮
        ironwall_item_->setVisible(inRoom);
        poisonblade_item_->setVisible(inRoom);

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

        // 准备按钮
        ready_item_->setVisible(inRoom);

        ready_item_->setEnabled(
            canOperate && !localCharacter.empty()
        );

        const std::string readyText =
            localReady ? "Cancel Ready" : "Ready";

        if (ready_label_->getString() != readyText) {
            ready_label_->setString(readyText);

            ready_item_->setContentSize(
                ready_label_->getContentSize()
            );
        }

        // 只有房主能够看到开始游戏按钮
        start_item_->setVisible(
            inRoom && manager.IsHost()
        );

        start_item_->setEnabled(
            canOperate &&
            manager.IsHost() &&
            manager.CanStartGame()
        );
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