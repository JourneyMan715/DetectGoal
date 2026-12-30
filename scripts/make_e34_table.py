# -*- coding: utf-8 -*-
"""生成 E34 单页实验统计表（可复制到 PPT 的表格）。"""
import os
from pptx import Presentation
from pptx.util import Inches
from pptx.enum.text import PP_ALIGN, MSO_ANCHOR
from pptx.enum.shapes import MSO_SHAPE
from pptx.dml.color import RGBColor

from make_ppt import (
    NAVY, INK, GRAY, LIGHT, WHITE, BORDER, TEAL, TEAL_DARK, TEAL_PALE,
    SOFT_BLUE, add_rect, add_text, add_chip, new_slide, add_notes, set_font,
)

ROW_FILL = RGBColor(0xF2, 0xF6, 0xFA)


def build_deck(out_path):
    prs = Presentation()
    prs.slide_width = Inches(13.333)
    prs.slide_height = Inches(7.5)
    s = new_slide(prs, LIGHT)

    add_text(s, 0.55, 0.26, 9.8, 0.72, "E34 测试统计", size=28, color=NAVY, bold=True)
    add_rect(s, 0.55, 1.02, 0.9, 0.06, TEAL, radius=None, shape=MSO_SHAPE.RECTANGLE)
    add_chip(s, 11.25, 0.36, 1.55, 0.4, "模式 2", TEAL_PALE, TEAL_DARK, 10.5)
    add_text(s, 0.58, 1.18, 11.8, 0.34,
             "参考 reference_car.png（42×43）  ·  视频 CARS.mp4  ·  当前运行记录",
             size=12.5, color=GRAY)

    rows = [
        ["指标", "数值", "指标", "数值"],
        ["模式", "2", "运行时间", "46.9 s"],
        ["帧数", "617", "平均耗时", "76.0 ms/帧"],
        ["TRACK", "612", "SEARCH", "5"],
        ["跳过搜索", "2", "预测帧", "0"],
        ["首次 TRACK", "帧 5", "找到帧", "613 / 617"],
        ["模板准备", "0.1 ms", "全图粗搜", "2 次，均 84.9 ms"],
        ["ROI 跟踪", "611 次，均 29.6 ms", "ROI 精搜", "2 次，均 72.0 ms"],
    ]
    width = 12.2
    x0, y0, table_h = 0.55, 1.72, 4.55
    shape = s.shapes.add_table(len(rows), 4, Inches(x0), Inches(y0), Inches(width), Inches(table_h))
    table = shape.table
    widths = [2.25, 3.85, 2.25, 3.85]
    for i, w in enumerate(widths):
        table.columns[i].width = Inches(w)

    for r, row in enumerate(rows):
        for c, value in enumerate(row):
            cell = table.cell(r, c)
            cell.text = value
            cell.fill.solid()
            if r == 0:
                cell.fill.fore_color.rgb = NAVY
                text_color = WHITE
                bold = True
                size = 14
            else:
                cell.fill.fore_color.rgb = TEAL_PALE if c in (0, 2) else WHITE
                text_color = TEAL_DARK if c in (0, 2) else INK
                bold = c in (0, 2)
                size = 13
            cell.margin_left = Inches(0.09)
            cell.margin_right = Inches(0.06)
            cell.margin_top = Inches(0.02)
            cell.margin_bottom = Inches(0.02)
            cell.vertical_anchor = MSO_ANCHOR.MIDDLE
            for p in cell.text_frame.paragraphs:
                p.alignment = PP_ALIGN.CENTER
                for run in p.runs:
                    set_font(run, size, text_color, bold)

    add_text(s, 0.58, 6.42, 11.8, 0.32,
             "数据来源：doc/test/logs/E34_mode2.log；配置与运行时间来自 doc/test/测试记录.md",
             size=10.5, color=GRAY)

    add_rect(s, 0.55, 6.99, 12.25, 0.012, BORDER, radius=None, shape=MSO_SHAPE.RECTANGLE)
    add_text(s, 0.55, 7.06, 8.0, 0.28, "GoalDetect · E34 测试统计", size=9, color=GRAY)
    add_text(s, 11.05, 7.06, 1.75, 0.28, "1 / 1", size=9, color=GRAY, align=PP_ALIGN.RIGHT)

    add_notes(s, "E34 是模式 2 的当前运行记录。数据来自 E34_mode2.log：617 帧、46.9 秒、"
                 "平均 76.0 ms/帧，TRACK=612、SEARCH=5、跳过 2、预测帧 0、首次 TRACK 帧 5，"
                 "找到帧 613/617。ROI 跟踪 611 次、平均 29.6 ms；ROI 精搜 2 次、平均 72.0 ms。")

    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    prs.save(out_path)
    return out_path


if __name__ == "__main__":
    path = build_deck(os.path.join("doc", "presentation", "E34-测试统计表.pptx"))
    print("saved:", path)
