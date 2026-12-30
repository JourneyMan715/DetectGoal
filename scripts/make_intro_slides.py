# -*- coding: utf-8 -*-
"""生成独立的 GoalDetect 项目背景/项目总体方案两页幻灯片（不改现有进度 PPT）。"""
import os
from pathlib import Path
from pptx import Presentation
from pptx.util import Inches
from pptx.enum.text import PP_ALIGN, MSO_ANCHOR
from pptx.enum.shapes import MSO_SHAPE
from pptx.dml.color import RGBColor

from make_ppt import (
    FONT, NAVY, INK, GRAY, LIGHT, WHITE, BORDER, TEAL, TEAL_DARK, TEAL_PALE,
    AMBER, AMBER_DARK, AMBER_PALE, SOFT_BLUE,
    add_rect, add_outline, add_text, add_chip, new_slide, add_notes,
)


def add_page_header(slide, title, chip_text):
    add_text(slide, 0.55, 0.26, 10.7, 0.72, title, size=28, color=NAVY, bold=True)
    add_rect(slide, 0.55, 1.02, 0.9, 0.06, TEAL, radius=None, shape=MSO_SHAPE.RECTANGLE)
    add_chip(slide, 11.25, 0.36, 1.55, 0.4, chip_text, TEAL_PALE, TEAL_DARK, 10.5)


def add_footer(slide, label, page):
    add_rect(slide, 0.55, 6.99, 12.25, 0.012, BORDER, radius=None, shape=MSO_SHAPE.RECTANGLE)
    add_text(slide, 0.55, 7.06, 8.0, 0.28, label, size=9, color=GRAY)
    add_text(slide, 11.05, 7.06, 1.75, 0.28, f"{page} / 2", size=9,
             color=GRAY, align=PP_ALIGN.RIGHT)


def add_info_card(slide, x, y, w, h, number, title, body, accent=TEAL):
    add_rect(slide, x, y, w, h, WHITE, line=BORDER, radius=0.1)
    add_rect(slide, x, y + 0.32, 0.08, h - 0.64, accent, radius=None, shape=MSO_SHAPE.RECTANGLE)
    add_rect(slide, x + 0.28, y + 0.28, 0.48, 0.48, accent, radius=0.5, shape=MSO_SHAPE.OVAL)
    add_text(slide, x + 0.28, y + 0.34, 0.48, 0.34, number, size=11.5, color=WHITE, bold=True,
             align=PP_ALIGN.CENTER, anchor=MSO_ANCHOR.MIDDLE)
    add_text(slide, x + 0.92, y + 0.25, w - 1.15, 0.4, title, size=17, color=NAVY, bold=True)
    add_text(slide, x + 0.92, y + 0.78, w - 1.2, h - 0.88, body, size=12.8, color=GRAY,
             line_spacing=1.16, space_after=2)


def add_text_card(slide, x, y, w, h, title, body, accent=TEAL):
    add_rect(slide, x, y, w, h, WHITE, line=BORDER, radius=0.08)
    add_rect(slide, x, y + 0.22, 0.07, h - 0.44, accent, radius=None, shape=MSO_SHAPE.RECTANGLE)
    add_text(slide, x + 0.24, y + 0.16, w - 0.42, 0.34, title, size=16, color=NAVY, bold=True)
    add_text(slide, x + 0.24, y + 0.58, w - 0.42, h - 0.66, body, size=12.2, color=GRAY,
             line_spacing=1.14, space_after=1)


def add_photo(slide, x, y, w, h, path):
    add_rect(slide, x - 0.025, y - 0.025, w + 0.05, h + 0.05, WHITE, line=BORDER, radius=0.02)
    return slide.shapes.add_picture(str(path), Inches(x), Inches(y), Inches(w), Inches(h))


def build_deck(out_path):
    prs = Presentation()
    prs.slide_width = Inches(13.333)
    prs.slide_height = Inches(7.5)

    # ---------------- 1. GoalDetect 项目背景与介绍 ----------------
    s = new_slide(prs, LIGHT)
    add_page_header(s, "GoalDetect 项目背景与介绍", "项目介绍")
    add_rect(s, 0.55, 1.28, 12.25, 0.82, TEAL_PALE, line=None, radius=0.22)
    add_text(s, 0.86, 1.38, 11.5, 0.6,
             "在真实视频场景中，检测、预测并持续跟踪多个指定目标",
             size=19, color=TEAL_DARK, bold=True, anchor=MSO_ANCHOR.MIDDLE)

    assets = Path("doc") / "presentation" / "assets"
    photos = [
        (assets / "background_warszawa_cameras.jpg",
         "城市路口监控设备  ·  Wikimedia Commons / Cybularny（CC0）"),
        (assets / "background_cavite_road.jpg",
         "道路交通场景  ·  Wikimedia Commons / Ianlopez1115（CC BY）"),
        (assets / "background_nist_agv.jpg",
         "仓储移动机器人  ·  NIST（Public Domain）"),
    ]
    px = [0.55, 4.60, 8.65]
    for x, (path, caption) in zip(px, photos):
        add_photo(s, x, 2.22, 3.9, 1.44, path)
        add_text(s, x, 3.69, 3.9, 0.2, caption, size=7.8, color=GRAY)

    cards = [
        ("01", "现实场景", "城市路口监控、道路交通、仓储移动机器人和车载辅助驾驶，都需要在连续视频中检测并跟踪多个指定目标，持续输出位置和运动趋势。", TEAL),
        ("02", "核心难点", "目标尺度变化、外观和光照变化、遮挡、短时丢失；多目标互相遮挡，复杂背景容易造成误检。只靠单帧模板匹配很难长期稳定。", AMBER),
        ("03", "项目方案", "手写 NCC 做多尺度模板匹配，颜色直方图抑制误检，ROI/状态机处理丢失重捕；高阶卡尔曼做运动预测，Qt 做多目标显示与交互。", TEAL),
    ]
    for x, (num, title, body, accent) in zip(px, cards):
        add_text_card(s, x, 3.96, 3.9, 1.78, title, body, accent)

    x = 0.55
    for text, fill, color in [
        ("NCC 模板匹配", TEAL_PALE, TEAL_DARK),
        ("高阶卡尔曼滤波", AMBER_PALE, AMBER_DARK),
        ("Qt 多目标可视化", TEAL_PALE, TEAL_DARK),
        ("OpenCV 只做 I/O", WHITE, GRAY),
    ]:
        add_chip(s, x, 6.0, 2.55, 0.4, text, fill, color, 10.5, line=BORDER)
        x += 2.78
    add_footer(s, "GoalDetect · 项目背景与介绍", 1)
    add_notes(s, "本项目面向图片和连续视频中的指定目标检测与跟踪。现实场景包括城市路口监控、道路交通、"
                 "仓储移动机器人和车载辅助驾驶：都需要在连续画面中检测并持续跟踪多个目标。"
                 "技术难点包括尺度变化、外观和光照变化、遮挡、短时丢失、多目标互相遮挡和复杂背景误检。"
                 "项目方案是手写 NCC 多尺度模板匹配 + 颜色直方图验证 + ROI/状态机 + 高阶卡尔曼运动预测 + Qt 多目标显示。"
                 "图片来自 Wikimedia Commons / NIST，具体为：Warszawa rondo de Gaulle'a kamery（Cybularny，CC0）、"
                 "Cavite-Laguna Expressway（Ianlopez1115，CC BY）、NIST AGV（Public Domain）。")

    # ---------------- 2. 项目总体方案封面 ----------------
    s = new_slide(prs, NAVY)
    add_rect(s, 0.82, 1.5, 0.12, 3.75, TEAL, radius=None, shape=MSO_SHAPE.RECTANGLE)
    add_text(s, 1.18, 1.25, 7.4, 0.35, "GoalDetect · 项目总体方案", size=13,
             color=SOFT_BLUE, bold=True)
    add_text(s, 1.2, 1.78, 8.0, 2.18, [
        "基于 NCC 模板匹配与高阶卡尔曼滤波算法的",
        "Qt 多目标检测与跟踪项目",
    ], size=27, color=WHITE, bold=True, line_spacing=1.18, space_after=4)
    add_text(s, 1.2, 4.08, 7.2, 0.4, "检测 · 预测 · 跟踪 · 可视化", size=18,
             color=SOFT_BLUE, bold=False)

    x = 1.2
    for text, fill, color in [
        ("NCC 模板匹配", TEAL, WHITE),
        ("高阶卡尔曼滤波", TEAL_DARK, WHITE),
        ("Qt 多目标界面", AMBER, NAVY),
    ]:
        add_chip(s, x, 4.78, 2.15, 0.48, text, fill, color, 11.5)
        x += 2.35
    add_text(s, 1.2, 6.25, 7.4, 0.35, "GoalDetect 课程项目 · 项目总体方案", size=13,
             color=RGBColor(0x8E, 0xA3, 0xBA))

    # 目标框装饰
    add_outline(s, 8.95, 1.85, 3.65, 3.65, TEAL, width=2.0)
    add_outline(s, 9.95, 2.85, 1.65, 1.65, TEAL, width=1.4)
    add_rect(s, 8.3, 3.67, 4.95, 0.02, TEAL, radius=None, shape=MSO_SHAPE.RECTANGLE)
    add_rect(s, 10.77, 1.25, 0.02, 4.85, TEAL, radius=None, shape=MSO_SHAPE.RECTANGLE)
    add_outline(s, 10.0, 2.9, 1.55, 1.55, AMBER, width=2.0, shape=MSO_SHAPE.RECTANGLE)
    add_rect(s, 10.63, 3.53, 0.28, 0.28, AMBER, radius=None, shape=MSO_SHAPE.OVAL)
    add_notes(s, "本页是项目总体方案页。项目围绕三个技术支柱展开：手写 NCC 模板匹配、高阶卡尔曼滤波预测、"
                 "Qt 多目标检测与跟踪界面。当前代码基础主要用于验证 NCC 检测、ROI、状态机和多目标框架；"
                 "高阶卡尔曼和 Qt 作为项目目标技术路线，在后续阶段继续接入。")

    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    prs.save(out_path)
    return out_path


if __name__ == "__main__":
    path = build_deck(os.path.join("doc", "presentation", "GoalDetect-项目背景与介绍.pptx"))
    print("saved:", path)
