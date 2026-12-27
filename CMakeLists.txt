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
list(FILTER GAME_SOURCES EXCLUDE REGEX "/audio/")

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
  Classes/adventure/RelicManager.cpp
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
# C 的冒险/内容测试 + JSON 冒烟 + 网络战斗集成测试 + HP 继承测试
# -----------------------------------------------------------------------------
foreach(c_test
    json_smoke_test
    map_smoke
    reward_smoke
    event_relic_smoke
    shop_smoke
    content_smoke
    run_smoke
    network_battle_test
    hp_carry_test
    save_load_test)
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

# D module: LAN discovery tests
add_executable(lan_discovery_test
    tests/lan_discovery_test.cpp
)

target_link_libraries(lan_discovery_test
    PRIVATE game_logic
)

target_include_directories(lan_discovery_test PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Classes"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party"
)

set_target_properties(lan_discovery_test PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)

# D ion tests
add_executable(room_lan_test
    tests/room_lan_test.cpp
)

target_link_libraries(room_lan_test PRIVATE
    game_logic
)

target_include_directories(room_lan_test PRIVATE
    Classes
    third_party
)

set_target_properties(room_lan_test PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)

# Battle event serialization tests
add_executable(battle_event_codec_test
    tests/battle_event_codec_test.cpp
)

target_link_libraries(battle_event_codec_test
    PRIVATE game_logic
)

add_test(
    NAME battle_event_codec_test
    COMMAND battle_event_codec_test
)

# Cooperative adventure progression tests (D)
add_executable(coop_run_test
    tests/coop_run_test.cpp
)

target_link_libraries(coop_run_test
    PRIVATE game_logic
)

add_test(
    NAME coop_run_test
    COMMAND coop_run_test
)

set_tests_properties(coop_run_test PROPERTIES
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)

# Cooperative adventure snapshot codec tests (D)
add_executable(coop_run_state_codec_test
    tests/coop_run_state_codec_test.cpp
)

target_link_libraries(coop_run_state_codec_test
    PRIVATE game_logic
)

add_test(
    NAME coop_run_state_codec_test
    COMMAND coop_run_state_codec_test
)

set_tests_properties(coop_run_state_codec_test PROPERTIES
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)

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
    "${CMAKE_CURRENT_SOURCE_DIR}/Classes/audio/*.cpp"
  )

  # 逻辑层（不含 ui/）编成 game_logic 静态库；界面文件依赖引擎，跟 exe 一起编。
  #
  # game.rc 必须列进来，否则 exe 没有图标：图标和"属性→详细信息"的版本信息
  # 都来自这个 Windows 资源脚本，跟 cocos2d-x 无关。
  add_executable(paradigm-slay-adventure WIN32
    Classes/app/AppDelegate.h
    Classes/app/AppDelegate.cpp
    Classes/app/main.cpp
    Classes/app/GameContext.h
    Classes/app/GameContext.cpp
    ${SCENE_SOURCES}
    Classes/app/game.rc
    ${UI_SOURCES}
  )

  target_include_directories(paradigm-slay-adventure PRIVATE
    Classes
    "${COCOS2DX_ROOT_PATH}/cocos"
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

  # 上面那个函数在「配置阶段」就用 GLOB_RECURSE 把文件清单固定下来了，
  # 之后新增的图片/JSON 不会进拷贝命令，表现为「明明放进 Resources 了，游戏里没有」。
  # 这里再补一条整目录同步，每次生成都覆盖一遍，省得每加一张图都要重新 configure。
  add_custom_command(TARGET paradigm-slay-adventure POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${CMAKE_CURRENT_SOURCE_DIR}/Resources"
      "$<TARGET_FILE_DIR:paradigm-slay-adventure>/Resources"
  )

  # AudioEngine (MP3/OGG/OpenAL) 的运行时 DLL，SimpleAudioEngine 时代不需要。
  # 不复制会在启动时 0xC0000135（找不到 DLL）。
  add_custom_command(TARGET paradigm-slay-adventure POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${COCOS2DX_ROOT_PATH}/external/win32-specific/OpenalSoft/prebuilt/OpenAL32.dll"
      "${COCOS2DX_ROOT_PATH}/external/win32-specific/MP3Decoder/prebuilt/libmpg123.dll"
      "${COCOS2DX_ROOT_PATH}/external/win32-specific/OggDecoder/prebuilt/libogg.dll"
      "${COCOS2DX_ROOT_PATH}/external/win32-specific/OggDecoder/prebuilt/libvorbis.dll"
      "${COCOS2DX_ROOT_PATH}/external/win32-specific/OggDecoder/prebuilt/libvorbisfile.dll"
      "${COCOS2DX_ROOT_PATH}/tools/cocos2d-console/plugins/plugin_jscompile/bin/msvcr110.dll"
      "$<TARGET_FILE_DIR:paradigm-slay-adventure>"
  )

endif()