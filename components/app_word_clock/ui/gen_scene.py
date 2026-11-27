#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Generate ui/main.json for the word clock.

The letter grid and word positions are defined once here; run this script after
changing them and commit the regenerated main.json:

    python3 components/app_word_clock/ui/gen_scene.py
"""
import json
from pathlib import Path

GRID = (
    "ITLISASAMPM",
    "ACQUARTERDC",
    "TWENTYFIVEX",
    "HALFSTENFTO",
    "PASTERUNINE",
    "ONESIXTHREE",
    "FOURFIVETWO",
    "EIGHTELEVEN",
    "SEVENTWELVE",
    "TENSEOCLOCK",
)

# (bind name, row, first column, length). Bind names must match the setter
# table in app_word_clock.c, which follows the wc_word_t order.
WORDS = (
    ("w_it", 0, 0, 2),
    ("w_is", 0, 3, 2),
    ("w_am", 0, 7, 2),
    ("w_pm", 0, 9, 2),
    ("w_a", 1, 0, 1),
    ("w_quarter", 1, 2, 7),
    ("w_twenty", 2, 0, 6),
    ("w_five_min", 2, 6, 4),
    ("w_half", 3, 0, 4),
    ("w_ten_min", 3, 5, 3),
    ("w_to", 3, 9, 2),
    ("w_past", 4, 0, 4),
    ("w_one", 5, 0, 3),
    ("w_two", 6, 8, 3),
    ("w_three", 5, 6, 5),
    ("w_four", 6, 0, 4),
    ("w_five", 6, 4, 4),
    ("w_six", 5, 3, 3),
    ("w_seven", 8, 0, 5),
    ("w_eight", 7, 0, 5),
    ("w_nine", 4, 7, 4),
    ("w_ten", 9, 0, 3),
    ("w_eleven", 7, 5, 6),
    ("w_twelve", 8, 5, 6),
    ("w_oclock", 9, 5, 6),
)

SCREEN = 480
PITCH = 36                      # Cell size in pixels; the grid is 11 x 10 cells.
LEFT = (SCREEN - PITCH * 11) // 2
TOP = (SCREEN - PITCH * 10) // 2
FONT_SIZE = 24
TEXT_H = 28                     # Label box height; centered inside each cell.
TEXT_DY = (PITCH - TEXT_H) // 2
BACKGROUND = "#0B0B0B"
DIM = "#3A3A3A"
LIT = "#FFFFFF"
DOT = 8
DOT_CENTER = 36                 # Distance from each screen edge; inside the R60 corner arc.
REGULAR = "fonts/DejaVuSans.ttf"
BOLD = "fonts/DejaVuSans-Bold.ttf"


def letter(parent, x, y, ch, color, font):
    return {
        "type": "label", "parent": parent, "x": x, "y": y + TEXT_DY,
        "w": PITCH, "h": TEXT_H, "text": ch, "font_size": FONT_SIZE,
        "fg_color": color, "font": font, "text_align": "center",
    }


def dot(name, cx, cy, color, bind):
    obj = {
        "type": "container", "parent": -1, "x": cx - DOT // 2, "y": cy - DOT // 2,
        "w": DOT, "h": DOT, "bg_color": color, "radius": DOT // 2,
    }
    if bind:
        obj.update(name=name, bind=name, bind_target="visible", hidden=True)
    return obj


def build():
    assert all(len(row) == 11 for row in GRID)
    objects = []
    for r, row in enumerate(GRID):
        for c, ch in enumerate(row):
            objects.append(letter(-1, LEFT + c * PITCH, TOP + r * PITCH, ch, DIM, REGULAR))

    corners = (
        (DOT_CENTER, DOT_CENTER), (SCREEN - DOT_CENTER, DOT_CENTER),
        (SCREEN - DOT_CENTER, SCREEN - DOT_CENTER), (DOT_CENTER, SCREEN - DOT_CENTER),
    )
    for i, (cx, cy) in enumerate(corners):
        objects.append(dot(None, cx, cy, DIM, False))

    # Lit overlays: an opaque, initially hidden container per word that covers the
    # dim letters with bright ones. The controller only toggles their visibility.
    for name, r, c, n in WORDS:
        text = GRID[r][c:c + n]
        parent = len(objects)
        objects.append({
            "type": "container", "parent": -1, "x": LEFT + c * PITCH,
            "y": TOP + r * PITCH, "w": n * PITCH, "h": PITCH, "bg_color": BACKGROUND,
            "name": name, "bind": name, "bind_target": "visible", "hidden": True,
        })
        for i, ch in enumerate(text):
            objects.append(letter(parent, i * PITCH, 0, ch, LIT, BOLD))

    # Dots light clockwise from the top-left corner: 1 to 4 extra minutes.
    for i, (cx, cy) in enumerate(corners):
        objects.append(dot(f"dot_{i + 1}", cx, cy, LIT, True))

    return {
        "screen": "clock", "w": SCREEN, "h": SCREEN, "screen_bg": BACKGROUND,
        "font": REGULAR, "default_font_size": FONT_SIZE, "swipe": False,
        "objects": objects,
    }


if __name__ == "__main__":
    out = Path(__file__).with_name("main.json")
    out.write_text(json.dumps(build(), indent=1) + "\n", encoding="utf-8")
    print(f"wrote {out}")
