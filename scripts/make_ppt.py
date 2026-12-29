# -*- coding: utf-8 -*-
"""生成 GoalDetect 当前进度汇报 PPT（模式 1–5 + 测试模式 6）。"""
import os
from lxml import etree
from pptx import Presentation
from pptx.util import Inches, Pt
from pptx.dml.color import RGBColor
from pptx.enum.text import PP_ALIGN, MSO_ANCHOR
from pptx.enum.shapes import MSO_SHAPE
from pptx.chart.data import CategoryChartData
from pptx.enum.chart import XL_CHART_TYPE, XL_LABEL_POSITION
from pptx.oxml.ns import qn

FONT = "Microsoft YaHei"

NAVY = RGBColor(0x16, 0x25, 0x3F)
INK = RGBColor(0x1F, 0x2A, 0x3D)
GRAY = RGBColor(0x5D, 0x6B, 0x7C)
LIGHT = RGBColor(0xF4, 0xF7, 0xFB)
WHITE = RGBColor(0xFF, 0xFF, 0xFF)
BORDER = RGBColor(0xE0, 0xE7, 0xEF)
TEAL = RGBColor(0x25, 0xB5, 0xA3)
TEAL_DARK = RGBColor(0x12, 0x72, 0x67)
TEAL_PALE = RGBColor(0xE7, 0xF6, 0xF3)
AMBER = RGBColor(0xE8, 0xA9, 0x32)
AMBER_DARK = RGBColor(0x9A, 0x61, 0x0D)
AMBER_PALE = RGBColor(0xFD, 0xF3, 0xDF)
RED = RGBColor(0xC4, 0x51, 0x45)
RED_PALE = RGBColor(0xFB, 0xEC, 0xEA)
SOFT_BLUE = RGBColor(0x9F, 0xB3, 0xC8)
TOTAL_SLIDES = 10


def set_font(run, size, color, bold=False, font=FONT):
    run.font.name = font
    run.font.size = Pt(size)
    run.font.bold = bold
    run.font.color.rgb = color
    rpr = run._r.get_or_add_rPr()
    for tag in ("a:ea", "a:cs"):
        el = rpr.find(qn(tag))
        if el is None:
            el = etree.SubElement(rpr, qn(tag))
        el.set("typeface", font)


def no_shadow(shape):
    try:
        shape.shadow.inherit = False
    except Exception:
        pass


def add_rect(slide, x, y, w, h, fill, line=None, radius=None, shape=MSO_SHAPE.ROUNDED_RECTANGLE, line_width=1.0):
    sp = slide.shapes.add_shape(shape, Inches(x), Inches(y), Inches(w), Inches(h))
    if fill is None:
        sp.fill.background()
    else:
        sp.fill.solid()
        sp.fill.fore_color.rgb = fill
    if line is None:
        sp.line.fill.background()
    else:
        sp.line.color.rgb = line
        sp.line.width = Pt(line_width)
    no_shadow(sp)
    if radius is not None and shape == MSO_SHAPE.ROUNDED_RECTANGLE:
        try:
            sp.adjustments[0] = radius
        except Exception:
            pass
    return sp


def add_outline(slide, x, y, w, h, color, width=2.0, shape=MSO_SHAPE.OVAL):
    sp = slide.shapes.add_shape(shape, Inches(x), Inches(y), Inches(w), Inches(h))
    sp.fill.background()
    sp.line.color.rgb = color
    sp.line.width = Pt(width)
    no_shadow(sp)
    return sp


def add_text(slide, x, y, w, h, lines, size=15, color=INK, bold=False,
             align=PP_ALIGN.LEFT, anchor=MSO_ANCHOR.TOP, line_spacing=1.1,
             space_after=2, font=FONT):
    if isinstance(lines, str):
        lines = [lines]
    tb = slide.shapes.add_textbox(Inches(x), Inches(y), Inches(w), Inches(h))
    tf = tb.text_frame
    tf.word_wrap = True
    tf.margin_left = Inches(0.04)
    tf.margin_right = Inches(0.04)
    tf.margin_top = Inches(0.02)
    tf.margin_bottom = Inches(0.02)
    tf.vertical_anchor = anchor
    for i, line in enumerate(lines):
        p = tf.paragraphs[0] if i == 0 else tf.add_paragraph()
        p.alignment = align
        p.line_spacing = line_spacing
        p.space_after = Pt(space_after)
        if isinstance(line, str):
            runs = [(line, {})]
        else:
            runs = line
        for text, opt in runs:
            r = p.add_run()
            r.text = text
            set_font(r, opt.get("size", size), opt.get("color", color),
                     opt.get("bold", bold), opt.get("font", font))
    return tb


def add_chip(slide, x, y, w, h, text, fill, text_color, size=10.5, line=None):
    add_rect(slide, x, y, w, h, fill, line=line, radius=0.5)
    add_text(slide, x, y + 0.02, w, h - 0.02, text, size=size, color=text_color,
             bold=True, align=PP_ALIGN.CENTER, anchor=MSO_ANCHOR.MIDDLE)


def add_title(slide, title):
    add_text(slide, 0.55, 0.26, 10.7, 0.72, title, size=28, color=NAVY, bold=True)
    add_rect(slide, 0.55, 1.02, 0.9, 0.06, TEAL, radius=None, shape=MSO_SHAPE.RECTANGLE)
    add_chip(slide, 11.25, 0.36, 1.55, 0.4, "当前进度", TEAL_PALE, TEAL_DARK, 10.5)


def add_footer(slide, page):
    add_rect(slide, 0.55, 6.99, 12.25, 0.012, BORDER, radius=None, shape=MSO_SHAPE.RECTANGLE)
    add_text(slide, 0.55, 7.06, 8.0, 0.28, "GoalDetect · 当前进度", size=9, color=GRAY)
    add_text(slide, 11.05, 7.06, 1.75, 0.28, f"{page} / {TOTAL_SLIDES}", size=9,
             color=GRAY, align=PP_ALIGN.RIGHT)


def add_notes(slide, text):
    slide.notes_slide.notes_text_frame.text = text


def new_slide(prs, bg=LIGHT):
    slide = prs.slides.add_slide(prs.slide_layouts[6])
    add_rect(slide, 0, 0, 13.333, 7.5, bg, radius=None, shape=MSO_SHAPE.RECTANGLE)
    return slide


def content_slide(prs, page, title, notes):
    s = new_slide(prs)
    add_title(s, title)
    add_footer(s, page)
    add_notes(s, notes)
    return s


def add_kpi(slide, x, y, w, label, value, color=TEAL):
    add_rect(slide, x, y, w, 0.92, WHITE, line=BORDER, radius=0.12)
    add_rect(slide, x, y + 0.14, 0.07, 0.64, color, radius=None, shape=MSO_SHAPE.RECTANGLE)
    add_text(slide, x + 0.22, y + 0.1, w - 0.3, 0.26, label, size=10.5, color=GRAY)
    add_text(slide, x + 0.22, y + 0.37, w - 0.3, 0.45, value, size=15.5, color=NAVY, bold=True)


def add_issue_card(slide, x, y, w, h, title, body, accent=RED):
    add_rect(slide, x, y, w, h, WHITE, line=BORDER, radius=0.1)
    add_rect(slide, x, y + 0.12, 0.08, h - 0.24, accent, radius=None, shape=MSO_SHAPE.RECTANGLE)
    add_text(slide, x + 0.28, y + 0.17, w - 0.5, 0.4, title, size=17, color=NAVY, bold=True)
    add_text(slide, x + 0.28, y + 0.68, w - 0.55, h - 0.8, body, size=13, color=GRAY, line_spacing=1.15)


def build_deck(out_path):
    prs = Presentation()
    prs.slide_width = Inches(13.333)
    prs.slide_height = Inches(7.5)

    # ---------------- 1. 标题 ----------------
    s = new_slide(prs, NAVY)
    add_rect(s, 0.82, 1.5, 0.12, 3.75, TEAL, radius=None, shape=MSO_SHAPE.RECTANGLE)
    add_text(s, 1.18, 1.34, 7.6, 1.15, "GoalDetect", size=54, color=WHITE, bold=True)
    add_text(s, 1.2, 2.62, 7.3, 0.55, "手写 NCC 的目标检测与跟踪", size=24, color=RGBColor(0xD6, 0xE1, 0xEF), bold=True)
    add_chip(s, 1.18, 3.48, 5.9, 0.56, "项目进度汇报 · 模式 1–5 + 测试模式 6", TEAL, WHITE, 15)
    add_text(s, 1.2, 4.36, 7.2, 0.4, "模式 3/4 为预留；模式 5/6 是测试模式", size=14, color=SOFT_BLUE)
    add_text(s, 1.2, 6.25, 7.4, 0.35, "GoalDetect 课程项目 · 当前进度", size=13, color=RGBColor(0x8E, 0xA3, 0xBA))

    # 目标框装饰
    add_outline(s, 8.95, 1.85, 3.65, 3.65, TEAL, width=2.0)
    add_outline(s, 9.95, 2.85, 1.65, 1.65, TEAL, width=1.4)
    add_rect(s, 8.3, 3.67, 4.95, 0.02, TEAL, radius=None, shape=MSO_SHAPE.RECTANGLE)
    add_rect(s, 10.77, 1.25, 0.02, 4.85, TEAL, radius=None, shape=MSO_SHAPE.RECTANGLE)
    add_outline(s, 10.0, 2.9, 1.55, 1.55, AMBER, width=2.0, shape=MSO_SHAPE.RECTANGLE)
    add_rect(s, 10.63, 3.53, 0.28, 0.28, AMBER, radius=None, shape=MSO_SHAPE.OVAL)
    add_notes(s, "各位老师好，我汇报的是 GoalDetect 项目的当前进度。项目用手写 NCC 在图片和视频里找目标。"
                 "目前真正实现的是模式 1 和模式 2；模式 3（多参考）和模式 4（卡尔曼）只是预留扩展，还没有实现。模式 5 是模式 2 的测试版；另外新增了模式 6（多目标）测试模式，它也不是正式模式 1/2。")

    # ---------------- 2. 目标与限制 ----------------
    s = content_slide(prs, 2, "项目目标与限制", "先讲目标和限制。我们不用 OpenCV 现成的匹配函数，NCC 匹配和画框都是自己写的，"
                                                "OpenCV 只负责读写图片/视频和显示。核心思路是 NCC 匹配，再加上多尺度、ROI 和找/跟状态机。")
    card_x = [0.55, 4.75, 8.95]
    cards = [
        ("做什么", ["• 给一张参考图，加一张图片或一段视频", "• 找出“最像”的位置并画框", "• 目标丢了能重新找（模式 2）"]),
        ("核心做法", ["• 手写 NCC（积分图加速）", "• 模板 6 个尺度 + ROI 搜索", "• 速度预测 + 找/跟状态机"]),
        ("边界", ["• OpenCV 只做读写与显示", "• 不用 matchTemplate 等现成匹配", "• 正式模式保持简单；模式 5/6 只作测试版"]),
    ]
    for i, (title, bullets) in enumerate(cards):
        x = card_x[i]
        add_rect(s, x, 1.45, 3.8, 4.15, WHITE, line=BORDER, radius=0.08)
        add_rect(s, x, 1.45, 3.8, 0.1, TEAL, radius=None, shape=MSO_SHAPE.RECTANGLE)
        add_text(s, x + 0.28, 1.75, 3.2, 0.45, title, size=19, color=NAVY, bold=True)
        add_text(s, x + 0.26, 2.4, 3.3, 2.9, bullets, size=14, color=GRAY, line_spacing=1.18, space_after=8)
    add_rect(s, 0.55, 5.92, 12.25, 0.58, TEAL_PALE, line=None, radius=0.25)
    add_text(s, 0.55, 6.03, 12.25, 0.4, "当前进度：模式 1、2 已实现；模式 5/6 为测试模式；模式 3、4 仅为预留扩展（尚未实现）",
             size=14, color=TEAL_DARK, bold=True, align=PP_ALIGN.CENTER)

    # ---------------- 3. 当前四个模式 ----------------
    s = content_slide(prs, 3, "当前四个正式模式 + 测试模式 5/6", "菜单里有四个正式模式和测试模式 5/6。模式 1 是图片找参考；模式 2 是视频找单参考，包含 NCC、ROI、"
                                            "速度预测和找/跟状态机。模式 3、4 现在点进去只会打印“尚未实现”，属于后续计划；模式 5 是模式 2 的测试版，模式 6 是多目标测试，二者都只用于对照试验。")
    modes = [
        ("1", "图片找参考", "已实现", True, "整张图算 NCC；命中后用颜色直方图验证"),
        ("2", "视频找单参考", "已实现", True, "多尺度 NCC + ROI + 速度预测 + 找/跟状态机"),
        ("3", "视频找多参考", "预留", False, "目前只打印“尚未实现（预留）”"),
        ("4", "模式 2 + 卡尔曼滤波", "预留", False, "目前只打印“尚未实现（预留）”"),
    ]
    positions = [(0.55, 1.35), (6.75, 1.35), (0.55, 3.7), (6.75, 3.7)]
    for (num, title, chip, ok, desc), (x, y) in zip(modes, positions):
        add_rect(s, x, y, 5.9, 2.08, WHITE, line=BORDER, radius=0.08)
        add_rect(s, x + 0.3, y + 0.32, 0.55, 0.55, TEAL if ok else AMBER, radius=0.5, shape=MSO_SHAPE.OVAL)
        add_text(s, x + 0.3, y + 0.42, 0.55, 0.38, num, size=17, color=WHITE, bold=True,
                 align=PP_ALIGN.CENTER, anchor=MSO_ANCHOR.MIDDLE)
        add_text(s, x + 1.02, y + 0.26, 3.4, 0.45, title, size=19, color=NAVY, bold=True)
        add_chip(s, x + 4.35, y + 0.34, 1.25, 0.36, chip, TEAL_PALE if ok else AMBER_PALE,
                 TEAL_DARK if ok else AMBER_DARK, 10.5)
        add_text(s, x + 1.02, y + 0.95, 4.55, 0.82, desc, size=14, color=GRAY, line_spacing=1.15)
    add_rect(s, 0.55, 6.04, 12.25, 0.55, AMBER_PALE, line=None, radius=0.25)
    add_text(s, 0.55, 6.13, 12.25, 0.38, "状态说明：模式 1、2 可运行；模式 5/6 为测试模式；模式 3、4 仍为预留。",
             size=13.5, color=AMBER_DARK, bold=True, align=PP_ALIGN.CENTER)

    # ---------------- 4. 一步步实现 ----------------
    s = content_slide(prs, 4, "一步步实现：想法 → 功能 → 优化", "实现过程是一条“遇到问题 → 想个办法”的路线：先做图片匹配，再套到视频；"
                                                          "全图太慢就加 ROI；目标会动就加速度预测；丢了就加找/跟状态机；找不到时搜得太频繁就加退避。")
    steps = [
        ("1", "图片找参考", "整图 NCC + 颜色直方图验证"),
        ("2", "视频逐帧找", "模板 6 个尺度；每帧全图找，很慢"),
        ("3", "用 ROI 缩小范围", "只在上一帧目标附近找；找不到就扩大"),
        ("4", "速度预测", "预测中心 = 上次中心 + 速度；ROI 围着预测中心"),
        ("5", "找 / 跟状态机", "丢了回 SEARCH：0.5× 粗搜 → 原图精搜 → 连续确认 2 次"),
        ("6", "搜索退避", "连续找不到：搜索间隔 3 → 6 → 12 帧"),
    ]
    for i, (num, title, desc) in enumerate(steps):
        col, row = i % 3, i // 3
        x = [0.55, 4.75, 8.95][col]
        y = [1.35, 3.62][row]
        add_rect(s, x, y, 3.85, 2.05, WHITE, line=BORDER, radius=0.08)
        add_rect(s, x + 0.22, y + 0.22, 0.42, 0.42, TEAL, radius=0.5, shape=MSO_SHAPE.OVAL)
        add_text(s, x + 0.22, y + 0.29, 0.42, 0.3, num, size=13, color=WHITE, bold=True,
                 align=PP_ALIGN.CENTER, anchor=MSO_ANCHOR.MIDDLE)
        add_text(s, x + 0.76, y + 0.18, 2.9, 0.4, title, size=15.5, color=NAVY, bold=True)
        add_text(s, x + 0.24, y + 0.72, 3.4, 1.15, desc, size=13, color=GRAY, line_spacing=1.14)
    add_text(s, 0.55, 5.95, 12.25, 0.55,
             "每一步都是“遇到问题 → 想个办法 → 变成功能 / 优化”；详细版见通俗版 md。",
             size=13.5, color=GRAY, align=PP_ALIGN.CENTER)

    # ---------------- 5. 模式 2 一帧流程 ----------------
    s = content_slide(prs, 5, "模式 2：一帧怎么走", "这是模式 2 的每一帧流程。已经跟住时在预测位置附近的小框里找，分数够就继续跟；连续丢了 10 帧就回到 SEARCH。"
                                                    "SEARCH 时每隔几帧做一次 0.5 倍缩小的全图粗搜，找到候选后下一帧回原图精搜，连续确认 2 次才重新进入 TRACK。")
    for x, title, color, bullets in [
        (0.55, "TRACK · 已经跟上", TEAL_DARK,
         ["• 上一帧中心 + 速度 = 预测中心",
          "• 在预测中心附近（ROI）算 6 个尺度的 NCC",
          "• 分数 ≥ 0.45：更新位置 / 速度，继续跟",
          "• 没找到：ROI 翻倍；连续丢 10 帧 → SEARCH"]),
        (6.85, "SEARCH · 还没找到 / 丢了", AMBER_DARK,
         ["• 每隔 3 → 6 → 12 帧，在 0.5× 整张图上粗搜",
          "• 找到候选：下一帧回原图、在候选附近精搜",
          "• 精搜 ≥ 0.50：确认次数 +1；连续 2 次 → TRACK",
          "• 失败：确认次数清零，继续等下一次搜索"]),
    ]:
        add_rect(s, x, 1.35, 5.9, 4.65, WHITE, line=BORDER, radius=0.08)
        add_text(s, x + 0.32, 1.55, 5.25, 0.5, title, size=20, color=color, bold=True)
        add_text(s, x + 0.32, 2.22, 5.25, 3.5, bullets, size=14.5, color=GRAY, line_spacing=1.22, space_after=10)
    add_rect(s, 0.55, 6.15, 12.25, 0.56, TEAL_PALE, line=None, radius=0.25)
    add_text(s, 0.55, 6.24, 12.25, 0.38,
             "当前阈值：跟踪 0.45 / 确认 0.50；连续确认 2 次；连续丢失 10 帧 → SEARCH；搜索间隔 3 → 6 → 12。",
             size=12.5, color=TEAL_DARK, bold=True, align=PP_ALIGN.CENTER)

    # ---------------- 6. 速度预测 vs 卡尔曼 ----------------
    s = content_slide(prs, 6, "速度预测 ≠ 卡尔曼滤波", "这里特别澄清：现在的速度预测不是卡尔曼滤波。它只是匀速外推，再加一个固定 0.5 权重的速度平滑；"
                                                     "卡尔曼会额外维护不确定性、动态计算权重，那是模式 4 的预留内容，还没有实现。")
    for x, title, color, bullets in [
        (0.55, "当前：速度预测（已实现）", TEAL_DARK,
         ["• 预测：上一帧中心 + 速度",
          "• 更新：找到后用新中心修正",
          "• 速度平滑：固定 0.5 权重（指数平滑）",
          "• 没有“不确定性”，权重固定"]),
        (6.75, "卡尔曼滤波（模式 4：预留）", AMBER_DARK,
         ["• 状态：位置 + 速度 + 不确定性",
          "• 权重：按预测 / 测量的可靠程度动态计算",
          "• 输出：用测量修正后的位置",
          "• 现状：模式 4 预留，只打印“尚未实现”"]),
    ]:
        add_rect(s, x, 1.35, 6.0, 4.65, WHITE, line=BORDER, radius=0.08)
        add_text(s, x + 0.32, 1.55, 5.35, 0.5, title, size=19, color=color, bold=True)
        add_text(s, x + 0.32, 2.28, 5.35, 3.45, bullets, size=15, color=GRAY, line_spacing=1.22, space_after=10)
    add_rect(s, 0.55, 6.15, 12.25, 0.58, AMBER_PALE, line=None, radius=0.25)
    add_text(s, 0.55, 6.24, 12.25, 0.4,
             "报告口径：当前是“匀速运动模型 + 速度指数平滑的速度预测”；卡尔曼是预留扩展，尚未实现。",
             size=13, color=AMBER_DARK, bold=True, align=PP_ALIGN.CENTER)

    # ---------------- 7. 耗时实验 ----------------
    s = content_slide(prs, 7, "耗时实验（E6–E11）",
                      "这是最近一次完整运行（E6–E11，模式 2 和模式 5 各跑 20 秒）。"
                      "模式 2 的全图粗搜一次约 0.5 到 1.0 秒；模式 5 的后台粗搜平均 72 毫秒，但用了 0.25× 降采样，条件不完全相同。"
                      "ROI 跟踪在 E7 约 43.7 毫秒、在 E11 约 178.4 毫秒；同一台机器其他程序也在运行，数值只适合同轮比较。"
                      "另外 E12 单独测试了模式 5 粗搜优化（0.25×、按尺度并行、跳点步长 2）：后台粗搜平均 11.1 毫秒，但 TRACK 较少；速度与候选召回还需要权衡。")
    add_kpi(s, 0.55, 1.28, 3.8, "最大耗时", "全图粗搜 0.5–1.0 s/次", TEAL)
    add_kpi(s, 4.7, 1.28, 3.8, "ROI 跟踪（E7）", "平均 43.7 ms/次", TEAL)
    add_kpi(s, 8.85, 1.28, 3.8, "模式 5 后台粗搜（E11）", "平均 72.1 ms/次", AMBER)

    chart_data = CategoryChartData()
    chart_data.categories = ["ROI 跟踪（E7）", "ROI 跟踪（E11）", "后台粗搜（E11）", "全图粗搜（E8）", "全图粗搜（E7）"]
    chart_data.add_series("平均耗时 (ms)", (43.7, 178.4, 72.1, 536.4, 1024.6))
    chart_shape = s.shapes.add_chart(XL_CHART_TYPE.BAR_CLUSTERED, Inches(0.55), Inches(2.42),
                                     Inches(6.9), Inches(3.5), chart_data)
    chart = chart_shape.chart
    chart.has_legend = False
    chart.has_title = True
    chart.chart_title.text_frame.text = "平均单次搜索耗时（ms）"
    for p in chart.chart_title.text_frame.paragraphs:
        for r in p.runs:
            set_font(r, 12, NAVY, True)
    plot = chart.plots[0]
    plot.gap_width = 55
    plot.has_data_labels = True
    plot.data_labels.number_format = "0.0"
    plot.data_labels.number_format_is_linked = False
    plot.data_labels.position = XL_LABEL_POSITION.OUTSIDE_END
    plot.data_labels.font.size = Pt(9.5)
    plot.series[0].format.fill.solid()
    plot.series[0].format.fill.fore_color.rgb = TEAL
    chart.category_axis.tick_labels.font.size = Pt(10)
    chart.category_axis.tick_labels.font.color.rgb = INK
    chart.value_axis.tick_labels.font.size = Pt(9)
    chart.value_axis.has_major_gridlines = False

    rows = [
        ["实验", "帧数", "平均 ms/帧"],
        ["E6 图片模式 1", "—", "5.2 s（含 5 s 显示）"],
        ["E7 模式 2 跟踪", "362", "55.2"],
        ["E8 模式 2 全图搜索", "390", "51.5"],
        ["E11 模式 5 测试版", "349", "57.6"],
    ]
    tbl_shape = s.shapes.add_table(5, 3, Inches(7.72), Inches(2.55), Inches(5.03), Inches(2.4))
    tbl = tbl_shape.table
    tbl.columns[0].width = Inches(1.85)
    tbl.columns[1].width = Inches(0.9)
    tbl.columns[2].width = Inches(2.43)
    for r in range(5):
        for c in range(3):
            cell = tbl.cell(r, c)
            cell.text = rows[r][c]
            cell.fill.solid()
            if r == 0:
                cell.fill.fore_color.rgb = NAVY
            else:
                cell.fill.fore_color.rgb = WHITE if r % 2 == 1 else RGBColor(0xF2, 0xF6, 0xFA)
            cell.margin_left = Inches(0.06)
            cell.margin_right = Inches(0.04)
            cell.margin_top = Inches(0.02)
            cell.margin_bottom = Inches(0.02)
            cell.vertical_anchor = MSO_ANCHOR.MIDDLE
            for p in cell.text_frame.paragraphs:
                p.alignment = PP_ALIGN.CENTER if c > 0 else PP_ALIGN.LEFT
                for rr in p.runs:
                    set_font(rr, 11.5 if r == 0 else 11, WHITE if r == 0 else INK, r == 0)

    add_text(s, 0.55, 5.95, 12.25, 0.9,
             ["注：同一台机器、不同时间其他程序负载不同；本页只作同轮参考。",
              "来源：doc/test/测试记录.md（按编号归档，最近完整运行 E6–E11）。",
              "E9 / E10：模式 3 / 模式 4 预留检查（只打印提示，不计耗时）。"],
             size=11.5, color=GRAY, line_spacing=1.02)

    # ---------------- 8. 已知问题 ----------------
    s = content_slide(prs, 8, "已知问题（当前进度中的限制）",
                      "当前版本的几个限制：正式模式 2 只用 NCC，目标走了可能误锁背景；SEARCH 的全图搜索在主线程，会卡；"
                      "ROI 里 6 个尺度逐个计算也不便宜；模式 3、4 还没有实现。模式 5 测试版已试点颜色和后台粗搜。")
    issues = [
        ("NCC-only 可能误锁", "目标离开后，背景纹理可能拿到约 0.5 分；模式 2 当前跟踪阈值 0.45，可能锁到背景；模式 5 测试版已试点颜色门限。", RED),
        ("SEARCH 那几帧会卡", "全图粗搜在主线程做；本次单次粗搜 0.5–1.0 s。", RED),
        ("ROI 搜索仍不便宜", "ROI 内 6 个尺度逐个算；本次模式 2 ROI 跟踪平均 43.7 ms/次，模式 5 测试版 178.4 ms/次。", AMBER),
        ("两个扩展尚未实现", "模式 3 多参考、模式 4 卡尔曼目前只预留。", AMBER),
    ]
    for i, (title, body, color) in enumerate(issues):
        col, row = i % 2, i // 2
        x = 0.55 if col == 0 else 6.75
        y = 1.35 if row == 0 else 3.58
        add_issue_card(s, x, y, 5.9, 2.0, title, body, accent=color)
    add_rect(s, 0.55, 5.85, 12.25, 0.58, RED_PALE, line=None, radius=0.25)
    add_text(s, 0.55, 5.94, 12.25, 0.4,
             "当前结论：四个正式模式 + 模式 5 测试版属于阶段性进度；这些限制留给后续的预留扩展与优化。",
             size=13.5, color=RED, bold=True, align=PP_ALIGN.CENTER)

    # ---------------- 9. 预留扩展与下一步 ----------------
    s = content_slide(prs, 9, "预留扩展与模式 5 测试情况",
                      "模式 3、4 仍是预留扩展，强调一下——都没有实现。模式 5 是模式 2 的测试版，已经试点颜色确认开关、退出规则、高 NCC 颜色规则与后台粗搜；"
                      "后台粗搜还试了固定线程池、跳点和多参考，跟踪时只搜当前参考附近尺度，ROI 先半分辨粗找；但正式模式 2 还没有采用这些优化，不能算正式完成功能。")
    plans = [
        ("模式 3：多参考", "预留", "想法：目标外观 / 尺寸会变；计划：多张参考图 + 换参考保护（迟滞）。"),
        ("模式 4：卡尔曼滤波", "预留", "想法：速度预测较粗；计划：位置 + 速度 + 不确定性，权重动态变化。"),
        ("防误锁：颜色验证", "测试版", "模式 5 已试点 BC 准入/退出（可开关；NCC≥0.70 时 BC≥0.60）；正式模式 2 尚未采用。"),
        ("搜索提速", "测试版", "模式 5 已试点后台 0.25×、固定线程池、跳点粗搜、ROI 半分辨；正式模式 2 仍同步搜索。"),
    ]
    for i, (title, chip, body) in enumerate(plans):
        col, row = i % 2, i // 2
        x = 0.55 if col == 0 else 6.75
        y = 1.35 if row == 0 else 3.58
        add_rect(s, x, y, 5.9, 2.0, WHITE, line=BORDER, radius=0.08)
        add_rect(s, x, y + 0.12, 0.08, 1.76, AMBER, radius=None, shape=MSO_SHAPE.RECTANGLE)
        add_text(s, x + 0.28, y + 0.18, 3.7, 0.4, title, size=17, color=NAVY, bold=True)
        add_chip(s, x + 4.3, y + 0.24, 1.25, 0.36, chip, AMBER_PALE, AMBER_DARK, 10.5)
        add_text(s, x + 0.28, y + 0.7, 5.25, 1.15, body, size=13, color=GRAY, line_spacing=1.15)
    add_rect(s, 0.55, 5.85, 12.25, 0.66, AMBER_PALE, line=None, radius=0.22)
    add_text(s, 0.55, 5.95, 12.25, 0.48,
             "模式 3/4 仍为计划；颜色验证、后台粗搜、线程池/ROI 优化只在模式 5 测试版试点，正式模式 2 尚未采用。",
             size=14, color=AMBER_DARK, bold=True, align=PP_ALIGN.CENTER)

    # ---------------- 10. 总结 ----------------
    s = content_slide(prs, 10, "总结：当前进度", "总结一下：当前完成的是四模式框架、模式 1、模式 2、模式 5（模式 2 的测试版），以及模式 6（多目标）测试模式；"
                                                "模式 3、4 和后续优化都是计划。这个 PPT 是进度汇报，不是最终完成版。谢谢，欢迎老师提问。")
    for x, title, color, bullets in [
        (0.55, "已完成（当前可运行）", TEAL_DARK,
         ["• 四模式框架与菜单",
          "• 模式 1：图片找参考（NCC + 颜色直方图）",
          "• 模式 2：视频找单参考（NCC + ROI + 速度预测 + 找/跟状态机）",
          "• 模式 5：模式 2 的测试版（多参考 / ROI 半分辨 / 线程池 / BC 开关 / 后台粗搜 / 隔帧检测 / 帧率封顶）",
          "• 模式 6：多目标实验版（每个目标组只保留最优框）",
          "• 耗时输出 + 按编号追加归档（当前到 E26）",
          "• 通俗版文档与代码注释"]),
        (6.75, "预留 / 后续（模式 3/4 尚未实现）", AMBER_DARK,
         ["• 模式 3：多参考（预留）",
          "• 模式 4：卡尔曼滤波（预留）",
          "• 颜色验证：模式 5 测试版已试点（正式模式 2 未采用）",
          "• 后台粗搜：模式 5 测试版已试点（正式模式 2 未采用）"]),
    ]:
        add_rect(s, x, 1.35, 6.0, 4.3, WHITE, line=BORDER, radius=0.08)
        add_text(s, x + 0.32, 1.55, 5.3, 0.45, title, size=18, color=color, bold=True)
        add_text(s, x + 0.32, 2.2, 5.3, 3.2, bullets, size=14, color=GRAY, line_spacing=1.22, space_after=8)
    add_text(s, 0.55, 5.86, 12.25, 0.42, "当前为阶段性进度汇报，不是最终完成版",
             size=18, color=NAVY, bold=True, align=PP_ALIGN.CENTER)
    add_text(s, 0.55, 6.35, 12.25, 0.55, "谢谢！欢迎老师提问",
             size=24, color=TEAL_DARK, bold=True, align=PP_ALIGN.CENTER)

    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    prs.save(out_path)
    return out_path


if __name__ == "__main__":
    path = build_deck(os.path.join("doc", "presentation", "GoalDetect-进度汇报.pptx"))
    print("saved:", path)
