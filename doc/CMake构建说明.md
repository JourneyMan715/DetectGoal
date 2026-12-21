# CMake 构建与运行说明（默认 OpenCV，Qt 可选）

- 日期：2026-12-21
- 目标：拉取项目后**不需要 `.sln`/`.vcxproj`**，Visual Studio 和 VS Code 都通过 CMake 构建、运行。
- 协作默认：**只要求 OpenCV，不要求 Qt**。队友不需要安装 Qt，直接构建 `testFunctions`。
- Qt 测试/界面：由 CMake cache 变量 `GOAL_DETECT_ENABLE_QT` 控制，默认 `OFF`；需要 Qt 的机器在本机 preset 中设为 `ON`。
- 相关共享文件：[CMakeLists.txt](../CMakeLists.txt)｜[CMakePresets.json](../CMakePresets.json)
- 本机用户模板：[CMakeUserPresets.example.json](CMakeUserPresets.example.json)

## 1. 两种模式

默认 `GOAL_DETECT_ENABLE_QT=OFF` 时：

- 不调用 `find_package(Qt6)`，不需要 Qt 安装。
- 只有 `testFunctions` 可执行 target（源文件 [test-Functions.cpp](../test-Functions.cpp)，当前位于根目录；CMake 也会查找 `tests/` 下的同名文件）。
- 适合队友的 Visual Studio 协作环境。

设置 `GOAL_DETECT_ENABLE_QT=ON` 时：

- 增加 `Project1_GoalDetect` Qt 测试 target，源文件 [qt_test.cpp](../qt_test.cpp)。
- 该 target 链接 Qt6 并自动执行 `windeployqt`。
- 适合安装了 Qt 的机器；本机当前使用 ON。

两个测试文件都含 `main()`，所以必须分成独立 target。正式主程序/UI target 尚未接入。

## 2. 共享配置与本机配置

| 文件 | 是否提交 | 内容 |
|---|---|---|
| [CMakeLists.txt](../CMakeLists.txt) | 是 | target、源码、OpenCV 链接、可选 Qt |
| [CMakePresets.json](../CMakePresets.json) | 是 | 隐藏的通用基础 preset（生成器、架构、构建目录）；**不含本机依赖路径** |
| `CMakeUserPresets.json` | **否（.gitignore 已忽略）** | 每人本机的 `OpenCV_DIR`；Qt 用户额外填 `CMAKE_PREFIX_PATH` 和 `GOAL_DETECT_ENABLE_QT=ON` |
| `.vscode/`、`.vs/` | 否 | 本机 IDE 状态和 IntelliSense 配置 |

共享基础 preset 已设为 `hidden`，实际能看到并选择的配置来自本机 `CMakeUserPresets.json`。

## 3. 队友（不需要 Qt）的一次性设置

1. 把 [CMakeUserPresets.example.json](CMakeUserPresets.example.json) 复制到项目根目录，命名为 `CMakeUserPresets.json`。
2. 只修改 OpenCV 路径：

   ```json
   "OpenCV_DIR": "C:/opencv/build",
   "GOAL_DETECT_ENABLE_QT": "OFF"
   ```

   - `OpenCV_DIR` 填含 `OpenCVConfig.cmake` 的目录，例如 `D:/opencv/build`；使用 `D:/opencv/build/x64/vc16/lib` 下的配置也可以。
   - 路径用 `/` 分隔。
   - 不需要填写 `CMAKE_PREFIX_PATH`，不需要安装 Qt。
3. 不要提交 `CMakeUserPresets.json`。

当前 CMake 要求 OpenCV 使用 **world** 构建（`opencv_world...`，当前环境是 4.14.0）。如果队友的 OpenCV 不是 world 构建，需要调整 [CMakeLists.txt](../CMakeLists.txt) 中 `find_package(OpenCV REQUIRED COMPONENTS world)` 的组件列表。

Visual Studio：

1. **文件 → 打开 → 文件夹**，选项目根目录。
2. 等待 CMake 识别 [CMakeLists.txt](../CMakeLists.txt)，选择 preset **本机 MSVC + OpenCV**。
3. **视图 → 其他窗口 → CMake 目标**，找到 `testFunctions`，**设为启动项**。
4. 生成后按 `F5` 或 `Ctrl+F5`。

此时 CMake 不会查找 Qt，也不会生成 `Project1_GoalDetect` Qt target。

## 4. 需要 Qt 的机器

在本机 `CMakeUserPresets.json` 的 cacheVariables 中启用：

```json
"CMAKE_PREFIX_PATH": "C:/Qt/6.13.0/msvc2022_64",
"OpenCV_DIR": "C:/opencv/build",
"GOAL_DETECT_ENABLE_QT": "ON"
```

preset 的显示名可以改成 **本机 MSVC + OpenCV + Qt**。本机当前 `CMakeUserPresets.json` 已经是这个配置（`D:/QT/6.13.0/msvc2022_64`、`D:/opencv/build`、`GOAL_DETECT_ENABLE_QT=ON`）。

- `CMAKE_PREFIX_PATH` 填 Qt 安装根目录（其下有 `lib/cmake/Qt6/Qt6Config.cmake`）。
- 需要 Qt/OpenCV 使用 **MSVC x64** 版本；不能和 MinGW 库混用。
- Qt target：`Project1_GoalDetect`，源文件 [qt_test.cpp](../qt_test.cpp)，构建后自动执行 `windeployqt`。本机 F5 配置运行它。

VS Code 的本机 `.vscode/tasks.json`、`.vscode/launch.json` 已使用这个 Qt-enabled preset，且 F5 的构建任务只构建 `Project1_GoalDetect`。这些是本机文件、不提交。

命令行等价命令：

```powershell
cmake --preset "Visual Studio Community 2026 Release - amd64"
cmake --build "out/build/Visual Studio Community 2026 Release - amd64" --config Debug
```

## 5. 常见错误

- **队友机器找不到 Qt / 要求 Qt**：确认 preset 中 `GOAL_DETECT_ENABLE_QT` 是 `OFF`（默认值），并确认 CMake 用的是当前 `CMakeLists.txt`；OFF 时不会调用 `find_package(Qt6)`。
- **Qt6 找不到（仅 Qt 用户）**：确认 `GOAL_DETECT_ENABLE_QT=ON`、`CMAKE_PREFIX_PATH` 指向 Qt 根目录，且 CMake Tools 选中的是本机 Qt preset。
- **OpenCV 找不到**：确认 `OpenCV_DIR` 指向含 `OpenCVConfig.cmake` 的目录；OpenCV 需要 world 构建。
- **CMake 使用了共享基础 preset（命令里没有 `OpenCV_DIR`）**：共享基础 preset 已隐藏，正常只能选到本机 preset；如果 IDE 还保留旧状态，执行一次 **CMake: Select Configure Preset** 或重载窗口。
- **生成器找不到**：共享基础 preset 使用 `Visual Studio 18 2026`；VS 版本不同请在本机 preset 中换生成器。
- **运行缺 OpenCV DLL**：`testFunctions` 依赖 OpenCV；本机 `.vscode` 的 F5 环境已加入 `D:/opencv/build/x64/vc16/bin`，VS 使用者需要把 OpenCV 的 bin 目录加入进程 PATH，或发布时复制 DLL。
- **运行缺 Qt DLL（仅 Qt 用户）**：`Project1_GoalDetect` 构建后由 `windeployqt` 复制 Qt DLL 和平台插件；如果手动移动 exe，需要带上这些 DLL 和插件目录。

## 6. 当前限制

- 当前 `Project1_GoalDetect` 编译 [qt_test.cpp](../qt_test.cpp)（仅 `GOAL_DETECT_ENABLE_QT=ON`），`testFunctions` 编译 [test-Functions.cpp](../test-Functions.cpp)；[main.cpp](../main.cpp) 没有加入 target，加入前必须保证整个可执行目标只有一个 `main()`。
- `test-Functions.cpp` 使用 `#include "Lib/includes.hpp"` 和 `./case_test/jpg/...` 相对路径；因此 `testFunctions` 已把项目根目录加入 include 路径，并把调试工作目录设为项目根目录。
- 当前仓库没有 `tests/` 目录；`testFunctions` 会自动在根目录或 `tests/` 下查找 `test-Functions.cpp`。
- 根目录当前没有旧 `.sln`/`.vcxproj`；CMake 流程不依赖它们。
