// =============================================================================
// 文件：Classes/cards/CardManager.h
// 模块：cards（卡池与出牌校验）
// 所有者：B
// 消费者：A 的 BattleManager、C 的奖励系统、D 的界面
//
// 两个职责：
//   1. 卡池：启动时从 cards.json 加载所有定义，之后只读；
//   2. 校验：出牌前检查"这张牌现在能不能打"。
//
// 为什么校验放在这里而不是 BattleManager：
//   校验需要知道卡牌定义（费用、目标类型、是否可打出），这些只有 B 知道。
//   A 只负责"按顺序调用校验、然后结算"，不关心具体规则。
//
// 校验只读：不扣能量、不移牌、不发事件。真正扣费在 BattleManager。
// =============================================================================
#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "cards/Card.h"
#include "cards/CardEffect.h"
#include "common/Types.h"

namespace ccg {

    class Player;             // 校验时读能量/手牌，前向声明即可
    struct GameState;         // 校验时读当前阶段/行动者
    class CharacterDatabase;  // 角色数据库，使用前向声明即可

    class CardManager {
    public:
        CardManager() = default;
        ~CardManager() = default;

        // 从 JSON 加载全部卡牌定义。
        // 失败时 error 写清"文件 + 第几条 + 原因"。
        bool LoadFromJson(const std::string& path, std::string* error);

        // 按定义 id 查原型。查不到返回 nullptr（不要返回默认对象，
        // 否则配错 id 会静默变成一张无效果的牌）。
        const Card* GetPrototype(const CardDefId& id) const;

        // 按定义 id 创建一张新卡（拷贝原型）。用于构建牌堆。
        std::unique_ptr<Card> Create(const CardDefId& id) const;

        // 出牌校验。返回 kNone 表示可以打。
        //
        // 检查顺序（与 BattleManager 一致，不能乱）：
        //   1. 战斗是否结束
        //   2. 是否当前玩家
        //   3. 牌是否在自己手里
        //   4. 能量是否足够
        //   5. 目标是否合法（类型、是否存活）
        //   6. 是否是可打出的牌（状态/诅咒不行）
        //
        // 注意：seq 的校验在联机层做（D 的 RoomManager），不在这里。
        RejectReason ValidatePlay(const Player& player, int card_instance_id,
            const CardTarget& target,
            const GameState& state) const;

        // 某角色可获得的卡池（战后三选一用）。
        // 实现：读 characters.json 里的 card_pool 字段。
        std::vector<CardDefId> CardsForCharacter(const CharacterId& id) const;

        // 设置角色数据库
        void SetCharacterDatabase(const CharacterDatabase* database);

        // 检查角色初始牌组和卡牌池中的卡牌是否都存在
        bool ValidateCharacterCards(const CharacterId& id,
            std::string* error) const;

        // 全部卡牌 id，调试/校验用。
        std::vector<CardDefId> AllCardIds() const;

    private:
        // 用 unique_ptr 存原型：Card 是多态类型，不能按值存进 map。
        std::map<CardDefId, std::unique_ptr<Card>> prototypes_;

        // 角色数据库，由外部初始化并传入
        const CharacterDatabase* character_db_ = nullptr;
    };

}  // namespace ccg