# Builds the bike park's vegetation meshes (low-poly, vertex coloured, our own) and exports one FBX each.
# Run headless:  blender -b --factory-startup --python park_veg_blender.py -- <fbx folder>
#
# Meshes (metres, origin at the base, +Z up):
#   SM_Veg_GumRed     tall pale-trunked gum with a split trunk and clumpy grey-green crown (~16 m)
#   SM_Veg_GumString  straighter dark stringybark with a narrower crown (~13 m)
#   SM_Veg_Mallee     multi-stemmed small eucalypt (~5 m)
#   SM_Veg_Wattle     round wattle shrub with yellow flower clusters (~2.5 m)
#   SM_Veg_Tussock    spiky grass tussock (~0.6 m)
#   SM_Veg_Fern       ground fern with arching fronds (~0.9 m), for the gullies
#   SM_Veg_Flowers    low clump of small yellow and purple wildflowers (~0.3 m)
#   SM_Veg_Branch     fallen forked branch (~3 m long)
#   SM_Veg_Stump      cut stump (~0.5 m)
#   SM_Veg_Litter     flat scatter of bark strips and leaves (~2 m across)
import math, os, random, sys
import bmesh
import bpy
from mathutils import Matrix, Vector, noise

args = sys.argv[sys.argv.index("--") + 1:]
OUT = args[0]
os.makedirs(OUT, exist_ok=True)

BARK_PALE = (0.78, 0.74, 0.66)
BARK_GREY = (0.58, 0.56, 0.50)
BARK_DARK = (0.34, 0.25, 0.18)
BARK_RED = (0.55, 0.36, 0.25)
LEAF_GUM = (0.33, 0.38, 0.26)  # eucalyptus: grey-green
LEAF_GUM_DARK = (0.22, 0.27, 0.18)
LEAF_WATTLE = (0.24, 0.33, 0.15)
WATTLE_FLOWER = (0.95, 0.78, 0.10)
GRASS = (0.70, 0.62, 0.36)
GRASS_GREEN = (0.42, 0.50, 0.22)
FERN = (0.16, 0.42, 0.10)
FLOWER_Y = (0.98, 0.84, 0.15)
FLOWER_P = (0.55, 0.30, 0.70)
WOOD_CUT = (0.70, 0.52, 0.34)
LITTER = (0.45, 0.34, 0.22)


class Builder:
    """Collects triangles with a colour per face corner into one bmesh."""

    def __init__(self):
        self.bm = bmesh.new()
        self.face_cols = []  # one colour per face, in the order the faces were made

    def face(self, pts, c):
        vs = [self.bm.verts.new(p) for p in pts]
        f = self.bm.faces.new(vs)
        self.face_cols.append(c[:3])
        return f

    def tube(self, a, b, r0, r1, c, sides=7, wobble=0.0, seed=0, c2=None):
        """Tapered tube from a to b, closed at the top."""
        a, b = Vector(a), Vector(b)
        axis = (b - a)
        L = axis.length
        z = axis.normalized()
        x = z.orthogonal().normalized()
        y = z.cross(x)
        rings = max(2, int(L / 0.8) + 1)
        ring_pts = []
        for i in range(rings):
            t = i / (rings - 1)
            r = r0 + (r1 - r0) * t
            ctr = a + axis * t
            if wobble:
                ctr = ctr + (x * noise.noise(Vector((seed, t * 3, 0))) + y * noise.noise(Vector((t * 3, seed, 1)))) * wobble
            ring = []
            for k in range(sides):
                ang = 2 * math.pi * k / sides
                rr = r * (1 + 0.08 * noise.noise(Vector((seed + k, t * 4, 2))))
                ring.append(ctr + (x * math.cos(ang) + y * math.sin(ang)) * rr)
            ring_pts.append(ring)
        for i in range(rings - 1):
            for k in range(sides):
                k2 = (k + 1) % sides
                cc = c
                if c2 is not None:
                    # Mottled bark: blend towards the second colour in soft patches.
                    m = max(0.0, min(1.0, 0.5 + 0.9 * noise.noise(Vector((k * 0.7, i * 0.5, seed * 1.3)))))
                    cc = tuple(c[j] * (1 - m) + c2[j] * m for j in range(3))
                self.face([ring_pts[i][k], ring_pts[i][k2], ring_pts[i + 1][k2], ring_pts[i + 1][k]], cc)
        self.face(list(ring_pts[-1]), c)

    def blob(self, ctr, rx, ry, rz, c, c_dark=None, subdiv=1, seed=0, lumpy=0.25):
        """Lumpy ellipsoid (a clump of leaves)."""
        tmp = bmesh.new()
        bmesh.ops.create_icosphere(tmp, subdivisions=subdiv, radius=1.0)
        ctr = Vector(ctr)
        vmap = {}
        for v in tmp.verts:
            n = v.co.normalized()
            d = 1 + lumpy * noise.noise(n * 2.3 + Vector((seed, seed * 0.7, 0)))
            vmap[v] = ctr + Vector((n.x * rx * d, n.y * ry * d, n.z * rz * d))
        for f in tmp.faces:
            pts = [vmap[v] for v in f.verts]
            low = sum(p.z for p in pts) / len(pts) < ctr.z
            self.face(pts, c_dark if (c_dark and low) else c)
        tmp.free()

    def blade(self, base, direction, length, width, c, bend=0.3):
        """A curved two-segment leaf blade (double sided via the material)."""
        base = Vector(base)
        d = Vector(direction).normalized()
        side = d.cross(Vector((0, 0, 1)))
        if side.length < 1e-3:
            side = Vector((1, 0, 0))
        side.normalize()
        mid = base + d * length * 0.55 + Vector((0, 0, -bend * length * 0.15))
        tip = base + d * length + Vector((0, 0, -bend * length * 0.5))
        self.face([base - side * width, base + side * width, mid + side * width * 0.7, mid - side * width * 0.7], c)
        self.face([mid - side * width * 0.7, mid + side * width * 0.7, tip], c)

    def export(self, name, trunk=None):
        """trunk = (radius, height): adds a simple collision box round the trunk (UCX_), so riders hit trunks
        but ride under the leaves."""
        me = bpy.data.meshes.new(name)
        # Point every face outwards so the sun lights the sunny side (the parts are built in mixed order).
        bmesh.ops.recalc_face_normals(self.bm, faces=self.bm.faces[:])
        self.bm.to_mesh(me)
        self.bm.free()
        # Vertex colours: the palette is written as the colour you see; bring it down to linear (gamma about
        # 1.6). The FBX export (colors_type LINEAR) writes these values as they are, and Unreal reads them as
        # linear colour. The export writes the active colour attribute, so make it active.
        import numpy as np
        fc = np.clip(np.asarray(self.face_cols, np.float32), 0, 1) ** 1.6
        per_loop = np.repeat(fc, [p.loop_total for p in me.polygons], axis=0)
        ca = me.color_attributes.new("Col", 'BYTE_COLOR', 'CORNER')
        ca.data.foreach_set("color", np.concatenate([per_loop, np.ones((len(per_loop), 1), np.float32)], 1).ravel())
        me.color_attributes.active_color = ca
        me.color_attributes.render_color_index = 0
        # Unreal reads the vertex colours from these files as black, so the colour also goes in UV channels
        # 1 (red, green) and 2 (blue), after an empty channel 0. Unreal flips V on import (1 - v).
        me.uv_layers.new(name="UVMap")
        rg = me.uv_layers.new(name="ColRG")
        rg.data.foreach_set("uv", np.stack([per_loop[:, 0], 1.0 - per_loop[:, 1]], 1).astype(np.float32).ravel())
        bl = me.uv_layers.new(name="ColB")
        bl.data.foreach_set("uv", np.stack([per_loop[:, 2], np.ones(len(per_loop))], 1).astype(np.float32).ravel())
        ob = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(ob)
        for o in bpy.context.scene.objects:
            o.select_set(False)
        ob.select_set(True)
        if trunk:
            cb = bmesh.new()
            bmesh.ops.create_cone(cb, cap_ends=True, segments=8, radius1=trunk[0], radius2=trunk[0] * 0.8, depth=trunk[1])
            bmesh.ops.translate(cb, verts=cb.verts, vec=(0, 0, trunk[1] * 0.5))
            cm = bpy.data.meshes.new("UCX_" + name + "_00")
            cb.to_mesh(cm)
            cb.free()
            co = bpy.data.objects.new("UCX_" + name + "_00", cm)
            bpy.context.scene.collection.objects.link(co)
            co.select_set(True)
        bpy.context.view_layer.objects.active = ob
        bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + ".fbx"), use_selection=True, object_types={'MESH'},
                                 apply_unit_scale=True, apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE',
                                 add_leaf_bones=False, bake_anim=False, axis_forward='-Z', axis_up='Y',
                                 colors_type='LINEAR')
        print("VEG", name, len(me.polygons), "faces")


for o in list(bpy.data.objects):
    bpy.data.objects.remove(o)


def gum(name, height, bark, bark2, crown_w, split, seed):
    random.seed(seed)
    b = Builder()
    split_h = height * split
    b.tube((0, 0, 0), (0.15, 0.05, split_h), 0.45 * height / 16, 0.32 * height / 16, bark, sides=9, wobble=0.2, seed=seed, c2=bark2)
    # flared base
    b.tube((0, 0, -0.3), (0, 0, 0.6), 0.65 * height / 16, 0.45 * height / 16, bark2, sides=9, seed=seed + 1)
    tops = []
    n = 3
    for i in range(n):
        ang = 2 * math.pi * i / n + random.uniform(-0.4, 0.4)
        lean = random.uniform(0.25, 0.45)
        top = Vector((math.cos(ang) * crown_w * lean, math.sin(ang) * crown_w * lean, height * random.uniform(0.78, 0.92)))
        b.tube((0.15, 0.05, split_h - 0.3), top, 0.26 * height / 16, 0.09 * height / 16, bark, sides=7, wobble=0.4, seed=seed + 10 + i)
        tops.append(top)
        # side limbs
        for j in range(2):
            t = random.uniform(0.4, 0.8)
            p = Vector((0.15, 0.05, split_h)).lerp(top, t)
            a2 = ang + random.uniform(-1.2, 1.2)
            end = p + Vector((math.cos(a2) * crown_w * 0.35, math.sin(a2) * crown_w * 0.35, height * 0.12))
            b.tube(p, end, 0.09 * height / 16, 0.04 * height / 16, bark, sides=5, seed=seed + 20 + i * 3 + j)
            tops.append(end)
    # clumpy crown: separate leaf clumps with gaps (gums have open, clumped crowns)
    for k, t in enumerate(tops):
        for m in range(3):
            off = Vector((random.uniform(-1, 1), random.uniform(-1, 1), random.uniform(-0.3, 0.6))) * crown_w * 0.18
            s = crown_w * random.uniform(0.16, 0.26)
            b.blob(t + off, s, s, s * 0.6, LEAF_GUM, LEAF_GUM_DARK, seed=seed + k * 5 + m)
    b.export(name, trunk=(0.42 * height / 16, split_h))


gum("SM_Veg_GumRed", 16.0, BARK_PALE, BARK_GREY, 11.0, 0.42, 3)
gum("SM_Veg_GumString", 13.0, BARK_DARK, BARK_RED, 7.0, 0.62, 7)

# Mallee: several thin stems from one base.
random.seed(11)
b = Builder()
for i in range(5):
    ang = 2 * math.pi * i / 5 + random.uniform(-0.3, 0.3)
    top = Vector((math.cos(ang) * 1.3, math.sin(ang) * 1.3, random.uniform(3.8, 4.8)))
    b.tube((math.cos(ang) * 0.15, math.sin(ang) * 0.15, 0), top, 0.09, 0.04, BARK_RED if i % 2 else BARK_GREY, sides=5, wobble=0.25, seed=i)
    b.blob(top + Vector((0, 0, 0.3)), 1.0, 1.0, 0.6, LEAF_GUM, LEAF_GUM_DARK, seed=i)
b.export("SM_Veg_Mallee", trunk=(0.3, 2.5))

# Wattle: round shrub, green with yellow flower clusters.
random.seed(5)
b = Builder()
b.tube((0, 0, 0), (0, 0, 0.8), 0.07, 0.05, BARK_DARK, sides=5)
for i in range(7):
    p = Vector((random.uniform(-0.7, 0.7), random.uniform(-0.7, 0.7), random.uniform(1.0, 2.0)))
    b.blob(p, 0.75, 0.75, 0.6, LEAF_WATTLE, LEAF_GUM_DARK, seed=i)
for i in range(22):
    ang = random.uniform(0, 2 * math.pi)
    z = random.uniform(0.9, 2.3)
    r = 1.05 - abs(z - 1.6) * 0.4
    b.blob((math.cos(ang) * r, math.sin(ang) * r, z), 0.18, 0.18, 0.14, WATTLE_FLOWER, subdiv=1, seed=40 + i, lumpy=0.1)
b.export("SM_Veg_Wattle")

# Tussock grass: a fan of arching blades.
random.seed(2)
b = Builder()
for i in range(26):
    ang = random.uniform(0, 2 * math.pi)
    up = random.uniform(0.5, 0.95)
    d = (math.cos(ang) * (1 - up), math.sin(ang) * (1 - up), up)
    b.blade((math.cos(ang) * 0.05, math.sin(ang) * 0.05, 0), d, random.uniform(0.45, 0.7), 0.025,
            GRASS if i % 3 else GRASS_GREEN, bend=0.5)
b.export("SM_Veg_Tussock")

# Fern: arching fronds with leaflets.
random.seed(8)
b = Builder()
for i in range(9):
    ang = 2 * math.pi * i / 9 + random.uniform(-0.2, 0.2)
    d = Vector((math.cos(ang) * 0.75, math.sin(ang) * 0.75, 0.65)).normalized()
    b.blade((0, 0, 0), d, 1.0, 0.03, FERN, bend=0.9)
    for j in range(6):
        t = 0.2 + j * 0.13
        p = Vector((0, 0, 0)) + d * t + Vector((0, 0, -0.9 * t * t * 0.4))
        side = d.cross(Vector((0, 0, 1))).normalized()
        for sgn in (-1, 1):
            b.blade(p, side * sgn + d * 0.4, 0.22 * (1.1 - t), 0.03, FERN, bend=0.4)
b.export("SM_Veg_Fern")

# Wildflowers: thin stems with yellow and purple heads.
random.seed(4)
b = Builder()
for i in range(14):
    x, y = random.uniform(-0.25, 0.25), random.uniform(-0.25, 0.25)
    h = random.uniform(0.18, 0.35)
    b.blade((x, y, 0), (0.05, 0, 1), h, 0.008, GRASS_GREEN, bend=0.05)
    b.blob((x + 0.01, y, h), 0.035, 0.035, 0.025, FLOWER_Y if i % 3 else FLOWER_P, subdiv=1, seed=i, lumpy=0.05)
b.export("SM_Veg_Flowers")

# Fallen branch with a fork.
b = Builder()
b.tube((-1.5, 0, 0.12), (1.4, 0.2, 0.08), 0.12, 0.05, BARK_GREY, sides=6, wobble=0.1, seed=1, c2=BARK_PALE)
b.tube((0.2, 0.05, 0.1), (1.3, -0.9, 0.06), 0.06, 0.03, BARK_GREY, sides=5, seed=2)
b.export("SM_Veg_Branch")

# Stump with a cut top.
b = Builder()
b.tube((0, 0, -0.1), (0, 0, 0.5), 0.32, 0.28, BARK_DARK, sides=9, seed=3, c2=BARK_RED)
b.export("SM_Veg_Stump", trunk=(0.3, 0.5))
# recolour the stump top (the last face) as cut wood
# (kept simple: the closing face colour comes from the tube colour; good enough for greybox)

# Leaf litter: flat strips of bark and leaves lying on the ground.
random.seed(9)
b = Builder()
for i in range(40):
    x, y = random.uniform(-1, 1), random.uniform(-1, 1)
    ang = random.uniform(0, math.pi)
    L = random.uniform(0.1, 0.45)
    w = random.uniform(0.02, 0.06)
    dx, dy = math.cos(ang) * L, math.sin(ang) * L
    sx, sy = -math.sin(ang) * w, math.cos(ang) * w
    z = 0.01 + i * 0.0005
    b.face([(x - dx + sx, y - dy + sy, z), (x - dx - sx, y - dy - sy, z), (x + dx - sx, y + dy - sy, z), (x + dx + sx, y + dy + sy, z)],
           LITTER if i % 3 else BARK_PALE)
b.export("SM_Veg_Litter")
print("VEG done")
