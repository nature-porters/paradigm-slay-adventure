#include "scenes/JoinScene.h"
#include "scenes/SceneManager.h"
#include "app/GameContext.h"
#include "network/RelayConfig.h"
#include "audio/AudioManager.h"

#include <string>
#include <cstdint>
#include <chrono>

USING_NS_CC;

namespace ccg {

    namespace {

        MenuItemImage* MakeImageButton(const std::string& path,
            const ccMenuCallback& callback) {
            auto* item = MenuItemImage::create(path, path, callback);
            if (item != nullptr) {
                item->setScale(0.28f);
            }
            return item;
        }

        std::string LocalizeError(const std::string& error) {
            if (error == "room_not_found") return "房间不存在或已关闭。";
            if (error == "room_full") return "房间已满。";
            if (error == "room_timeout") return "房间等待超时。";
            if (error == "Failed to connect to relay server") return "无法连接中继服务器。";
            return error;
        }

    }  // namespace


    bool JoinScene::init()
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

        // 1. 背景
        auto background = LayerColor::create(
            Color4B(22, 18, 16, 255)
        );
        addChild(background);

        auto* artwork = Sprite::create("images/lobby/bg_lobby.png");
        if (artwork) {
            artwork->setPosition(Vec2(cx, origin.y + size.height / 2));
            artwork->setScaleX(size.width / artwork->getContentSize().width);
            artwork->setScaleY(size.height / artwork->getContentSize().height);
            addChild(artwork);
        }

        auto* shade = LayerColor::create(Color4B(0, 0, 0, 85),
            size.width, size.height);
        shade->setPosition(origin);
        addChild(shade);

        auto* frame = Sprite::create("images/lobby/panel_room.png");
        if (frame) {
            frame->setPosition(cx, origin.y + size.height * 0.52f);
            frame->setScaleX(size.width * 0.72f / frame->getContentSize().width);
            frame->setScaleY(size.height * 0.52f / frame->getContentSize().height);
            addChild(frame);
        }

        // 2. 标题
        auto title = Label::createWithSystemFont(
            "加 入 房 间", "Microsoft YaHei", 48
        );

        title->setColor(Color3B(231, 213, 173));
        title->setPosition(
            cx, origin.y + size.height - 65
        );
        addChild(title);

        // 3. 提示文字
        hint_label_ = Label::createWithSystemFont(
            "请输入六位房间号",
            "Microsoft YaHei", 22
        );

        hint_label_->setColor(Color3B(210, 198, 175));
        hint_label_->setPosition(
            cx, origin.y + size.height - 125
        );
        addChild(hint_label_);

        // 4. 创建输入框的辅助函数
        auto createInput =
            [this, cx](
                const std::string& labelText,
                const std::string& placeholder,
                float y,
                Node*& group
                ) -> ui::EditBox*
            {
                group = Node::create();
                addChild(group);

                auto label = Label::createWithSystemFont(
                    labelText, "Microsoft YaHei", 26
                );

                label->setAnchorPoint(Vec2(1.0f, 0.5f));
                label->setPosition(cx - 210, y);
                group->addChild(label);

                auto inputBackground =
                    ui::Scale9Sprite::create();

                auto input = ui::EditBox::create(
                    Size(420, 55),
                    inputBackground
                );

                auto panel = LayerColor::create(
                    Color4B(35, 26, 22, 255),
                    420,
                    55
                );

                panel->setPosition(cx - 180, y - 27.5f);
                group->addChild(panel);
                auto* border = DrawNode::create();
                border->drawRect(Vec2(cx - 180, y - 27.5f),
                    Vec2(cx + 240, y + 27.5f),
                    Color4F(0.62f, 0.45f, 0.25f, 1.0f));
                group->addChild(border);
                label->setColor(Color3B(231, 213, 173));

                input->setPosition(Vec2(cx + 30, y));
                input->setFontName("Microsoft YaHei");
                input->setFontSize(24);
                input->setFontColor(Color3B::WHITE);

                input->setPlaceholderFontName("Microsoft YaHei");
                input->setPlaceholderFontSize(22);
                input->setPlaceholderFontColor(
                    Color3B(160, 145, 125)
                );

                input->setPlaceHolder(
                    placeholder.c_str()
                );

                input->setInputMode(
                    ui::EditBox::InputMode::SINGLE_LINE
                );

                input->setReturnType(
                    ui::EditBox::KeyboardReturnType::DONE
                );

                group->addChild(input);

                return input;
            };

        // 5. 六位房间号输入框
        code_input_ = createInput(
            "房间号",
            "六位数字房间号",
            origin.y + size.height * 0.60f,
            code_group_
        );

        code_input_->setMaxLength(6);
        code_input_->setInputMode(
            ui::EditBox::InputMode::NUMERIC
        );

        // 6. IP 地址输入框
        ip_input_ = createInput(
            "房主 IP",
            "127.0.0.1",
            origin.y + size.height * 0.60f,
            ip_group_
        );

        ip_input_->setText("127.0.0.1");
        ip_input_->setMaxLength(15);

        // 7. 端口输入框
        port_input_ = createInput(
            "端口",
            "请输入房主端口",
            origin.y + size.height * 0.50f,
            port_group_
        );

        port_input_->setMaxLength(5);
        port_input_->setInputMode(
            ui::EditBox::InputMode::NUMERIC
        );

        // 8. 公共昵称输入框
        Node* nicknameGroup = nullptr;

        nickname_input_ = createInput(
            "昵称",
            "Guest",
            origin.y + size.height * 0.40f,
            nicknameGroup
        );

        nickname_input_->setText("Guest");
        nickname_input_->setMaxLength(20);

        // 9. 状态提示
        status_label_ = Label::createWithSystemFont(
            "请输入连接信息", "Microsoft YaHei", 20
        );

        status_label_->setColor(
            Color3B(210, 198, 175)
        );

        status_label_->setPosition(
            cx, origin.y + size.height * 0.255f
        );

        addChild(status_label_);

        // 10. 连接模式切换按钮
        mode_label_ = Label::createWithSystemFont(
            "切换至 IP 直连模式",
            "Microsoft YaHei", 22
        );

        mode_label_->setColor(
            Color3B(231, 213, 173)
        );

        mode_item_ = MenuItemLabel::create(
            mode_label_,
            [this](Ref*) { OnSwitchMode(); }
        );

        mode_item_->setPosition(
            cx, origin.y + size.height * 0.775f
        );

        // 11. 加入房间按钮
        join_item_ = MakeImageButton(
            "images/lobby/btn_join_room.png",
            [this](Ref*) { OnJoin(); }
        );

        join_item_->setScale(0.34f);
        join_item_->setPosition(
            cx, origin.y + size.height * 0.165f
        );

        // 12. 返回按钮
        auto backItem = MakeImageButton(
            "images/common/btn_back.png",
            [this](Ref*) { OnBack(); }
        );

        backItem->setPosition(
            cx, origin.y + 55
        );

        // 13. 添加按钮
        auto menu = Menu::create(
            mode_item_,
            join_item_,
            backItem,
            nullptr
        );

        menu->setPosition(Vec2::ZERO);
        addChild(menu);

        // LAN room list, independent of the manual input fields.
        lan_group_ = Node::create();
        addChild(lan_group_, 2);
        const float listWidth = size.width * 0.54f;
        const float listHeight = size.height * 0.22f;
        lan_count_label_ = Label::createWithSystemFont(
            "可用房间（0）", "Microsoft YaHei", 22);
        lan_count_label_->setColor(Color3B(231, 213, 173));
        lan_count_label_->setPosition(cx - listWidth * 0.30f,
            origin.y + size.height * 0.685f);
        lan_group_->addChild(lan_count_label_);
        auto refreshLabel = Label::createWithSystemFont(
            "刷新列表", "Microsoft YaHei", 22);
        refreshLabel->setColor(Color3B(231, 213, 173));
        refresh_item_ = MenuItemLabel::create(refreshLabel,
            [this](Ref*) { OnRefreshLan(); });
        refresh_item_->setPosition(cx + listWidth * 0.30f,
            origin.y + size.height * 0.685f);
        auto refreshMenu = Menu::create(refresh_item_, nullptr);
        refreshMenu->setPosition(Vec2::ZERO);
        lan_group_->addChild(refreshMenu);
        lan_list_ = ui::ListView::create();
        lan_list_->setDirection(ui::ScrollView::Direction::VERTICAL);
        lan_list_->setContentSize(Size(listWidth, listHeight));
        lan_list_->setPosition(Vec2(cx - listWidth / 2,
            origin.y + size.height * 0.425f));
        lan_list_->setItemsMargin(6);
        lan_list_->setBounceEnabled(false);
        lan_group_->addChild(lan_list_);

        // 14. 初始化连接模式
        RefreshMode();
        StartLanSearch();

        // 每帧处理网络消息
        scheduleUpdate();

        return true;
    }


    void JoinScene::OnSwitchMode()
    {
        if (joining_) return;
        auto& manager = GameContext::Get().room();
        manager.StopLanSearch();
        switch (connection_mode_) {
        case ConnectionMode::kLan: connection_mode_ = ConnectionMode::kDirect; break;
        case ConnectionMode::kDirect: connection_mode_ = ConnectionMode::kRelay; break;
        case ConnectionMode::kRelay: connection_mode_ = ConnectionMode::kLan; break;
        }
        RefreshMode();
        status_label_->setColor(Color3B(210, 198, 175));
        status_label_->setString("请输入连接信息");
        if (connection_mode_ == ConnectionMode::kLan) StartLanSearch();
    }

    void JoinScene::RefreshMode()
    {
        const bool lan = connection_mode_ == ConnectionMode::kLan;
        const bool relay = connection_mode_ == ConnectionMode::kRelay;
        const bool direct = connection_mode_ == ConnectionMode::kDirect;
        code_group_->setVisible(relay);
        ip_group_->setVisible(direct);
        port_group_->setVisible(direct);
        lan_group_->setVisible(lan);
        lan_list_->setTouchEnabled(lan && !joining_);
        refresh_item_->setEnabled(lan && !joining_);
        join_item_->setVisible(!lan);
        join_item_->setEnabled(!lan && !joining_);
        const float height = Director::getInstance()->getVisibleSize().height;
        code_group_->setPositionY(relay ? -height * 0.025f : 0.0f);
        nickname_input_->getParent()->setPositionY(lan ? -height * 0.045f :
            (relay ? height * 0.025f : 0.0f));
        code_input_->setEnabled(relay && !joining_);
        ip_input_->setEnabled(direct && !joining_);
        port_input_->setEnabled(direct && !joining_);
        hint_label_->setString(lan ? "自动搜索局域网房间" :
            (relay ? "请输入六位房间号" : "请输入房主的 IP 地址和端口"));
        mode_label_->setString(lan ? "高级选项：IP 直连" :
            (direct ? "高级选项：房间号联机" : "返回局域网联机"));
    }

    void JoinScene::StartLanSearch()
    {
        auto& manager = GameContext::Get().room();
        displayed_rooms_.clear();
        lan_list_->removeAllItems();
        lan_count_label_->setString("可用房间（0）");
        lan_refresh_elapsed_ = 0.0f;
        std::string error;
        if (!manager.IsLanSearching() && !manager.StartLanSearch(&error)) {
            status_label_->setColor(Color3B(240, 130, 130));
            status_label_->setString("搜索失败：" + error);
            return;
        }
        status_label_->setColor(Color3B(210, 198, 175));
        status_label_->setString("正在搜索房间……");
        RefreshLanRooms();
    }

    void JoinScene::OnRefreshLan()
    {
        if (joining_ || connection_mode_ != ConnectionMode::kLan) return;
        auto& manager = GameContext::Get().room();
        if (!manager.IsLanSearching()) { StartLanSearch(); return; }
        manager.RefreshLanSearch();
        status_label_->setColor(Color3B(210, 198, 175));
        status_label_->setString("正在刷新房间……");
        RefreshLanRooms();
    }

    void JoinScene::RefreshLanRooms()
    {
        auto& manager = GameContext::Get().room();
        const auto rooms = manager.GetLanRooms();
        bool changed = rooms.size() != displayed_rooms_.size();
        for (size_t i = 0; !changed && i < rooms.size(); ++i) {
            const auto& a = rooms[i];
            const auto& b = displayed_rooms_[i];
            changed = a.room_code != b.room_code || a.host_name != b.host_name ||
                a.ip != b.ip || a.port != b.port ||
                a.player_count != b.player_count || a.max_players != b.max_players;
        }
        if (changed) {
            displayed_rooms_ = rooms;
            lan_list_->removeAllItems();
            for (const auto& room : rooms) {
                auto row = ui::Button::create();
                row->ignoreContentAdaptWithSize(false);
                row->setContentSize(Size(lan_list_->getContentSize().width, 58));
                auto background = LayerColor::create(Color4B(55, 40, 29, 240),
                    row->getContentSize().width, 58);
                row->addChild(background, -1);
                auto border = DrawNode::create();
                border->drawRect(Vec2::ZERO, Vec2(row->getContentSize().width, 58),
                    Color4F(0.62f, 0.45f, 0.25f, 1.0f));
                row->addChild(border);
                const std::string name = room.host_name == "Host" ? "房主" : room.host_name;
                auto label = Label::createWithSystemFont(
                    name + "  |  " + room.room_code + "  |  " +
                    std::to_string(room.player_count) + "/" + std::to_string(room.max_players),
                    "Microsoft YaHei", 22);
                label->setColor(Color3B(231, 213, 173));
                label->setPosition(row->getContentSize().width / 2, 29);
                row->addChild(label);
                row->addClickEventListener([this, room](Ref*) { OnJoinLanRoom(room); });
                lan_list_->pushBackCustomItem(row);
            }
        }
        lan_count_label_->setString("可用房间（" + std::to_string(rooms.size()) + "）");
        // Preserve failure messages until a manual refresh or a list change.
        if (changed) {
            status_label_->setColor(Color3B(210, 198, 175));
            status_label_->setString(rooms.empty() ? "暂无可用房间，正在继续搜索……" : "点击房间即可加入");
        }
    }

    void JoinScene::OnJoinLanRoom(const LanRoomInfo& room)
    {
        if (joining_ || connection_mode_ != ConnectionMode::kLan) return;
        const LanRoomInfo selected = room;
        const std::string nickname = nickname_input_->getText();
        if (nickname.find_first_not_of(" \t\r\n") == std::string::npos) {
            status_label_->setString("请输入昵称。");
            return;
        }
        auto& manager = GameContext::Get().room();
        std::string error;
        if (!manager.JoinLanRoom(selected, nickname, &error)) {
            manager.CloseRoom();
            // Defer list rebuilding to update, outside the button callback.
            std::string searchError;
            manager.StartLanSearch(&searchError);
            status_label_->setColor(Color3B(240, 130, 130));
            status_label_->setString("加入失败：" + LocalizeError(error));
            return;
        }
        SetJoining(true);
        status_label_->setColor(Color3B(210, 198, 175));
        status_label_->setString("正在等待房间信息……");
    }

    void JoinScene::onExit()
    {
        GameContext::Get().room().StopLanSearch();
        Scene::onExit();
    }

    void JoinScene::SetJoining(bool joining)
    {
        joining_ = joining;

        if (joining_) {
            join_started_ =
                std::chrono::steady_clock::now();
        }

        join_item_->setEnabled(!joining_);
        mode_item_->setEnabled(!joining_);

        nickname_input_->setEnabled(!joining_);

        RefreshMode();
    }



    void JoinScene::OnJoin()
    {
        // 防止重复提交连接请求
        if (joining_ || connection_mode_ == ConnectionMode::kLan) {
            return;
        }

        status_label_->setColor(
            Color3B(210, 198, 175)
        );

        const std::string nickname =
            nickname_input_->getText();

        // 1. 检查昵称
        if (nickname.empty() ||
            nickname.find_first_not_of(" \t\r\n") ==
            std::string::npos) {

            status_label_->setString(
                "请输入昵称。"
            );
            return;
        }

        auto& manager = GameContext::Get().room();

        std::string error;
        bool started = false;

        // 2. 房间号中继模式
        if (connection_mode_ == ConnectionMode::kRelay) {

            const std::string code =
                code_input_->getText();

            if (code.size() != 6 ||
                code.find_first_not_of("0123456789") !=
                std::string::npos) {

                status_label_->setString(
                    "请输入有效的六位房间号。"
                );
                return;
            }

            started = manager.JoinRelayRoom(
                relay_config::kServerIp,
                relay_config::kServerPort,
                code,
                nickname,
                &error
            );
        }

        // 3. IP 直连模式
        else {

            const std::string ip =
                ip_input_->getText();

            const std::string portText =
                port_input_->getText();

            if (ip.empty()) {
                status_label_->setString(
                    "请输入房主 IP 地址。"
                );
                return;
            }

            if (portText.empty() ||
                portText.size() > 5 ||
                portText.find_first_not_of("0123456789") !=
                std::string::npos) {

                status_label_->setString(
                    "请输入有效端口。"
                );
                return;
            }

            const int port = std::stoi(portText);

            if (port < 1 || port > 65535) {
                status_label_->setString(
                    "端口范围为 1 至 65535。"
                );
                return;
            }

            started = manager.JoinRoom(
                ip,
                static_cast<uint16_t>(port),
                nickname,
                &error
            );
        }

        // 4. 检查连接请求是否成功启动
        if (!started) {

            status_label_->setColor(
                Color3B(240, 130, 130)
            );

            status_label_->setString(
                "连接失败：" + LocalizeError(error)
            );

            return;
        }

        // 5. 进入等待状态
        SetJoining(true);

        if (connection_mode_ == ConnectionMode::kRelay) {
            status_label_->setString(
                "正在连接中继服务器……"
            );
        }
        else {
            status_label_->setString(
                "连接成功，正在等待房间信息……"
            );
        }
    }


    void JoinScene::OnBack()
    {
        unscheduleUpdate();

        GameContext::Get().room().CloseRoom();

        SetJoining(false);

        SceneManager::Get().GoTo(
            SceneId::kLobby
        );
    }


    void JoinScene::update(float dt)
    {
        if (!joining_) {
            if (connection_mode_ == ConnectionMode::kLan) {
                lan_refresh_elapsed_ += dt;
                if (lan_refresh_elapsed_ >= 0.5f) {
                    lan_refresh_elapsed_ = 0.0f;
                    RefreshLanRooms();
                }
            }
            return;
        }

        auto& manager = GameContext::Get().room();

        // 1. 处理网络消息
        manager.Tick();

        // 统一处理失败并恢复输入界面
        auto failJoin = [this, &manager](
            const std::string& message)
            {
                manager.CloseRoom();

                SetJoining(false);
                if (connection_mode_ == ConnectionMode::kLan) StartLanSearch();

                status_label_->setColor(
                    Color3B(240, 130, 130)
                );

                status_label_->setString(message);
            };

        // 2. 检查服务器或房主返回的错误
        if (!manager.LastError().empty()) {

            const std::string error =
                manager.LastError();

            failJoin(LocalizeError(error));
            return;
        }

        // 3. 检查房间是否关闭
        if (manager.room().phase ==
            RoomPhase::kClosed) {

            failJoin("房间已关闭或连接断开。");
            return;
        }

        // 4. 检查连接超时
        const auto elapsed =
            std::chrono::steady_clock::now() -
            join_started_;

        if (elapsed >= std::chrono::seconds(20)) {

            failJoin("连接超时，请重试。");
            return;
        }

        // 5. 处理中继异步连接状态
        if (manager.IsRelayMode()) {

            const auto relayState =
                manager.GetRelayState();

            if (relayState ==
                NetworkManager::RelayState::kFailed) {

                failJoin("中继服务器连接失败。");
                return;
            }

            if (relayState ==
                NetworkManager::RelayState::kConnecting) {

                status_label_->setString(
                    "正在连接中继服务器……"
                );

                return;
            }

            if (relayState ==
                NetworkManager::RelayState::kPairing ||
                relayState ==
                NetworkManager::RelayState::kWaitingForGuest) {

                status_label_->setString(
                    "正在连接房主……"
                );

                return;
            }
        }

        // 6. 检查已建立的连接是否断开
        if (!manager.IsConnected()) {

            failJoin("连接已断开。");
            return;
        }

        status_label_->setString(
            "连接成功，正在等待房间信息……"
        );

        // 7. 收到房间信息后进入大厅
        for (const auto& player :
            manager.room().players) {

            if (player.id == manager.LocalPlayer() &&
                player.connected) {

                SetJoining(false);

                unscheduleUpdate();

                SceneManager::Get().GoTo(
                    SceneId::kLobby
                );

                return;
            }
        }
    }


} // namespace ccg