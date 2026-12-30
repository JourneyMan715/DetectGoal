# -*- coding: utf-8 -*-
"""生成单页“项目目标与总体概览”幻灯片；不改现有 PPT。"""
import os
from pptx import Presentation
from pptx.util import Inches
from pptx.enum.text import PP_ALIGN, MSO_ANCHOR
from pptx.enum.shapes import MSO_SHAPE
from pptx.dml.color import RGBColor

from make_ppt import (
    NAVY, GRAY, LIGHT, WHITE, BORDER, TEAL, TEAL_DARK, TEAL_PALE,
    AMBER, AMBER_DARK, AMBER_PALE, SOFT_BLUE, RED, RED_PALE,
    add_rect, add_text, add_chip, new_slide, add_notes,
)


def add_header(slide, title):
    add_text(slide, 0.55, 0.26, 10.7, 0.72, title, size=28, color=NAVY, bold=True)
    add_rect(slide, 0.55, 1.02, 0.9, 0.06, TEAL, radius=None, shape=MSO_SHAPE.RECTANGLE)
    add_chip(slide, 11.25, 0.36, 1.55, 0.4, "项目概览", TEAL_PALE, TEAL_DARK, 10.5)


def add_footer(slide):
    add_rect(slide, 0.55, 6.99, 12.25, 0.012, BORDER, radius=None, shape=MSO_SHAPE.RECTANGLE)
    add_text(slide, 0.55, 7.06, 8.0, 0.28, "GoalDetect · 项目目标与总体概览", size=9, color=GRAY)
    add_text(slide, 11.05, 7.06, 1.75, 0.28, "1 / 1", size=9, color=GRAY, align=PP_ALIGN.RIGHT)


def add_status_card(slide, x, y, w, h, title, status, body, accent, fill):
    add_rect(slide, x, y, w, h, WHITE, line=BORDER, radius=0.1)
    add_rect(slide, x, y + 0.18, 0.07, h - 0.36, accent, radius=None, shape=MSO_SHAPE.RECTANGLE)
    add_text(slide, x + 0.26, y + 0.12, w - 2.0, 0.36, title, size=16, color=NAVY, bold=True)
    add_chip(slide, x + w - 1.55, y + 0.16, 1.25, 0.32, status, fill, accent, 9.5, line=None)
    add_text(slide, x + 0.26, y + 0.56, w - 0.5, h - 0.65, body, size=12.2, color=GRAY,
             line_spacing=1.15, space_after=1)


def add_goal_bullet(slide, y, text):
    add_text(slide, 0.85, y, 0.25, 0.3, "•", size=18, color=TEAL, bold=True)
    add_text(slide, 1.1, y - 0.01, 4.95, 0.7, text, size=13.2, color=NAVY,
             line_spacing=1.16, space_after=1)


def build_deck(out_path):
    prs = Presentation()
    prs.slide_width = Inches(13.333)
    prs.slide_height = Inches(7.5)

    s = new_slide(prs, LIGHT)
    add_header(s, "项目目标与总体概览")

    # 左栏：项目目标
    add_rect(s, 0.55, 1.38, 5.9, 4.95, WHITE, line=BORDER, radius=0.1)
    add_rect(s, 0.55, 1.38, 0.09, 4.95, TEAL, radius=None, shape=MSO_SHAPE.RECTANGLE)
    add_text(s, 0.85, 1.58, 4.8, 0.45, "项目目标", size=21, color=TEAL_DARK, bold=True)
    add_text(s, 0.85, 2.04, 4.9, 0.3, "检测 · 跟踪 · 多目标 · 可视化", size=11.5, color=GRAY)

    bullets = [
        "检测：用手写 NCC 在图片/视频中定位指定目标，支持多尺度和颜色验证。",
        "跟踪：用 ROI、速度预测和 SEARCH/TRACK 状态机处理丢失与重捕。",
        "多目标与预测：每个参考组对应一个目标，用高阶卡尔曼做运动预测。",
        "交互与约束：Qt 多目标显示与交互；核心算法手写，OpenCV 只做 I/O。",
    ]
    for i, b in enumerate(bullets):
        add_goal_bullet(s, 2.45 + i * 0.83, b)

    add_rect(s, 0.85, 5.93, 5.1, 0.35, TEAL_PALE, line=None, radius=0.18)
    add_text(s, 0.95, 5.96, 4.9, 0.28, "阶段目标：稳定、可解释、可复现的多目标检测与跟踪",
             size=10.5, color=TEAL_DARK, bold=True)

    # 右栏：总体概览
    add_status_card(
        s, 6.72, 1.38, 5.98, 1.43,
        "当前基础", "已完成", 
        "模式 1 图片找参考、模式 2 视频单参考；NCC + 积分图、6 尺度、ROI、速度预测、SEARCH/TRACK、BC。",
        TEAL_DARK, TEAL_PALE)
    add_status_card(
        s, 6.72, 2.98, 5.98, 1.43,
        "测试版能力", "测试中",
        "模式 5：多参考、BC 开关、线程池、后台粗搜、隔帧预测；模式 6：多目标、每组一个目标。",
        AMBER, AMBER_PALE)
    add_status_card(
        s, 6.72, 4.58, 5.98, 1.43,
        "同步展开", "同步展开",
        "模式 3 多参考正式版、模式 4 高阶卡尔曼、FFT 加速、Qt 界面、旋转/形变/光照鲁棒性。",
        GRAY, WHITE)

    add_footer(s)
    add_notes(s, "项目目标是用手写 NCC 在图片/视频中检测目标，结合 ROI、速度预测和 SEARCH/TRACK 状态机实现持续跟踪；"
                 "多目标场景按参考组区分目标，高阶卡尔曼用于运动预测，Qt 用于多目标显示与交互。"
                 "当前基础是模式 1/2；模式 5/6 是测试版；模式 3/4、FFT、Qt 和鲁棒性优化按同步展开推进，代码后续补齐。")

    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    prs.save(out_path)
    return out_path


if __name__ == "__main__":
    path = build_deck(os.path.join("doc", "presentation", "项目目标与总体概览-同步展开版.pptx"))
    print("saved:", path)
