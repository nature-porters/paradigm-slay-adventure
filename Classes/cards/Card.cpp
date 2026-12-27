// =============================================================================
// 文件：Classes/cards/Card.cpp
// 负责人：B
//
// Card 基类的实现：存数据、按顺序执行效果、生成描述。
// 具体卡牌（攻击/技能/能力）不需要重写这些，直接用。
// =============================================================================
#include "cards/Card.h"

#include <string>
#include <utility>

namespace ccg {

    Card::Card(std::string def_id, std::string name, CardType type, int cost,
        TargetType target, bool exhaust, bool unplayable,
        std::string description, Rarity rarity)
        : def_id_(std::move(def_id)),
        name_(std::move(name)),
        type_(type),
        cost_(cost),
        target_(target),
        exhaust_(exhaust),
        unplayable_(unplayable),
        description_(std::move(description)),
        rarity_(rarity) {
    }

    void Card::AddEffect(std::unique_ptr<CardEffect> effect) {
        if (effect) {
            effects_.push_back(std::move(effect));
        }
    }

    void Card::Apply(BattleContext& ctx, int owner_id,
        const CardTarget& target) const {
        // 按添加顺序执行。顺序会影响结果，所以 JSON 里 effects 的数组顺序不能乱。
        for (const auto& effect : effects_) {
            effect->Execute(ctx, owner_id, target);
        }
    }

    std::string Card::Describe() const {
        // 配置里写了描述就直接用；没写就用效果拼一个。
        if (!description_.empty()) {
            return description_;
        }
        std::string out;
        for (const auto& effect : effects_) {
            if (!out.empty()) {
                out += "，";
            }
            out += effect->Describe();
        }
        return out;
    }

    // 深拷贝当前卡牌
    std::unique_ptr<Card> Card::Clone() const {
        std::unique_ptr<Card> new_card;

        // 根据卡牌类型创建对应的子类
        switch (type_) {
        case CardType::kAttack:
            new_card = std::make_unique<AttackCard>(
                def_id_, name_, type_, cost_,
                target_, exhaust_, unplayable_, description_, rarity_);
            break;

        case CardType::kSkill:
            new_card = std::make_unique<SkillCard>(
                def_id_, name_, type_, cost_,
                target_, exhaust_, unplayable_, description_, rarity_);
            break;

        case CardType::kPower:
            new_card = std::make_unique<PowerCard>(
                def_id_, name_, type_, cost_,
                target_, exhaust_, unplayable_, description_, rarity_);
            break;

        case CardType::kStatus:
        case CardType::kCurse:
            new_card = std::make_unique<Card>(
                def_id_, name_, type_, cost_,
                target_, exhaust_, unplayable_, description_, rarity_);
            break;
        }

        // 逐个深拷贝效果
        for (const auto& effect : effects_) {
            new_card->AddEffect(effect->Clone());
        }

        return new_card;
    }

}  // namespace ccg
