# PM-Plugin — TrafficMonitor 积分监控插件

## 功能

在 Windows 任务栏的 TrafficMonitor 中实时显示 Points Magazine 积分数据：

- **PM 当前弹匣** — 当前弹匣剩余百分比（青色 #00ffff 进度条）
- **PM 总剩余** — 全部弹匣总剩余百分比（粉色 #ff66cc 进度条）

## 架构

```
TrafficMonitor.exe
    ↕ (TM插件SDK)
PMPlugin.dll
    ↕ (WinHTTP, 5秒轮询)
http://127.0.0.1:28793/api/system-status
    ↕
usage-server.js (Points Magazine 主服务)
```

## 编译

### 方法1：一键编译（需要编译器）

```cmd
cd C:\Users\Administrator\Desktop\PM-Plugin
build.bat
```

### 方法2：手动编译

```cmd
g++ -shared -o PMPlugin.dll PMPlugin.cpp -lwinhttp -lole32 -O2 -s -DNDEBUG -static-libgcc -static-libstdc++
```

### 安装编译器（任选其一）

| 编译器 | 安装命令 | 大小 |
|--------|---------|------|
| WinLibs MinGW | `winget install BrechtSanders.WinLibs.POSIX.UCRT` | ~260MB |
| LLVM-MinGW | `winget install MartinStorsjo.LLVM-MinGW.UCRT` | ~200MB |
| MSYS2 | `winget install MSYS2.MSYS2` → `pacman -S mingw-w64-x86_64-gcc` | ~400MB |

> ⚠️ 当前服务器网络到 GitHub 较慢，建议在网速好的环境下载

## 安装

1. 编译得到 `PMPlugin.dll`
2. 确保 TrafficMonitor **未运行**
3. 复制 `PMPlugin.dll` 到 TrafficMonitor 的 plugins 目录：
   - `%APPDATA%\TrafficMonitor\plugins\` （推荐）
   - 或 TrafficMonitor 安装目录下 `plugins\` 子目录
4. 启动 TrafficMonitor
5. 右键任务栏 → 插件 → 勾选 **PM 当前弹匣** 和 **PM 总剩余**

## API 依赖

插件从 `http://127.0.0.1:28793/api/system-status` 拉取数据，需要 usage-server.js 运行中。

关键字段：
- `magazineAvgPercent` — 当前弹匣剩余百分比
- `magazineTotalRemaining` — 总剩余积分数
- `magazineTotalLimit` — 总积分上限（9600）

## 文件说明

| 文件 | 说明 |
|------|------|
| `PMPlugin.cpp` | 插件源码（单文件，无外部依赖） |
| `PluginInterface.h` | TrafficMonitor 插件 SDK 接口定义 |
| `build.bat` | 一键编译脚本 |
| `README.md` | 本文件 |

## 技术细节

- **单例模式**：CPMPlugin 全局唯一实例
- **线程安全**：CRITICAL_SECTION 保护共享数据
- **轮询间隔**：5秒（TM 的 DataRequired 周期调用）
- **自绘模式**：IsCustomDraw=true，自定义进度条 + 文字渲染
- **资源图**：IsDrawResourceUsageGraph=1，TM 可显示迷你图
- **超时**：WinHTTP 3秒连接/收发超时，避免阻塞 TM

## GPL 合规

TrafficMonitor 采用 GPL-3.0 许可。本插件作为独立 DLL 加载（聚合体），不修改 TM 源码，不链接 TM 的 GPL 代码。插件本身采用 MIT 许可。
