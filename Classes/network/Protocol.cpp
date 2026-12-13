// =============================================================================
// 文件：Classes/network/Protocol.cpp
// 负责人：D
//
// 分帧：TCP 是字节流，必须自己标出"一条消息到哪结束"。
// 本协议用 4 字节大端长度 + JSON 正文。
//
//   +--------+---------------------------+
//   | 长度 N |      N 字节的 JSON        |
//   +--------+---------------------------+
//
// 发送：Frame() 加长度头
// 接收：TryDecode() 先看够不够 4 字节，再看够不够 N 字节
// =============================================================================
#include "network/Protocol.h"

#include <cstdint>
#include <string>

namespace ccg
{

  std::string Protocol::Frame(const std::string &json)
  {
    if (json.empty() || json.size() > kMaxFrame)
    {
      return {};
    }

    const uint32_t n = static_cast<uint32_t>(json.size());

    std::string out;
    out.resize(4);
    // 大端：高位在前。两端都用这个顺序，跨平台才不会错。
    out[0] = static_cast<char>((n >> 24) & 0xFF);
    out[1] = static_cast<char>((n >> 16) & 0xFF);
    out[2] = static_cast<char>((n >> 8) & 0xFF);
    out[3] = static_cast<char>(n & 0xFF);

    out += json;
    return out;
  }

  bool Protocol::TryDecode(std::string *buffer, Message *out,
                           std::string *error)
  {
    if (error != nullptr)
    {
      error->clear();
    }

    if (buffer == nullptr || out == nullptr)
    {
      if (error != nullptr)
        *error = "参数为空";
      return false;
    }

    // 1. 连长度头都不够，等下次数据
    if (buffer->size() < 4)
    {
      return false;
    }

    // 2. 读长度（大端）
    const auto *p = reinterpret_cast<const unsigned char *>(buffer->data());
    const uint32_t length = (static_cast<uint32_t>(p[0]) << 24) |
                            (static_cast<uint32_t>(p[1]) << 16) |
                            (static_cast<uint32_t>(p[2]) << 8) |
                            static_cast<uint32_t>(p[3]);

    // 3. 长度异常：直接判坏包，避免等一个永远等不到的巨包
    if (length == 0 || length > kMaxFrame)
    {
      if (error != nullptr)
        *error = "消息长度非法";
      return false;
    }

    // 4. 正文还没收全，等下次数据
    if (buffer->size() < 4 + length)
    {
      return false;
    }

    // 5. 取出一条完整消息，并把已消费的字节从缓冲区删掉
    const std::string body = buffer->substr(4, length);
    buffer->erase(0, 4 + length);

    return Message::FromJson(body, out, error);
  }

} // namespace ccg
