# Builds the bike park's meshes from park_design.py's output and exports them as FBX for Unreal.
# Run headless:  blender -b --factory-startup --python park_build_blender.py -- <design folder> <fbx folder>
# Ground: 80 m x 80 m tiles at 0.5 m. Trails: ribbons every 0.25 m, cut into ~150 m pieces. Rocks: 6 shapes.
# Vertex colours carry what the material needs: ground R = slope, G = trail wear, B = rock; trail R = surface
# type / 8, G = roughness, B = distance from the centre line.
import bpy, bmesh, json, math, os, sys
import numpy as np

args = sys.argv[sys.argv.index("--") + 1:]
SRC, OUT = args[0], args[1]
os.makedirs(OUT, exist_ok=True)

H = np.load(os.path.join(SRC, "terrain.npy")).astype(np.float64)
DIST = np.load(os.path.join(SRC, "trail_dist.npy")).astype(np.float64)
NAT = np.load(os.path.join(SRC, "natural.npy")).astype(np.float64)
meta = json.load(open(os.path.join(SRC, "trails.json")))
CELL, X0, Y0 = meta["cell"], meta["x0"], meta["y0"]
rng = np.random.default_rng(7)

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'


def export(obj, name):
    for o in bpy.data.objects:
        if o is not None and o.name in bpy.context.view_layer.objects:
            o.select_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + ".fbx"), use_selection=True, object_types={'MESH'},
                             apply_unit_scale=True, apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE',
                             add_leaf_bones=False, bake_anim=False, axis_forward='-Z', axis_up='Y',
                             colors_type='LINEAR')
    me = obj.data
    bpy.data.objects.remove(obj)
    bpy.data.meshes.remove(me)


def add_colour_uvs(me, per_loop):
    """Also stores each corner's colour in UV channels 1 (red, green) and 2 (blue): Unreal's FBX import reads
    the vertex colours from these files as black, but always reads UVs. Unreal flips V on import (1 - v)."""
    import numpy as np
    if not len(me.uv_layers):
        me.uv_layers.new(name="UVMap")
    rg = me.uv_layers.new(name="ColRG")
    rg.data.foreach_set("uv", np.stack([per_loop[:, 0], 1.0 - per_loop[:, 1]], 1).astype(np.float32).ravel())
    b = me.uv_layers.new(name="ColB")
    b.data.foreach_set("uv", np.stack([per_loop[:, 2], np.ones(len(per_loop))], 1).astype(np.float32).ravel())


def make_mesh(name, verts, faces, cols=None, uvs=None, origin=(0, 0, 0)):
    me = bpy.data.meshes.new(name)
    v = np.asarray(verts, dtype=np.float64) - np.asarray(origin)
    me.vertices.add(len(v))
    me.vertices.foreach_set("co", v.astype(np.float32).ravel())
    f = np.asarray(faces, dtype=np.int32)
    nl = len(f)
    me.loops.add(nl * f.shape[1])
    me.polygons.add(nl)
    me.loops.foreach_set("vertex_index", f.ravel())
    me.polygons.foreach_set("loop_start", np.arange(0, nl * f.shape[1], f.shape[1], dtype=np.int32))
    me.polygons.foreach_set("loop_total", np.full(nl, f.shape[1], dtype=np.int32))
    me.update(calc_edges=True)
    li = f.ravel()
    if cols is not None:
        ca = me.color_attributes.new("Col", 'BYTE_COLOR', 'CORNER')
        c = np.asarray(cols, dtype=np.float32)
        c4 = np.concatenate([c, np.ones((len(c), 1), np.float32)], 1)
        ca.data.foreach_set("color", c4[li].ravel())
    if uvs is not None:
        uv = me.uv_layers.new(name="UVMap")
        uv.data.foreach_set("uv", np.asarray(uvs, dtype=np.float32)[li].ravel())
    if cols is not None:
        add_colour_uvs(me, np.asarray(cols, dtype=np.float32)[li])
    me.polygons.foreach_set("use_smooth", np.ones(nl, dtype=bool))
    me.validate()
    ob = bpy.data.objects.new(name, me)
    ob.location = origin
    scene.collection.objects.link(ob)
    return ob


# ---------------------------------------------------------------- ground tiles
gy_, gx_ = np.gradient(H, CELL)
slope = np.hypot(gx_, gy_)
wear = np.clip(1.0 - DIST / 2.5, 0.0, 1.0)  # worn ground right beside trails
rock = np.clip((NAT - H) * 0 + (slope - 0.55) / 0.5, 0.0, 1.0)
TILE = 160
rows, cols = H.shape
manifest = dict(ground=[], trails=[], rocks=[])
for ty in range(0, rows - 1, TILE):
    for tx in range(0, cols - 1, TILE):
        r1, c1 = min(ty + TILE, rows - 1), min(tx + TILE, cols - 1)
        sub = H[ty:r1 + 1, tx:c1 + 1]
        h, w = sub.shape
        jj, ii = np.mgrid[ty:r1 + 1, tx:c1 + 1]
        X = X0 + ii * CELL
        Y = Y0 + jj * CELL
        verts = np.stack([X.ravel(), Y.ravel(), sub.ravel()], 1)
        idx = np.arange(h * w).reshape(h, w)
        a, b, c, d = idx[:-1, :-1].ravel(), idx[:-1, 1:].ravel(), idx[1:, 1:].ravel(), idx[1:, :-1].ravel()
        faces = np.stack([a, b, c, d], 1)
        colv = np.stack([np.clip(slope[ty:r1 + 1, tx:c1 + 1] / 1.2, 0, 1).ravel(), wear[ty:r1 + 1, tx:c1 + 1].ravel(),
                         rock[ty:r1 + 1, tx:c1 + 1].ravel()], 1)
        uvs = np.stack([X.ravel() / 4.0, Y.ravel() / 4.0], 1)
        name = f"SM_Park_Ground_{ty // TILE:02d}_{tx // TILE:02d}"
        ox, oy = float(X.mean()), float(Y.mean())
        ob = make_mesh(name, verts, faces, colv, uvs, origin=(ox, oy, 0.0))
        manifest["ground"].append(dict(name=name, x=ox, y=oy, z=0.0))
        export(ob, name)

# ---------------------------------------------------------------- trail ribbons
CHUNK = 600  # samples (150 m)


def ground_z(px, py):
    """The ground mesh's height at a point (bilinear between its 0.5 m grid points)."""
    fx, fy = (px - X0) / CELL, (py - Y0) / CELL
    ix = min(max(int(math.floor(fx)), 0), H.shape[1] - 2)
    iy = min(max(int(math.floor(fy)), 0), H.shape[0] - 2)
    tx, ty = fx - ix, fy - iy
    return (H[iy, ix] * (1 - tx) * (1 - ty) + H[iy, ix + 1] * tx * (1 - ty) + H[iy + 1, ix] * (1 - tx) * ty
            + H[iy + 1, ix + 1] * tx * ty)


# Bridge decks stand clear of the ground; everywhere else the ribbon's outer edge tucks into it.
_props = json.load(open(os.path.join(SRC, "props.json")))
BRIDGES = [(b["trail"], b["s0"], b["s1"]) for b in _props.get("bridges", [])]
for key, t in meta["trails"].items():
    x, y, z = np.array(t["x"]), np.array(t["y"]), np.array(t["z"])
    bank, wid = np.radians(np.array(t["bank"])), np.array(t["w"])
    surf, rough = np.array(t["surf"]), np.array(t["rough"])
    s = np.array(t["s"])
    dx, dy = np.gradient(x), np.gradient(y)
    hd = np.arctan2(dy, dx)
    lx, ly = -np.sin(hd), np.cos(hd)
    n = len(x)
    # Lateral stations (fractions of half-width, plus shoulders in metres).
    for c0 in range(0, n - 1, CHUNK):
        c1 = min(c0 + CHUNK, n - 1)
        verts, colv, uvs, faces = [], [], [], []
        NL = 13
        for i in range(c0, c1 + 1):
            hw = wid[i] * 0.5
            lats = [-(hw + 0.7), -(hw + 0.3)] + list(np.linspace(-hw, hw, NL - 4)) + [hw + 0.3, hw + 0.7]
            tb = math.tan(bank[i])
            for li, lat in enumerate(lats):
                cl = max(-hw, min(hw, lat))
                zz = z[i] - cl * tb
                if li in (0, NL - 1):
                    zz -= 0.35
                    # Where the ground falls away beside the trail (built-up fills, berms, jump lips) the edge reaches
                    # down below the ground, so the trail never hangs in the air with a gap under it.
                    if not any(k == key and s0 <= s[i] <= s1 for k, s0, s1 in BRIDGES):
                        zz = min(zz, ground_z(x[i] + lx[i] * lat, y[i] + ly[i] * lat) - 0.15)
                elif li in (1, NL - 2):
                    zz -= 0.05
                else:
                    if rough[i] > 0:
                        zz += rough[i] * (rng.random() - 0.5) * 2.0 * (1.0 - (abs(lat) / max(hw, 0.1)) ** 4 * 0.5)
                    # A slightly worn centre groove.
                    zz -= 0.015 * (1.0 - (lat / max(hw, 0.1)) ** 2)
                verts.append((x[i] + lx[i] * lat, y[i] + ly[i] * lat, zz))
                colv.append((surf[i] / 8.0 + 0.03, min(1.0, rough[i] * 8.0), min(1.0, abs(lat) / max(hw, 0.1))))
                uvs.append((lat / 1.5, s[i] / 1.5))
        rowsN = c1 - c0 + 1
        for r in range(rowsN - 1):
            for q in range(NL - 1):
                a = r * NL + q
                # Wound so the faces look up (lateral stations run from right to left): a face seen from below is
                # invisible in Unreal and lets the bike fall through.
                faces.append((a, a + NL, a + NL + 1, a + 1))
        verts = np.array(verts)
        org = verts.mean(0)
        org[2] = 0.0
        name = f"SM_Park_Trail_{key}_{c0 // CHUNK:02d}"
        ob = make_mesh(name, verts, faces, colv, uvs, origin=tuple(org))
        manifest["trails"].append(dict(name=name, trail=key, x=float(org[0]), y=float(org[1]), z=0.0))
        export(ob, name)

# ---------------------------------------------------------------- rock shapes (1 m across)
for v in range(6):
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=3, radius=0.5)
    r2 = np.random.default_rng(100 + v)
    sq = r2.uniform([0.8, 0.7, 0.45], [1.25, 1.1, 0.75])
    freqs = r2.uniform(1.5, 3.5, size=(4, 3))
    phases = r2.uniform(0, 6.28, size=(4, 3))
    for vert in bm.verts:
        p = np.array(vert.co)
        disp = 0.0
        for k in range(4):
            disp += 0.06 / (k + 1) * math.sin(freqs[k] @ p * 3.0 + phases[k].sum())
        p = p * (1.0 + disp)
        p = p * sq
        # Flatten facets a little so it reads as broken stone, not a blob.
        vert.co = p
    bmesh.ops.planar_faces(bm, faces=bm.faces, iterations=2, factor=0.6)
    me = bpy.data.meshes.new(f"SM_Park_Rock_{v}")
    bm.to_mesh(me)
    bm.free()
    for p in me.polygons:
        p.use_smooth = False
    ob = bpy.data.objects.new(me.name, me)
    scene.collection.objects.link(ob)
    manifest["rocks"].append(me.name)
    export(ob, me.name)

json.dump(manifest, open(os.path.join(OUT, "manifest.json"), "w"), indent=1)
print("PARK BUILD DONE", len(manifest["ground"]), "ground tiles,", len(manifest["trails"]), "trail pieces")
