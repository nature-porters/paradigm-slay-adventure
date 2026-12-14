cmake_minimum_required(VERSION 3.16)
project(paradigm-slay-adventure LANGUAGES CXX)

enable_testing()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (MSVC)
  # 源码含中文注释与中文提示，必须告诉 MSVC 用 UTF-8
  add_compile_options(/utf-8 /W4)
endif()

# -----------------------------------------------------------------------------
# 冒烟测试：不依赖 Cocos2d-x，装完编译器就能跑
#
#   cmake -S . -B build
#   cmake --build build --config Debug
#   build\Debug\smoke.exe
# -----------------------------------------------------------------------------
add_executable(smoke tests/smoke_main.cpp )
target_include_directories(smoke PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/Classes
  ${CMAKE_CURRENT_SOURCE_DIR}/third_party)

# -----------------------------------------------------------------------------
# 逻辑层静态库：把 Classes 下所有 .cpp 编进来
#
# 作用：在 VS 里按 Ctrl+Shift+B 就能一次编译全部源文件，不用一个个敲 cl。
# 静态库只编译不链接，所以"函数还没实现完"也不会报 LNK2019。
#
#   cmake -S . -B build
#   cmake --build build --config Debug
# -----------------------------------------------------------------------------
file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/Classes/*.cpp")

if (GAME_SOURCES)
  add_library(game_logic STATIC ${GAME_SOURCES} )
  target_include_directories(game_logic PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/Classes
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
endif()

# -----------------------------------------------------------------------------
# 正式游戏目标（第三周接入 Cocos2d-x 后再取消注释）
#
#   需要先设置 COCOS2DX_ROOT，例如：
#     cmake -S . -B build -DCOCOS2DX_ROOT=D:/cocos2d-x-3.17.2
#
# add_executable(paradigm-slay-adventure
#   Classes/app/AppDelegate.cpp
#   Classes/app/main.cpp
#   ${GAME_SOURCES}
# )
# target_include_directories(paradigm-slay-adventure PRIVATE Classes ${COCOS2DX_ROOT})
# target_link_libraries(paradigm-slay-adventure PRIVATE cocos2d)
# -----------------------------------------------------------------------------
# -----------------------------------------------------------------------------
# 测试目标
# -----------------------------------------------------------------------------
enable_testing()

add_executable(battle_test
  Classes/common/Types.cpp
  Classes/battle/BattleLog.cpp
  Classes/battle/Player.cpp
  Classes/battle/Enemy.cpp
  Classes/battle/EnemyAI.cpp
  Classes/battle/StatusEffect.cpp
  Classes/battle/Intent.cpp
  tests/battle_logic_test.cpp )
target_include_directories(battle_test PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/Classes
  ${CMAKE_CURRENT_SOURCE_DIR}/third_party)

add_executable(battle_flow_test
  Classes/common/Types.cpp
  Classes/battle/BattleLog.cpp
  Classes/battle/Player.cpp
  Classes/battle/Enemy.cpp
  Classes/battle/EnemyAI.cpp
  Classes/battle/StatusEffect.cpp
  Classes/battle/Intent.cpp
  Classes/battle/TurnManager.cpp
  Classes/battle/BattleManager.cpp
  Classes/cards/Card.cpp
  Classes/cards/CardEffect.cpp
  Classes/cards/DeckManager.cpp
  Classes/cards/CardManager.cpp
  Classes/cards/CardFactory.cpp
  Classes/cards/Character.cpp
  tests/battle_flow_test.cpp )
target_include_directories(battle_flow_test PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/Classes
  ${CMAKE_CURRENT_SOURCE_DIR}/third_party)

# 关键：VS 里按 F5 时，工作目录默认是 build 输出目录，
# 不加这一行，battle_flow_test 找不到 Resources/data/cards.json
set_target_properties(battle_flow_test PROPERTIES
  VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

add_test(NAME smoke COMMAND smoke
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
add_test(NAME battle_test COMMAND battle_test
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
add_test(NAME battle_flow_test COMMAND battle_flow_test
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

# -----------------------------------------------------------------------------
# 网络测试目标：直接链接 game_logic，不用重复列源文件
# -----------------------------------------------------------------------------
foreach(net_test
    network_protocol_test
    game_state_codec_test
    room_manager_test
    network_tcp_test)
  add_executable(${net_test} tests/${net_test}.cpp )
  target_link_libraries(${net_test} PRIVATE game_logic)
  target_include_directories(${net_test} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Classes
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
  set_target_properties(${net_test} PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
  add_test(NAME ${net_test} COMMAND ${net_test}
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endforeach()
# -----------------------------------------------------------------------------
# C 的冒险/内容测试 + JSON 冒烟 + 网络战斗集成测试
# -----------------------------------------------------------------------------
foreach(c_test
    json_smoke_test
    map_smoke
    reward_smoke
    event_relic_smoke
    content_smoke
    run_smoke
    network_battle_test)
  add_executable(${c_test} tests/${c_test}.cpp)
  target_link_libraries(${c_test} PRIVATE game_logic)
  target_include_directories(${c_test} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Classes
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
  set_target_properties(${c_test} PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
  add_test(NAME ${c_test} COMMAND ${c_test}
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endforeach()