# Tetris

[简体中文](README.zh-CN.md)

## Windows x64

Open PowerShell in the project directory and run the build script.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\build-windows.ps1
```

The first build requires an internet connection to download LLVM-MinGW (Clang++), SDL3, Asio, nlohmann/json, and the build tools.

When the build finishes, double-click `build/windows-x64/Tetris.exe` to play.

## macOS

Install the Xcode Command Line Tools with `xcode-select --install` if needed. Then use Homebrew to install CMake and SDL3 and build from the project directory.

```sh
brew install cmake sdl3
cmake -S . -B build/macos -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$(brew --prefix sdl3)"
cmake --build build/macos --parallel
./build/macos/Tetris
```

The build also produces the room server at `build/macos/blockfall_server`. The first build downloads Asio and nlohmann/json.

## Controls

- **← / →** move, **↑** rotate, **↓** soft drop
- **Space** hard drop, **P** pause, **R** restart, **Esc** quit

## Two-player online play

Each player plays on their own board. The first player to top out loses. Pause and restart are disabled during online matches.

1. Start the room server in a separate terminal. Run `build/windows-x64/blockfall_server.exe` on Windows or `./build/macos/blockfall_server` on macOS. It listens on `127.0.0.1:28440` by default.
2. Launch the game twice. On macOS, run `./build/macos/Tetris` in two separate terminal tabs. In the first game window, press **F2** to create a room and note the six-digit room code.
3. In the second window, press **F3**, enter the room code, and press **Enter**. The match starts automatically for both players. Your opponent's board appears on the right.
4. Press **F4** to change the server address. It accepts a hostname, an IPv4 address, or `hostname:port`. Press **F5** to leave the room or return to single-player mode from the results screen.

During a match, press **F6** to compose a chat message, **Enter** to send it, or **Esc** to cancel. The chat panel shows the six most recent messages, with a limit of 30 characters per message. The Windows client supports Chinese text input and display. Pieces keep falling while you type.

### Room server on Linux

Use a C++20 compiler and CMake. The first build downloads Asio and nlohmann/json. The server builds without SDL3.

```sh
cmake -S src/server -B build/server -DCMAKE_BUILD_TYPE=Release
cmake --build build/server
./build/server/blockfall_server
```

The server accepts `blockfall_server [bind-address] [port]`. To test on a trusted local network, bind to a LAN address and use **F4** on both clients to enter the server address. The current version uses unencrypted TCP and accepts only local connections by default. Add TLS before deploying on the public internet.

## Source layout

- `src/client/` contains the SDL3 game, client networking code, and window resources. Configure it separately with `cmake -S src/client -B build/client`. To specify the SDL3 location, add `-DSDL3_DIR=<directory containing SDL3Config.cmake>`.
- `src/server/` contains the standalone room server.
- `src/shared/` contains the networking protocol, board dimensions, and message validation used by both the client and server.
