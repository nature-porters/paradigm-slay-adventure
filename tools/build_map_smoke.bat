@echo off
cd /d "%~dp0.."
chcp 65001 >nul
echo ============================================
echo   Build and Run MapManager smoke test
echo ============================================
echo.

g++ -std=c++17 -finput-charset=UTF-8 -fexec-charset=UTF-8 -I Classes -I third_party/nlohmann_json tests\map_smoke.cpp Classes\adventure\MapManager.cpp -o map_smoke.exe

if errorlevel 1 (
    echo.
    echo [BUILD FAILED] See the error messages above.
) else (
    echo [BUILD OK] Running tests...
    echo.
    .\map_smoke.exe
)

echo.
pause
