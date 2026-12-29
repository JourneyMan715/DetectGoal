# -*- coding: utf-8 -*-
"""画出滑动窗口 NCC 与模式 5 的速度差异来源。"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

W, H = 2400, 1350
BG = (247, 249, 252)
WHITE = (255, 255, 255)
NAVY = (15, 30, 46)
MUTED = (84, 100, 120)
BORDER = (216, 223, 235)

BLUE = (37, 99, 235)
BLUE_L = (234, 241, 255)
TEAL = (14, 159, 138)
TEAL_L = (231, 247, 244)
AMBER = (197, 139, 42)
AMBER_L = (255, 247, 232)
GREEN = (22, 163, 74)
GREEN_L = (231, 250, 238)
ORANGE = (228, 125, 18)
ORANGE_L = (255, 242, 226)
GREY = (105, 120, 140)
GREY_L = (242, 246, 251)
RED = (194, 65, 60)

FONT_REG = r"C:\Windows\Fonts\msyh.ttc"
FONT_BOLD = r"C:\Windows\Fonts\msyhbd.ttc"


def font(size, bold=False):
    return ImageFont.truetype(FONT_BOLD if bold else FONT_REG, size)


def text(d, xy, s, f, fill=NAVY, anchor="la", spacing=5):
    if "\n" in s:
        d.multiline_text(xy, s, font=f, fill=fill, anchor=anchor, spacing=spacing)
    else:
        d.text(xy, s, font=f, fill=fill, anchor=anchor)


def rrect(d, box, radius, fill, outline=BORDER, width=2, shadow=True):
    x0, y0, x1, y1 = box
    if shadow:
        d.rounded_rectangle((x0 + 7, y0 + 9, x1 + 7, y1 + 9), radius, fill=(230, 235, 244))
    d.rounded_rectangle(box, radius, fill=fill, outline=outline, width=width)


def pill(d, xy, s, fg, bg, size=21):
    x, y = xy
    w = d.textlength(s, font=font(size, True))
    d.rounded_rectangle((x, y, x + w + 32, y + 40), 20, fill=bg)
    text(d, (x + 16, y + 5), s, font(size, True), fg)
    return x + w + 32


def main():
    img = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(img)

    text(d, (70, 38), "滑动窗口 NCC → 模式 5：速度从哪里来", font(64, True), NAVY)
    text(d, (74, 130), "NCC 公式没变；提升主要来自少算位置 / 尺度 / 参考 / 帧，再加并行、复用与计时器。",
         font(28), MUTED)

    # ---------------- 左上：原始滑动窗口 ----------------
    rrect(d, (60, 190, 820, 800), 26, WHITE, (207, 216, 232), 2)
    d.rounded_rectangle((60, 190, 820, 244), radius=26, fill=GREY_L)
    text(d, (88, 201), "原始滑动窗口 NCC", font(30, True), NAVY)
    text(d, (88, 264), "每帧 × 全部参考 × 6 个尺度 × 全图每个位置 × 模板面积", font(21), MUTED)

    # 帧 + 网格 + 滑动模板
    fx0, fy0, fx1, fy1 = 110, 330, 760, 570
    d.rectangle((fx0, fy0, fx1, fy1), fill=(248, 250, 253), outline=(170, 181, 197), width=3)
    for gx in range(fx0 + 20, fx1, 28):
        d.line([(gx, fy0 + 2), (gx, fy1 - 2)], fill=(225, 231, 240), width=1)
    for gy in range(fy0 + 20, fy1, 24):
        d.line([(fx0 + 2, gy), (fx1 - 2, gy)], fill=(225, 231, 240), width=1)
    # 滑动模板位置
    for ox, oy, col in [(420, 390, (190, 205, 226)), (470, 420, (167, 188, 219)), (520, 450, ORANGE)]:
        d.rectangle((ox, oy, ox + 128, oy + 58), outline=col, width=4)
    text(d, (650, 510), "模板滑动", font(18, True), ORANGE)
    text(d, (128, 580), "每个位置都算：S_I、S_II、S_IT", font(21), MUTED)
    d.rounded_rectangle((88, 624, 792, 694), 16, fill=AMBER_L, outline=(235, 207, 160), width=2)
    text(d, (110, 638), "成本 ≈ 帧数 × 位置数 × 尺度数 × 参考数 × 模板面积", font(22, True), AMBER)
    text(d, (88, 716), "位置多、尺度多、参考多、帧多，乘起来非常大。", font(20), MUTED)
    text(d, (88, 752), "SEARCH 全图要扫，TRACK 每帧也要扫。", font(20), MUTED)

    # ---------------- 右上：5 个“少算” ----------------
    rrect(d, (850, 190, 2340, 800), 26, BLUE_L, (190, 211, 247), 2)
    text(d, (880, 201), "现在：5 处减少 NCC 计算（算法 / 搜索空间）", font(30, True), BLUE)
    cards = [
        ("全图粗搜先降到 0.25×，跳点步长 2",
         "SEARCH 粗搜；位置约 1/64、模板面积约 1/16，S_IT 约 1/1024（同尺度粗略估算）", "SEARCH", AMBER, AMBER_L),
        ("粗搜只找候选，精搜回到 ROI",
         "全图原分辨率不再逐位置扫；只在候选附近开 ROI 精搜", "SEARCH", BLUE, WHITE),
        ("TRACK 只搜上次命中的参考 + 最近 3 个尺度",
         "2 参考 × 6 尺度 = 12 个模板 → 1 参考 × 3 尺度 = 3 个（约 4× 少）", "TRACK", GREEN, GREEN_L),
        ("ROI 先 0.5× 粗找，再回原图精找",
         "TRACK 检测帧：粗找位置约 1/4；精找只在候选附近的小 ROI 里算", "TRACK", TEAL, WHITE),
        ("每 2 帧检测一次；预测帧完全不搜",
         "TRACK 的 NCC 检测约减半；预测帧线程池任务数 = 0", "TRACK", ORANGE, ORANGE_L),
    ]
    cy = 260
    for i, (title, detail, badge, accent, fill) in enumerate(cards, 1):
        rrect(d, (880, cy, 2310, cy + 90), 16, fill, (219, 226, 239), 2)
        d.ellipse((900, cy + 19, 952, cy + 71), fill=accent)
        text(d, (926, cy + 22), str(i), font(26, True), WHITE, anchor="ma")
        text(d, (976, cy + 10), title, font(23, True), NAVY)
        text(d, (976, cy + 48), detail, font(18), MUTED)
        bw = d.textlength(badge, font=font(17, True))
        d.rounded_rectangle((2282 - bw - 16, cy + 13, 2282, cy + 45), 12, fill=WHITE, outline=(216, 223, 235))
        text(d, (2282 - bw - 8, cy + 17), badge, font(17, True), accent)
        cy += 100
    text(d, (880, 772), "越粗 / 越少搜索，召回风险越高；TRACK 丢失 3 次后回 SEARCH 用全部参考全尺度重搜。",
         font(18), MUTED)

    # ---------------- 左下：公式没变 ----------------
    rrect(d, (60, 830, 1180, 1290), 24, WHITE, (198, 213, 238), 2)
    d.rounded_rectangle((60, 830, 1180, 884), radius=24, fill=BLUE_L)
    text(d, (88, 841), "NCC 公式本身没有变", font(30, True), BLUE)
    text(d, (88, 906),
         "NCC = (S_IT - S_I·S_T / n) / sqrt((S_II - S_I² / n)·(S_TT - S_T² / n))",
         font(24), NAVY)
    pill(d, (88, 960), "S_I / S_II：积分图查表 → O(1)", GREEN, GREEN_L)
    pill(d, (88, 1014), "S_IT：仍逐像素乘加 → O(w×h)", ORANGE, ORANGE_L)
    text(d, (88, 1082), "PrepareNccFrame：每个搜索帧只建一次 SAT1 / SAT2，多个模板共用。", font(21), MUTED)
    text(d, (88, 1124), "没有用 FFT；也没有把 S_IT 变成 O(1)。", font(21, True), ORANGE)
    text(d, (88, 1172), "所以：速度提升主要来自“少做位置”，不是把每个位置的 NCC 完全变成 O(1)。",
         font(20), NAVY)
    text(d, (88, 1216), "多参考本身会增加模板；TRACK 的提速来自只用 activeRef × 最近 3 个尺度。", font(19), MUTED)

    # ---------------- 右下：工程 + 计时 ----------------
    rrect(d, (1220, 830, 2340, 1290), 24, WHITE, (188, 228, 207), 2)
    d.rounded_rectangle((1220, 830, 2340, 884), radius=24, fill=TEAL_L)
    text(d, (1248, 841), "工程加速 + 计时（不是 NCC 公式变快）", font(30, True), TEAL)
    text(d, (1248, 906), "① 固定 4 线程池：线程只创建一次，搜索任务复用", font(20), MUTED)
    text(d, (1296, 940), "每次搜索不再新建 12 个线程。", font(18), MUTED)
    text(d, (1248, 990), "② 后台粗搜线程：SEARCH 全图粗搜不阻塞主线程", font(20), MUTED)
    text(d, (1296, 1024), "省的是等待，不是总计算量。", font(18), MUTED)
    text(d, (1248, 1074), "③ SAT 预建：每个搜索帧只建一次，所有 worker 共享", font(20), MUTED)
    text(d, (1296, 1108), "避免每个模板重复建积分图。", font(18), MUTED)
    text(d, (1248, 1158), "④ 1 ms 计时器：waitKey(32) 实际约 46 ms → 约 33 ms", font(20), MUTED)
    text(d, (1296, 1192), "E15 431 帧 → E16 578 帧；这不是算法改变。", font(18), ORANGE)

    # 右侧迷你柱状图
    d.rounded_rectangle((1780, 900, 2308, 1248), 18, fill=WHITE, outline=(212, 222, 236), width=2)
    text(d, (1802, 914), "每 20 s 处理帧数（越多越好）", font(19, True), NAVY)
    base_x, base_y = 1810, 1210
    bars = [("E14", 376, (171, 183, 201)), ("E15", 431, (83, 132, 196)), ("E16", 578, TEAL)]
    # 水平柱
    for i, (name, val, color) in enumerate(bars):
        yy = 970 + i * 82
        text(d, (1812, yy + 8), name, font(19, True), NAVY)
        x1 = 1880
        barw = int(val / 600 * 390)
        d.rounded_rectangle((x1, yy, x1 + barw, yy + 34), 10, fill=color)
        text(d, (x1 + barw + 10, yy + 4), str(val), font(18, True), color if color != (171, 183, 201) else MUTED)
    text(d, (1812, 1218), "E16：34.8 ms/帧 ≈ 28.7 fps", font(18, True), TEAL)

    # 页脚
    text(d, (70, 1308), "估算说明：1/64、1/16、1/1024 为同一尺度下的计算量近似；各实验同时改了多个参数，未逐项独立消融。",
         font(18), MUTED)
    text(d, (2300, 1308), "GoalDetect · 模式 5 测试版", font(18, True), TEAL, anchor="ra")

    out = Path(r"D:\Codes\Cpp_Codes\Project1_GoalDetect\doc\design\模式5_NCC加速来源图.png")
    out.parent.mkdir(parents=True, exist_ok=True)
    img.save(out)
    print("saved", out)


if __name__ == "__main__":
    main()
