# -*- coding: utf-8 -*-
"""多目标检测的多线程任务分配示意图（建议方案）。"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

W, H = 2400, 1650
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


def text(d, xy, s, f, fill=NAVY, anchor="la", spacing=4):
    if "\n" in s:
        d.multiline_text(xy, s, font=f, fill=fill, anchor=anchor, spacing=spacing)
    else:
        d.text(xy, s, font=f, fill=fill, anchor=anchor)


def rrect(d, box, radius, fill, outline=BORDER, width=2, shadow=True):
    x0, y0, x1, y1 = box
    if shadow:
        d.rounded_rectangle((x0 + 6, y0 + 8, x1 + 6, y1 + 8), radius, fill=(230, 235, 244))
    d.rounded_rectangle(box, radius, fill=fill, outline=outline, width=width)


def arrow(d, p0, p1, color=(144, 158, 178), width=4, head=14):
    import math
    x0, y0 = p0
    x1, y1 = p1
    dx, dy = x1 - x0, y1 - y0
    ln = math.hypot(dx, dy)
    if ln < 1:
        return
    ux, uy = dx / ln, dy / ln
    ex, ey = x1 - ux * head, y1 - uy * head
    d.line([(x0, y0), (ex, ey)], fill=color, width=width)
    px, py = -uy, ux
    d.polygon([(x1, y1), (x1 - ux * head + px * head * 0.55, y1 - uy * head + py * head * 0.55),
               (x1 - ux * head - px * head * 0.55, y1 - uy * head - py * head * 0.55)], fill=color)


def chip(d, x, y, w, h, s, fill, color):
    d.rounded_rectangle((x, y, x + w, y + h), 12, fill=fill, outline=(219, 226, 238))
    text(d, (x + 14, y + 8), s, font(17, True), color)


def main():
    img = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(img)

    text(d, (70, 36), "多目标检测：多线程任务分配图", font(64, True), NAVY)
    text(d, (74, 128), "单进程；一个视频源；每个目标一份状态；所有 NCC 任务进入同一个固定线程池（建议方案）。",
         font(27), MUTED)

    # ================= 顶部：线程分工 =================
    rrect(d, (60, 190, 2340, 1020), 28, WHITE, (190, 211, 247), 2)
    d.rounded_rectangle((60, 190, 2340, 246), radius=28, fill=BLUE_L)
    text(d, (90, 202), "① 线程如何协作：目标多了，只增加任务，不增加线程池", font(31, True), BLUE)
    text(d, (90, 252), "任务粒度 =（目标ID, 帧号, 参考, 尺度, 区域）；预测帧不产生任务。", font(19), MUTED)

    # 主线程
    rrect(d, (100, 290, 760, 445), 18, BLUE_L, (192, 213, 247), 2)
    text(d, (126, 306), "主线程（1 个）", font(26, True), BLUE)
    text(d, (126, 348), "读视频 / 显示 / 调度 / 串行更新目标状态", font(19), NAVY)
    text(d, (126, 386), "OpenCV 显示窗口只在这个线程", font(18), MUTED)

    # 目标状态
    text(d, (100, 468), "目标状态（每目标一份）", font(20, True), NAVY)
    states = [
        ("目标 A", "state=TRACK", "activeRef=2", "activeScale=1.0", "lost=0 / confirm=0", GREEN, GREEN_L),
        ("目标 B", "state=SEARCH", "activeRef=-1", "activeScale=1.0", "confirm=1", BLUE, BLUE_L),
        ("目标 C", "state=TRACK", "activeRef=1", "activeScale=0.75", "lost=1", ORANGE, ORANGE_L),
    ]
    for i, (title, s1, s2, s3, s4, accent, fill) in enumerate(states):
        x0 = 100 + i * 225
        rrect(d, (x0, 505, x0 + 205, 770), 16, fill, (219, 227, 239), 2)
        d.rounded_rectangle((x0 + 14, 520, x0 + 90, 548), 12, fill=WHITE, outline=(224, 231, 241))
        text(d, (x0 + 22, 523), title, font(18, True), accent)
        text(d, (x0 + 18, 570), s1, font(18, True), NAVY)
        text(d, (x0 + 18, 610), s2, font(17), MUTED)
        text(d, (x0 + 18, 650), s3, font(17), MUTED)
        text(d, (x0 + 18, 690), s4, font(17), MUTED)
    arrow(d, (430, 445), (430, 498), (144, 158, 178), 4, 12)
    text(d, (448, 457), "串行更新", font(17), MUTED)

    # 后台粗搜线程
    rrect(d, (820, 290, 1450, 445), 18, AMBER_L, (235, 207, 160), 2)
    text(d, (846, 306), "后台粗搜线程（1 个）", font(26, True), AMBER)
    text(d, (846, 348), "只在 SEARCH 时执行；所有目标共用；不阻塞主线程", font(18), NAVY)
    text(d, (846, 386), "0.25× 全图粗搜，提交带目标ID的任务", font(18), MUTED)

    # 任务队列
    rrect(d, (820, 500, 1450, 790), 18, GREY_L, (205, 215, 231), 2)
    text(d, (846, 514), "共享任务队列（FIFO）", font(24, True), NAVY)
    text(d, (846, 554), "main / 后台线程都只往这里投任务", font(18), MUTED)
    queue = [
        ("目标A · ref2 · 尺度1.2 · frame 126", GREEN_L, GREEN),
        ("目标B · ref1 · 尺度0.75 · frame 126", BLUE_L, BLUE),
        ("目标C · activeRef · 尺度0.75 · frame 126", ORANGE_L, ORANGE),
        ("目标A · ref1 · 尺度1.5 · frame 126", GREEN_L, GREEN),
    ]
    qy = 590
    for s, fill, color in queue:
        chip(d, 844, qy, 580, 34, s, fill, color)
        qy += 41
    text(d, (846, 756), "最多 4 个同时执行；任务带 frame_id，旧帧结果丢弃", font(17), MUTED)

    arrow(d, (760, 330), (820, 585), (151, 164, 184), 4, 13)
    arrow(d, (1135, 445), (1135, 500), (157, 170, 190), 4, 13)
    arrow(d, (1450, 610), (1500, 610), TEAL, 5, 15)

    # 线程池
    rrect(d, (1500, 290, 2318, 790), 20, TEAL_L, (186, 227, 220), 2)
    text(d, (1526, 306), "固定线程池（4 个 worker）", font(26, True), TEAL)
    text(d, (1526, 348), "worker 只从队列取任务；线程只创建一次", font(18), MUTED)
    workers = [(1530, 415, 1860, 595), (1910, 415, 2240, 595),
               (1530, 615, 1860, 785), (1910, 615, 2240, 785)]
    for i, (x0, y0, x1, y1) in enumerate(workers, 1):
        rrect(d, (x0, y0, x1, y1), 15, WHITE, (197, 226, 221), 2)
        text(d, (x0 + 18, y0 + 14), f"worker {i}", font(22, True), TEAL)
        text(d, (x0 + 18, y0 + 54), "取 (目标,参考,尺度)", font(17), NAVY)
        text(d, (x0 + 18, y0 + 86), "→ NCC → 分数/框", font(17), MUTED)

    # 结果回填
    rrect(d, (1500, 815, 2318, 990), 18, BLUE_L, (190, 211, 247), 2)
    text(d, (1526, 829), "结果回填（按目标ID + 帧号）", font(23, True), BLUE)
    text(d, (1526, 870), "主线程串行更新对应目标状态", font(18), NAVY)
    text(d, (1526, 906), "同一目标只保留最新结果；旧帧结果丢弃", font(18), MUTED)
    arrow(d, (1909, 790), (1909, 815), (151, 164, 184), 4, 12)

    # 共享帧/SAT
    rrect(d, (100, 810, 1450, 990), 18, TEAL_L, (186, 227, 220), 2)
    text(d, (126, 824), "共享只读帧 / SAT", font(23, True), TEAL)
    text(d, (126, 864), "一帧只读一次：BGR → 灰度 / ROI；每个搜索帧 SAT 只建一次。", font(19), NAVY)
    text(d, (126, 900), "所有目标的模板任务共用该帧 / SAT；不在每个目标里重复拷贝。", font(18), MUTED)
    text(d, (126, 936), "目标状态和数据只在主线程改；worker 只读共享数据、只返回结果。", font(18), MUTED)

    # ================= 底部：每帧任务量 =================
    rrect(d, (60, 1050, 2340, 1530), 26, WHITE, (206, 218, 235), 2)
    d.rounded_rectangle((60, 1050, 2340, 1104), radius=26, fill=AMBER_L)
    text(d, (90, 1062), "② 每帧任务怎么拆：线程池固定，任务数随目标数线性增加", font(30, True), AMBER)
    text(d, (90, 1114), "N = 目标数；R = 每个目标的参考数；activeRef = 上次命中的参考。", font(18), MUTED)

    cards = [
        ("SEARCH 后台粗搜", "任务数 = N × R × 6", "例：3目标 × 2参考 = 36 个", "0.25× 全图，跳点步长2；后台线程提交", BLUE, BLUE_L),
        ("SEARCH ROI 精搜", "任务数 = N × R × 6", "例：3目标 × 2参考 = 36 个", "当前帧 ROI 原图；NCC 门槛后确认", AMBER, AMBER_L),
        ("TRACK 检测帧", "任务数 = N × activeRef × 3 × 2", "每目标：3 半分辨 + 3 原图 = 6", "例：3目标 = 18 个任务", GREEN, GREEN_L),
        ("TRACK 预测帧", "任务数 = 0", "不提交 NCC 任务", "PRED 框 = 各目标上次成功 NCC 框", ORANGE, ORANGE_L),
    ]
    for i, (title, main_line, ex_line, note, accent, fill) in enumerate(cards):
        x0 = 90 + i * 555
        rrect(d, (x0, 1165, x0 + 530, 1415), 18, fill, (224, 231, 242), 2)
        text(d, (x0 + 20, 1180), title, font(23, True), NAVY)
        text(d, (x0 + 20, 1223), main_line, font(19, True), accent)
        text(d, (x0 + 20, 1262), ex_line, font(17), NAVY)
        text(d, (x0 + 20, 1320), note, font(16), MUTED)

    rrect(d, (90, 1440, 2310, 1505), 16, TEAL_L, (186, 227, 220), 2, shadow=False)
    text(d, (114, 1453), "线程预算：主线程 1 + 后台粗搜 1 + 线程池 4 = 6 个线程；不是 N目标 × 4。任务再多，只是排队。",
         font(20, True), TEAL)

    text(d, (70, 1580), "任务带目标ID 和帧号；结果回填必须按目标ID 隔离；当前模式5只有 1 个目标，本图是多目标扩展的设计。",
         font(18), MUTED)
    text(d, (2328, 1580), "GoalDetect · 多目标扩展建议", font(18, True), TEAL, anchor="ra")

    out = Path(r"D:\Codes\Cpp_Codes\Project1_GoalDetect\doc\design\多目标多线程任务图.png")
    out.parent.mkdir(parents=True, exist_ok=True)
    img.save(out)
    print("saved", out)


if __name__ == "__main__":
    main()
