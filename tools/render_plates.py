"""Vowelz's panel, rendered in Blender 5.x (Cycles).

    python tools/panel_paint.py
    blender -b -P tools/render_plates.py -- --all [--draft]
    blender -b -P tools/render_plates.py -- --page VOICE [--page SPACE ...] [--mouths] [--draft]

Writes tools/chassis/plate_<page>.png (draft_<page>.png with --draft), for a page with switches a second picture with all of
them on (on_<page>.png), with --all or --mouths the face's mouth in every position (mouth_<effort>_<vowel>.png, cut from
VOICE at the film's box), and chassis/pointer.json. The normal MPC build never runs Blender; the plates are checked in.

Plaster slab, raised beads round the columns, terracotta pebble knobs in plaster collars, pressed tablets for the read-outs,
and on VOICE the face: a height field from face.py. All geometry is original. Camera orthographic, tilted G.TILT degrees.
"""
import json
import math
import sys
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Vector

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
import face  # noqa: E402
import panel_geom as G  # noqa: E402

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
DRAFT = "--draft" in ARGS
RUN_ALL = "--all" in ARGS
PAGES_TO_RENDER = G.PAGES if RUN_ALL else [b for a, b in zip(ARGS, ARGS[1:]) if a == "--page"]
OUT = TOOLS / "chassis"
T = math.radians(G.TILT)
ST, CT = math.sin(T), math.cos(T)
Z = G.PANEL_Z
EXPOSURE = 0.14


def wx(px):
    return (px - G.W / 2.0) / G.PPU


def wy(py, z):
    return ((G.H / 2.0 - py) / G.PPU - z * ST) / CT


def srgb(c):
    return tuple(((v / 255.0) / 12.92) if v / 255.0 <= 0.04045 else (((v / 255.0) + 0.055) / 1.055) ** 2.4 for v in c)


def setup_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 32 if DRAFT else 160
    scene.cycles.use_denoising = True
    scene.cycles.seed = 3
    prefs = bpy.context.preferences.addons["cycles"].preferences
    for backend in ("OPTIX", "CUDA", "HIP", "METAL"):
        try:
            prefs.compute_device_type = backend
            prefs.refresh_devices()
            if any(dev.type == backend for dev in prefs.devices):
                for dev in prefs.devices:
                    dev.use = dev.type == backend
                scene.cycles.device = "GPU"
                break
        except (TypeError, RuntimeError):
            continue
    scene.render.resolution_x, scene.render.resolution_y = G.W, G.H
    scene.render.resolution_percentage = 100
    scene.render.image_settings.color_mode = "RGB"
    scene.world = bpy.data.worlds.new("Studio")
    scene.world.use_nodes = True
    scene.world.node_tree.nodes["Background"].inputs[0].default_value = (0.80, 0.77, 0.78, 1)
    scene.world.node_tree.nodes["Background"].inputs[1].default_value = 0.36
    scene.view_settings.view_transform = "Standard"
    scene.view_settings.look = "None"
    scene.view_settings.exposure = EXPOSURE
    return scene


def material(name, color, rough=0.75, spec=0.18):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*color, 1)
    p.inputs["Roughness"].default_value = rough
    p.inputs["Specular IOR Level"].default_value = spec
    return m


def grain(m, scale, strength):
    nt = m.node_tree
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = scale
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = strength
    bump.inputs["Distance"].default_value = 0.02
    nt.links.new(geo.outputs["Position"], noise.inputs["Vector"])
    nt.links.new(noise.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], nt.nodes["Principled BSDF"].inputs["Normal"])
    return m


def projected(m, picture, z):
    nt = m.node_tree
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (G.PPU / G.W, G.PPU * CT / G.H, 1)
    mp.inputs["Location"].default_value = (0.5, 0.5 + z * ST * G.PPU / G.H, 0)
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(str(OUT / picture))
    tex.extension = "EXTEND"
    tex.interpolation = "Cubic"
    nt.links.new(geo.outputs["Position"], mp.inputs["Vector"])
    nt.links.new(mp.outputs["Vector"], tex.inputs["Vector"])
    nt.links.new(tex.outputs["Color"], nt.nodes["Principled BSDF"].inputs["Base Color"])
    return m


def add_object(scene, name, bm, mat, smooth=True):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    if smooth:
        for f in me.polygons:
            f.use_smooth = True
    o = bpy.data.objects.new(name, me)
    scene.collection.objects.link(o)
    me.materials.append(mat)
    return o


def rounded(x0, y0, x1, y1, r, n=10):
    """the outline of a rounded rectangle in panel pixels, clockwise"""
    r = min(r, (x1 - x0) / 2.0, (y1 - y0) / 2.0)
    out = []
    for cx, cy, a0 in ((x1 - r, y0 + r, -90), (x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90), (x0 + r, y0 + r, 180)):
        for k in range(n + 1):
            a = math.radians(a0 + 90.0 * k / n)
            out.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return out


def ribbon(scene, name, outline_at, profile, mat, cap=None):
    """rings of a rounded rectangle: profile = [(inset px, z above the panel)]"""
    bm = bmesh.new()
    loops = []
    for inset, z in profile:
        loops.append([bm.verts.new((wx(px), wy(py, Z + z), Z + z)) for px, py in outline_at(inset)])
    for a, b in zip(loops, loops[1:]):
        n = len(a)
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new((a[i], a[j], b[j], b[i]))
    if cap:
        bm.faces.new(loops[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return add_object(scene, name, bm, mat)


def lathe(scene, name, px, py, profile, mat, seg=72):
    """profile = [(z above the panel, radius in units)]"""
    x, y = wx(px), wy(py, Z)
    bm = bmesh.new()
    loops = [[bm.verts.new((x + r * math.cos(i * math.tau / seg), y + r * math.sin(i * math.tau / seg), Z + z)) for i in range(seg)] for z, r in profile]
    for a, b in zip(loops, loops[1:]):
        for i in range(seg):
            j = (i + 1) % seg
            bm.faces.new((a[i], a[j], b[j], b[i]))
    bm.faces.new(loops[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return add_object(scene, name, bm, mat)


def face_mesh(scene, vowel, effort, mat, closed=False):
    h, inside, x, y = face.heights(vowel, effort, closed)
    rows, cols = h.shape
    bm = bmesh.new()
    verts = {}
    zs = h / G.PPU

    def vert(r, c):
        v = verts.get((r, c))
        if v is None:
            z = Z + 0.002 + float(zs[r, c])
            v = verts[(r, c)] = bm.verts.new((wx(float(x[r, c])), wy(float(y[r, c]), z), z))
        return v

    use = inside[:-1, :-1] | inside[1:, :-1] | inside[:-1, 1:] | inside[1:, 1:]
    for r, c in zip(*np.nonzero(use)):
        bm.faces.new((vert(r, c), vert(r + 1, c), vert(r + 1, c + 1), vert(r, c + 1)))
    return add_object(scene, "Face", bm, mat)


def area(name, loc, power, color, size, aim=(0, 0, 0.3)):
    bpy.ops.object.light_add(type="AREA", location=loc)
    o = bpy.context.object
    o.name = name
    o.rotation_euler = (Vector(aim) - o.location).to_track_quat("-Z", "Y").to_euler()
    o.data.energy, o.data.color, o.data.size = power, color, size


def build(page, on=False):
    scene = setup_scene()
    plaster = grain(material("Plaster", srgb(G.PLASTER), 0.85, 0.12), 24.0, 0.14)
    slab_m = grain(projected(material("Slab", srgb(G.PLASTER), 0.85, 0.10), G.plate(page, "print"), Z), 24.0, 0.10)
    tablet = material("Tablet", srgb(G.TABLET), 0.8, 0.10)
    clay = grain(material("Clay", srgb(G.CLAY), 0.62, 0.25), 60.0, 0.10)
    face_m = grain(material("Face plaster", srgb((232, 219, 206)), 0.66, 0.2), 30.0, 0.12)
    coral = material("Coral", srgb(G.CORAL), 0.55, 0.3)
    groove = material("Groove", srgb((150, 118, 106)), 0.9, 0.05)

    ribbon(scene, "Slab", lambda i: rounded(-60, -60, G.W + 60, G.H + 60, 20), [(0, 0.0)], slab_m, cap=True)
    for caption, box, _ in G.columns(page) + ([("", G.LIVE_FRAME, [])] if page == "VOICE" else []):
        x0, y0, x1, y1 = box
        ribbon(scene, "Bead", lambda i: rounded(x0 + i, y0 + i, x1 - i, y1 - i, max(4.0, 16 - i)),
               [(-4.0, 0.0), (-2.6, 0.032), (0.0, 0.046), (2.6, 0.032), (4.0, 0.0)], plaster)
    for i, cell, _ in G.cells(page):
        p = G.parts(cell)
        x0, y0, x1, y1 = p["window"]
        # a tablet: a raised lip round a flat floor
        ribbon(scene, "Lip", lambda k: rounded(x0 + k, y0 + k, x1 - k, y1 - k, max(3.0, 11 - k)),
               [(-4.5, 0.0), (-3.0, 0.040), (-0.5, 0.040), (0.8, 0.006)], plaster)
        ribbon(scene, "Floor", lambda k: rounded(x0 + k, y0 + k, x1 - k, y1 - k, max(3.0, 11 - k)), [(0.8, 0.006)], tablet, cap=True)
        px, py = p["knob"]
        if i in G.rockers(page):
            w, h = G.SWITCH_SIZE
            ribbon(scene, "Slot rim", lambda k: rounded(px - w / 2 + k, py - h / 2 + k, px + w / 2 - k, py + h / 2 - k, h / 2 - k),
                   [(-5, 0.0), (-3, 0.05), (-0.5, 0.05), (1, 0.006)], plaster)
            ribbon(scene, "Slot", lambda k: rounded(px - w / 2 + k, py - h / 2 + k, px + w / 2 - k, py + h / 2 - k, h / 2 - k),
                   [(1, 0.006)], coral if on else groove, cap=True)
            q = px + (w / 2 - h / 2) * (1 if on else -1)
            R = (h / 2 - 3) / G.PPU
            lathe(scene, "Switch pebble", q, py, [(0.006, R), (0.07, R * .98), (0.12, R * .80), (0.145, R * .45), (0.152, 0.004)], clay)
        else:
            R, KH = G.KNOB
            lathe(scene, "Collar", px, py, [(0.0, R * 1.16), (0.035, R * 1.13), (0.042, R * 1.05), (0.012, R * 1.0)], plaster)
            lathe(scene, "Pebble", px, py, [(0.0, R * 0.99), (0.10, R * 0.985), (0.16, R * 0.95), (0.20, R * 0.86), (0.228, R * 0.66),
                                            (KH - 0.002, R * 0.36), (KH, 0.004)], clay)
    bpy.ops.object.light_add(type="SUN")                                  # low from the right: the raking side light, even everywhere
    sun = bpy.context.object
    sun.rotation_euler = Vector((-0.78, -0.38, -0.50)).to_track_quat("-Z", "Y").to_euler()
    sun.data.energy, sun.data.color, sun.data.angle = 2.0, (1.0, 0.93, 0.85), math.radians(14)
    area("Fill", (-7.0, -3.0, 7.0), 90, (0.92, 0.93, 1.0), 7.0)
    area("Top", (-2.0, 7.0, 8.0), 60, (1.0, 0.97, 0.94), 8.0)

    bpy.ops.object.camera_add(location=(0, -ST * 40, CT * 40), rotation=(T, 0, 0))
    cam = bpy.context.object
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = G.W / G.PPU
    cam.data.clip_end = 500
    scene.camera = cam
    return scene, face_m


def shot(scene, name):
    scene.render.filepath = str(OUT / name)
    bpy.ops.render.render(write_still=True)


def render_page(page, on=False):
    scene, face_m = build(page, on)
    if page == "VOICE":
        face_mesh(scene, 0.62, 0.5, face_m)
    shot(scene, G.plate(page, ("draft_on" if on else "draft") if DRAFT else "on" if on else "plate"))


def render_mouths():
    """the film of the mouth: the same VOICE scene, only the film's box rendered, one face after another"""
    scene, face_m = build("VOICE")
    x, y, w, h = G.MOUTH_BOX
    r = scene.render
    r.use_border, r.use_crop_to_border = True, True
    r.border_min_x, r.border_max_x = x / G.W, (x + w) / G.W
    r.border_min_y, r.border_max_y = 1 - (y + h) / G.H, 1 - y / G.H
    shots = [("mouth_%d_%d.png" % (e, v), v / 8.0, (0.12, 0.5, 0.92)[e], False) for e in range(3) for v in range(9)]
    for name, v, effort, closed in shots + [("mouth_closed.png", 0.5, 0.3, True)]:
            o = face_mesh(scene, v, effort, face_m, closed)
            shot(scene, name)
            me = o.data
            bpy.data.objects.remove(o)
            bpy.data.meshes.remove(me)


if __name__ == "__main__":
    for name in PAGES_TO_RENDER:
        print("Rendering plate:", name, flush=True)
        render_page(name)
        if G.rockers(name):
            render_page(name, True)
    if RUN_ALL or "--mouths" in ARGS:
        render_mouths()
    (OUT / "pointer.json").write_text(json.dumps(dict(
        dy=round(-G.KNOB[1] * ST * G.PPU, 2), rx=round(G.KNOB[0] * G.PPU * 0.80, 2), ry=round(G.KNOB[0] * G.PPU * 0.80 * CT, 2)), indent=1) + "\n")
