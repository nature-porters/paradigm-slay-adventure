// =============================================================================
// 文件：Classes/network/Protocol.h
// 模块：network（分帧）
// 所有者：D
// 消费者：D 的 NetworkManager
//
// TCP 是字节流，不保证"一次 recv 就是一条消息"：
//   - 可能一次收到两条（粘包）；
//   - 也可能只收到半条（半包）。
// 所以必须自己定边界。本协议用"4 字节大端长度 + JSON 正文"。
//
// 为什么长度放前面：
//   先读 4 字节就知道后面要读多少，解析器可以明确判断"够不够一条"。
//   用换行分隔在 JSON 里也能做，但 JSON 字符串里可能出现转义的 \n，
//   处理起来更容易出错。
// =============================================================================
#pragma once

#include <cstddef>
#include <string>

#include "network/Message.h"

namespace ccg {

class Protocol {
 public:
  // 单条消息上限 256 KB。超过直接判坏包，防止恶意/错误数据撑爆内存。
  static constexpr size_t kMaxFrame = 256 * 1024;

  // 给 JSON 正文加 4 字节长度头，返回可直接 send 的字节串。
  static std::string Frame(const std::string& json);

  // 从缓冲区里尝试取一条完整消息。
  //
  // 参数：
  //   buffer : 累积的接收缓冲区。取出一条后会从头部删掉对应字节。
  //   out    : 解析出的消息
  //   error  : 失败原因
  //
  // 返回：
  //   true  = 成功取出一条（buffer 已前移）
  //   false = 数据还不够一条（buffer 不动），或解析失败（error 非空）
  //
  // 调用方应该循环调用，直到返回 false。
  static bool TryDecode(std::string* buffer, Message* out, std::string* error);
};

}  // namespace ccg
