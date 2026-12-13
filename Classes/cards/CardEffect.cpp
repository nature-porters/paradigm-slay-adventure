// =============================================================================
// 文件：Classes/cards/CardEffect.cpp
// 负责人：B
//
// 7 种卡牌效果的实现。
//
// 核心规则：效果不能直接改 Player/Enemy，只能调用 BattleContext 的方法。
// 这样伤害公式只有一份（在 DamageCalc.h 里），不会每张卡各写一遍。
// =============================================================================
#include "cards/CardEffect.h"
#include <memory>
#include <string>

namespace ccg {

    // ---------------------------------------------------------------------------
    // 直接伤害
    // ---------------------------------------------------------------------------
    void DamageEffect::Execute(BattleContext& ctx, int owner_id,
        const CardTarget& target) const {
        // target.enemy_id 为 -1 时由 BattleManager 校验阶段拦下，这里不重复判断。
        ctx.DealDamageToEnemy(owner_id, target.enemy_id, amount_, times_);
    }

    std::string DamageEffect::Describe() const {
        std::string out = "造成 " + std::to_string(amount_) + " 点伤害";
        if (times_ > 1) {
            out += " ×" + std::to_string(times_) + " 段";
        }
        return out;
    }

    // ---------------------------------------------------------------------------
    // 护盾
    // ---------------------------------------------------------------------------
    void BlockEffect::Execute(BattleContext& ctx, int owner_id,
        const CardTarget& target) const {
        (void)target;  // 护盾永远加给自己，不需要目标
        ctx.GainBlock(owner_id, amount_);
    }

    std::string BlockEffect::Describe() const {
        return "获得 " + std::to_string(amount_) + " 点护盾";
    }

    // ---------------------------------------------------------------------------
    // 中毒
    // ---------------------------------------------------------------------------
    void PoisonEffect::Execute(BattleContext& ctx, int owner_id,
        const CardTarget& target) const {
        (void)owner_id;  // 中毒不关心谁施加的，只关心层数
        ctx.ApplyStatusToEnemy(target.enemy_id, "poison", stacks_);
    }

    std::string PoisonEffect::Describe() const {
        return "施加 " + std::to_string(stacks_) + " 层中毒";
    }

    // ---------------------------------------------------------------------------
    // 抽牌
    // ---------------------------------------------------------------------------
    void DrawEffect::Execute(BattleContext& ctx, int owner_id,
        const CardTarget& target) const {
        (void)target;
        ctx.DrawCards(owner_id, count_);
    }

    std::string DrawEffect::Describe() const {
        return "抽 " + std::to_string(count_) + " 张牌";
    }

    // ---------------------------------------------------------------------------
    // 能量
    // ---------------------------------------------------------------------------
    void EnergyEffect::Execute(BattleContext& ctx, int owner_id,
        const CardTarget& target) const {
        (void)target;
        ctx.GainEnergy(owner_id, amount_);
    }

    std::string EnergyEffect::Describe() const {
        return "获得 " + std::to_string(amount_) + " 点能量";
    }

    // ---------------------------------------------------------------------------
    // 治疗
    // ---------------------------------------------------------------------------
    void HealEffect::Execute(BattleContext& ctx, int owner_id,
        const CardTarget& target) const {
        (void)owner_id;
        // 治疗的目标是玩家；如果没指定就默认自己
        const int who = (target.player_id == kNoPlayer) ? owner_id : target.player_id;
        ctx.HealPlayer(who, amount_);
    }

    std::string HealEffect::Describe() const {
        return "回复 " + std::to_string(amount_) + " 点生命";
    }

    // ---------------------------------------------------------------------------
    // 引爆：消耗目标全部中毒层数，每层造成 per_stack 伤害
    //
    // 这是毒刃的专属机制，也是验收项 R1 要演示的东西。
    // 顺序很重要：先取层数（此时毒已经被清掉），再按层数结算伤害。
    // ---------------------------------------------------------------------------
    void ConsumePoisonEffect::Execute(BattleContext& ctx, int owner_id,
        const CardTarget& target) const {
        const int stacks = ctx.ConsumeStatusFromEnemy(target.enemy_id, "poison");
        if (stacks > 0) {
            ctx.DealDamageToEnemy(owner_id, target.enemy_id, stacks * per_stack_, 1);
        }
    }

    std::string ConsumePoisonEffect::Describe() const {
        return "消耗目标全部中毒，每层造成 " + std::to_string(per_stack_) + " 点伤害";
    }

    // 深拷贝各种卡牌效果

    std::unique_ptr<CardEffect> DamageEffect::Clone() const {
        return std::make_unique<DamageEffect>(amount_, times_);
    }

    std::unique_ptr<CardEffect> BlockEffect::Clone() const {
        return std::make_unique<BlockEffect>(amount_);
    }

    std::unique_ptr<CardEffect> PoisonEffect::Clone() const {
        return std::make_unique<PoisonEffect>(stacks_);
    }

    std::unique_ptr<CardEffect> DrawEffect::Clone() const {
        return std::make_unique<DrawEffect>(count_);
    }

    std::unique_ptr<CardEffect> EnergyEffect::Clone() const {
        return std::make_unique<EnergyEffect>(amount_);
    }

    std::unique_ptr<CardEffect> HealEffect::Clone() const {
        return std::make_unique<HealEffect>(amount_);
    }

    std::unique_ptr<CardEffect> ConsumePoisonEffect::Clone() const {
        return std::make_unique<ConsumePoisonEffect>(per_stack_);
    }

}  // namespace ccg
