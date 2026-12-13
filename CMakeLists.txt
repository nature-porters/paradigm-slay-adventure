cmake_minimum_required(VERSION 3.16)
project(paradigm-slay-adventure LANGUAGES CXX)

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
add_executable(smoke tests/smoke_main.cpp)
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
  add_library(game_logic STATIC ${GAME_SOURCES})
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
