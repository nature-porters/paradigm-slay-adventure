
#include "cards/DeckManager.h"

#include <algorithm>
#include <utility>

#include "cards/Card.h"
#include "cards/CardManager.h"
#include "common/Rng.h"

namespace ccg {

    // 初始化牌堆
    void DeckManager::Init(const std::vector<CardDefId>& deck,
        CardManager& cards, Rng& rng) {
        // 1. 清空之前的牌堆
        draw_.clear();
        hand_.clear();
        discard_.clear();
        exhaust_.clear();

        // 2. 保存外部对象的地址（不负责释放）
        cards_ = &cards;
        rng_ = &rng;

        // 3. 重置实例编号
        next_instance_id_ = 1;

        // 4. 检查所有卡牌定义是否存在
        for (const auto& id : deck) {
            if (cards.GetPrototype(id) == nullptr) {
                // 有卡牌定义不存在，初始化失败
                draw_.clear();
                cards_ = nullptr;
                rng_ = nullptr;
                return;
            }
        }

        // 5. 根据卡牌定义创建具体实例
        for (const auto& id : deck) {
            CardInstance instance;

            instance.instance_id = next_instance_id_++;
            instance.def_id = id;
            instance.cost_delta = 0;

            draw_.push_back(instance);
        }

        // 6. 洗乱初始牌堆
        // 加权洗牌：稀有度越高的牌越倾向于排到抽牌堆后面（更难抽到）。
        draw_ = rng_->WeightedDraw(draw_, [this](const CardInstance& c) {
            const Card* card = cards_ != nullptr
                ? cards_->GetPrototype(c.def_id) : nullptr;
            const Rarity r = card != nullptr ? card->rarity() : Rarity::kCommon;
            return CardWeightByRarity(r);
        }, static_cast<int>(draw_.size()));
    }


    // 抽取指定数量的牌
    bool DeckManager::Draw(int count) {
        // 抽取数量小于等于 0，不需要操作
        if (count <= 0) {
            return true;
        }

        // 尚未初始化，无法抽牌
        if (cards_ == nullptr || rng_ == nullptr) {
            return false;
        }

        int drawn = 0;

        while (drawn < count) {
            // 1. 检查手牌上限
            if (static_cast<int>(hand_.size()) >= kHandLimit) {
                break;
            }

            // 2. 抽牌堆为空时，尝试将弃牌堆洗回抽牌堆
            if (draw_.empty()) {
                if (discard_.empty()) {
                    break;
                }

                ShuffleDiscardIntoDraw();
            }

            // 3. 如果仍然没有牌，停止抽取
            if (draw_.empty()) {
                break;
            }

            // 4. 取出抽牌堆顶部的牌（下标 0）
            hand_.push_back(draw_.front());

            // 5. 从抽牌堆中移除这张牌
            draw_.erase(draw_.begin());

            ++drawn;
        }

        // 抽取数量不足时返回 false
        return drawn == count;
    }


    // 回合结束，将所有手牌放入弃牌堆
    void DeckManager::DiscardHand() {
        discard_.insert(discard_.end(), hand_.begin(), hand_.end());

        hand_.clear();
    }


    // 将指定手牌放入弃牌堆
    bool DeckManager::Discard(int instance_id) {
        auto it = std::find_if(
            hand_.begin(), hand_.end(),
            [instance_id](const CardInstance& card) {
                return card.instance_id == instance_id;
            }
        );

        // 没找到这张牌
        if (it == hand_.end()) {
            return false;
        }

        // 移动到弃牌堆
        discard_.push_back(*it);

        // 从手牌中删除
        hand_.erase(it);

        return true;
    }


    // 将指定手牌放入消耗堆
    bool DeckManager::Exhaust(int instance_id) {
        auto it = std::find_if(
            hand_.begin(), hand_.end(),
            [instance_id](const CardInstance& card) {
                return card.instance_id == instance_id;
            }
        );

        if (it == hand_.end()) {
            return false;
        }

        exhaust_.push_back(*it);
        hand_.erase(it);

        return true;
    }


    // 从手牌中直接移除指定卡牌，不进入其他牌堆
    bool DeckManager::RemoveFromHand(int instance_id) {
        auto it = std::find_if(
            hand_.begin(), hand_.end(),
            [instance_id](const CardInstance& card) {
                return card.instance_id == instance_id;
            }
        );

        if (it == hand_.end()) {
            return false;
        }

        hand_.erase(it);

        return true;
    }


    // 在手牌中查找指定实例
    bool DeckManager::FindInHand(int instance_id,
        CardInstance* out) const {
        auto it = std::find_if(
            hand_.begin(), hand_.end(),
            [instance_id](const CardInstance& card) {
                return card.instance_id == instance_id;
            }
        );

        if (it == hand_.end()) {
            return false;
        }

        // 如果调用方提供了输出指针，就复制卡牌实例
        if (out != nullptr) {
            *out = *it;
        }

        return true;
    }


    // 将弃牌堆洗回抽牌堆
    void DeckManager::ShuffleDiscardIntoDraw() {
        // 没有弃牌时，不需要洗牌
        if (discard_.empty()) {
            return;
        }

        // 没有随机数生成器，无法执行洗牌
        if (rng_ == nullptr) {
            return;
        }

        // 将弃牌堆中的所有牌移动到抽牌堆
        draw_.insert(draw_.end(), discard_.begin(), discard_.end());

        // 清空弃牌堆
        discard_.clear();

        // 使用外部随机数生成器洗牌
        // 加权洗牌：稀有度越高的牌越倾向于排到抽牌堆后面（更难抽到）。
        draw_ = rng_->WeightedDraw(draw_, [this](const CardInstance& c) {
            const Card* card = cards_ != nullptr
                ? cards_->GetPrototype(c.def_id) : nullptr;
            const Rarity r = card != nullptr ? card->rarity() : Rarity::kCommon;
            return CardWeightByRarity(r);
        }, static_cast<int>(draw_.size()));
    }

}  // namespace ccg
