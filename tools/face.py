"""The face: a classical profile in plaster relief, as a height field (think of a medallion). No eyes, no teeth.
render_plates.py builds the mesh from this.

heights(vowel, effort, closed) -> (h, inside, x, y): a grid in panel pixels, h in pixels above the panel. vowel 0..1 (oo .. ee)
shapes the lips, together with effort 0..1 it opens the jaw; closed is the hum. Numpy only.

The head is a smooth outline filled with a rounded bevel and a few broad volumes. The lips are separate round "tubes" laid over
it, so they keep a full round edge wherever they go.
"""
import math

import numpy as np

STEP = 0.8
X0, Y0, X1, Y1 = 40, 100, 345, 566
PIVOT = (178.0, 372.0)
#               oo    .     oh    .     ah    .     eh    .     ee
VOWEL_OPEN = [0.16, 0.28, 0.46, 0.72, 1.00, 0.78, 0.56, 0.36, 0.20]
VOWEL_PUSH = [1.00, 0.82, 0.58, 0.28, 0.02, -0.14, -0.30, -0.46, -0.64]     # lips forward (rounded) or back (spread)


def spline(pts, n=10):
    p = np.array(pts, float)
    out = []
    N = len(p)
    for i in range(N):
        a, b, c, d = p[(i - 1) % N], p[i], p[(i + 1) % N], p[(i + 2) % N]
        for k in range(n):
            t = k / n
            out.append(0.5 * ((2 * b) + (-a + c) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (-a + 3 * b - 3 * c + d) * t * t * t))
    return np.array(out)


def mask_and_dist(poly, x, y):
    inside = np.zeros(x.shape, bool)
    dist = np.full(x.shape, 1e9)
    n = len(poly)
    for i in range(n):
        ax, ay = poly[i]
        bx, by = poly[(i + 1) % n]
        dx, dy = bx - ax, by - ay
        L = dx * dx + dy * dy + 1e-9
        t = np.clip(((x - ax) * dx + (y - ay) * dy) / L, 0, 1)
        dist = np.minimum(dist, np.hypot(x - ax - t * dx, y - ay - t * dy))
        if ay != by:
            cross = ((ay > y) != (by > y)) & (x < ax + (y - ay) * dx / dy)
            inside ^= cross
    return inside, dist


def bump(x, y, cx, cy, rx, ry, h, ang=0.0):
    c, s = math.cos(math.radians(ang)), math.sin(math.radians(ang))
    u = ((x - cx) * c + (y - cy) * s) / rx
    v = (-(x - cx) * s + (y - cy) * c) / ry
    return h * np.exp(-(u * u + v * v))


def smooth(a, n):
    k = np.ones(n) / n
    for _ in range(3):
        a = np.apply_along_axis(lambda r: np.convolve(np.pad(r, n // 2, mode="edge"), k, "valid")[:r.size], 0, a)
        a = np.apply_along_axis(lambda r: np.convolve(np.pad(r, n // 2, mode="edge"), k, "valid")[:r.size], 1, a)
    return a


def shape(vowel, effort, closed=False):
    v = vowel * (len(VOWEL_OPEN) - 1)
    i = min(len(VOWEL_OPEN) - 2, int(v))
    t = v - i
    op = VOWEL_OPEN[i] * (1 - t) + VOWEL_OPEN[i + 1] * t
    push = VOWEL_PUSH[i] * (1 - t) + VOWEL_PUSH[i + 1] * t
    op = min(1.2, op * (0.74 + 0.52 * effort) + 0.06 * effort)
    if closed:
        op, push = 0.0, 0.05
    drop = 19.0 * op                                # how far the lower lip travels

    def jaw(p, amount=1.0):
        a = math.radians(4.0) * op * amount
        px, py = p[0] - PIVOT[0], p[1] - PIVOT[1]
        return (PIVOT[0] + math.cos(a) * px - math.sin(a) * py, PIVOT[1] + math.sin(a) * px + math.cos(a) * py + 0.7 * drop * amount)

    fw = 5.5 * push                                 # forward (rounded) or back (spread)
    lift = -2.5 * op                                # the upper lip lifts a little
    cx = 278.0 - 6.0 * max(0.0, -push) + 2.0 * max(0.0, push) - 3.0 * op
    mid = 378.0 + drop * 0.45                       # the corner of the mouth
    pp = 1.6 * max(0.0, push)                       # rounded lips are fuller
    # upper lip: a soft cupid's bow under the philtrum, a full round front, then in to the corner. A filled shape.
    upper = [(276.0, 350.0), (284.0 + fw * 0.4, 356.0 + lift), (289.5 + fw, 361.0 + lift), (292.5 + fw + pp, 366.0 + lift), (293.0 + fw + pp, 371.5 + lift),
             (290.5 + fw + pp, 376.0 + lift), (285.0 + fw, 377.6 + lift), (280.0 + fw * 0.6, 377.2 + lift * 0.6), (cx, mid - 0.5), (268.0, 362.0)]
    low_y = 376.8 + drop + min(4.0, op * 14.0)
    lower = [(cx - 7.0, mid + 3.0), (cx, mid + 0.5), (280.0 + fw * 0.6, low_y), (286.0 + fw, low_y + 0.5), (290.5 + fw + pp, low_y + 4.0),
             (291.0 + fw + pp, low_y + 9.5), (287.5 + fw + pp, low_y + 14.0), (282.0 + fw * 0.8, low_y + 17.0), (276.0, low_y + 21.0), (266.0, low_y + 19.0)]
    # the jaw and chin turn with the drop
    groove = jaw((276.0, 404.0 + 19.0 * 0.0), 1.0)
    chin = [jaw(p) for p in ((281.0, 420.0), (283.5, 435.0), (278.0, 449.0), (264.0, 458.0))]
    under = [jaw((238.0, 462.0), 0.8), jaw((214.0, 466.0), 0.45)]
    core = [(196, 106), (240, 112), (270, 134), (285, 172), (287, 204), (291, 224), (283, 246), (288, 264), (303, 296), (319, 320),
            (320, 330), (312, 337), (297, 340), (289, 346), (283, 355)] + upper[2:8] + [(cx, mid)] + \
           lower[2:9] + [groove] + chin + under + \
           [(202, 486), (202, 506), (203, 524), (201, 537), (188, 545), (163, 548), (138, 545), (117, 537), (106, 526), (106, 514),
            (107, 496), (104, 478), (90, 450), (62, 410), (46, 350), (46, 284), (62, 214), (96, 156), (142, 118)]
    return core, upper, lower, (cx, mid), jaw, op


def heights(vowel, effort, closed=False):
    core, upper, lower, corner, jaw, op = shape(vowel, effort, closed)
    x, y = np.meshgrid(np.arange(X0, X1 + 1e-6, STEP), np.arange(Y0, Y1 + 1e-6, STEP))
    inside, dist = mask_and_dist([tuple(p) for p in spline(core, 9)], x, y)
    q = np.clip(dist / 16.0, 0, 1)
    h = 13.0 * np.sqrt(np.clip(1 - (1 - q) ** 2, 0, 1)) + 7.0 * np.clip(dist / 60.0, 0, 1)
    soft = np.clip((dist - 1) / 18.0, 0, 1)
    f = np.zeros_like(h)
    f += bump(x, y, 222, 340, 50, 48, 9)                     # cheek
    f += bump(x, y, 262, 222, 36, 15, 5.5, -10)              # brow
    f += bump(x, y, 256, 250, 24, 13, -5.5)                  # the hollow under the brow
    f += bump(x, y, 258, 258, 15, 6.5, 3.6, 8)               # a closed lid, serene
    f += bump(x, y, 300, 318, 14, 30, 7, -36)                # ridge of the nose
    f += bump(x, y, 296, 330, 11, 9, 4)                      # wing
    f += bump(x, y, 299, 338, 6.5, 2.8, -3.5, 14)            # nostril
    f += bump(x, y, 280, 352, 5, 11, -2.0, 36)               # philtrum
    chin = jaw((270, 444))
    f += bump(x, y, chin[0], chin[1], 22, 20, 3.0)           # chin
    g = jaw((266, 412))
    f += bump(x, y, g[0], g[1], 20, 6, -2.6)                 # the dimple under the lower lip
    j = jaw((226, 462), 0.7)
    f += bump(x, y, 206, 482, 62, 9, -3.2, -12)              # under the jaw: a soft shadow line
    f += bump(x, y, j[0] - 4, j[1] - 22, 46, 16, 2.2, 18)    # the jaw itself, gently
    f += bump(x, y, 176, 510, 14, 60, 2.6, -24)              # the neck's long muscle
    f += bump(x, y, corner[0] - 6, corner[1], 9, 6, -2.4)    # the corner of the mouth
    # hair: one calm mass swept back into a low knot, a few broad waves
    edge = [(258, 122), (228, 160), (196, 196), (178, 250), (170, 320), (158, 372), (130, 420), (104, 470), (90, 566)]
    hx = np.interp(y, [p[1] for p in edge], [p[0] for p in edge])
    hair = np.clip((hx - x) / 12.0, 0, 1) * np.clip((476 - y) / 16.0, 0, 1)
    ang = np.arctan2(y - 330.0, x - 250.0)
    rad = np.hypot(x - 250.0, (y - 330.0) * 0.9)
    wave = np.sin(rad / 6.4 + 1.6 * np.sin(ang * 2.0 + 0.6))
    f += hair * (4.6 + 2.3 * wave)
    f += bump(x, y, 92, 408, 40, 34, 8, 28)                  # the knot
    f += bump(x, y, 92, 408, 18, 13, -2.2, 28)
    h = np.where(inside, h + f * soft, 0.0)
    # the lips: full and round, a little proud of the face, the line between them running back to a soft corner
    h = smooth(h, 5)
    low_y = lower[2][1]
    up = upper[4]
    f2 = bump(x, y, up[0] - 9.0, up[1] - 2.0, 12, 8.5, 5.0, 14) + bump(x, y, lower[5][0] - 11.0, low_y + 9.0, 12, 9.0, 4.0, -8)
    f2 += bump(x, y, corner[0] - 4.0, corner[1], 12, 3.0, -4.0, 4) + bump(x, y, corner[0] - 14.0, corner[1] + 1.0, 6, 6, 1.5)
    h = np.where(inside, h + f2 * np.clip(dist / 4.0, 0, 1), 0.0)
    h = smooth(h, 3)
    # the neck melts into the slab
    t = np.clip((556.0 - y) / 60.0, 0.0, 1.0)
    h *= 0.3 + 0.7 * t * t * (3 - 2 * t)
    h = np.where(inside, np.maximum(h, 0.6), 0.0)
    return h, inside, x, y
