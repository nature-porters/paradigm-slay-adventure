// =============================================================================
// 文件：tests/json_smoke_test.cpp
// 用途：验证 nlohmann/json 已经正确放进 third_party 并能编译、解析。
//
// 前置：third_party/nlohmann_json/json.hpp 存在
//   （运行 tools\fetch_json.ps1 获取）
//
// 运行：powershell -ExecutionPolicy Bypass -File tools\run_json_test.ps1
// =============================================================================
#include <cstdio>
#include <string>

#include "nlohmann_json/json.hpp"

int main() {
  using nlohmann::json;

  int failed = 0;
  auto check = [&failed](bool ok, const char* name) {
    if (ok) {
      std::printf("[OK] %s\n", name);
    } else {
      std::printf("[X ] %s\n", name);
      ++failed;
    }
  };

  // 1. 解析一条协议消息
  const std::string text =
      R"({"type":"PLAY_CARD","seq":3,"payload":{"player_id":0,"card_id":7}})";
  json data = json::parse(text, nullptr, false);
  check(!data.is_discarded(), "解析合法 JSON");
  check(data.value("type", std::string()) == "PLAY_CARD", "读取字符串字段");
  check(data.value("seq", 0) == 3, "读取整数字段");
  check(data["payload"].value("card_id", 0) == 7, "读取嵌套字段");

  // 2. 生成再解析
  json out;
  out["type"] = "READY";
  out["seq"] = 4;
  const std::string dumped = out.dump();
  json again = json::parse(dumped, nullptr, false);
  check(!again.is_discarded() && again.value("type", std::string()) == "READY",
        "生成后重新解析");

  // 3. 非法 JSON 不抛异常
  json bad = json::parse("{not json", nullptr, false);
  check(bad.is_discarded(), "非法 JSON 返回 discarded");

  std::printf("\n");
  if (failed == 0) {
    std::printf("JSON 库可用\n");
    return 0;
  }
  std::printf("%d 项失败\n", failed);
  return 1;
}
