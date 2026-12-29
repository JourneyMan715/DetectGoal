# 项目文档

本目录按类别归档项目文档；新增文档请放到对应分类目录下，并更新本索引。

## 分类

| 分类 | 目录 | 内容 |
|---|---|---|
| 设计 | [design/](design/) | 技术方案、测试计划 |
| 流程 | [process/](process/) | 团队工作流与报告计划、规范、代码量统计 |
| 构建 | [build/](build/) | CMake 构建说明、本机 preset 示例、环境配置 |
| 优化 | [optimization/](optimization/) | 优化说明（Fast* 函数、ROI 扩大策略等） |
| 测试 | [test/](test/) | 测试记录（脚本自动生成） |
| 汇报 | [presentation/](presentation/) | 当前进度 PPT（由 `scripts/make_ppt.py` 生成） |
| Issue | [issues/](issues/) | 问题与改进建议的 issue 文档 |
| 归档 | [legacy/](legacy/) | 已归档的 Visual Studio Open Folder 配置 |

## 文档列表

> 版本说明：当前 `main.cpp` 为**模式 1–5 + 测试模式 6**（1 图片找参考、2 视频找单参考、3 多参考预留、4 卡尔曼预留、5 模式 2 的测试版、6 模式 5 + 多线程多目标）；模式 5 详见通俗版 §13，模式 6 详见通俗版 §14 和 [模式 6 说明](design/模式6说明.md)；请先读 [项目实现说明（通俗版）](design/当前技术路线-通俗版.md)。本目录中关于 11 模式完整实验版的详细文档（当前技术路线、主程序流程与架构、多参考模板判定策略、全图发现优化建议、相关 Issue 等）保留作开发过程记录，不再与当前 `main.cpp` 一一对应；旧 `main.cpp` 备份在 [doc/legacy/main_11modes.cpp](legacy/main_11modes.cpp)。


### design/ 设计与测试

- [技术方案](design/技术方案.md) — 约束、架构、数据结构、NCC/直方图/卡尔曼、Qt 界面、风险与前置整改
- [测试计划](design/测试计划.md) — 测试层级、用例矩阵、指标、真值/结果格式、验收标准
- [主程序流程与架构](design/主程序流程与架构.md) — main.cpp 的模式、流程、数据结构、函数索引、参数与审查要点
- [多参考模板判定策略](design/多参考模板判定策略.md) — 同一目标多参考模板的候选生成与判定策略讨论（仍单目标）
- [项目实现说明（通俗版）](design/当前技术路线-通俗版.md) — 先看这个：模式 1–5 + 测试模式 6 的项目故事（想法→功能→优化）、当前流程与报告/PPT 提纲
- [模式 5 线程池运行说明](design/模式5线程池运行说明.md) — 固定 4 线程池、任务来源、SEARCH/TRACK 流程图与读图说明
- [模式 5 NCC 加速来源说明](design/模式5_NCC加速来源说明.md) — 与滑动窗口 NCC 对比：哪些是搜索空间优化，哪些是积分图/并行/计时器
- [模式 5 检测逻辑图](design/模式5检测逻辑图.png) — SEARCH / TRACK / 预测帧的判定流程与当前阈值
- [模式 6 说明](design/模式6说明.md) — 多目标输入、每个目标组只保留最优目标、测试结果与当前限制
- [多目标多线程任务图](design/多目标多线程任务图.png) — 模式 6 的多目标/后台发现/线程池任务关系图

### process/ 流程与规范

- [团队工作流与报告计划](process/团队工作流与报告计划.md) — 分工、两周半排期、Git 流程、报告章节与交付清单
- [规范](process/规范.md) — 代码与目录约定
- [代码量统计](process/代码量统计.md) — 代码量快照、统计口径和报告附录建议
- [工作记录](process/工作记录.md) — 已完成的全部工作与改动时间线（每次改动后追加）

### build/ 构建与环境

- [CMake 构建说明](build/CMake构建说明.md) — 拉取后无需 `.sln`，VS/VS Code 使用 CMake 配置、运行的方法
- [preparations.md](build/preparations.md) — 环境配置与前期准备
- [CMakeUserPresets.example.json](build/CMakeUserPresets.example.json) — 本机 preset 示例（复制到项目根目录改名使用）

### optimization/ 优化

- [优化说明](optimization/优化说明.md) — 灰度转换 / 裁剪 / 颜色直方图的 fast 实现与实测数据、ROI 扩大策略
- [全图发现优化建议（A2 / A3 / A4 / A5）](optimization/全图发现优化建议-A2A3A4A5.md) — 主参考粗筛、按需/降频、跳过稳定组、降低发现分辨率的实施建议（待评审）

### test/ 测试记录

- [测试记录](test/测试记录.md) — 测试与耗时实验记录（按编号追加归档；E1–E5 为较早一批，E6–E11 为完整运行，E12 为模式 5 粗搜优化单测，E13/E14 为模式 5 多参考测试，E15/E16 为模式 5 速度优化测试，E17 为 PRED 框显示调整，E18 为高 NCC 颜色规则，E19–E21 为 BC 开关测试（E20 提前退出），E22/E24 为已删除模式 7 的历史测试记录，E23/E25 为模式 6 多目标测试，E26 为模式 5 回归测试；旧的 11 模式记录在 `legacy/old_test_records/`）

### scripts/ 辅助脚本

- [scripts/README.md](../scripts/README.md) — 测试脚本、代码量统计与 PPT 生成脚本的用法

### presentation/ 汇报材料

- [GoalDetect-进度汇报.pptx](presentation/GoalDetect-进度汇报.pptx) — 当前进度汇报（10 页；模式 3/4 明确标为预留/尚未实现；模式 5/6 为测试模式；耗时页使用最近完整运行 E6–E11；总结页当前到 E26；含演讲备注）
- 生成方式：`python scripts/make_ppt.py`
### issues/ 问题与改进

- [Issue：目标丢失后的重捕策略与 NCC 阈值设置优化](issues/Issue-目标丢失与重捕优化.md)
- [Issue：搜索卡顿与 NCC 开销记录](issues/Issue-搜索卡顿与NCC优化.md) — 实测数据、NCC 工作量估算、少搜几帧与优化方向（讨论中）
- [Issue：全图多峰发现耗时优化与 NCC 算法升级](issues/Issue-全图多峰发现耗时优化.md) — 7 张 jpg 参考 1.8 s/次的原因、术语定义与 A/B/C 三类优化项（待评审）

### legacy/ 归档

- [legacy/README.md](legacy/README.md) — 已归档的 Visual Studio Open Folder 配置与跨 IDE/编译器配置约定

## 约定

- 设计决策改变时同步更新本目录文档，并在提交信息中说明。
- 报告内容从这些文档提取，实验数字必须能追溯到测试配置、数据与代码提交。
- 本文档目录不修改现有源码；涉及代码整改的事项只作为排期任务记录。
- **以后所有工作都要写文档并归类**：新文档放进对应分类目录（design / process / build / optimization / issues），并在本索引登记；
- 每次改动（功能 / 修复 / 优化）完成后，在 [process/工作记录.md](process/工作记录.md) 追加一条记录。
- 测试数据放 doc/test/（由 scripts/run_tests.ps1 生成）；代码量由 scripts/count_code.ps1 生成；辅助脚本统一放 scripts/。
