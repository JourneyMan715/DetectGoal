# -*- coding: utf-8 -*-
"""模式 5 的检测逻辑流程图（SEARCH / TRACK / 预测帧）。"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

W, H = 2400, 1500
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
    d.line([(x0, y0), (x1 - ux * head, y1 - uy * head)], fill=color, width=width)
    px, py = -uy, ux
    d.polygon([(x1, y1), (x1 - ux * head + px * head * 0.55, y1 - uy * head + py * head * 0.55),
               (x1 - ux * head - px * head * 0.55, y1 - uy * head - py * head * 0.55)], fill=color)


def node(d, box, title, body="", accent=BLUE, fill=WHITE, title_size=23, body_size=18):
    rrect(d, box, 16, fill, (215, 223, 235), 2)
    x0, y0, x1, y1 = box
    d.rounded_rectangle((x0 + 8, y0 + 12, x0 + 20, y1 - 12), 5, fill=accent)
    text(d, (x0 + 36, y0 + 12), title, font(title_size, True), NAVY)
    if body:
        text(d, (x0 + 36, y0 + 52), body, font(body_size), MUTED, spacing=4)


def diamond(d, cx, cy, w, h, title, body="", fill=BLUE_L, outline=BLUE):
    pts = [(cx, cy - h / 2), (cx + w / 2, cy), (cx, cy + h / 2), (cx - w / 2, cy)]
    d.polygon([(p[0] + 6, p[1] + 8) for p in pts], fill=(230, 235, 244))
    d.polygon(pts, fill=fill, outline=outline, width=3)
    if body:
        text(d, (cx, cy - 38), title, font(21, True), NAVY, anchor="ma")
        text(d, (cx, cy - 4), body, font(16), MUTED, anchor="ma", spacing=2)
    else:
        text(d, (cx, cy - 14), title, font(21, True), NAVY, anchor="ma")


def side(d, box, s, fill=GREY_L, color=MUTED, size=17):
    rrect(d, box, 12, fill, (224, 231, 241), 2, shadow=False)
    x0, y0, x1, y1 = box
    text(d, (x0 + 14, y0 + 10), s, font(size), color, spacing=2)


def main():
    img = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(img)

    text(d, (70, 36), "模式 5：检测逻辑流程图", font(64, True), NAVY)
    text(d, (74, 128), "SEARCH 用全部参考 × 全部尺度；TRACK 只用 activeRef × 最近 3 个尺度；只有检测帧计算 NCC。",
         font(27), MUTED)

    # ---------------- SEARCH ----------------
    rrect(d, (60, 190, 1160, 1440), 26, WHITE, (190, 211, 247), 2)
    d.rounded_rectangle((60, 190, 1160, 244), radius=26, fill=BLUE_L)
    text(d, (88, 201), "SEARCH：找回目标", font(30, True), BLUE)
    text(d, (88, 250), "每 3 → 6 → 12 帧；无待处理后台结果且到达间隔时投递", font(18), MUTED)

    sx, sw, scx = 160, 520, 420
    sside_x0, sside_x1 = 710, 1136

    node(d, (sx, 282, sx + sw, 376), "投递后台粗搜", "0.25× 全图 · 全部参考×全部尺度\n跳点步长 2 · 固定线程池", AMBER, WHITE)
    arrow(d, (scx, 376), (scx, 420))

    # 后台结果年龄
    diamond(d, scx, 470, 400, 100, "结果年龄 ≤ 30 帧？", "", BLUE_L, BLUE)
    arrow(d, (scx, 520), (scx, 555))
    side(d, (sside_x0, 442, sside_x1, 498), "否 → 丢弃旧结果；继续显示", GREY_L)

    node(d, (sx, 555, sx + sw, 645), "当前帧 ROI 精搜", "全部参考 × 全部尺度\nNCC 阈值 0.45；通过后检查颜色", BLUE, BLUE_L)
    arrow(d, (scx, 645), (scx, 680))

    diamond(d, scx, 730, 400, 100, "NCC ≥ 0.45？", "", GREEN_L, GREEN)
    arrow(d, (scx, 780), (scx, 815))
    side(d, (sside_x0, 700, sside_x1, 760), "否 → confirm=0\n搜索间隔 ×2（最多 12）", RED_L, RED)

    diamond(d, scx, 865, 400, 100, "BC ≥ 0.60？", "多参考取最高 BC", TEAL_L, TEAL)
    arrow(d, (scx, 915), (scx, 950))
    side(d, (sside_x0, 835, sside_x1, 895), "否 → confirm=0\n搜索间隔 ×2（最多 12）", RED_L, RED)

    node(d, (sx, 950, sx + sw, 1022), "颜色确认通过 → confirm++", "", TEAL, WHITE)
    arrow(d, (scx, 1022), (scx, 1057))

    diamond(d, scx, 1107, 400, 100, "confirm ≥ 2？", "", BLUE_L, BLUE)
    arrow(d, (scx, 1157), (scx, 1195))
    side(d, (sside_x0, 1077, sside_x1, 1137), "否 → 继续搜索；保持当前确认次数", GREY_L)

    node(d, (sx, 1195, sx + sw, 1285), "进入 TRACK", "记录 activeRef、activeScale\nconfirm=0；检测间隔=2 帧", GREEN, GREEN_L)
    # 失败/退避说明
    rrect(d, (88, 1302, 1112, 1398), 16, RED_L, (242, 199, 196), 2, shadow=False)
    text(d, (110, 1316), "失败处理：NCC 或 BC 不通过 → confirm=0；搜索间隔 3→6→12；下一次重新投递后台粗搜。",
         font(18, True), RED)

    # ---------------- TRACK ----------------
    rrect(d, (1240, 190, 2340, 1440), 26, WHITE, (188, 228, 207), 2)
    d.rounded_rectangle((1240, 190, 2340, 244), radius=26, fill=GREEN_L)
    text(d, (1268, 201), "TRACK：隔帧确认", font(30, True), GREEN)
    text(d, (1268, 250), "检测帧每 2 帧一次；其他帧只画 PRED，不做 NCC", font(18), MUTED)

    tx, tw, tcx = 1340, 520, 1600
    tside_x0, tside_x1 = 1890, 2318

    node(d, (tx, 282, tx + tw, 350), "检测帧（每 2 帧）", "", GREEN, WHITE)
    arrow(d, (tcx, 350), (tcx, 385))

    node(d, (tx, 385, tx + tw, 478), "预测中心 ROI → 0.5× ROI 粗找", "activeRef × 最近 3 个尺度\n粗找阈值 0.30；固定线程池", TEAL, TEAL_L)
    arrow(d, (tcx, 478), (tcx, 512))

    diamond(d, tcx, 562, 400, 100, "找到候选？", "", TEAL_L, TEAL)
    arrow(d, (tcx, 612), (tcx, 648))
    side(d, (tside_x0, 532, tside_x1, 590), "否 → miss++（见下方失败处理）", RED_L, RED)

    node(d, (tx, 648, tx + tw, 738), "回原图精找", "activeRef × 最近 3 个尺度\n精找阈值 0.55；NCC ≥ 0.55", GREEN, GREEN_L)
    arrow(d, (tcx, 738), (tcx, 772))

    node(d, (tx, 772, tx + tw, 862), "颜色 BC 门限", "NCC≥0.70：BC≥0.60\nNCC<0.70：BC≥0.55", ORANGE, ORANGE_L)
    arrow(d, (tcx, 862), (tcx, 897))

    diamond(d, tcx, 947, 400, 100, "BC 通过？", "", ORANGE_L, ORANGE)
    arrow(d, (tcx, 997), (tcx, 1032))
    side(d, (tside_x0, 917, tside_x1, 977), "否 → miss++（见下方失败处理）", RED_L, RED)

    node(d, (tx, 1032, tx + tw, 1104), "成功：更新位置、速度、margin；lost=0", "", GREEN, WHITE)

    rrect(d, (tx, 1139, tx + tw, 1235), 16, RED_L, (242, 199, 196), 2)
    text(d, (tx + 18, 1152), "失败处理：miss++；lost≥3 → SEARCH", font(21, True), RED)
    text(d, (tx + 18, 1194), "清空 activeRef；下一次重新用全部参考×全部尺度", font(17), MUTED)

    # 预测帧单独说明
    rrect(d, (1268, 1262, 2312, 1398), 18, ORANGE_L, (242, 205, 164), 2, shadow=False)
    text(d, (1292, 1276), "预测帧（其余帧）：0 个 NCC 任务", font(23, True), ORANGE)
    text(d, (1292, 1318), "不搜 NCC，不算颜色；直接显示上一次成功 NCC 框。",
         font(18), MUTED)
    text(d, (1292, 1354), "橙色 PRED 框 = 上一次成功 NCC 框；检测帧仍画绿色 NCC 框。", font(18, True), NAVY)

    # 页脚
    text(d, (70, 1462), "BC开关：默认开（--no-bc / 菜单可关，关闭时跳过所有 BC 判定）；NCC跟踪 0.55 / 精搜确认 0.45；BC准入 0.60 / 退出 0.55；确认2；丢失3。",
         font(16), MUTED)
    text(d, (2330, 1462), "GoalDetect · 模式 5 测试版", font(17, True), TEAL, anchor="ra")

    out = Path(r"D:\Codes\Cpp_Codes\Project1_GoalDetect\doc\design\模式5检测逻辑图.png")
    out.parent.mkdir(parents=True, exist_ok=True)
    img.save(out)
    print("saved", out)


if __name__ == "__main__":
    main()
