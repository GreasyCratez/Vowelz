"""Vowelz artwork that is not part of the rendered panel, drawn from code (Pillow + NumPy).

The breath lines (one a singer, moving), the pad's puck, the mouth's film from Blender's renders, and the Sounds mode tile's
ground (cut from VOICE's own plate).
"""
import math
from functools import lru_cache
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

import panel
import panel_geom as G

HERE = Path(__file__).resolve().parent


@lru_cache(None)
def font(size, kind="semi"):
    name = {"semi": "BarlowSemiCondensed-SemiBold.ttf", "medium": "BarlowSemiCondensed-Medium.ttf",
            "black": "TitilliumWeb-Black.ttf", "bold": "TitilliumWeb-Bold.ttf", "value": "TitilliumWeb-Bold.ttf"}[kind]
    return ImageFont.truetype(str(HERE / "fonts" / name), size)


def lines():
    """frame 0 silent, then 8 singer counts x the phases: arcs like breath leaving the mouth, one a singer"""
    x0, y0, w, h = G.LINES_BOX
    ox, oy = G.MOUTH_AT[0] - x0, G.MOUTH_AT[1] - y0
    frames, s = 1 + 8 * panel.LINE_PHASES, 3
    out = Image.new("RGBA", (w, h * frames))
    for f in range(1, frames):
        count, phase = (f - 1) // panel.LINE_PHASES + 1, (f - 1) % panel.LINE_PHASES
        im = Image.new("RGBA", (w * s, h * s))
        d = ImageDraw.Draw(im)
        for k in range(count):
            r = 24 + (k * 7.0 / (count - 1) if count > 1 else 2.0) * 9.6 + phase * 9.6 / panel.LINE_PHASES
            span = 42 + 8 * math.sin(k * 2.3)
            alpha = int(max(80, 255 - r * 1.35))
            colour = G.CORAL if k % 2 == 0 else (168, 96, 80)
            pts = []
            for q in range(49):
                t = q / 48.0 * 2 - 1
                a = math.radians(span * t + 7 * math.sin(k * 1.7))
                rr = r + min(1.6, r / 40.0) * math.sin(t * 4.0 + k * 1.3 + phase * math.tau / panel.LINE_PHASES)
                pts.append((ox + rr * math.cos(a), oy + rr * math.sin(a)))
            for q in range(48):
                wide = 4.2 * (0.2 + 0.8 * math.sin(math.pi * (q + 0.5) / 48))
                d.line([(pts[q][0] * s, pts[q][1] * s), (pts[q + 1][0] * s, pts[q + 1][1] * s)], fill=colour + (alpha,), width=max(1, int(wide * s)))
        out.alpha_composite(im.resize((w, h), Image.LANCZOS), (0, h * f))
    return out


def mouth_film():
    """28 renders (the last is the closed, humming mouth; before it (effort x vowel) stacked, their edges feathered into the plate"""
    x, y, w, h = G.MOUTH_BOX
    mask = np.ones((h, w), np.float32)
    ramp = np.linspace(0, 1, 9)[1:]
    for k, v in enumerate(ramp):
        mask[k, :] *= v
        mask[h - 1 - k, :] *= v
        mask[:, k] *= v
        mask[:, w - 1 - k] *= v
    alpha = Image.fromarray((mask * 255).astype(np.uint8))
    out = Image.new("RGBA", (w, h * 28))
    for e in range(3):
        for v in range(9):
            im = Image.open(G.CHASSIS + "/mouth_%d_%d.png" % (e, v)).convert("RGBA")
            assert im.size == (w, h), im.size
            im.putalpha(alpha)
            out.paste(im, (0, h * (e * 9 + v)))
    im = Image.open(G.CHASSIS + "/mouth_closed.png").convert("RGBA")
    im.putalpha(alpha)
    out.paste(im, (0, h * 27))
    return out


def puck():
    s, n = 4, G.PUCK
    im = Image.new("RGBA", (n * s, n * s))
    d = ImageDraw.Draw(im)
    d.ellipse([3 * s, 4 * s, (n - 1) * s, n * s], fill=(70, 40, 30, 60))
    im = im.filter(ImageFilter.GaussianBlur(1.6 * s))
    d = ImageDraw.Draw(im)
    d.ellipse([3 * s, 3 * s, (n - 3) * s, (n - 3) * s], outline=(255, 250, 244, 235), width=5 * s)
    d.ellipse([4 * s, 4 * s, (n - 4) * s, (n - 4) * s], outline=G.CORAL + (255,), width=int(2.4 * s))
    return im.resize((n, n), Image.LANCZOS)


def tile_art():
    """the face in profile and its breath on rose clay, for the Sounds mode tile: 270 x 110 shaped"""
    import face
    plate = Image.open(G.CHASSIS + "/" + G.plate("VOICE")).convert("RGB")
    _, inside, x, y = face.heights(0.62, 0.5)
    mask = Image.fromarray((inside * 255).astype(np.uint8)).resize((int(face.X1 - face.X0), int(face.Y1 - face.Y0)), Image.LANCZOS)
    full = Image.new("L", plate.size, 0)
    full.paste(mask, (face.X0, face.Y0))
    full = full.filter(ImageFilter.GaussianBlur(0.7))
    head = plate.copy()
    head.putalpha(full)
    head = head.crop((40, 104, 345, 566))
    out = Image.new("RGB", (680, 280), (150, 88, 70))
    k = 280 / head.height
    head = head.resize((int(head.width * k), 280), Image.LANCZOS)
    out.paste(head, (10, 0), head)
    d = ImageDraw.Draw(out, "RGBA")
    cx, cy = int((298 - 40) * k) + 4, int((388 - 104) * k)
    for n in range(7):
        r = 40 + n * 54
        d.arc([cx - r, cy - r, cx + r, cy + r], -36, 36, fill=(255, 214, 198, 235 - n * 26), width=10)
    return out
