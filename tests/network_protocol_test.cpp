#include <iostream>
#include <string>

#include "network/Message.h"
#include "network/Protocol.h"

using namespace ccg;

int passed = 0;
int failed = 0;

void Check(bool condition, const std::string &name)
{
    if (condition)
    {
        std::cout << "[PASS] " << name << '\n';
        ++passed;
    }
    else
    {
        std::cout << "[FAIL] " << name << '\n';
        ++failed;
    }
}

int main()
{
    Message msg;
    msg.type = MessageType::kCreateRoom;
    msg.seq = 1;
    msg.payload = R"({"nickname":"Murphy"})";

    Message decoded;
    std::string error;

    // 1. JSON 序列化与反序列化
    std::string json = msg.ToJson();

    bool ok = Message::FromJson(json, &decoded, &error);

    Check(ok &&
              decoded.type == msg.type &&
              decoded.seq == msg.seq &&
              decoded.payload == msg.payload,
          "JSON round trip");

    // 2. 正常分帧与解码
    std::string frame = Protocol::Frame(json);
    std::string buffer = frame;

    ok = Protocol::TryDecode(&buffer, &decoded, &error);

    Check(ok && buffer.empty() && error.empty(),
          "Normal frame");

    // 3. 长度头半包
    buffer = frame.substr(0, 2);
    error = "old error";

    ok = Protocol::TryDecode(&buffer, &decoded, &error);

    Check(!ok && error.empty() &&
              buffer == frame.substr(0, 2),
          "Partial header");

    // 4. 正文半包
    buffer = frame.substr(0, frame.size() - 1);
    std::string original = buffer;

    ok = Protocol::TryDecode(&buffer, &decoded, &error);

    Check(!ok && error.empty() && buffer == original,
          "Partial body");

    // 5. 补齐半包
    buffer += frame.back();

    ok = Protocol::TryDecode(&buffer, &decoded, &error);

    Check(ok && buffer.empty(),
          "Completed partial frame");

    // 6. 粘包
    Message second = msg;
    second.seq = 2;

    buffer = frame + Protocol::Frame(second.ToJson());

    bool first_ok =
        Protocol::TryDecode(&buffer, &decoded, &error) && decoded.seq == 1;

    bool second_ok =
        Protocol::TryDecode(&buffer, &decoded, &error) && decoded.seq == 2;

    Check(first_ok && second_ok && buffer.empty(),
          "Multiple frames");

    // 7. 非法 JSON
    ok = Message::FromJson("invalid json", &decoded, &error);

    Check(!ok && !error.empty(),
          "Invalid JSON");

    // 8. 未知消息类型
    ok = Message::FromJson(
        R"({"type":"UNKNOWN","seq":1,"payload":{}})",
        &decoded, &error);

    Check(!ok && !error.empty(),
          "Unknown message type");

    // 9. 空消息
    Check(Protocol::Frame("").empty(),
          "Empty frame");

    // 10. 超长消息
    std::string oversized(Protocol::kMaxFrame + 1, 'a');

    Check(Protocol::Frame(oversized).empty(),
          "Oversized frame");

    // 11. 非法长度头
    buffer = std::string(4, '\0');

    ok = Protocol::TryDecode(&buffer, &decoded, &error);

    Check(!ok && !error.empty(),
          "Invalid frame length");

    // 12. 负数序号
    ok = Message::FromJson(
        R"({"type":"PING","seq":-1,"payload":{}})",
        &decoded, &error);

    Check(!ok && !error.empty(),
          "Negative sequence");

    // 13. 序号溢出
    ok = Message::FromJson(
        R"({"type":"PING","seq":4294967296,"payload":{}})",
        &decoded, &error);

    Check(!ok && !error.empty(),
          "Sequence overflow");

    // 14. 非法 payload
    ok = Message::FromJson(
        R"({"type":"PING","seq":1,"payload":[]})",
        &decoded, &error);

    Check(!ok && !error.empty(),
          "Invalid payload");

    std::cout << "\n========================\n";
    std::cout << "Passed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';
    std::cout << "========================\n";

    return failed == 0 ? 0 : 1;
}