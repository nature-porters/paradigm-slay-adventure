
// =============================================================================
// 文件：Classes/cards/Character.cpp
// 模块：cards（角色定义）
// 功能：读取 characters.json，管理角色定义
// =============================================================================

#include "Character.h"

#include <fstream>
#include <set>
#include <exception>

#include <nlohmann_json/json.hpp>

namespace ccg {

    using json = nlohmann::json;

    // -----------------------------------------------------------------------------
    // 从 JSON 文件加载所有角色
    // -----------------------------------------------------------------------------
    bool CharacterDatabase::LoadFromJson(
        const std::string& path,
        std::string* error
    ) {
        // 清空错误信息
        if (error != nullptr) {
            error->clear();
        }

        // 打开 JSON 文件
        std::ifstream file(path);

        if (!file.is_open()) {
            if (error != nullptr) {
                *error = "无法打开角色文件：" + path;
            }
            return false;
        }

        try {
            // 解析 JSON
            json data;
            file >> data;

            // 最外层必须是数组
            if (!data.is_array()) {
                if (error != nullptr) {
                    *error = path + "：最外层必须是 JSON 数组";
                }
                return false;
            }

            // 暂存解析结果，全部成功后再替换原数据
            std::vector<CharacterDef> new_characters;

            // 用于检查角色 ID 是否重复
            std::set<CharacterId> used_ids;

            // 逐个读取角色
            for (std::size_t i = 0; i < data.size(); ++i) {
                const json& item = data[i];

                // 每一项必须是对象
                if (!item.is_object()) {
                    if (error != nullptr) {
                        *error = path + "：第 " + std::to_string(i + 1)
                            + " 个角色不是 JSON 对象";
                    }
                    return false;
                }

                CharacterDef character;

                // 读取各个字段
                character.id = item.at("id").get<std::string>();
                character.name = item.at("name").get<std::string>();
                character.mechanic_text =
                    item.at("mechanic_text").get<std::string>();

                // 立绘：显式写了就用写的，没写按 id 拼默认路径
                character.portrait = item.value(
                    "portrait", "characters/portrait_" + character.id + ".png");

                character.max_hp = item.at("max_hp").get<int>();
                character.max_energy = item.at("max_energy").get<int>();

                character.retain_block =
                    item.at("retain_block").get<bool>();

                character.starting_deck =
                    item.at("starting_deck").get<std::vector<CardDefId>>();

                character.starting_relics =
                    item.at("starting_relics").get<std::vector<RelicDefId>>();

                character.card_pool =
                    item.at("card_pool").get<std::vector<CardDefId>>();

                // 检查角色 ID 和名称
                if (character.id.empty() || character.name.empty()) {
                    if (error != nullptr) {
                        *error = path + "：第 " + std::to_string(i + 1)
                            + " 个角色的 ID 或名称不能为空";
                    }
                    return false;
                }

                // 检查角色 ID 是否重复
                if (!used_ids.insert(character.id).second) {
                    if (error != nullptr) {
                        *error = path + "：角色 ID 重复：" + character.id;
                    }
                    return false;
                }

                // 检查生命值和能量
                if (character.max_hp <= 0 || character.max_energy < 0) {
                    if (error != nullptr) {
                        *error = path + "：角色 " + character.id
                            + " 的生命值或能量设置不合法";
                    }
                    return false;
                }

                // 检查初始牌组数量
                if (character.starting_deck.size() != 10) {
                    if (error != nullptr) {
                        *error = path + "：角色 " + character.id
                            + " 的初始牌组必须恰好有 10 张牌";
                    }
                    return false;
                }

                // 保存当前角色
                new_characters.push_back(std::move(character));
            }

            // 全部读取成功后，替换数据库中的角色数据
            characters_ = std::move(new_characters);

            return true;
        }
        catch (const std::exception& e) {
            // JSON 解析失败、字段缺失或字段类型错误等情况
            if (error != nullptr) {
                *error = path + "：JSON 读取失败，原因：" + e.what();
            }
            return false;
        }
    }

    // -----------------------------------------------------------------------------
    // 根据角色 ID 查找角色
    // 查不到返回 nullptr
    // -----------------------------------------------------------------------------
    const CharacterDef* CharacterDatabase::Get(
        const CharacterId& id
    ) const {
        for (const auto& character : characters_) {
            if (character.id == id) {
                return &character;
            }
        }

        return nullptr;
    }

    // -----------------------------------------------------------------------------
    // 获取所有角色 ID
    // -----------------------------------------------------------------------------
    std::vector<CharacterId> CharacterDatabase::ids() const {
        std::vector<CharacterId> result;

        for (const auto& character : characters_) {
            result.push_back(character.id);
        }

        return result;
    }

} // namespace ccg
