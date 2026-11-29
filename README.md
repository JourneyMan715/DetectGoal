# GoalDetect

C++17 + OpenCV 4.14.0，**MSVC / Visual Studio 2026 工具链**，不依赖 CMake。

## 工具链位置

| 项 | 路径 |
|---|---|
| 编译器 | `D:\Codes\VS2026\VC\Tools\MSVC\14.51.36231\bin\Hostx64\x64\cl.exe`（19.51） |
| 环境脚本 | `D:\Codes\VS2026\VC\Auxiliary\Build\vcvars64.bat` |
| OpenCV 头文件 | `D:\opencv\build\include` |
| OpenCV 库 | `D:\opencv\build\x64\vc16\lib\opencv_world4140.lib` |
| OpenCV DLL | `D:\opencv\build\x64\vc16\bin\opencv_world4140.dll` |

## ⚠️ 运行前提：PATH

本工程**不往输出目录拷 dll**，运行时靠 PATH 找 OpenCV。每台机器都要有：

```
D:\opencv\build\x64\vc16\bin
```

配置一次即可（新开终端生效）：

```powershell
setx PATH "$env:PATH;D:\opencv\build\x64\vc16\bin"
```

> 为什么要这样：`opencv_world4140.dll` 76 MB、Debug 版 128 MB，每个工程拷一份太浪费。
> 全机器共用 PATH 里那一份就够了。代价是 exe 不能单独发给没装 OpenCV 的人。

## VS Code 里怎么用

- **`Ctrl+Shift+B`** — 编译当前打开的文件，输出同目录同名 `.exe`
- **`F5`** — 先构建再启动调试（`cppvsdbg`）
- **清理** — 运行任务 `clean`

编译动作由 `.vscode/build.bat` 完成：先 `call vcvars64.bat` 进入 MSVC 环境，再调 `cl.exe`。
改编译选项就改那个 bat，不用碰 `tasks.json`。

## 用 Visual Studio 2026 的同事

1. 把 `D:\opencv` 整个目录拷到**同样的路径** `D:\opencv`（约 960 MB）
   —— 路径不同也能用，但要改 `GoalDetect.vcxproj` 里 `D:\opencv` 开头的几行
2. 按上面「运行前提」把 OpenCV 的 bin 加进 PATH
3. 双击 `GoalDetect.sln`
4. 上方配置选 `x64` + `Debug`（或 `Release`），按 `F5`

工程文件里已经配好了，不需要手填任何东西：

| 项 | Debug | Release |
|---|---|---|
| 附加依赖项 | `opencv_world4140d.lib` | `opencv_world4140.lib` |
| 运行库 | `/MDd` | `/MD` |
| 输出 | `bin\x64\Debug\GoalDetect.exe` | `bin\x64\Release\GoalDetect.exe` |

> 如果他的 VS 不是 2026（工具集不是 `v145`），右键解决方案 →「重定解决方案目标」即可。

> 注意：**不要用「文件 → 打开 → 文件夹」**打开这个工程，那个模式不加载 `.vcxproj`。
> 要双击 `.sln`，或者「文件 → 打开 → 项目/解决方案」。

## 目录结构

```
Project1_GoalDetect\
├── main.cpp              源码
├── Lib\
│   └── l.hpp             头文件（已经在 include 路径里，直接 #include "l.hpp" 即可）
├── GoalDetect.sln        Visual Studio 解决方案
├── GoalDetect.vcxproj    VS 工程（已配好 OpenCV）
├── main.exe              VS Code 流程产物（可删，不提交）
├── build\                VS Code 流程的中间文件，随时可删
│   ├── main.obj
│   ├── main.pdb
│   ├── vc140.pdb
│   └── main.ilk
├── bin\                  VS 流程的产物
│   └── x64\Debug\GoalDetect.exe
└── .vscode\              本机 IDE 配置（不提交）
```

`build\` 和 `bin\` 里的东西全都可以删：删了只是下次重新编译 + 丢失调试符号，程序照跑。

## 命令行编译

`cl.exe` 必须先进入 vcvars 环境，否则找不到标准库头文件：

```bat
call "D:\Codes\VS2026\VC\Auxiliary\Build\vcvars64.bat"
cd /d D:\Codes\Cpp_Codes\Project1_GoalDetect
cl /nologo /std:c++17 /EHsc /MD /Zi /utf-8 ^
   /I "D:\opencv\build\include" ^
   /I "Lib" ^
   main.cpp ^
   /Fe:main.exe ^
   /link /LIBPATH:"D:\opencv\build\x64\vc16\lib" opencv_world4140.lib
```

或者直接打开 **「x64 Native Tools Command Prompt for VS 2026」**，环境已经配好。

## 注意

- 链接的是 **Release** 版 `opencv_world4140.lib`，对应 `/MD`。若切到 Debug 库（`opencv_world4140d.lib`），必须同时改用 `/MDd`，否则报 `LNK2038 / _ITERATOR_DEBUG_LEVEL` 不匹配
- 读视频文件（`VideoCapture("xx.mp4")`）还需要 `opencv_videoio_ffmpeg4140_64.dll`，它在 `D:\opencv\build\x64\vc16\bin` 里，PATH 通了就能用，不用拷
- 源码里 `#include <windows.h>` 建议改成：

  ```cpp
  #define NOMINMAX
  #include <windows.h>
  ```

  否则 MSVC 的 `min` / `max` 宏会破坏 `std::min`、`std::max`、`std::numeric_limits<...>::max()`
- 想关掉 OpenCV 的 INFO 日志：环境变量 `OPENCV_LOG_LEVEL=ERROR`（已全局设置）
