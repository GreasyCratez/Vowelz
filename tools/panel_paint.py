"""panel_paint.py - the print on Vowelz's plaster, one picture per page (3 x screen pixels).

    python tools/panel_paint.py          writes tools/chassis/print_<page>.png

Warm white plaster with a faint grain, a rose clay hollow under each Q-Link column with its title and a coral line, scale
dots round every pebble, the names, and the Greasy.wtf mark (gc_mark.stamp, never the name in a font).
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gc_mark  # noqa: E402
import panel  # noqa: E402
import panel_geom as G  # noqa: E402

S = 3
OUT = G.CHASSIS


def font(size, kind="semi"):
    name = {"semi": "BarlowSemiCondensed-SemiBold.ttf", "medium": "BarlowSemiCondensed-Medium.ttf",
            "black": "TitilliumWeb-Black.ttf", "bold": "TitilliumWeb-Bold.ttf"}[kind]
    return ImageFont.truetype(os.path.join(HERE, "fonts", name), int(round(size * S)))


def width(s, size, track=0.0, kind="semi"):
    f = font(size, kind)
    return sum(f.getlength(c) for c in s) / S + track * (len(s) - 1) if track else f.getlength(s) / S


def text(d, x, y, s, size, fill=G.INK, anchor="lm", track=0.0, kind="semi"):
    f = font(size, kind)
    if not track:
        d.text((x * S, y * S), s, font=f, fill=fill, anchor=anchor)
        return f.getlength(s) / S
    w = width(s, size, track, kind)
    cx = x - w / 2.0 if anchor[0] == "m" else x - w if anchor[0] == "r" else x
    for c in s:
        d.text((cx * S, y * S), c, font=f, fill=fill, anchor="l" + anchor[1])
        cx += f.getlength(c) / S + track
    return w


def ground():
    """plaster: broad soft clouds and a fine tooth, too faint to disturb print"""
    rng = np.random.default_rng(8)
    h, w = G.H * S, G.W * S

    def noise(cell, amp):
        a = (rng.random((h // cell + 2, w // cell + 2)) * 255).astype(np.uint8)
        return (np.asarray(Image.fromarray(a).resize((w, h), Image.BICUBIC), np.float32) - 127) / 127 * amp

    v = noise(260, 3.5) + noise(40, 1.6) + noise(3, 2.2)
    return np.clip(np.array(G.PLASTER, np.float32)[None, None] + v[..., None], 0, 255)


def hollow(a, box, tint, radius=16):
    """a column's niche: the clay tint, darker under its top left lip, lighter along the bottom right"""
    x0, y0, x1, y1 = (int(v * S) for v in box)
    mask = Image.new("L", (a.shape[1], a.shape[0]), 0)
    ImageDraw.Draw(mask).rounded_rectangle([x0, y0, x1, y1], radius=radius * S, fill=255)
    m = np.asarray(mask, np.float32) / 255.0
    blur = mask.filter(ImageFilter.GaussianBlur(7 * S))

    def shifted(dx, dy):
        return np.roll(np.asarray(blur, np.float32) / 255.0, (dy * S, dx * S), (0, 1))

    a += m[..., None] * (np.array(tint, np.float32) - np.array(G.PLASTER, np.float32))
    a -= (m * np.clip(1 - shifted(6, 7), 0, 1))[..., None] * np.array((34, 36, 36), np.float32)
    a += (m * np.clip(1 - shifted(-6, -7), 0, 1))[..., None] * np.array((14, 14, 14), np.float32)


def scale(d, x, y, bipolar, steps=0):
    r = G.KNOB[0] * G.PPU
    n = steps if 2 <= steps <= 12 else 11
    for i in range(n):
        a = math.radians(-G.SWEEP / 2.0 + G.SWEEP * i / (n - 1))
        centre = bipolar and n % 2 == 1 and i == n // 2
        big = centre or i in (0, n - 1)
        q = 2.6 if centre else 2.0 if big else 1.25
        px, py = x + (r + 7.0) * math.sin(a), y - (r + 7.0) * math.cos(a)
        d.ellipse([(px - q) * S, (py - q) * S, (px + q) * S, (py + q) * S], fill=G.CORAL if centre else G.INK if big else G.SOFT)


def header(im, d, page):
    y = G.HEADER_Y
    gc_mark.stamp(im, 24 * S, int((y - 96 / gc_mark.ASPECT / 2) * S), 96 * S, G.INK)
    x = 138 + text(d, 138, y - 0.5, "VOWELZ", 34, G.INK, "lm", 7.0, "black") + 22
    d.line([x * S, (y - 14) * S, x * S, (y + 14) * S], fill=G.CORAL, width=int(2.4 * S))
    text(d, x + 18, y + 0.5, G.SUBTITLE[page], 23, G.SOFT, "lm", 0.4, "medium")
    text(d, G.W - 24, y, G.TITLE.get(page, page), 24, G.INK, "rm", 4.0, "bold")


def paint(page, base):
    a = base.copy()
    for caption, box, _ in G.columns(page):
        hollow(a, box, G.NICHE)
    if page == "VOICE":
        hollow(a, G.LIVE_FRAME, G.NICHE)
    im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    header(im, d, page)

    def title(box, caption):
        x0, y0, x1, _ = box
        w = width(caption, 22, 2.4, "bold")
        cx = (x0 + x1) / 2.0
        assert w < x1 - x0 - 20, "title too wide: " + caption
        text(d, cx, y0 + 18, caption, 22, G.INK, "mm", 2.4, "bold")
        d.rounded_rectangle([(cx - w / 2) * S, (y0 + 32) * S, (cx + w / 2) * S, (y0 + 35) * S], radius=int(1.5 * S), fill=G.CORAL)

    for caption, box, _ in G.columns(page):
        title(box, caption)
    if page == "VOICE":
        x, y, s = G.LEGEND
        assert x + text(d, x + 10, y, s, 22, G.SOFT, "lm", 0.2, "medium") < G.LIVE_FRAME[2] - 8
    for i, cell, name in G.cells(page):
        p = G.parts(cell)
        par = panel.params[i]
        steps = len(par[7]) if par[6] == "choice" else 0
        if not panel.rocker(i):
            scale(d, p["knob"][0], p["knob"][1], par[3] == -par[4], steps)
        assert p["name"][0] + text(d, p["name"][0], p["name"][1], name, 22, G.INK, "lm", 1.0) <= cell[2], "name too wide: " + name
    im.save(os.path.join(OUT, G.plate(page, "print")))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    base = ground()
    for page in G.PAGES:
        paint(page, base)
    print("print: %d pages" % len(G.PAGES))
