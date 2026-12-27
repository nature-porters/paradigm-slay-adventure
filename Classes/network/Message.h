// =============================================================================
// 文件：Classes/network/Message.h
// 模块：network（消息定义）
// 所有者：D
// 消费者：D 的 Protocol / NetworkManager / RoomManager
//
// 一条消息 = 类型 + 序号 + 一段 JSON。
//
// 为什么 payload 用字符串而不是 union/variant：
//   1. 各消息字段差异大，硬塞进一个结构体会有一堆用不上的字段；
//   2. 序列化/反序列化只需要一处，加字段不用改结构体；
//   3. 出问题时抓包直接看到 JSON，联调快。
//
// 约定：payload 的字段名统一小写下划线，和 docs/01-接口契约.md 一致。
// =============================================================================
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "common/Types.h"

namespace ccg {

// 消息类型。名字和协议文档一一对应。
enum class MessageType {
  kCreateRoom,       // C->S 创建房间 {nickname}
  kJoinRoom,         // C->S 加入房间 {nickname}
  kRoomInfo,         // S->C 房间信息
  kSelectCharacter,  // C->S 选择角色 {character}
  kReady,            // C->S 准备/取消 {ready}
  kStartGame,        // C->S 开始游戏（仅房主）
  kPlayCard,         // C->S 出牌请求
  kEndTurn,          // C->S 结束回合 {player_id, seq}
  kGameState,        // S->C 权威状态
  kGameOver,         // S->C 战斗结果 {result}
  kActionRejected,   // S->C 操作被拒 {reason, message, seq}
  kError,            // S->C 错误 {message}
  kPing,             // 双向心跳
  kPong,             // 双向心跳回应
  kBattleEvent,      // S->C 权威战斗事件，用于动画和音效同步
  kCoopRunState,     // S->C 双人冒险完整状态快照
  kChooseReward,     // C->S 选择战后奖励卡牌
  kSkipReward,       // C->S 跳过战后奖励
};

// 大厅里显示的一名玩家。
struct RoomPlayer {
  int id = -1;
  std::string nickname;
  std::string character;  // 已选角色 id，空表示还没选
  bool ready = false;
  bool connected = false;
};

// 房间信息。任何成员变化都全量广播，不做增量。
struct RoomInfo {
  std::string code;  // 6 位房间码
  RoomPhase phase = RoomPhase::kLobby;
  std::vector<RoomPlayer> players;
  bool random_map = false;  // 房主选择的随机地图开关
};

// 出牌请求的 payload。
struct PlayCardPayload {
  int player_id = -1;
  int card_instance_id = 0;
  int target_enemy_id = -1;
  int target_player_id = -1;
  uint32_t seq = 0;  // 客户端看到的状态版本
};

// 一条完整消息。
struct Message {
  MessageType type = MessageType::kPing;
  uint32_t seq = 0;      // 消息序号（心跳/对应关系用）
  std::string payload;   // JSON 对象文本，例如 {"nickname":"A"}

  // 序列化成一行 JSON（不含换行；分帧由 Protocol 负责）。
  std::string ToJson() const;

  // 从一行 JSON 解析。失败返回 false，error 写清原因。
  static bool FromJson(const std::string& text, Message* out,
                       std::string* error);

  // 类型与字符串互转，日志和协议文档对照用。
  static const char* TypeName(MessageType type);
  static bool TypeFromName(const std::string& name, MessageType* out);
};

}  // namespace ccg
