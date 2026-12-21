#include "scenes/JoinScene.h"
#include "scenes/SceneManager.h"
#include "app/GameContext.h"
#include "audio/AudioManager.h"

#include <string>
#include <cstdint>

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
            Color4B(20, 28, 41, 255)
        );
        addChild(background);

        // 2. 标题
        auto title = Label::createWithSystemFont(
            "JOIN ROOM", "Arial", 48
        );
        title->setColor(Color3B(231, 213, 173));
        title->setPosition(
            cx, origin.y + size.height - 65
        );
        addChild(title);

        // 3. 提示文字
        auto hint = Label::createWithSystemFont(
            "Enter the host's IP address and port",
            "Arial", 22
        );
        hint->setColor(Color3B(180, 190, 205));
        hint->setPosition(
            cx, origin.y + size.height - 125
        );
        addChild(hint);

        // 4. 创建输入框的辅助函数
        auto createInput =
            [this, cx](
                const std::string& labelText,
                const std::string& placeholder,
                float y
                ) -> ui::EditBox*
            {
                auto label = Label::createWithSystemFont(
                    labelText, "Arial", 26
                );

                label->setAnchorPoint(Vec2(1.0f, 0.5f));
                label->setPosition(cx - 210, y);
                addChild(label);

                // 使用纯色背景，不依赖额外图片资源
                auto inputBackground =
                    ui::Scale9Sprite::create();

                auto input = ui::EditBox::create(
                    Size(420, 55),
                    inputBackground
                );

                auto panel = LayerColor::create(
                    Color4B(38, 51, 69, 255),
                    420,
                    55
                );

                panel->setPosition(cx - 180, y - 27.5f);
                addChild(panel);

                input->setPosition(Vec2(cx + 30, y));
                input->setFontName("Arial");
                input->setFontSize(24);
                input->setFontColor(Color3B::WHITE);

                input->setPlaceholderFontName("Arial");
                input->setPlaceholderFontSize(22);
                input->setPlaceholderFontColor(
                    Color3B(160, 170, 185)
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

                addChild(input);

                return input;
            };

        // 5. IP 地址输入框
        ip_input_ = createInput(
            "Host IP",
            "127.0.0.1",
            origin.y + size.height * 0.70f
        );

        ip_input_->setText("127.0.0.1");
        ip_input_->setMaxLength(15);

        // 6. 端口输入框
        port_input_ = createInput(
            "Port",
            "Enter host port",
            origin.y + size.height * 0.56f
        );

        port_input_->setMaxLength(5);

        port_input_->setInputMode(
            ui::EditBox::InputMode::NUMERIC
        );

        // 7. 昵称输入框
        nickname_input_ = createInput(
            "Nickname",
            "Guest",
            origin.y + size.height * 0.42f
        );

        nickname_input_->setText("Guest");
        nickname_input_->setMaxLength(20);

        // 8. 状态提示
        status_label_ = Label::createWithSystemFont(
            "Ready to connect", "Arial", 20
        );

        status_label_->setColor(
            Color3B(180, 190, 205)
        );

        status_label_->setPosition(
            cx, origin.y + size.height * 0.30f
        );

        addChild(status_label_);

        // 9. 加入房间按钮
        auto joinItem = MakeImageButton(
            "images/lobby/btn_join_room.png",
            [this](Ref*) { OnJoin(); }
        );

        // 10. 返回按钮
        auto backItem = MakeImageButton(
            "images/common/btn_back.png",
            [this](Ref*) { OnBack(); }
        );

        auto menu = Menu::create(
            joinItem,
            backItem,
            nullptr
        );

        menu->alignItemsVerticallyWithPadding(25);

        menu->setPosition(
            cx, origin.y + size.height * 0.15f
        );

        addChild(menu);

        // 每帧处理网络消息
        scheduleUpdate();

        return true;
    }

    void JoinScene::OnJoin()
    {
        // 防止重复提交连接请求
        if (joining_) {
            return;
        }

        const std::string ip =
            ip_input_->getText();

        const std::string portText =
            port_input_->getText();

        const std::string nickname =
            nickname_input_->getText();

        // 1. 检查 IP
        if (ip.empty()) {
            status_label_->setString(
                "Please enter the host IP."
            );
            return;
        }

        // 2. 检查端口
        if (portText.empty() ||
            portText.size() > 5 ||
            portText.find_first_not_of(
                "0123456789"
            ) != std::string::npos) {

            status_label_->setString(
                "Please enter a valid port."
            );
            return;
        }

        const int port = std::stoi(portText);

        if (port < 1 || port > 65535) {
            status_label_->setString(
                "Port must be between 1 and 65535."
            );
            return;
        }

        // 3. 检查昵称
        if (nickname.empty() ||
            nickname.find_first_not_of(
                " \t\r\n"
            ) == std::string::npos) {

            status_label_->setString(
                "Please enter your nickname."
            );
            return;
        }

        // 4. 调用真实网络接口
        auto& manager = GameContext::Get().room();

        std::string error;

        if (!manager.JoinRoom(
            ip,
            static_cast<uint16_t>(port),
            nickname,
            &error
        )) {
            status_label_->setString(
                "Connection failed: " + error
            );
            return;
        }

        // TCP 已连接，等待房主确认加入
        joining_ = true;

        status_label_->setString(
            "Connected. Waiting for room information..."
        );
    }

    void JoinScene::OnBack()
    {
        GameContext::Get().room().CloseRoom();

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

        // 处理收到的网络消息
        manager.Tick();

        // 检查连接是否断开
        if (!manager.IsConnected()) {

            std::string error =
                manager.LastError();

            manager.CloseRoom();

            joining_ = false;

            status_label_->setString(
                error.empty()
                ? "Connection lost."
                : error
            );

            return;
        }

        // 检查房主是否拒绝加入
        if (!manager.LastError().empty()) {

            const std::string error =
                manager.LastError();

            manager.CloseRoom();

            joining_ = false;

            status_label_->setString(error);

            return;
        }

        // 收到房间信息，并确认本地玩家已加入
        for (const auto& player :
            manager.room().players) {

            if (player.id == manager.LocalPlayer()
                && player.connected) {

                joining_ = false;

                SceneManager::Get().GoTo(
                    SceneId::kLobby
                );

                return;
            }
        }
    }

} // namespace ccg