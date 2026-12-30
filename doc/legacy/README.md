# 历史归档

本目录保存旧 11 模式版本、旧测试和旧配置，只用于查阅历史；当前代码和文档请看 [doc/README.md](../README.md)。

## old_docs/

- [old_docs/README.md](old_docs/README.md) — 重置前 11 模式/早期规划文档的分类说明。
- 包含旧版当前技术路线、主程序流程与架构、技术方案、测试计划、优化建议、issue、团队计划和构建说明。

## main_11modes.cpp

- 原位置：仓库根目录 `main.cpp`。
- 内容：重置前的完整实验版，包含多参考、BC、后台线程、多目标、分组参考等 11 个模式。
- 当前主程序已重写为模式 1–6；本文件只作历史参考，不能直接与当前测试脚本/文档配套使用。

## old_test_records/

- [old_test_records/README.md](old_test_records/README.md) — 旧测试归档说明。
- [old_test_records/测试记录_11modes.md](old_test_records/测试记录_11modes.md) — 旧 11 模式测试汇总。
- 目录内保留旧日志。

## CppProperties.visual-studio-open-folder.json

- 原位置：仓库根目录 `CppProperties.json`。
- 用途：Visual Studio “打开文件夹”（非 CMake）模式下的 C/C++ IntelliSense 配置。
- 当前工程构建以 CMake 和 MSVC 命令行脚本为准；这个配置不再放回根目录。
- 恢复时先按当前环境重新检查路径和架构。

## 当前配置约定

当前工程使用：

- `CMakeLists.txt`、`CMakePresets.json`：共享构建配置；
- `CMakeUserPresets.json`：本机配置，不提交；
- `scripts/run_tests.ps1`：当前实际编译和测试入口；
- `.vscode/`、`.vs/`：本机 IDE 状态，不提交。

当前主程序没有 Qt 界面，OpenCV 用于读取、显示和画框。
