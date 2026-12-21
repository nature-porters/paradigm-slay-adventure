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
            frame->setScaleX(size.width * 0.65f / frame->getContentSize().width);
            frame->setScaleY(size.height * 0.47f / frame->getContentSize().height);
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

        // 14. 初始化连接模式
        RefreshMode();

        // 每帧处理网络消息
        scheduleUpdate();

        return true;
    }


    void JoinScene::OnSwitchMode()
    {
        if (joining_) {
            return;
        }

        relay_mode_ = !relay_mode_;

        RefreshMode();

        status_label_->setString("请输入连接信息");

        status_label_->setColor(
            Color3B(210, 198, 175)
        );
    }

    void JoinScene::RefreshMode()
    {
        // 切换输入区域
        code_group_->setVisible(relay_mode_);
        ip_group_->setVisible(!relay_mode_);
        port_group_->setVisible(!relay_mode_);

        const float height = Director::getInstance()->getVisibleSize().height;
        code_group_->setPositionY(relay_mode_ ? -height * 0.025f : 0.0f);
        nickname_input_->getParent()->setPositionY(relay_mode_ ? height * 0.025f : 0.0f);

        // 禁止操作隐藏的输入框
        code_input_->setEnabled(relay_mode_ && !joining_);
        ip_input_->setEnabled(!relay_mode_ && !joining_);
        port_input_->setEnabled(!relay_mode_ && !joining_);

        if (relay_mode_) {
            hint_label_->setString(
                "请输入六位房间号"
            );

            mode_label_->setString(
                "切换至 IP 直连模式"
            );
        }
        else {
            hint_label_->setString(
                "请输入房主的 IP 地址和端口"
            );

            mode_label_->setString(
                "切换至房间号联机"
            );
        }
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
        if (joining_) {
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
        if (relay_mode_) {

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

        if (relay_mode_) {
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
        (void)dt;

        if (!joining_) {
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