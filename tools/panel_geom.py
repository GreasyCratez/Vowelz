"""panel_geom.py - where everything sits on Vowelz's six pages, in final screen pixels (1280 x 628).

The print painter (panel_paint.py), the Blender bake (render_plates.py) and the skin (make_skin.py) all read this one file, so
the art, the hardware and the touch areas cannot drift apart. It needs only panel.py.

The bake's camera is orthographic and tilted TILT degrees, so a rectangle on the panel stays a rectangle on the screen. Only
things that stand up shift upwards, by height * sin(TILT) * PPU pixels.

The instrument: a slab of warm white sculptor's plaster. Each Q-Link column is a shallow rose clay niche with a raised bead
round it; knobs are smooth terracotta pebbles; read-outs are pressed tablets. VOICE adds the face: a plaster relief in profile
whose mouth follows the vowel and the effort, with one breath line per singer. Same bake route as our other panel synths (handbook
references/synth-panel.md), otherwise its own cell, materials and picture.
"""
import math
import os

import panel

W, H = 1280, 628
PPU = 100.0
TILT = 12.0
CT = math.cos(math.radians(TILT))
PANEL_Z = 0.30
KNOB = (0.31, 0.24)              # pebble radius and height, in units (1 unit = PPU pixels)
SWEEP = 270.0
HEADER_Y = 30
COL_TOP, COL_BOT = 62, 620
ROW0, PITCH, CELL_H = 100, 129, 122
WIN_H = 42

# ---- the colours every tool shares (RGB) -----------------------------------------------------------------------------
PLASTER = (234, 225, 214)        # the slab
NICHE = (223, 204, 193)          # a column's hollow
TABLET = (209, 184, 172)         # a read-out
INK = (52, 32, 27)               # print
SOFT = (98, 68, 58)              # small print
CORAL = (206, 78, 58)            # the one accent: lines and marks
CORAL_INK = (146, 44, 30)
CLAY = (176, 112, 92)            # the knobs
LIVE = (250, 242, 234)           # pointer


def columns_x(page):
    """(x of the first column, column width, gap)."""
    return (428, 205, 6) if page == "VOICE" else (20, 304, 8)


def cell_rect(page, c, r):
    x0, w, gap = columns_x(page)
    x = x0 + (w + gap) * c
    return (x + 6, ROW0 + PITCH * r, x + w - 6, ROW0 + PITCH * r + CELL_H)


def parts(cell):
    """Knob centre, the name's left-middle point (above the knob), the read-out's tablet."""
    x0, y0, x1, y1 = cell
    return dict(knob=(x0 + 36, y0 + 76), name=(x0 + 6, y0 + 19), window=(x0 + 70, y0 + 55, x1 - 3, y0 + 55 + WIN_H))


# ---- VOICE's left side: the face ------------------------------------------------------------------------------------
LIVE_FRAME = (20, COL_TOP, 420, COL_BOT)
FACE_BOX = (28, 96, 412, 570)            # the relief's ground, inside the live frame
MOUTH_BOX = (150, 322, 196, 244)         # x, y, width, height of the mouth's film
LINES_BOX = (310, 270, 102, 240)         # the breath lines' film
MOUTH_AT = (298, 396)                    # where the breath comes from
PAD = (34, 100, 372, 466)                # x, y, width, height: across Vowel, up Effort
PUCK = 34
LEGEND = (34, 596, "Across: vowel.  Up: effort.")

# ---- switches: a parameter with two choices -------------------------------------------------------------------------
SWITCH_SIZE = (62, 36)
SWITCH_PATCH = (-38, -28, 76, 52)


def rockers(page):
    return [i for _, ids in panel.pages[page] for i in ids if panel.rocker(i)]


PAGES = [t[0] for t in panel.TABS]
SUBTITLE = {
    "VOICE": "two voices, one mouth",
    "SINGERS": "what A and B each do",
    "GRAIN": "the voice as cloud, FM and wave",
    "CHOIR": "entries, harmony and hands",
    "SHAPE": "loudness, tone and movement",
    "SPACE": "room, echo, old machine, out",
}
TITLE = {"GRAIN": "GRAIN / FM"}

NAMES = {"wheel": "MOD WHEEL", "press": "PRESS", "velsens": "TOUCH", "singers": "SINGERS", "detail": "DETAIL", "cmode": "CASCADE",
         "voicea": "VOICE A", "voiceb": "VOICE B", "chartype": "CHARACTER", "air": "AIR SHINE", "hlevel": "LEVEL", "noise": "NOISE",
         "gfreeze": "FREEZE", "fdec": "ENV TIME", "fenv": "ENVELOPE", "keyf": "KEY FOLLOW", "cross": "LFO CROSS"}
PREFIX = ("Grain ", "FM ", "Echo ", "Room ", "Filter ")
DROP = {"A NOTE": " A", "A BODY": " A", "B NOTE": " B", "B BODY": " B"}
OWN = {"Echo": "LEVEL"}


def short(i, caption=""):
    pid, name = panel.params[i][:2]
    if pid in NAMES:
        return NAMES[pid]
    if name in OWN:
        return OWN[name]
    if caption in DROP and name.endswith(DROP[caption]):
        name = name[:-2]
    for pre in PREFIX:
        if name.startswith(pre) and len(name) > len(pre):
            name = name[len(pre):]
            break
    return name.upper()


def columns(page):
    x0, w, gap = columns_x(page)
    out = []
    for c, (caption, ids) in enumerate(panel.pages[page]):
        x = x0 + (w + gap) * c
        out.append((caption, (x, COL_TOP, x + w, COL_BOT), [(i, cell_rect(page, c, r)) for r, i in enumerate(ids)]))
    return out


def cells(page):
    return [(i, q, short(i, caption)) for caption, _, col in columns(page) for i, q in col]


def plate(page, kind="plate"):
    return "%s_%s.png" % (kind, page.lower())


CHASSIS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "chassis")
