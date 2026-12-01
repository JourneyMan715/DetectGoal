# 环境配置

 双击 `.sln`，或者「文件 → 打开 → 项目/解决方案」。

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
│  └── x64\Debug\GoalDetect.exe
├
├——test.cpp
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
**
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




# START