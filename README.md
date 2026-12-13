
# SlayTheSpire

## 1. 项目介绍

本项目是《程序设计范式》期末课程项目。
使用 C++ 和 Cocos2d-x 开发一款卡组构筑冒险游戏，
参考《杀戮尖塔》的核心玩法。

## 2. 项目成员

| 姓名 | 学号 | 分工 |
|---|---|---|
| A-郭颖   | 2552323 | 战斗核心与集成 |
| B-田旭莹 | 2553271 | 卡牌与遗物系统 |
| C-陈诗颐 | 2551689 | UI与冒险流程   |
| D-黎锦珊 | 2551686 | 联机与第二角色 |

## 3. 开发环境

- Windows 10 / Windows 11
- Visual Studio
- C++
- Cocos2d-x
- Git

## 4. 项目功能

- 角色选择
- 回合制战斗
- 卡牌抽取与使用
- 能量系统
- 伤害、护盾、中毒
- 遗物系统
- 敌人意图
- 分支地图
- 战后奖励
- 首领战
- 双人局域网合作

## 5. 项目目录结构

说明 Classes、Resources、docs 等目录。

## 6. 编译方式

说明 Cocos2d-x 版本、项目构建步骤。

## 7. 游戏操作

说明如何开始游戏、出牌、结束回合、
选择路线、创建房间和加入房间。

## 8. 资源说明

注明第三方资源及许可证。

## 9. AI 使用说明

注明 AI 参与的模块及相关对话记录。

## 10.构建与测试

cmake -S . -B build
cmake --build build --config Debug
powershell -ExecutionPolicy Bypass -File tools\run_all_checks.ps1