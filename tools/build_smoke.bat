@echo off
cd /d "%~dp0.."
chcp 65001 >nul
echo ============================================
echo   Build and Run ALL smoke tests (C part)
echo ============================================
echo.

set FLAGS=-std=c++17 -finput-charset=UTF-8 -fexec-charset=UTF-8 -I Classes -I third_party/nlohmann_json

echo [1/5] MapManager...
g++ %FLAGS% tests\map_smoke.cpp Classes\adventure\MapManager.cpp -o map_smoke.exe
if errorlevel 1 ( echo [FAILED] MapManager build. & goto :end )
.\map_smoke.exe

echo.
echo [2/5] RewardManager...
g++ %FLAGS% tests\reward_smoke.cpp Classes\adventure\RewardManager.cpp -o reward_smoke.exe
if errorlevel 1 ( echo [FAILED] RewardManager build. & goto :end )
.\reward_smoke.exe

echo.
echo [3/5] RunManager...
g++ %FLAGS% tests\run_smoke.cpp Classes\adventure\RunManager.cpp Classes\adventure\ContentDatabase.cpp Classes\adventure\RewardManager.cpp Classes\adventure\MapManager.cpp -o run_smoke.exe
if errorlevel 1 ( echo [FAILED] RunManager build. & goto :end )
.\run_smoke.exe

echo.
echo [4/5] EventManager + RelicManager...
g++ %FLAGS% tests\event_relic_smoke.cpp Classes\adventure\EventManager.cpp Classes\adventure\RelicManager.cpp -o event_relic_smoke.exe
if errorlevel 1 ( echo [FAILED] EventManager/RelicManager build. & goto :end )
.\event_relic_smoke.exe

echo.
echo [5/5] ContentDatabase...
g++ %FLAGS% tests\content_smoke.cpp Classes\adventure\ContentDatabase.cpp -o content_smoke.exe
if errorlevel 1 ( echo [FAILED] ContentDatabase build. & goto :end )
.\content_smoke.exe

:end
echo.
pause
