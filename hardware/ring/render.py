"""Studio pictures of the ring. blender -b -P render.py -- VIEW[,VIEW] THEME[,THEME] WIDTH SAMPLES
Reads out/*.stl from ring.py. "anim" renders the opening sequence, "turn" one turn of the ring, 48 frames each.
The studio set-up is shared with OpenPulse Band."""
import math
import os
import sys

import bpy
from mathutils import Euler, Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
STL, OUT = os.path.join(HERE, "out"), os.path.join(HERE, "pictures")
os.makedirs(OUT, exist_ok=True)
args = sys.argv[sys.argv.index("--") + 1:]
views, themes, width, samples = args[0].split(","), args[1].split(","), int(args[2]), int(args[3])
S = 0.1  # one unit is 10 mm

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.device = "CPU"
scene.cycles.samples = samples
scene.cycles.use_adaptive_sampling = True
scene.cycles.adaptive_threshold = 0.015
scene.cycles.use_denoising = True
scene.cycles.max_bounces = 14
scene.cycles.transmission_bounces = 12
scene.view_settings.view_transform = "AgX"
scene.view_settings.look = "AgX - Medium High Contrast"
scene.render.image_settings.file_format = "PNG"


def material(name, colour, rough=0.5, metal=0.0, coat=0.0, trans=0.0, grain=0.0, ior=1.5, emit=0.0, brushed=False):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    n = m.node_tree
    b = n.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*colour, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    b.inputs["Coat Weight"].default_value = coat
    b.inputs["Transmission Weight"].default_value = trans
    b.inputs["IOR"].default_value = ior
    if emit:
        b.inputs["Emission Color"].default_value = (*colour, 1)
        b.inputs["Emission Strength"].default_value = emit
    if grain:
        t = n.nodes.new("ShaderNodeTexNoise")
        t.inputs["Scale"].default_value = 60
        c = n.nodes.new("ShaderNodeTexCoord")
        u = n.nodes.new("ShaderNodeBump")
        u.inputs["Strength"].default_value = grain
        u.inputs["Distance"].default_value = 0.004
        if brushed:  # lines around the ring: the noise changes along the axis only
            s = n.nodes.new("ShaderNodeMapping")
            s.inputs["Scale"].default_value = (0.02, 0.02, 3.0)
            n.links.new(c.outputs["Object"], s.inputs["Vector"])
            n.links.new(s.outputs["Vector"], t.inputs["Vector"])
        else:
            n.links.new(c.outputs["Object"], t.inputs["Vector"])
        n.links.new(t.outputs["Fac"], u.inputs["Height"])
        n.links.new(u.outputs["Normal"], b.inputs["Normal"])
    return m


TITAN = material("titanium", (0.36, 0.35, 0.34), 0.27, 1.0, grain=0.10, brushed=True)
MAT = {
    "shell": TITAN, "liner": material("resin", (0.80, 0.84, 0.84), 0.04, trans=1.0, ior=1.5),
    "print": material("print", (0.045, 0.050, 0.052), 0.55, grain=0.25), "pads": material("gold", (0.85, 0.60, 0.28), 0.22, 1.0),
    "cell": material("foil", (0.62, 0.63, 0.65), 0.32, 1.0, grain=0.10), "board": material("flex", (0.010, 0.060, 0.042), 0.32, coat=0.3),
    "chips": material("chips", (0.018, 0.019, 0.022), 0.28, coat=0.2), "passives": material("ceramic", (0.42, 0.33, 0.24), 0.42),
    "antenna": material("feed", (0.80, 0.80, 0.78), 0.25, 1.0), "lamp": material("lamp", (0.20, 1.0, 0.42), 0.3, emit=5.0),
    "diodes": material("diode", (0.020, 0.024, 0.045), 0.12, coat=0.6), "cradle": material("cradle", (0.050, 0.056, 0.058), 0.52, grain=0.25),
    "black": material("black titanium", (0.028, 0.029, 0.031), 0.30, 1.0, grain=0.10, brushed=True),
    "warm": material("warm titanium", (0.62, 0.40, 0.22), 0.26, 1.0, grain=0.10, brushed=True),
    "red": material("red lamp", (1.0, 0.06, 0.03), 0.3, emit=5.0),
    "pins": material("pin", (0.85, 0.60, 0.28), 0.22, 1.0),
}


def load(file, mat, smooth=26):
    bpy.ops.wm.stl_import(filepath=os.path.join(STL, file + ".stl"))
    o = bpy.context.object
    o.data.transform(Matrix.Scale(S, 4))
    if "liner" in file:  # two faces at the same place flicker: leave 0.02 mm between resin and metal
        o.data.transform(Matrix.Diagonal((0.9983, 0.9983, 0.999, 1)))
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(smooth))
    o.data.materials.clear()
    o.data.materials.append(MAT[mat])
    return o


INSIDE = ("cell", "board", "chips", "passives", "antenna", "lamp", "diodes", "pads")


class Group:
    """One ring: an empty that carries its parts"""

    def __init__(self, name, files):
        self.root = bpy.data.objects.new(name, None)
        scene.collection.objects.link(self.root)
        self.part = {}
        for key, (file, mat) in files.items():
            o = load(file, mat)
            o.parent = self.root
            self.part[key] = o

    def place(self, at=(0, 0, 0), turn=(0, 0, 0)):
        self.root.location, self.root.rotation_euler = at, Euler([math.radians(v) for v in turn])


def ring(kind, half=False, metal="shell", lamp="lamp"):
    files = {k: (f"{kind}_{k}", k) for k in INSIDE}
    tail = "_half" if half else ""
    files["shell"] = (f"{kind}_shell{tail}", metal if kind == "thin" else "print")
    files["lamp"] = (f"{kind}_lamp", lamp)
    files["liner"] = (f"{kind}_liner{tail}", "liner")
    return Group(kind + tail, files)


cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
scene.collection.objects.link(cam)
scene.camera = cam
rig = []


def area(at, to, size, power, colour=(1, 1, 1), size_y=None):
    d = bpy.data.lights.new("area", "AREA")
    d.energy, d.color, d.size = power, colour, size
    if size_y:
        d.shape, d.size_y = "RECTANGLE", size_y
    o = bpy.data.objects.new("area", d)
    scene.collection.objects.link(o)
    o.location = at
    o.rotation_euler = (Vector(to) - Vector(at)).to_track_quat("-Z", "Y").to_euler()
    rig.append(o)


def studio(theme, floor_z):
    for o in rig:
        bpy.data.objects.remove(o)
    rig.clear()
    tone = (0.90, 0.905, 0.90) if theme == "light" else (0.012, 0.0135, 0.0145)
    w = bpy.data.worlds.get("w") or bpy.data.worlds.new("w")
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (1, 1, 1, 1) if theme == "light" else (0.5, 0.6, 0.65, 1)
    w.node_tree.nodes["Background"].inputs[1].default_value = 0.8 if theme == "light" else 0.05
    if theme == "dark" and not w.node_tree.nodes.get("Light Path"):  # metal needs something bright to mirror, the floor does not
        n = w.node_tree
        p, mix = n.nodes.new("ShaderNodeLightPath"), n.nodes.new("ShaderNodeMapRange")
        mix.inputs["To Min"].default_value, mix.inputs["To Max"].default_value = 0.05, 0.55
        n.links.new(p.outputs["Is Glossy Ray"], mix.inputs["Value"])
        n.links.new(mix.outputs["Result"], n.nodes["Background"].inputs[1])
    elif theme == "light":
        for link in list(w.node_tree.nodes["Background"].inputs[1].links):
            w.node_tree.links.remove(link)
        if w.node_tree.nodes.get("Light Path"):
            w.node_tree.nodes.remove(w.node_tree.nodes["Light Path"])
    scene.view_settings.exposure = 0.45 if theme == "light" else 0.35
    scene.world = w
    verts, n = [], 24
    prof = [(-60, 0)] + [(30 + 25 * math.sin(math.pi / 2 * i / n), 25 - 25 * math.cos(math.pi / 2 * i / n)) for i in range(n + 1)] + [(55, 90)]
    for y, z in prof:
        verts += [(-150, y, z + floor_z), (150, y, z + floor_z)]
    faces = [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2) for i in range(len(prof) - 1)]
    me = bpy.data.meshes.new("floor")
    me.from_pydata(verts, [], faces)
    me.shade_smooth()
    f = bpy.data.objects.new("floor", me)
    me.materials.append(material("floor_" + theme, tone, 0.6 if theme == "light" else 0.85))
    scene.collection.objects.link(f)
    rig.append(f)
    k = 1.0 if theme == "light" else 1.25
    area((-9, -7, 13), (0, 0, 0), 7, 1500 * k, (1, 0.985, 0.96))
    area((12, 2, 9), (0, 0, 0), 3, 900 * k, (0.93, 0.97, 1), 10)
    area((0, 14, 9), (0, 0, 1), 12, (700 if theme == "light" else 1300), (0.95, 0.98, 1), 3)
    area((-3, -14, 3), (0, 0, 0), 8, 260 if theme == "light" else 800)


def look(at, to, lens, fstop=None):
    cam.location = at
    cam.rotation_euler = (Vector(to) - Vector(at)).to_track_quat("-Z", "Y").to_euler()
    cam.data.lens = lens
    cam.data.dof.use_dof = bool(fstop)
    if fstop:
        cam.data.dof.aperture_fstop = fstop
        cam.data.dof.focus_distance = (Vector(to) - Vector(at)).length


def clear():
    for o in list(bpy.data.objects):
        if o != cam and o not in rig:
            bpy.data.objects.remove(o)


# where each part goes along the axis when the ring opens, in units
GAP = {"shell": 1.95, "cell": 0.75, "chips": -0.25, "passives": -0.25, "antenna": -0.25, "board": -0.25, "lamp": -0.25, "diodes": -0.25, "liner": -1.75, "pads": -1.75}
R1, H = 1.216, 0.3045


def set_up(view):
    """Builds a view and returns the height of the floor"""
    clear()
    scene.render.resolution_x, scene.render.resolution_y = width, width * 5 // 8
    if view == "hero":          # standing, sensors at the bottom of the bore
        ring("thin").place((0, 0, 0), (90, 128, 34))
        look((-3.7, -10.5, 3.5), (0.05, 0, -0.05), 88, 9)
        return -R1
    if view == "pair":
        ring("thin").place((-1.62, -0.35, 0), (90, 128, 30))
        ring("measuring").place((1.5, 0.35, 0.072), (90, 128, 30))
        look((-2.1, -15.2, 4.4), (-0.12, 0, -0.05), 84)
        return -R1
    if view == "sensors":       # into the bore
        ring("thin").place((0, 0, 0), (0, 0, 270))
        look((0.5, -4.6, 4.2), (0, 0.75, 0.0), 82, 7)
        return -H
    if view == "cutaway":
        ring("thin", half=True).place((0, 0, 0), (0, 0, 65))
        look((-0.9, -6.4, 6.4), (0, -0.05, 0), 82)
        return -H
    if view == "electronics":
        g = ring("thin")
        for k in ("shell", "liner", "pads", "cell"):
            g.part[k].hide_render = True
        g.place((0, 0, 0), (0, 0, 90))
        look((-1.9, -6.6, 3.0), (0, -0.6, 0.02), 96, 11)
        return -0.27
    if view == "cradle":
        ring("thin").place((0, 0, 0), (0, 0, 0))
        g = Group("cradle", {"cradle": ("cradle", "cradle"), "pins": ("pins", "pins")})
        g.place()
        look((-7.0, -10.6, 7.1), (0, 0, -0.42), 84)
        return -H - 0.9
    if view == "sizes":
        x = -(sum(2.55 + 0.1626 / 2 * i for i in range(8)) - 2.55) / 2
        for i, us in enumerate(range(6, 14)):
            r = (16.51 + 0.8128 * i) / 20 + 0.228
            g = Group(f"size{us}", {"shell": (f"size{us:02d}_shell", "shell"), "liner": (f"size{us:02d}_liner", "liner")})
            g.place((x, 0, r - R1), (90, 128, 24))
            x += 2.55 + 0.1626 / 2 * i
        look((-4.5, -40, 10), (0, 0, 0.1), 62)
        scene.render.resolution_y = width * 5 // 16
        return -R1
    if view == "finishes":
        for x, metal in ((-2.75, "shell"), (0, "black"), (2.75, "warm")):
            ring("thin", metal=metal).place((x, 0, 0), (90, 128, 30))
        look((-2.6, -21, 5.6), (0.05, 0, 0), 84)
        scene.render.resolution_y = width * 7 // 16
        return -R1
    if view == "colours":       # what the lamp does by day and at night
        ring("thin").place((-1.45, 0, 0), (0, 0, 270))
        ring("thin", lamp="red").place((1.45, 0, 0), (0, 0, 270))
        look((0, -8.6, 7.4), (0, 0.18, 0), 74, 11)
        scene.render.resolution_y = width // 2
        return -H
    if view == "turn":
        turning.ring = ring("thin")
        look((0, -11.2, 3.3), (0, 0, -0.05), 88)
        return -R1
    raise SystemExit("unknown view " + view)


def turning(k):
    turning.ring.root.rotation_euler = (Matrix.Rotation(math.radians(34 + 360 * k), 4, "Z") @ Euler((math.radians(90), math.radians(128), 0)).to_matrix().to_4x4()).to_euler()


def opening(k):
    for name, o in opening.ring.part.items():
        o.location = (0, 0, GAP[name] * k)


def exploded():
    clear()
    scene.render.resolution_x, scene.render.resolution_y = width, width * 5 // 8
    opening.ring = ring("thin")
    opening.ring.root.rotation_euler = Euler((0, math.radians(90), 0)).to_matrix().to_4x4().to_euler()
    opening.ring.root.rotation_euler = (Matrix.Rotation(math.radians(90), 4, "Y") @ Matrix.Rotation(math.radians(130), 4, "Z")).to_euler()
    look((-7.4, -10.6, 4.6), (0.05, 0, -0.12), 72)
    return -R1 - 0.05


def shoot(path):
    scene.render.filepath = os.path.join(OUT, path)
    bpy.ops.render.render(write_still=True)
    print("DONE", path, flush=True)


for view in views:
    for theme in themes:
        if view in ("anim", "exploded"):
            studio(theme, exploded())
            area((-10, -12, 5), (0, 0, 0), 8, 900 if theme == "dark" else 350)
            if view == "exploded":
                opening(1)
                shoot(f"exploded-{theme}.png")
                continue
            frames = 48
            for i in range(frames):
                t = i / (frames - 1)
                opening(t * t * (3 - 2 * t))
                shoot(f"anim_{theme}_{i:03d}.png")
        else:
            studio(theme, set_up(view))
            if view == "turn":
                for i in range(48):
                    turning(i / 48)
                    shoot(f"turn_{theme}_{i:03d}.png")
                continue
            shoot(f"{view}-{theme}.png")
