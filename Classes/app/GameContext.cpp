#include "app/GameContext.h"

#include "cocos2d.h"

namespace ccg {

    namespace {

        // 存档放在可写目录（Windows 下是 %LOCALAPPDATA%\应用名\），
        // 和 exe 所在目录解耦，重装/清理构建目录都不会丢档。
        std::string RunSavePath() {
            auto* file_utils = cocos2d::FileUtils::getInstance();
            const std::string dir = file_utils->getWritablePath();
            if (!dir.empty()) {
                file_utils->createDirectory(dir);
            }
            return dir + "run_save.json";
        }

    }  // namespace

    GameContext::GameContext()
        : run_manager_(characters_)
    {
    }

    GameContext& GameContext::Get()
    {
        static GameContext instance;
        return instance;
    }

    bool GameContext::Initialize(std::string* error)
    {
        if (error != nullptr) {
            error->clear();
        }

        if (initialized_) {
            return true;
        }

        // 1. 加载角色数据库
        if (!characters_.LoadFromJson(
            "Resources/data/characters.json",
            error)) {
            return false;
        }

        if (characters_.ids().empty()) {
            if (error != nullptr) {
                *error = "角色数据库为空";
            }
            return false;
        }

        // 2. 加载卡牌数据库
        if (!cards_.LoadFromJson(
            "Resources/data/cards.json",
            error)) {
            return false;
        }

        // 3. 绑定角色数据库
        cards_.SetCharacterDatabase(&characters_);

        // 4. 检查角色对应的卡牌是否存在
        for (const auto& id : characters_.ids()) {
            if (!cards_.ValidateCharacterCards(id, error)) {
                return false;
            }
        }

        // 5. 加载遗物数据库
        if (!relics_.LoadFromJson(
            "Resources/data/relics.json",
            error)) {
            return false;
        }

        // 为联机房间管理器注入游戏数据库
        room_manager_.ConfigureBattle(
            &characters_,
            &cards_
        );

        initialized_ = true;
        return true;
    }

    bool GameContext::StartNewRun(
        const CharacterId& character,
        uint64_t seed,
        std::string* error,
        bool random_map)
    {
        if (!Initialize(error)) {
            return false;
        }

        return run_manager_.StartNewRun(
            character, seed, error, random_map
        );
    }

    bool GameContext::StartLocalBattle(
        std::string* error)
    {
        if (!Initialize(error)) {
            return false;
        }

        // 从当前冒险状态构造战斗配置
        BattleConfig config =
            run_manager_.MakeBattleConfig();

        // 检查玩家配置
        if (config.players.empty()) {
            if (error != nullptr) {
                *error = "战斗配置中没有玩家";
            }
            return false;
        }

        // 检查敌人配置
        if (config.enemies.empty()) {
            if (error != nullptr) {
                *error = "当前节点没有有效敌人";
            }
            return false;
        }

        // 检查敌人定义
        for (const auto& enemy : config.enemies) {
            if (enemy.def == nullptr) {
                if (error != nullptr) {
                    *error = "敌人定义不存在: "
                        + enemy.def_id;
                }
                return false;
            }
        }

        // 为玩家装备本局拥有的遗物
        for (const auto& player : config.players) {
            relics_.Attach(
                player.player_id,
                player.relics
            );
        }

        // 启动真实的单机战斗
        local_battle_.Start(
            config,
            &cards_,
            &relics_,
            nullptr,
            0
        );

        return true;
    }

    const CharacterDatabase&
        GameContext::characters() const
    {
        return characters_;
    }

    const CardManager&
        GameContext::cards() const
    {
        return cards_;
    }

    const RelicManager&
        GameContext::relics() const
    {
        return relics_;
    }

    RunManager& GameContext::run()
    {
        return run_manager_;
    }

    IBattleDriver& GameContext::battle()
    {
        return local_battle_;
    }

    bool GameContext::SaveRun()
    {
        if (!initialized_) {
            return false;
        }

        return run_manager_.Save(RunSavePath());
    }

    bool GameContext::LoadRun()
    {
        if (!Initialize(nullptr)) {
            return false;
        }

        return run_manager_.Load(RunSavePath());
    }

    RoomManager& GameContext::room()
    {
        return room_manager_;
    }
    bool GameContext::initialized() const
    {
        return initialized_;
    }

} // namespace ccg