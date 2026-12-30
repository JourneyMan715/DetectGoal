# scripts

项目辅助脚本（不要放到源码目录）。

| 脚本 | 作用 |
|---|---|
| `run_tests.ps1` | 编译 `main.cpp` → `build/gd_test.exe`；每次运行给每个实验分配新的 E 编号（全局递增，不覆盖旧记录）：图片、模式 2 跟踪/全图搜索、模式 3 预留、模式 4 卡尔曼、模式 5 测试版；可用 `-OnlyMode6` 单独跑模式 6；日志写 `doc/test/logs/`，汇总追加 `doc/test/测试记录.md` |
| `count_code.ps1` | 统计 `main.cpp`、`Lib/`、`test_funcs/` 的物理行与代码行，生成 `doc/process/代码量统计.md` |
| `record_current_run.ps1` | 接收程序当前运行的临时日志，自动分配 E 编号、移动日志并追加测试记录 |
| `stat_logs.ps1` | 扫描 `doc/test/logs/E*_mode*.log`，生成 `doc/test/日志统计.md` 和 `日志统计.csv` |
| `make_ppt.py` | 用 `python-pptx` 生成当前进度汇报 PPT：`doc/presentation/GoalDetect-进度汇报.pptx`（10 页，含备注和耗时柱状图） |
| `make_intro_slides.py` | 生成独立的 2 页项目背景/项目总体方案幻灯片：`doc/presentation/GoalDetect-项目背景与介绍.pptx`；不改现有进度 PPT |
| `make_threadpool_diagram.py` | 用 Pillow 生成模式 5 线程池与运行流程图：`doc/design/模式5线程池运行图.png` |
| `make_ncc_speed_diagram.py` | 用 Pillow 生成模式 5 与滑动窗口 NCC 的加速来源图：`doc/design/模式5_NCC加速来源图.png` |
| `make_detection_logic_diagram.py` | 用 Pillow 生成模式 5 检测逻辑流程图：`doc/design/模式5检测逻辑图.png` |
| `make_multitarget_thread_diagram.py` | 用 Pillow 生成模式 6 多目标多线程任务图：`doc/design/多目标多线程任务图.png` |
| `gen_multi_test.cpp` | 合成 2 目标视频生成器（可给模式 6 做烟测；生成的视频在 `build/multi_test.avi`） |

## 用法

```powershell
# Windows PowerShell 5.1（本机没有 pwsh）
powershell -ExecutionPolicy Bypass -File scripts\run_tests.ps1
powershell -ExecutionPolicy Bypass -File scripts\run_tests.ps1 -Seconds 20
powershell -ExecutionPolicy Bypass -File scripts\run_tests.ps1 -SkipBuild   # 不重新编译
powershell -ExecutionPolicy Bypass -File scripts\run_tests.ps1 -OnlyMode5 -Seconds 12  # 只跑模式 5 并追加一条记录
powershell -ExecutionPolicy Bypass -File scripts\run_tests.ps1 -OnlyMode6 -Seconds 20  # 只跑模式 6
powershell -ExecutionPolicy Bypass -File scripts\count_code.ps1
powershell -ExecutionPolicy Bypass -File scripts\stat_logs.ps1
```

- `run_tests.ps1` 的 `-Seconds` 默认 20：模式 2 的两个耗时实验和模式 5 各跑 `-Seconds` 秒；
- 每次运行都会追加新的 E 编号（当前到 E37，下一次完整运行就是 E38–E43；模式 6 用 `-OnlyMode6` 单独追加），不再覆盖 `doc/test/测试记录.md`；
- 原始日志在 `doc/test/logs/`，汇总在 `doc/test/测试记录.md`（按编号追加归档，不写日期；旧记录在 `doc/legacy/old_test_records/`）；
- 耗时行由程序输出：`[耗时] 图片:`、`模板准备`、`全图粗搜`、`ROI跟踪`、`ROI精搜`、脚本自动计算次数与平均。
- 模式 6 的日志使用 `{DETECT}` / `{PREDICT}` 而不是 `{TRACK}` / `{SEARCH}`，所以 `Get-VideoStats` 的 TRACK/SEARCH 字段不适用于模式 6。

## 生成 PPT

```powershell
python scripts/make_ppt.py
```

需要 `python-pptx`（本机可用 DSH 自带的 Python，已安装 python-pptx）。
输出：`doc/presentation/GoalDetect-进度汇报.pptx`（当前进度版；模式 3 在 PPT 中明确标为预留/未实现）。

## 生成模式 5 线程池图

```powershell
python scripts/make_threadpool_diagram.py
```

输出：`doc/design/模式5线程池运行图.png`（2400×1350，图内文字为中文）；读图说明在 `doc/design/模式5线程池运行说明.md`。

NCC 加速来源图：

```powershell
python scripts/make_ncc_speed_diagram.py
```

输出：`doc/design/模式5_NCC加速来源图.png`；读图说明在 `doc/design/模式5_NCC加速来源说明.md`。

检测逻辑图：

```powershell
python scripts/make_detection_logic_diagram.py
```

输出：`doc/design/模式5检测逻辑图.png`；对应流程说明在 `doc/design/模式5_NCC加速来源说明.md`。

## 脚本里的本机路径

`run_tests.ps1` 顶部写死了本机工具链路径（`vcvars64.bat`、OpenCV include/lib/bin），换机器时改这几行即可。

## 模式 5（模式 2 的测试版）

- 模式 5 是模式 2 的测试版（实验版），模式 2 保持不变；模式 5 已纳入 `run_tests.ps1` 的完整运行。
- 模式 5 的 BC 颜色确认默认开启；关闭用 `-Mode5NoBc`，会向程序传 `--no-bc`。
- 只测试模式 5 并追加归档（自动分配新编号）：

```powershell
powershell -ExecutionPolicy Bypass -File scripts\run_tests.ps1 -OnlyMode5 -Seconds 12
powershell -ExecutionPolicy Bypass -File scripts\run_tests.ps1 -OnlyMode5 -Mode5NoBc -Seconds 20
```

- 单独试跑命令（不归档，仅用于界面观察）：

```powershell
build\gd_test.exe 5 cases\img\redcar_reference_01_02.png cases\video\huanqiu_video01.mp4
```

- 模式 5 当前实现：多参考（菜单文件窗口一次多选，最多 6 张）、固定 4 线程池、积分图每个搜索帧只建一次、TRACK 只搜上次命中的参考 + 最近 3 个尺度、ROI 先 0.5× 粗找再原图精找、BC 颜色确认开关（默认开，`--no-bc`/菜单可关；开启时 SEARCH 准入 0.60、TRACK 退出 0.55、NCC≥0.70 时 BC≥0.60）、后台粗搜（0.25×、跳点步长 2）、隔帧检测 + PRED 框、1 ms 计时器帧率封顶；具体参数见通俗版 §13。
- 最新测试：E19（BC 开）480 帧 / 41.9 ms，TRACK=124；E21（BC 关）581 帧 / 34.4 ms，TRACK=580，但第 1 帧锁到背景；E20 只运行 2.3 s 提前退出。E18 验证 TRACK 高 NCC 颜色规则；E17 将 PRED 框改为上一次 NCC 框；E15/E16 把 TRACK 从 16 帧提升到 104 帧。更早的 E12（单参考）后台粗搜平均 11.1 ms；E13/E14 多参考未改善识别。
