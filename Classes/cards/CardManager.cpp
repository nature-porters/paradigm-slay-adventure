
#include "CardManager.h"
#include "Card.h"
#include "CardEffect.h"

#include "battle/Player.h"
#include "battle/GameState.h"
#include "cards/DeckManager.h"
#include "cards/Character.h"

#include <algorithm>
#include "cards/CardFactory.h"

#include <fstream>
#include <set>
#include <exception>

#include <nlohmann_json/json.hpp>

namespace ccg {


    // 从 JSON 文件加载所有卡牌定义
    bool CardManager::LoadFromJson(
        const std::string& path,
        std::string* error
    ) {
    if (error != nullptr) {
        error->clear();
    }

    // 打开 JSON 文件
    std::ifstream file(path);

    if (!file.is_open()) {
        if (error != nullptr) {
            *error = "无法打开卡牌文件：" + path;
        }
        return false;
    }

    using json = nlohmann::json;

    try {
        json data;
        file >> data;

        // 最外层必须是数组
        if (!data.is_array()) {
            if (error != nullptr) {
                *error = path + "：最外层必须是 JSON 数组";
            }
            return false;
        }

        // 暂存新卡牌，全部成功后再替换原有数据
        std::map<CardDefId, std::unique_ptr<Card>> new_prototypes;

        for (std::size_t i = 0; i < data.size(); ++i) {
            const json& item = data[i];

            if (!item.is_object()) {
                if (error != nullptr) {
                    *error = path + "：第 " + std::to_string(i + 1)
                        + " 张卡牌不是 JSON 对象";
                }
                return false;
            }

            CardDef def;

            // 读取基本信息
            def.id = item.at("id").get<std::string>();
            def.name = item.at("name").get<std::string>();
            def.text = item.at("text").get<std::string>();
            def.cost = item.at("cost").get<int>();

            // exhaust 和 unplayable 是可选字段
            def.exhaust = item.value("exhaust", false);
            def.unplayable = item.value("unplayable", false);

            // rarity 是可选字段，缺省 common
            def.rarity = ParseRarity(item.value("rarity", "common"));

            // 检查基本信息
            if (def.id.empty() || def.name.empty() || def.cost < 0) {
                if (error != nullptr) {
                    *error = path + "：第 " + std::to_string(i + 1)
                        + " 张卡牌的基本信息不合法";
                }
                return false;
            }

            // 解析卡牌类型
            const std::string type =
                item.at("type").get<std::string>();

            if (type == "attack") {
                def.type = CardType::kAttack;
            }
            else if (type == "skill") {
                def.type = CardType::kSkill;
            }
            else if (type == "power") {
                def.type = CardType::kPower;
            }
            else if (type == "status") {
                def.type = CardType::kStatus;
            }
            else if (type == "curse") {
                def.type = CardType::kCurse;
            }
            else {
                if (error != nullptr) {
                    *error = path + "：卡牌 " + def.id
                        + " 的类型不合法：" + type;
                }
                return false;
            }

            // 解析目标类型
            const std::string target =
                item.at("target").get<std::string>();

            if (target == "none") {
                def.target = TargetType::kNone;
            }
            else if (target == "self") {
                def.target = TargetType::kSelf;
            }
            else if (target == "single_enemy") {
                def.target = TargetType::kSingleEnemy;
            }
            else if (target == "all_enemies") {
                def.target = TargetType::kAllEnemies;
            }
            else if (target == "single_ally") {
                def.target = TargetType::kSingleAlly;
            }
            else if (target == "all_allies") {
                def.target = TargetType::kAllAllies;
            }
            else {
                if (error != nullptr) {
                    *error = path + "：卡牌 " + def.id
                        + " 的目标类型不合法：" + target;
                }
                return false;
            }

            // 解析效果列表
            const json& effects = item.at("effects");

            if (!effects.is_array()) {
                if (error != nullptr) {
                    *error = path + "：卡牌 " + def.id
                        + " 的 effects 必须是数组";
                }
                return false;
            }

            for (const auto& effect_json : effects) {
                EffectDef effect;

                effect.kind =
                    effect_json.at("kind").get<std::string>();

                effect.amount =
                    effect_json.value("amount", 0);

                effect.times =
                    effect_json.value("times", 1);

                effect.target =
                    effect_json.value("target", std::string());

                effect.status =
                    effect_json.value("status", std::string());

                effect.stacks =
                    effect_json.value("stacks", 0);

                effect.per_stack =
                    effect_json.value("per_stack", 0);

                def.effects.push_back(std::move(effect));
            }

            // 检查卡牌 ID 是否重复
            if (new_prototypes.find(def.id) != new_prototypes.end()) {
                if (error != nullptr) {
                    *error = path + "：卡牌 ID 重复：" + def.id;
                }
                return false;
            }

            // 使用 CardFactory 创建卡牌
            auto card = CardFactory::CreateCard(def);

            if (card == nullptr) {
                if (error != nullptr) {
                    *error = path + "：卡牌 " + def.id
                        + " 创建失败，可能包含不支持的效果";
                }
                return false;
            }

            new_prototypes.emplace(def.id, std::move(card));
        }

        // 全部成功后替换原有卡牌库
        prototypes_ = std::move(new_prototypes);

        return true;
    }
    catch (const std::exception& e) {
        if (error != nullptr) {
            *error = path + "：JSON 读取失败，原因：" + e.what();
        }
        return false;
    }
}

    // 根据卡牌定义 ID 查找卡牌原型
    const Card* CardManager::GetPrototype(const CardDefId& id) const {
        auto it = prototypes_.find(id);

        if (it == prototypes_.end()) {
            return nullptr;
        }

        return it->second.get();
    }

    // 根据卡牌定义 ID 创建一张新的卡牌
    std::unique_ptr<Card> CardManager::Create(const CardDefId& id) const {
        const Card* prototype = GetPrototype(id);

        // 找不到对应的卡牌定义
        if (prototype == nullptr) {
            return nullptr;
        }

        // 深拷贝原型，得到独立的卡牌对象
        return prototype->Clone();
    }

    RejectReason CardManager::ValidatePlay(
        const Player& player,
        int card_instance_id,
        const CardTarget& target,
        const GameState& state
    ) const {

        // ---------------------------------------------------------
        // 1. 检查战斗是否已经结束
        // ---------------------------------------------------------
        if (state.result != BattleResult::kNone ||
            state.phase == Phase::kBattleEnd) {
            return RejectReason::kBattleOver;
        }

        // ---------------------------------------------------------
        // 2. 检查是否轮到当前玩家行动
        // ---------------------------------------------------------
        if (state.phase != Phase::kPlayerTurn ||
            state.active_player != player.id()) {
            return RejectReason::kNotYourTurn;
        }

        // ---------------------------------------------------------
        // 3. 检查卡牌是否在自己的手牌中
        // ---------------------------------------------------------
        if (card_instance_id == kNoCard || player.deck() == nullptr) {
            return RejectReason::kCardNotInHand;
        }

        CardInstance instance;

        // 在自己的手牌中查找卡牌实例
        if (!player.deck()->FindInHand(card_instance_id, &instance)) {

            // 自己没有这张牌，再检查是否在队友手中
            for (const auto& teammate : state.players) {

                if (teammate.player_id == player.id()) {
                    continue;
                }

                for (const auto& card : teammate.hand) {
                    if (card.instance_id == card_instance_id) {
                        return RejectReason::kNotYourCard;
                    }
                }
            }

            return RejectReason::kCardNotInHand;
        }

        // 根据卡牌定义 ID 查找卡牌原型
        const Card* card = GetPrototype(instance.def_id);

        if (card == nullptr) {
            return RejectReason::kUnknownCard;
        }

        // ---------------------------------------------------------
        // 4. 检查能量是否足够
        // ---------------------------------------------------------
        // 实际费用 = 基础费用 + 当前卡牌实例的费用变化
        // 费用最低为 0
        const int actual_cost = std::max(
            0, card->cost() + instance.cost_delta
        );

        if (player.energy() < actual_cost) {
            return RejectReason::kNotEnoughEnergy;
        }

        // ---------------------------------------------------------
        // 5. 检查目标是否合法
        // ---------------------------------------------------------
        const TargetType target_type = card->target_type();

        // 检查指定玩家是否存在且存活
        auto is_alive_player = [&](int player_id) -> bool {
            for (const auto& p : state.players) {
                if (p.player_id == player_id) {
                    return p.alive;
                }
            }
            return false;
            };

        // 检查指定敌人是否存在且存活
        auto is_alive_enemy = [&](int enemy_id) -> bool {
            for (const auto& e : state.enemies) {
                if (e.enemy_id == enemy_id) {
                    return e.hp > 0;
                }
            }
            return false;
            };

        bool valid_target = false;

        switch (target_type) {

        case TargetType::kNone:
            // 无目标牌：两个目标编号都必须为空
            valid_target =
                target.enemy_id == kNoEnemy &&
                target.player_id == kNoPlayer;
            break;

        case TargetType::kSelf:
            // 以自己为目标
            valid_target =
                target.enemy_id == kNoEnemy &&
                target.player_id == player.id() &&
                is_alive_player(target.player_id);
            break;

        case TargetType::kSingleEnemy:
            // 指定一个存活的敌人
            valid_target =
                target.player_id == kNoPlayer &&
                target.enemy_id != kNoEnemy &&
                is_alive_enemy(target.enemy_id);
            break;

        case TargetType::kAllEnemies:
            // 全体敌人：不需要指定具体敌人
            valid_target =
                target.enemy_id == kNoEnemy &&
                target.player_id == kNoPlayer;
            break;

        case TargetType::kSingleAlly:
            // 指定一个存活的队友（包括自己）
            valid_target =
                target.enemy_id == kNoEnemy &&
                target.player_id != kNoPlayer &&
                is_alive_player(target.player_id);
            break;

        case TargetType::kAllAllies:
            // 全体队友：不需要指定具体玩家
            valid_target =
                target.enemy_id == kNoEnemy &&
                target.player_id == kNoPlayer;
            break;

        default:
            valid_target = false;
            break;
        }

        if (!valid_target) {
            return RejectReason::kInvalidTarget;
        }

        // ---------------------------------------------------------
        // 6. 检查卡牌是否可以打出
        // ---------------------------------------------------------
        if (card->unplayable() ||
            card->type() == CardType::kStatus ||
            card->type() == CardType::kCurse) {
            return RejectReason::kCardUnplayable;
        }

        // 所有检查通过
        return RejectReason::kNone;
    }


    // 获取卡牌库中所有卡牌的定义 ID
    std::vector<CardDefId> CardManager::AllCardIds() const {
        std::vector<CardDefId> ids;

        // 遍历卡牌原型表，收集所有卡牌 ID
        for (const auto& pair : prototypes_) {
            ids.push_back(pair.first);
        }

        return ids;
    }

    void CardManager::SetCharacterDatabase(const CharacterDatabase* database) {
        character_db_ = database;
    }

    std::vector<CardDefId> CardManager::CardsForCharacter(
        const CharacterId& id
    ) const {
        // 尚未设置角色数据库，返回空列表
        if (character_db_ == nullptr) {
            return {};
        }

        // 根据角色 ID 查找角色定义
        const CharacterDef* character = character_db_->Get(id);

        // 没有找到对应角色
        if (character == nullptr) {
            return {};
        }

        // 返回该角色可以使用的卡牌 ID 列表
        return character->card_pool;
    }

    bool CardManager::ValidateCharacterCards(
        const CharacterId& id,
        std::string* error
    ) const {
        if (error != nullptr) {
            error->clear();
        }

        // 必须先设置角色数据库
        if (character_db_ == nullptr) {
            if (error) {
                *error = "尚未设置 CharacterDatabase";
            }
            return false;
        }

        // 查找角色
        const CharacterDef* character = character_db_->Get(id);

        if (character == nullptr) {
            if (error) {
                *error = "找不到角色：" + id;
            }
            return false;
        }

        // 检查初始牌组中的卡牌
        for (const auto& card_id : character->starting_deck) {
            if (GetPrototype(card_id) == nullptr) {
                if (error) {
                    *error = "角色 " + character->name
                        + " 的初始牌组引用了不存在的卡牌："
                        + card_id;
                }
                return false;
            }
        }

        // 检查角色卡牌池中的卡牌
        for (const auto& card_id : character->card_pool) {
            if (GetPrototype(card_id) == nullptr) {
                if (error) {
                    *error = "角色 " + character->name
                        + " 的卡牌池引用了不存在的卡牌："
                        + card_id;
                }
                return false;
            }
        }

        return true;
    }

} // namespace ccg
