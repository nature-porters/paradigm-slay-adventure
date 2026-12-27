#pragma once

#include <string>
#include <cstdint>

#include "cards/Character.h"
#include "cards/CardManager.h"
#include "adventure/RunManager.h"
#include "adventure/RelicManager.h"
#include "battle/LocalBattleDriver.h"
#include "network/RoomManager.h"

namespace ccg {

    class GameContext {
    public:
        static GameContext& Get();

        // 初始化游戏数据库
        bool Initialize(std::string* error);

        // 开始一局新的单机冒险
        // random_map = true 时使用随机生成的地图。
        bool StartNewRun(
            const CharacterId& character,
            uint64_t seed,
            std::string* error,
            bool random_map = false
        );

        // 开始当前地图节点的战斗
        bool StartLocalBattle(std::string* error);

        // 获取角色数据库
        const CharacterDatabase& characters() const;

        // 获取卡牌数据库
        const CardManager& cards() const;

        // 获取遗物数据库（按 id 查 RelicDef 的名称/描述，UI 展示用）
        const RelicManager& relics() const;

        // 获取当前冒险管理器
        RunManager& run();

        // 获取单机战斗驱动
        IBattleDriver& battle();

        // 单机存档：写到可写目录下的 run_save.json，主菜单“继续”读取。
        bool SaveRun();
        bool LoadRun();

        // 获取联机房间管理器
        RoomManager& room();
        bool initialized() const;

        GameContext(const GameContext&) = delete;
        GameContext& operator=(const GameContext&) = delete;

    private:
        GameContext();

        CharacterDatabase characters_;
        CardManager cards_;
        RunManager run_manager_;
        RelicManager relics_;
        LocalBattleDriver local_battle_;
        RoomManager room_manager_;

        bool initialized_ = false;
    };

} // namespace ccg