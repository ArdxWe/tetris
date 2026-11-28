# Tetris

## Windows x64

在项目目录打开 PowerShell，运行：

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\build-windows.ps1
```

首次运行需要联网。脚本会自动下载 LLVM-MinGW（Clang++）、SDL3 和构建工具。

编译完成后，双击 `build/windows-x64/Tetris.exe` 开玩。

## 按键

- ← / → 移动，↑ 旋转，↓ 加速下落
- 空格落底，P 暂停，R 重开，Esc 退出
