# -*- coding: utf-8 -*-
"""画模式 5 的线程池与运行流程图（Pillow，中文字体）。"""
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
RED_L = (255, 239, 238)

FONT_REG = r"C:\Windows\Fonts\msyh.ttc"
FONT_BOLD = r"C:\Windows\Fonts\msyhbd.ttc"


def font(size, bold=False):
    return ImageFont.truetype(FONT_BOLD if bold else FONT_REG, size)


def text(d, xy, s, f, fill=NAVY, anchor="la", spacing=6):
    if "\n" in s:
        d.multiline_text(xy, s, font=f, fill=fill, anchor=anchor, spacing=spacing)
    else:
        d.text(xy, s, font=f, fill=fill, anchor=anchor)


def rrect(d, box, radius, fill, outline=BORDER, width=3, shadow=True):
    x0, y0, x1, y1 = box
    if shadow:
        d.rounded_rectangle((x0 + 8, y0 + 10, x1 + 8, y1 + 10), radius, fill=(229, 234, 243))
    d.rounded_rectangle(box, radius, fill=fill, outline=outline, width=width)


def arrow(d, p0, p1, color=MUTED, width=5, head=16, dashed=False):
    import math

    x0, y0 = p0
    x1, y1 = p1
    dx, dy = x1 - x0, y1 - y0
    length = math.hypot(dx, dy)
    if length < 1:
        return
    ux, uy = dx / length, dy / length
    # 线留出箭头长度
    ex, ey = x1 - ux * head, y1 - uy * head
    if dashed:
        dash, gap = 14, 11
        t = 0.0
        while t < length - head:
            s = t / length
            e = min(t + dash, length - head) / length
            d.line([(x0 + dx * s, y0 + dy * s), (x0 + dx * e, y0 + dy * e)], fill=color, width=width)
            t += dash + gap
    else:
        d.line([(x0, y0), (ex, ey)], fill=color, width=width)
    # 箭头三角形
    px, py = -uy, ux
    hx, hy = x1, y1
    bx, by = x1 - ux * head, y1 - uy * head
    d.polygon([(hx, hy), (bx + px * head * 0.55, by + py * head * 0.55),
               (bx - px * head * 0.55, by - py * head * 0.55)], fill=color)


def flow_box(d, box, title, lines=(), accent=BLUE, fill=WHITE, title_size=26, body_size=21):
    rrect(d, box, 18, fill, BORDER, 2)
    x0, y0, x1, y1 = box
    d.rounded_rectangle((x0 + 8, y0 + 14, x0 + 20, y1 - 14), 6, fill=accent)
    text(d, (x0 + 38, y0 + 16), title, font(title_size, True), NAVY)
    if lines:
        text(d, (x0 + 38, y0 + 58), "\n".join(lines), font(body_size), MUTED, spacing=4)


def label(d, xy, s, color=MUTED, size=21, bold=False, anchor="la"):
    text(d, xy, s, font(size, bold), color, anchor)


def main():
    img = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(img)

    # ---- 标题 ----
    text(d, (80, 42), "模式 5：固定线程池与运行流程", font(68, True), NAVY)
    text(d, (84, 136), "同一目标多参考图；SEARCH 用全部参考 × 全部尺度，TRACK 只用上次命中的参考 × 最近 3 个尺度",
         font(30), MUTED)

    # ---- 顶部：固定线程池 ----
    rrect(d, (60, 200, 2340, 752), 30, WHITE, (196, 220, 215), 3)
    d.rounded_rectangle((60, 200, 2340, 250), radius=30, fill=(238, 252, 249))
    label(d, (90, 214), "① 固定线程池：4 个常驻 worker，所有搜索复用", TEAL, 34, True)

    # 任务来源
    label(d, (100, 270), "任务来源", NAVY, 25, True)
    sources = [
        ("后台粗搜线程（仅 SEARCH）", "0.25× 全图 · 全部参考×尺度 · 跳点 2", "12 个/次", AMBER, AMBER_L),
        ("主线程：SEARCH 精搜", "当前帧 ROI 原图 · 全部参考×尺度", "12 个/次", BLUE, BLUE_L),
        ("主线程：TRACK 检测帧", "0.5× ROI 粗找 + 原图精找 · 当前参考×3 尺度", "3 + 3 个/检测", GREEN, GREEN_L),
    ]
    sy = 308
    for title, body, badge, accent, fill in sources:
        box = (96, sy, 585, sy + 92)
        rrect(d, box, 16, fill, (226, 232, 242), 2)
        d.rounded_rectangle((104, sy + 14, 116, sy + 78), 6, fill=accent)
        text(d, (132, sy + 12), title, font(24, True), NAVY)
        text(d, (132, sy + 48), body, font(19), MUTED)
        # badge
        tw = d.textlength(badge, font=font(18, True))
        d.rounded_rectangle((565 - tw - 16, sy + 10, 565, sy + 38), 8, fill=(255, 255, 255), outline=(225, 230, 240))
        text(d, (565 - tw - 8, sy + 14), badge, font(18, True), accent)
        sy += 100

    # 队列
    rrect(d, (640, 300, 900, 660), 20, AMBER_L, (235, 207, 160), 2)
    text(d, (670, 324), "任务队列", font(30, True), NAVY)
    text(d, (670, 378), "任务 = 图 + 模板", font(21), MUTED)
    text(d, (670, 418), "2 参考 × 6 尺度", font(22, True), AMBER)
    text(d, (670, 454), "= 12 个任务", font(22, True), AMBER)
    text(d, (670, 502), "最多 4 个同时执行", font(21), MUTED)
    text(d, (670, 544), "队列里的任务等", font(19), MUTED)
    text(d, (670, 574), "worker 空出来再取", font(19), MUTED)
    text(d, (670, 616), "预测帧：0 个任务", font(19, True), GREY)

    # 线程池 workers
    rrect(d, (940, 280, 1610, 660), 24, TEAL_L, (186, 227, 220), 2)
    text(d, (970, 300), "固定线程池", font(30, True), TEAL)
    text(d, (970, 346), "线程只创建一次；每次搜索向队列提交任务", font(21), MUTED)
    worker_boxes = [(980, 404, 1230, 520), (1280, 404, 1530, 520),
                    (980, 548, 1230, 644), (1280, 548, 1530, 644)]
    for i, b in enumerate(worker_boxes, 1):
        rrect(d, b, 16, WHITE, (197, 226, 221), 2)
        text(d, (b[0] + 24, b[1] + 14), f"worker {i}", font(24, True), TEAL)
        text(d, (b[0] + 24, b[1] + 52), "取任务 → NCC → 返回分数", font(18), MUTED)

    # 结果
    rrect(d, (1700, 290, 2300, 660), 22, BLUE_L, (190, 211, 247), 2)
    text(d, (1730, 314), "结果汇总", font(30, True), NAVY)
    text(d, (1730, 368), "取最高 NCC / 位置 / 尺度", font(22), MUTED)
    text(d, (1730, 418), "每个任务返回：", font(21, True), BLUE)
    text(d, (1730, 456), "NCC 分数、候选框、对应模板", font(20), MUTED)
    text(d, (1730, 512), "结果回到调用线程：", font(21, True), BLUE)
    text(d, (1730, 550), "后台粗搜 / 主线程使用", font(20), MUTED)

    # 共享 SAT 提示
    d.rounded_rectangle((96, 674, 2296, 738), 20, fill=(255, 255, 255), outline=(203, 222, 218), width=2)
    text(d, (122, 684), "每个搜索帧：", font(21, True), TEAL)
    text(d, (270, 684), "PrepareNccFrame 建一次 SAT1 / SAT2  →  所有 worker 只读共享  →  不按模板重复建积分图",
         font(21), NAVY)
    text(d, (122, 713), "注意：积分图加速 S_I / S_II；S_IT 仍是逐像素乘加（不能由普通积分图直接得到）。",
         font(17), MUTED)

    # 箭头：来源 → 队列
    for i in range(3):
        y = 308 + i * 100 + 46
        arrow(d, (585, y), (640, y), (185, 196, 214), 4, 12)
    # 队列 → worker
    arrow(d, (900, 470), (940, 470), TEAL, 6, 16)
    # workers → 结果
    arrow(d, (1610, 470), (1700, 470), BLUE, 6, 16)

    # ---- 底部：主线程运行流程 ----
    label(d, (80, 772), "② 主线程：模式 5 一帧的运行流程", NAVY, 34, True)

    # SEARCH 面板
    rrect(d, (60, 820, 1185, 1290), 24, WHITE, (190, 211, 247), 2)
    d.rounded_rectangle((60, 820, 1185, 874), radius=24, fill=BLUE_L)
    label(d, (88, 833), "SEARCH：全部参考 × 全部尺度", BLUE, 28, True)
    label(d, (88, 890), "每 3 → 6 → 12 帧投递一次后台粗搜；收到结果后用当前帧精搜确认。", MUTED, 20)
    search_titles = [
        ("投递后台粗搜", "每 3/6/12 帧\n0.25× 全图\n跳点步长 2", AMBER),
        ("显示 / 等待", "主线程不阻塞\n继续显示画面\n按键退出", GREY),
        ("ROI 原图精搜", "全部参考×尺度\n线程池计算\n阈值 0.45", BLUE),
        ("颜色 BC 准入", "≥ 0.60\n精搜确认 1 次\n否则继续搜索", TEAL),
        ("进入 TRACK", "记住 activeRef\n和 activeScale\n失败 3 次回 SEARCH", GREEN),
    ]
    bx, by, bw, bh, gap = 88, 935, 194, 150, 16
    for i, (t, body, accent) in enumerate(search_titles):
        flow_box(d, (bx, by, bx + bw, by + bh), t, body.split("\n"), accent=accent, title_size=22, body_size=18)
        if i < len(search_titles) - 1:
            arrow(d, (bx + bw, by + bh / 2), (bx + bw + gap, by + bh / 2), (150, 163, 185), 4, 12)
        bx += bw + gap
    text(d, (88, 1124), "后台粗搜：结果带帧号，最多落后 30 帧；收到的结果先做 ROI 精搜再计数。", font(19), MUTED)
    text(d, (88, 1162), "注意：SEARCH 全参考全尺度；只有进入 TRACK 后才会缩小搜索范围。", font(19), MUTED)
    text(d, (88, 1204), "1 次 ROI 精搜失败 → 确认清零；精搜成功 1 次 → 进入 TRACK。", font(19), MUTED)

    # TRACK 面板
    rrect(d, (1225, 820, 2340, 1290), 24, WHITE, (188, 228, 207), 2)
    d.rounded_rectangle((1225, 820, 2340, 874), radius=24, fill=GREEN_L)
    label(d, (1253, 833), "TRACK：上次命中参考 × 最近 3 个尺度；预测帧不计算", GREEN, 28, True)

    # 检测帧
    label(d, (1253, 890), "检测帧（每 2 帧）", NAVY, 22, True)
    det = [
        ("预测中心 ROI", "用上次位置\n+ 速度预测", BLUE),
        ("0.5× ROI 粗找", "当前参考×3尺度\n阈值 0.30", TEAL),
        ("原图 ROI 精找", "当前参考×3尺度\n阈值 0.55", GREEN),
        ("颜色 BC", "NCC≥0.70: ≥0.60\n否则 ≥0.55", ORANGE),
    ]
    dx, dy, dw, dh, dgap = 1253, 930, 230, 100, 18
    for i, (t, body, accent) in enumerate(det):
        flow_box(d, (dx, dy, dx + dw, dy + dh), t, body.split("\n"), accent=accent, title_size=22, body_size=18)
        if i < len(det) - 1:
            arrow(d, (dx + dw, dy + dh / 2), (dx + dw + dgap, dy + dh / 2), (150, 163, 185), 4, 12)
        dx += dw + dgap
    # 检测成功之后的动作，放在第二行右侧（向下弯折）
    text(d, (1253, 1050), "成功：更新位置、速度、margin；activeRef / activeScale 继续使用上次命中的结果。",
         font(19), MUTED)

    # 预测帧
    label(d, (1253, 1090), "预测帧（其余帧）", NAVY, 22, True)
    pred = [
        ("不搜 NCC", "0 个线程池任务", GREY),
        ("PRED 用上次 NCC 框", "不按速度外推\n检测帧 ROI 仍用速度", ORANGE),
        ("画橙色 PRED", "检测帧画绿框", ORANGE),
    ]
    px, py, pw, ph, pgap = 1253, 1120, 300, 98, 20
    for i, (t, body, accent) in enumerate(pred):
        flow_box(d, (px, py, px + pw, py + ph), t, body.split("\n"), accent=accent, title_size=20, body_size=16)
        if i < len(pred) - 1:
            arrow(d, (px + pw, py + ph / 2), (px + pw + pgap, py + ph / 2), (150, 163, 185), 4, 12)
        px += pw + pgap

    # 丢失回 SEARCH
    # 画在 TRACK 面板的右下角（预测行下面）
    d.rounded_rectangle((1253, 1222, 2308, 1266), 10, fill=RED_L, outline=(242, 199, 196), width=2)
    text(d, (1275, 1230), "连续 3 次检测失败 → 回 SEARCH，清空 activeRef，重新用全部参考 × 全部尺度搜索",
         font(19, True), RED)

    # 页脚
    text(d, (80, 1312), "E26（BC开，最新）：567 帧 / 20.0 s，35.3 ms/帧，TRACK=176；E21（BC关）：581 帧，TRACK=580（锁到背景）。",
         font(19), MUTED)
    text(d, (2320, 1312), "GoalDetect · 模式 5 测试版", font(18, True), TEAL, anchor="ra")

    out = Path(r"D:\Codes\Cpp_Codes\Project1_GoalDetect\doc\design\模式5线程池运行图.png")
    out.parent.mkdir(parents=True, exist_ok=True)
    img.save(out)
    print("saved", out)


if __name__ == "__main__":
    main()
