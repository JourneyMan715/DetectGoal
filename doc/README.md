# 项目文档

当前版本：**V1.0（控制台基线，未包装 Qt）**。版本策略见 [版本管理](process/版本管理.md)。

本目录按类别归档当前文档。当前代码为 **模式 1–6**：

- 模式 1：图片找参考；
- 模式 2：视频找单参考；
- 模式 3：多参考（预留）；
- 模式 4：模式 5 + 高阶卡尔曼滤波（实验版）；
- 模式 5：模式 2 的测试版；
- 模式 6：模式 5 + 多线程多目标（实验版）。

模式 5、模式 6 是测试模式，不替代正式的模式 1/2。模式 7 已删除，旧测试 E22/E24 仅作为历史记录保留。核心算法为手写 NCC；OpenCV 当前用于图片/视频读取、显示和画框。

## 当前文档

### design/ 设计与实现

- [项目实现说明（通俗版）](design/当前技术路线-通俗版.md) — 先看这个：用大白话说明当前模式、流程、优化、测试结果与限制。
- [当前技术路线](design/当前技术路线.md) — 当前实现的技术路线与算法流程。
- [主程序流程与架构](design/主程序流程与架构.md) — `main.cpp` 入口和 `Lib/` 中的模式、线程、状态机、函数与参数。
- [技术方案](design/技术方案.md) — 约束、系统架构、核心算法、模式设计与后续计划。
- [测试计划](design/测试计划.md) — 当前测试脚本、测试矩阵、指标、最新结果与待补测试。
- [多参考模板判定策略](design/多参考模板判定策略.md) — 单目标多参考与多目标多参考的当前做法。
- [模式 5 线程池运行说明](design/模式5线程池运行说明.md) — 固定线程池、任务来源与 SEARCH/TRACK 流程。
- [模式 5 NCC 加速来源说明](design/模式5_NCC加速来源说明.md) — 搜索空间、积分图、线程池与 ROI 优化。
- [模式 5 检测逻辑图](design/模式5检测逻辑图.png) — 当前阈值与判定分支。
- [模式 4 说明](design/模式4说明.md) — 模式 5 + 四阶卡尔曼滤波、Lib 接口和 E36 测试
- [卡尔曼调参教程](design/卡尔曼调参教程.md) — q/R 含义、调参顺序、现象速查和四阶状态注意事项
- [模式 6 说明](design/模式6说明.md) — 多目标输入、每个目标组只保留一个最优目标、测试与限制。
- [多目标多线程任务图](design/多目标多线程任务图.png) — 模式 6 的任务关系图。

### optimization/ 优化

- [优化说明](optimization/优化说明.md) — 当前模式 5/6 的优化汇总；细节见模式 5 说明和两张图。

### issues/ 当前问题

- [当前已知问题](issues/当前已知问题.md) — 模式 5/6、预留模式和测试覆盖方面的当前限制。

### process/ 流程与记录

- [规范](process/规范.md) — 代码、文档、测试和归档约定。
- [工作记录](process/工作记录.md) — 按条目追加的历史工作记录。
- [代码量统计](process/代码量统计.md) — 当前代码量快照与统计口径。

### build/ 构建与环境

- [CMake 构建说明](build/CMake构建说明.md) — 当前 OpenCV/CMake 与脚本构建方式。
- [环境配置](build/preparations.md) — 本机 MSVC/OpenCV 环境与命令行构建准备。
- [CMakeUserPresets.example.json](build/CMakeUserPresets.example.json) — 本机 preset 示例。

### test/ 测试记录

- [测试记录](test/测试记录.md) — 按 E 编号追加的耗时与回归测试；每条记录对应 `test/logs/E<n>_*.log`。
- 当前最新：E37（模式 6 当前运行记录）；E36（模式 4 当前运行记录）；
- 完整运行目前包含模式 1、2、3/4 预留检查、5；模式 6 用 `-OnlyMode6` 单独运行；
- [日志统计](test/日志统计.md) / [日志统计 CSV](test/日志统计.csv) — 由 `scripts/stat_logs.ps1` 汇总所有 E 日志。
- 下次完整运行从 E38 开始。

### scripts/

- [scripts/README.md](../scripts/README.md) — 编译测试、代码量统计、图示和 PPT 生成脚本的用法。

### presentation/

- [GoalDetect-进度汇报.pptx](presentation/GoalDetect-进度汇报.pptx) — 当前进度汇报（10 页）。
- 生成方式：`python scripts/make_ppt.py`。
- [GoalDetect-项目背景与介绍.pptx](presentation/GoalDetect-项目背景与介绍.pptx) — 独立的 2 页项目背景/总体方案幻灯片（不改现有进度 PPT）。
- 两页图片：[第 1 页](presentation/GoalDetect-项目背景与介绍_01.png)、[第 2 页](presentation/GoalDetect-项目背景与介绍_02.png)。

## 历史归档

- [legacy/README.md](legacy/README.md) — 旧 11 模式版本和旧测试的归档说明。
- [legacy/old_docs/README.md](legacy/old_docs/README.md) — 重置前 11 模式/早期规划文档。
- [legacy/main_11modes.cpp](legacy/main_11modes.cpp) — 旧 11 模式主程序备份。
- [legacy/old_test_records/测试记录_11modes.md](legacy/old_test_records/测试记录_11modes.md) — 旧测试记录。

## 约定

- 代码与文档以当前模式 1–6 为准；旧 11 模式内容只放在 `legacy/`。
- 实验按 E 编号追加，不写日期；日志放 `doc/test/logs/`。
- 每次功能、修复或优化完成后，在 [process/工作记录.md](process/工作记录.md) 追加记录。
- 代码量由 `scripts/count_code.ps1` 生成；测试由 `scripts/run_tests.ps1` 归档。
