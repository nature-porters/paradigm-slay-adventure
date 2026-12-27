
#include "cards/CardFactory.h"

namespace ccg {

    // ============================================================
    // 根据 EffectDef 创建具体的卡牌效果对象
    // ============================================================
    std::unique_ptr<CardEffect> CardFactory::CreateEffect(
        const EffectDef& def) {

        // 根据 kind 判断应该创建哪一种效果
        if (def.kind == "damage") {
            return std::make_unique<DamageEffect>(
                def.amount, def.times
            );
        }

        if (def.kind == "block") {
            return std::make_unique<BlockEffect>(
                def.amount
            );
        }

        if (def.kind == "apply_status") {
            // 目前只实现了中毒效果
            if (def.status == "poison") {
                return std::make_unique<PoisonEffect>(
                    def.stacks
                );
            }

            // 不支持的状态类型
            return nullptr;
        }

        if (def.kind == "draw") {
            return std::make_unique<DrawEffect>(
                def.amount
            );
        }

        if (def.kind == "gain_energy") {
            return std::make_unique<EnergyEffect>(
                def.amount
            );
        }

        if (def.kind == "heal") {
            return std::make_unique<HealEffect>(
                def.amount
            );
        }

        if (def.kind == "consume_status") {
            // 目前只支持消耗中毒层数
            if (def.status == "poison") {
                return std::make_unique<ConsumePoisonEffect>(
                    def.per_stack
                );
            }

            return nullptr;
        }

        // 遇到未知效果类型
        return nullptr;
    }


    // ============================================================
    // 根据 CardDef 创建完整的卡牌对象
    // ============================================================
    std::unique_ptr<Card> CardFactory::CreateCard(
        const CardDef& def) {

        std::unique_ptr<Card> card;

        // 1. 根据卡牌类型创建对应的卡牌对象
        switch (def.type) {

        case CardType::kAttack:
            card = std::make_unique<AttackCard>(
                def.id,
                def.name,
                def.type,
                def.cost,
                def.target,
                def.exhaust,
                def.unplayable,
                def.text,
                def.rarity
            );
            break;

        case CardType::kSkill:
            card = std::make_unique<SkillCard>(
                def.id,
                def.name,
                def.type,
                def.cost,
                def.target,
                def.exhaust,
                def.unplayable,
                def.text,
                def.rarity
            );
            break;

        case CardType::kPower:
            card = std::make_unique<PowerCard>(
                def.id,
                def.name,
                def.type,
                def.cost,
                def.target,
                def.exhaust,
                def.unplayable,
                def.text,
                def.rarity
            );
            break;

            // 状态牌和诅咒牌没有专门的子类，
            // 直接使用 Card 基类即可。
        case CardType::kStatus:
        case CardType::kCurse:
            card = std::make_unique<Card>(
                def.id,
                def.name,
                def.type,
                def.cost,
                def.target,
                def.exhaust,
                def.unplayable,
                def.text,
                def.rarity
            );
            break;

        default:
            // 未知卡牌类型
            return nullptr;
        }

        // 2. 根据配置逐个创建效果对象
        for (const auto& effect_def : def.effects) {

            std::unique_ptr<CardEffect> effect =
                CreateEffect(effect_def);

            // 只要有一个效果无法创建，
            // 整张卡牌就创建失败。
            if (effect == nullptr) {
                return nullptr;
            }

            // 将效果添加到卡牌中
            card->AddEffect(std::move(effect));
        }

        // 3. 返回创建完成的卡牌
        return card;
    }

}  // namespace ccg
