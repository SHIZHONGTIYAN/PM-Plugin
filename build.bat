@echo off
REM ============================================================
REM PM-Plugin Build Script
REM 编译 TrafficMonitor 的 Points Magazine 插件
REM ============================================================
REM 
REM 前置条件（任选其一）：
REM   1. MinGW-w64 (g++)
REM      - WinLibs: winget install BrechtSanders.WinLibs.POSIX.UCRT
REM      - 或下载: https://winlibs.com/
REM   2. LLVM-MinGW (clang++)
REM      - winget install MartinStorsjo.LLVM-MinGW.UCRT
REM   3. MSYS2 + MinGW
REM      - winget install MSYS2.MSYS2
REM      - pacman -S mingw-w64-x86_64-gcc
REM
REM 编译完成后，将 PMPlugin.dll 复制到:
REM   %APPDATA%\TrafficMonitor\plugins\
REM   或 TrafficMonitor 安装目录下的 plugins\ 子目录
REM ============================================================

setlocal

set DLL_NAME=PMPlugin.dll
set SRC=PMPlugin.cpp

REM 检测编译器
where g++ >nul 2>&1
if %ERRORLEVEL% EQU 0 (
    echo [OK] Found g++
    set CC=g++
    goto :build
)

where clang++ >nul 2>&1
if %ERRORLEVEL% EQU 0 (
    echo [OK] Found clang++
    set CC=clang++
    goto :build
)

echo [ERROR] No C++ compiler found!
echo.
echo Please install one of:
echo   1. WinLibs MinGW:  winget install BrechtSanders.WinLibs.POSIX.UCRT
echo   2. LLVM-MinGW:     winget install MartinStorsjo.LLVM-MinGW.UCRT
echo   3. MSYS2:          winget install MSYS2.MSYS2
echo.
echo Then restart this command prompt and run build.bat again.
pause
exit /b 1

:build
echo.
echo Compiling with %CC% ...
echo.

%CC% -shared -o %DLL_NAME% %SRC% ^
    -lwinhttp -lole32 ^
    -O2 -s -DNDEBUG ^
    -Wall -Wextra ^
    -static-libgcc -static-libstdc++

if %ERRORLEVEL% NEQ 0 (
    echo.
    echo [FAILED] Compilation error!
    pause
    exit /b 1
)

echo.
echo ============================================
echo   Build SUCCESS: %DLL_NAME%
echo ============================================
echo.
echo File size:
for %%A in (%DLL_NAME%) do echo   %%~zA bytes
echo.
echo Next steps:
echo   1. Make sure TrafficMonitor is NOT running
echo   2. Copy %DLL_NAME% to TrafficMonitor plugins folder
echo   3. Start TrafficMonitor
echo   4. Right-click taskbar ^> 插件 ^> 勾选 "PM 当前弹匣" 和 "PM 总剩余"
echo.

endlocal
