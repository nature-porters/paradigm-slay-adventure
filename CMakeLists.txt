cmake_minimum_required(VERSION 3.16)
project(paradigm-slay-adventure LANGUAGES C CXX)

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

# Cocos 场景及 UI 文件单独编入游戏可执行目标，
# 避免不依赖 Cocos2d-x 的逻辑层静态库引用引擎头文件。
list(FILTER GAME_SOURCES EXCLUDE REGEX "/app/")
list(FILTER GAME_SOURCES EXCLUDE REGEX "/scenes/")
list(FILTER GAME_SOURCES EXCLUDE REGEX "/ui/")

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
# Cocos2d-x game application
# -----------------------------------------------------------------------------

set(COCOS2DX_ROOT "" CACHE PATH "Path to Cocos2d-x 3.17.2")

if(COCOS2DX_ROOT)

  if(NOT WIN32)
    message(FATAL_ERROR "The game entry currently supports Windows only.")
  endif()

  if(NOT EXISTS "${COCOS2DX_ROOT}/cocos/CMakeLists.txt")
    message(FATAL_ERROR "Invalid COCOS2DX_ROOT")
  endif()

  set(COCOS2DX_ROOT_PATH "${COCOS2DX_ROOT}")
  list(APPEND CMAKE_MODULE_PATH
       "${COCOS2DX_ROOT_PATH}/cmake/Modules")

  include(CocosBuildSet)

  add_subdirectory(
    "${COCOS2DX_ROOT_PATH}/cocos"
    "${ENGINE_BINARY_PATH}/cocos/core"
  )

    file(GLOB_RECURSE SCENE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/Classes/scenes/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Classes/ui/*.cpp"
  )

  add_executable(paradigm-slay-adventure WIN32
    Classes/app/AppDelegate.h
    Classes/app/AppDelegate.cpp
    Classes/app/main.cpp
    Classes/app/GameContext.h
    Classes/app/GameContext.cpp
    ${SCENE_SOURCES}
  )

  target_include_directories(paradigm-slay-adventure PRIVATE
    Classes
    "${COCOS2DX_ROOT_PATH}/cocos/audio/include"
  )

  target_link_libraries(paradigm-slay-adventure PRIVATE
    cocos2d
    game_logic
  )

  # 和 battle_flow_test 一样：VS 里 F5 时工作目录设成仓库根，
  # 这样 FileUtils 能按 "Resources/data/..." 找到内容 JSON。
  #
  # CXX_STANDARD 必须显式写 17：cocos 的 CocosBuildSet 会把当前作用域的
  # 标准压回 C++11，而 common/Types.h 用了 C++17 的 inline constexpr，
  # 不写就会报 C7525「内联变量至少需要 /std:c++17」。
    setup_cocos_app_config(paradigm-slay-adventure)

  set_target_properties(paradigm-slay-adventure PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  )

  cocos_copy_target_dll(paradigm-slay-adventure)

  cocos_copy_target_res(paradigm-slay-adventure
    COPY_TO "$<TARGET_FILE_DIR:paradigm-slay-adventure>/Resources"
    FOLDERS "${CMAKE_CURRENT_SOURCE_DIR}/Resources"
  )

endif()