# 已归档的 Visual Studio 配置

## CppProperties.visual-studio-open-folder.json

- 原位置：仓库根目录 `CppProperties.json`
- 归档日期：2026-12-20
- 用途：Visual Studio 的 **“打开文件夹”（非 CMake）** 模式下的 C/C++ IntelliSense 配置。
- 归档原因：
  - 团队构建统一以 CMake 为准；Visual Studio 通过“打开文件夹 + CMake”或 CMake 生成的项目时，IntelliSense 由 CMake 提供，不再读取 `CppProperties.json`。
  - 原配置使用 `msvc_x86` / `windows-msvc-x86`，而当前工程使用 x64 的 MSVC Qt（`msvc2022_64`）和 x64 的 OpenCV，配置已经过时。
  - 根目录保留它会让成员误以为它是共享构建配置。

### 需要恢复时

只在明确要在 Visual Studio 中使用**非 CMake 的“打开文件夹”**模式时使用：

1. 把本文件复制回仓库根目录。
2. 重命名为 `CppProperties.json`。
3. 根据本机 Qt/OpenCV/编译器版本重新检查路径与架构（不要直接照搬旧 x86 配置）。

正常协作不需要恢复。

## 当前 IDE / 配置分工约定

| 文件/位置 | 是否共享 | 作用 |
|---|---|---|
| `CMakeLists.txt`、`CMakePresets.json` | 共享，进 Git | 构建、目标、依赖、编译器/生成器的唯一来源 |
| `CMakeUserPresets.json` | 本机，已在 `.gitignore` 中忽略 | 每台机器自己的 Qt/OpenCV 路径等；不含在共享配置中 |
| `CppProperties.json` | 不再保留在根目录 | 仅 VS 非 CMake Open Folder 使用；已归档到本目录 |
| `.vscode/` | 本机，已在 `.gitignore` 中忽略 | VS Code 的 IntelliSense/任务/调试配置，不能作为构建依据 |
| `.vs/` | 本机，已忽略 | Visual Studio 本机状态 |
| `GoalDetect.sln`、`GoalDetect.vcxproj` | 当前不在仓库 | 旧解决方案已移除；如仍需使用，可从 Git 历史恢复 |

### VS Code 的 `c_cpp_properties.json`

VS Code 的 C/C++ 扩展不直接读取 CMake，因此本机仍需要 IntelliSense 配置来源，可以是：

1. 保留 `.vscode/c_cpp_properties.json`（当前做法，本机有效，已忽略，不污染根目录）；或
2. 将 C/C++ 扩展的配置提供程序设为 CMake Tools，由 CMake 提供 include/宏；这样可去掉手写路径，但要求 CMake 配置稳定、已选择正确的 preset/kit。

CMake 的 Qt/OpenCV 依赖查找与链接已经接入；但核心主目标仍在迁移中，且 CMake Tools 配置提供程序此前不稳定，因此当前仍保留 `.vscode/c_cpp_properties.json` 作为本机 IntelliSense 后备。**任何绝对路径都不应复制进共享构建配置。**

### 跨编译器说明

- 当前 Qt 为 `msvc2022_64`，OpenCV 为 vc16/x64，二者都是 **MSVC x64** 构建。Visual Studio 和 VS Code 只要都使用 MSVC x64 即可共享本仓库的 CMake 配置。
- “跨编译器”如果是 MSVC 与 MinGW 混用：需要各自安装匹配的 Qt 和 OpenCV，并在 CMake 中增加对应的 configure preset / 工具链；仅修改 `cppproperties` 无法解决 ABI 和库不匹配。
- 共享 `CMakePresets.json` 已不再写本机路径；每人的 Qt/OpenCV 路径写在项目根目录、已被忽略的 `CMakeUserPresets.json` 中。详细步骤见[CMake 构建与运行说明](../build/CMake构建说明.md)。

## main_11modes.cpp

- 原位置：仓库根目录 `main.cpp`
- 归档日期：2026-12-29
- 内容：重置前的完整实验版（11 个模式：多参考、BC 验证、后台线程、多目标、每组参考、性能打点等）。
- 归档原因：用户要求把 `main.cpp` 重置为四模式精简版（1 图片找参考、2 视频找单参考（NCC+ROI+速度预测+找/跟状态机）、3 多参考预留、4 卡尔曼预留）。
- 恢复方式：把本文件复制回根目录并改名为 `main.cpp`；注意它配套的测试脚本/文档是 11 模式版本。

## old_test_records/

- 原位置：`doc/test/测试记录.md` 与 `doc/test/logs/`
- 归档日期：2026-12-29
- 内容：11 模式完整实验版（模式 1–11、后台线程、多目标、分组参考等）的测试记录与 95 个原始日志。
- 原因：`main.cpp` 重置为四模式精简版，当前测试归档从 2026-12-29 重新开始（见 `doc/test/测试记录.md`）。
