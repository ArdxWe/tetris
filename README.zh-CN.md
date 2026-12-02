# Tetris

[English](README.md)

## Windows x64

在项目目录打开 PowerShell，运行：

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\build-windows.ps1
```

首次运行需要联网。构建会下载 LLVM-MinGW（Clang++）、SDL3、Asio、nlohmann/json 和构建工具。

编译完成后，双击 `build/windows-x64/Tetris.exe` 开玩。

## macOS

如果尚未安装 Xcode 命令行工具，先运行 `xcode-select --install`。然后用 Homebrew 安装 CMake 和 SDL3，并在项目目录构建。

```sh
brew install cmake sdl3
cmake -S . -B build/macos -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$(brew --prefix sdl3)"
cmake --build build/macos --parallel
./build/macos/Tetris
```

构建也会生成房间服务端 `build/macos/blockfall_server`。首次构建会下载 Asio 和 nlohmann/json。

## 按键

- ← / → 移动，↑ 旋转，↓ 加速下落
- 空格落底，P 暂停，R 重开，Esc 退出

## 双人联机

双方各玩自己的棋盘，先堆到顶的一方输。联机对战期间停用暂停和重开。

1. 在单独的终端中启动房间服务。Windows 上运行 `build/windows-x64/blockfall_server.exe`，macOS 上运行 `./build/macos/blockfall_server`。默认监听 `127.0.0.1:28440`。
2. 启动两个游戏实例。macOS 上可在两个终端标签页分别运行 `./build/macos/Tetris`。在第一个游戏窗口按 **F2** 创建房间，记下六位房间码。
3. 在第二个窗口按 **F3**，输入房间码并回车。双方会自动开局，右侧显示对手棋盘。
4. **F4** 修改服务器地址，支持主机名、IPv4 地址或 `主机名:端口`。**F5** 离开房间或从结算返回单人模式。

开局后按 **F6** 输入聊天消息，**Enter** 发送，**Esc** 取消。聊天区显示最近六条消息，每条最多 30 个字符。Windows 客户端支持中文输入和显示，打字期间方块继续下落。

### Linux 房间服务

使用支持 C++20 的编译器和 CMake。首次构建会下载 Asio 和 nlohmann/json，服务端构建无需 SDL3。

```sh
cmake -S src/server -B build/server -DCMAKE_BUILD_TYPE=Release
cmake --build build/server
./build/server/blockfall_server
```

服务端支持 `blockfall_server [监听地址] [端口]`。需要在受信任的局域网内测试时，可监听局域网地址，并在两端按 F4 填服务器地址。当前版本使用明文 TCP，默认仅本机可连接。公网部署前需加入 TLS。

## 代码目录

- `src/client/` 包含 SDL3 游戏、客户端联网代码和窗口资源，可用 `cmake -S src/client -B build/client` 单独配置。需要指定 SDL3 时，添加 `-DSDL3_DIR=<SDL3Config.cmake 所在目录>`。
- `src/server/` 包含独立运行的房间服务。
- `src/shared/` 包含两端通用的消息收发、棋盘尺寸和消息校验。
