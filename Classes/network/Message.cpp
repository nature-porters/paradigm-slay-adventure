// =============================================================================
// 文件：Classes/network/Message.cpp
// 负责人：D
//
// 消息的序列化。这一版先做两件事：
//   1. 类型枚举 <-> 字符串（协议文档和日志要用）
//   2. 把 Message 拼成一行 JSON（ToJson）
// 解析（FromJson）需要 JSON 库，第二周接 nlohmann/json 后再写。
// =============================================================================
#include "network/Message.h"

#include <string>
#include <limits>
#include "nlohmann_json/json.hpp"

namespace ccg
{

  const char *Message::TypeName(MessageType type)
  {
    switch (type)
    {
    case MessageType::kCreateRoom:
      return "CREATE_ROOM";
    case MessageType::kJoinRoom:
      return "JOIN_ROOM";
    case MessageType::kRoomInfo:
      return "ROOM_INFO";
    case MessageType::kSelectCharacter:
      return "SELECT_CHARACTER";
    case MessageType::kReady:
      return "READY";
    case MessageType::kStartGame:
      return "START_GAME";
    case MessageType::kPlayCard:
      return "PLAY_CARD";
    case MessageType::kEndTurn:
      return "END_TURN";
    case MessageType::kGameState:
      return "GAME_STATE";
    case MessageType::kGameOver:
      return "GAME_OVER";
    case MessageType::kActionRejected:
      return "ACTION_REJECTED";
    case MessageType::kError:
      return "ERROR";
    case MessageType::kPing:
      return "PING";
    case MessageType::kPong:
      return "PONG";
    case MessageType::kBattleEvent:
        return "BATTLE_EVENT";
    case MessageType::kCoopRunState:
        return "COOP_RUN_STATE";
    case MessageType::kChooseReward:
        return "CHOOSE_REWARD";

    case MessageType::kSkipReward:
        return "SKIP_REWARD";
    }
    return "UNKNOWN";
  }

  bool Message::TypeFromName(const std::string &name, MessageType *out)
  {
    if (out == nullptr)
    {
      return false;
    }
    // 注意顺序要和 TypeName 一致，加新类型时两处都要改。
    static const struct
    {
      const char *name;
      MessageType type;
    } kTable[] = {
        {"CREATE_ROOM", MessageType::kCreateRoom},
        {"JOIN_ROOM", MessageType::kJoinRoom},
        {"ROOM_INFO", MessageType::kRoomInfo},
        {"SELECT_CHARACTER", MessageType::kSelectCharacter},
        {"READY", MessageType::kReady},
        {"START_GAME", MessageType::kStartGame},
        {"PLAY_CARD", MessageType::kPlayCard},
        {"END_TURN", MessageType::kEndTurn},
        {"GAME_STATE", MessageType::kGameState},
        {"GAME_OVER", MessageType::kGameOver},
        {"ACTION_REJECTED", MessageType::kActionRejected},
        {"ERROR", MessageType::kError},
        {"PING", MessageType::kPing},
        {"PONG", MessageType::kPong},
        {"BATTLE_EVENT", MessageType::kBattleEvent},
        {"COOP_RUN_STATE", MessageType::kCoopRunState},
        {"CHOOSE_REWARD", MessageType::kChooseReward},
        {"SKIP_REWARD", MessageType::kSkipReward},
    };
    for (const auto &item : kTable)
    {
      if (name == item.name)
      {
        *out = item.type;
        return true;
      }
    }
    return false;
  }

  std::string Message::ToJson() const
  {
    // 拼成：{"type":"PLAY_CARD","seq":3,"payload":{...}}
    std::string out = "{\"type\":\"";
    out += TypeName(type);
    out += "\",\"seq\":";
    out += std::to_string(seq);
    if (!payload.empty())
    {
      out += ",\"payload\":";
      out += payload;
    }
    out += "}";
    return out;
  }

  bool Message::FromJson(const std::string &text, Message *out,
                         std::string *error)
  {
    if (error != nullptr)
    {
      error->clear();
    }

    auto fail = [&](const std::string &reason)
    {
      if (error != nullptr)
      {
        *error = reason;
      }
      return false;
    };

    if (out == nullptr)
    {
      return fail("输出参数为空");
    }

    try
    {
      const auto json = nlohmann::json::parse(text);

      if (!json.is_object())
      {
        return fail("消息必须是 JSON 对象");
      }

      if (!json.contains("type") ||
          !json["type"].is_string())
      {
        return fail("type 字段缺失或类型错误");
      }

      Message msg;

      if (!TypeFromName(json["type"].get<std::string>(),
                        &msg.type))
      {
        return fail("未知消息类型");
      }

      if (!json.contains("seq") ||
          !json["seq"].is_number_integer())
      {
        return fail("seq 字段缺失或类型错误");
      }

      if (json["seq"] < 0 ||
          json["seq"] >
              std::numeric_limits<uint32_t>::max())
      {
        return fail("seq 超出有效范围");
      }

      msg.seq = json["seq"].get<uint32_t>();

      if (json.contains("payload"))
      {
        if (!json["payload"].is_object())
        {
          return fail("payload 必须是 JSON 对象");
        }

        msg.payload = json["payload"].dump();
      }
      else
      {
        msg.payload = "{}";
      }

      *out = msg;
      return true;
    }
    catch (const nlohmann::json::exception &e)
    {
      return fail(std::string("JSON 解析失败: ") +
                  e.what());
    }
  }

} // namespace ccg
