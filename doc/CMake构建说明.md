# CMake 构建与运行说明（VS / VS Code）

- 日期：2026-12-21
- 目标：拉取项目后**不需要 `.sln`/`.vcxproj`**，Visual Studio 和 VS Code 都通过 CMake 构建、运行。
- 当前有两个测试目标：
  - `Project1_GoalDetect`：源文件 [qt_test.cpp](../qt_test.cpp)，Qt 窗口测试；本机 F5 配置运行它。
  - `testFunctions`：源文件 [test-Functions.cpp](../test-Functions.cpp)，OpenCV 静态图测试；当前文件位于项目根目录，CMake 也会自动查找 `tests/` 下的同名文件。
  - 两者都含 `main()`，所以必须分开；正式主程序/UI target 尚未接入。
- 相关共享文件：[CMakeLists.txt](../CMakeLists.txt)｜[CMakePresets.json](../CMakePresets.json)
- 本机用户模板：[CMakeUserPresets.example.json](CMakeUserPresets.example.json)

## 1. 共享配置与本机配置

| 文件 | 是否提交 | 内容 |
|---|---|---|
| [CMakeLists.txt](../CMakeLists.txt) | 是 | 目标、源码、依赖、编译参数、OpenCV 链接 |
| [CMakePresets.json](../CMakePresets.json) | 是 | 隐藏的通用基础 preset（生成器、架构、构建目录）；**不含任何本机依赖路径** |
| `CMakeUserPresets.json` | **否（.gitignore 已忽略）** | 每人本机的 `CMAKE_PREFIX_PATH`、`OpenCV_DIR`，以及可见的 configure/build preset |
| `.vscode/`、`.vs/` | 否 | 本机 IDE 状态和 IntelliSense 配置 |

共享基础 preset 已设为 `hidden`，实际能看到并选择的配置来自本机 `CMakeUserPresets.json`。这样不会误选一个没有路径的基础 preset。

## 2. 每人一次性设置

1. 把 [CMakeUserPresets.example.json](CMakeUserPresets.example.json) 复制到项目根目录，命名为 `CMakeUserPresets.json`。
2. 修改其中两处：

   ```json
   "CMAKE_PREFIX_PATH": "C:/Qt/6.13.0/msvc2022_64",
   "OpenCV_DIR": "C:/opencv/build"
   ```

   - `CMAKE_PREFIX_PATH` 填 Qt 安装根目录（其下有 `lib/cmake/Qt6/Qt6Config.cmake`）。
   - `OpenCV_DIR` 填含 `OpenCVConfig.cmake` 的目录，例如 `D:/opencv/build`；如果使用 `D:/opencv/build/x64/vc16/lib` 下的配置也可以。
   - 路径用 `/` 分隔。
3. 不要提交 `CMakeUserPresets.json`。

> 仓库里已经有当前机器的 `CMakeUserPresets.json`（`D:/QT/6.13.0/msvc2022_64`、`D:/opencv/build`），该文件被 Git 忽略。换机器/给队友时按上面步骤重新填写。

当前 CMake 要求 OpenCV 使用 **world** 构建（`opencv_world...`，当前环境是 4.14.0）。如果队友的 OpenCV 不是 world 构建，需要调整 [CMakeLists.txt](../CMakeLists.txt) 中 `find_package(OpenCV REQUIRED COMPONENTS world)` 的组件列表。

## 3. Visual Studio 打开与运行

1. **文件 → 打开 → 文件夹**，选项目根目录；不是“打开项目/解决方案”。
2. 等待 CMake 识别 [CMakeLists.txt](../CMakeLists.txt)；在工具栏/CMake 配置中选择 **本机 MSVC + Qt/OpenCV**。
3. **视图 → 其他窗口 → CMake 目标**，找到 `Project1_GoalDetect`，右键**设为启动项**。
4. **生成 → 全部生成**，按 `F5` 或 `Ctrl+F5`。

不需要根目录的 `.sln`/`.vcxproj`；Visual Studio 为 CMake 生成的文件在 `out/build/...` 和 `.vs/` 中自动管理。等全队确认不再使用旧解决方案时，旧 `.sln/.vcxproj` 可以再归档。

共享基础 preset 的 CMake 生成器是 `Visual Studio 18 2026`。如果队友使用其他 VS 版本，需要在个人 `CMakeUserPresets.json` 中改用对应生成器（例如 `Visual Studio 17 2022`）；否则会报找不到生成器。当前 Qt/OpenCV 必须使用 **MSVC x64** 版本，不能用 MinGW 链接。

## 4. VS Code

1. CMake Tools 选择 configure preset：**本机 MSVC + Qt/OpenCV**。
2. **CMake: Configure / Build**，或使用本机 `.vscode` F5 配置（构建目录为 `out/build/Visual Studio Community 2026 Release - amd64`；F5 的构建任务只构建 Qt 目标 `Project1_GoalDetect`）。
3. `.vscode/tasks.json`、`.vscode/launch.json` 是本机文件、不提交；其他 VS Code 使用者需要自己的本机 preset，必要时同步本机任务。

命令行等价命令：

```powershell
cmake --preset "Visual Studio Community 2026 Release - amd64"
cmake --build "out/build/Visual Studio Community 2026 Release - amd64" --config Debug
```

## 5. 依赖与常见错误

- **Qt6 找不到**：确认本机 `CMakeUserPresets.json` 的 `CMAKE_PREFIX_PATH` 指向 Qt 根目录，且 CMake Tools 选中的是 **本机 MSVC + Qt/OpenCV**。
- **OpenCV 找不到**：确认 `OpenCV_DIR` 指向含 `OpenCVConfig.cmake` 的目录；当前目标要求 world 构建。
- **CMake 使用了共享基础 preset（命令里没有 `OpenCV_DIR`）**：现在共享基础 preset 已隐藏，正常只能选到本机 preset；如果 IDE 还保留旧状态，执行一次 **CMake: Select Configure Preset** 或重载窗口。
- **生成器找不到**：共享基础 preset 使用 `Visual Studio 18 2026`；VS 版本不同请在本机 preset 中换生成器。
- **运行缺 OpenCV DLL**：`testFunctions` 使用 OpenCV，本机 `.vscode` 的 F5 环境已加入 `D:/opencv/build/x64/vc16/bin`；VS 使用者需要把 OpenCV 的 bin 目录加入自己进程的 PATH，或在发布时复制 DLL。
- Qt 目标 `Project1_GoalDetect` 已链接 `Qt6::Widgets/Core/Gui`，构建后自动执行 `windeployqt`；`testFunctions` 只链接 OpenCV，不执行 Qt 部署。

## 6. 当前限制

- 当前 `Project1_GoalDetect` 编译 [qt_test.cpp](../qt_test.cpp)，`testFunctions` 编译 [test-Functions.cpp](../test-Functions.cpp)；[main.cpp](../main.cpp) 没有加入 target，加入前必须保证整个可执行目标只有一个 `main()`。
- `test-Functions.cpp` 使用 `#include "Lib/includes.hpp"` 和 `./case_test/jpg/...` 相对路径；因此 `testFunctions` 已把项目根目录加入 include 路径，并把调试工作目录设为项目根目录。
- 正式主程序/UI target 尚未接入。
- 当前仓库没有 `tests/` 目录；`testFunctions` 会自动在根目录或 `tests/` 下查找 `test-Functions.cpp`。
- 根目录当前已没有旧 `.sln`/`.vcxproj`；CMake 流程不依赖它们。
