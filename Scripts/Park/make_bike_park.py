# Builds the bike park level /Game/Maps/Park/L_BikePark from the files Scripts/Park/park_design.py and
# Scripts/Park/park_build_blender.py make (FBX meshes, trails.json, props.json, the map picture).
# Run: UnrealEditor.exe RidgeDrop.uproject -ExecCmds="py D:/Unreal/Dev/RidgeDrop/Scripts/Park/make_bike_park.py"
# It reads SourceArt/Park/ (made by Scripts/Park/build_park.ps1), replaces the park assets and the level, saves, quits.
# Units: park files are in metres with +Y north; Unreal is in cm with +Y south (P() converts).
import json, math, os, sys
import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(ROOT, "SourceArt", "Park")
FBX = os.path.join(SRC, "fbx")
MAP = "/Game/Maps/Park/L_BikePark"
GAME = "/Game/Park"
STAGE = os.environ.get("RIDGE_PARK_STAGE", "all")

assets = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

trails = json.load(open(os.path.join(SRC, "trails.json")))["trails"]
props = json.load(open(os.path.join(SRC, "props.json")))
manifest = json.load(open(os.path.join(FBX, "manifest.json")))


def log(msg):
    unreal.log("PARK " + msg)


def P(x, y, z):
    return unreal.Vector(x * 100.0, -y * 100.0, z * 100.0)


def R(yaw=0.0, pitch=0.0, roll=0.0):
    """Park yaw is anticlockwise from east; Unreal yaw is clockwise from +X, so it flips."""
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=-yaw)


# ---------------------------------------------------------------- import meshes
unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")


def import_fbx(files, dest, collision_complex=True):
    tasks = []
    for f in files:
        t = unreal.AssetImportTask()
        t.filename = f
        t.destination_path = dest
        t.automated = True
        t.replace_existing = True
        t.save = False
        o = unreal.FbxImportUI()
        o.import_mesh = True
        o.import_as_skeletal = False
        o.import_materials = False
        o.import_textures = False
        o.import_animations = False
        o.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
        sm = o.static_mesh_import_data
        sm.combine_meshes = True
        sm.auto_generate_collision = False
        sm.generate_lightmap_u_vs = False
        sm.vertex_color_import_option = unreal.VertexColorImportOption.REPLACE
        sm.import_uniform_scale = 100.0  # Blender metres -> Unreal centimetres
        t.options = o
        tasks.append(t)
    assets.import_asset_tasks(tasks)
    out = []
    for f in files:
        name = os.path.splitext(os.path.basename(f))[0]
        m = unreal.load_asset(dest + "/" + name)
        if m is None:
            unreal.log_error("PARK could not import " + f)
            continue
        if collision_complex:
            bs = m.get_editor_property("body_setup")
            bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        out.append(m)
    return out


ground_meshes = import_fbx([os.path.join(FBX, g["name"] + ".fbx") for g in manifest["ground"]], GAME + "/Ground")
trail_meshes = import_fbx([os.path.join(FBX, g["name"] + ".fbx") for g in manifest["trails"]], GAME + "/Trails")
rock_meshes = import_fbx([os.path.join(FBX, n + ".fbx") for n in manifest["rocks"]], GAME + "/Rocks", collision_complex=False)
for m in rock_meshes:
    # Rocks get a simple convex hull so the bike bumps off them.
    unreal.EditorStaticMeshLibrary.remove_collisions(m)
    unreal.EditorStaticMeshLibrary.add_simple_collisions(m, unreal.ScriptingCollisionShapeType.NDOP26)
log("imported %d ground, %d trail, %d rock meshes" % (len(ground_meshes), len(trail_meshes), len(rock_meshes)))

# The trail map picture for the big board at the trailhead.
tex_task = unreal.AssetImportTask()
tex_task.filename = os.path.join(SRC, "trail_map_board.png")
tex_task.destination_path = GAME + "/Textures"
tex_task.automated = True
tex_task.replace_existing = True
# Only import it once: re-importing over an existing picture can stop the editor with a question.
if not unreal.EditorAssetLibrary.does_asset_exist(GAME + "/Textures/trail_map_board"):
    assets.import_asset_tasks([tex_task])
map_tex = unreal.load_asset(GAME + "/Textures/trail_map_board")

# ---------------------------------------------------------------- materials


def new_material(name):
    path = GAME + "/Materials/" + name
    if eal.does_asset_exist(path):
        # Re-use the old material and clear it: deleting it while the old level still uses it asks a question.
        m = unreal.load_asset(path)
        mel.delete_all_material_expressions(m)
        return m
    return assets.create_asset(name, GAME + "/Materials", unreal.Material, unreal.MaterialFactoryNew())


def const3(m, c, x, y):
    n = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, x, y)
    n.set_editor_property("constant", unreal.LinearColor(c[0], c[1], c[2], 1.0))
    return n


def const1(m, v, x, y):
    n = mel.create_material_expression(m, unreal.MaterialExpressionConstant, x, y)
    n.set_editor_property("r", v)
    return n


def op(m, cls, a, b, x, y, oa="", ob=""):
    n = mel.create_material_expression(m, cls, x, y)
    mel.connect_material_expressions(a, oa, n, "A")
    if b is not None:
        mel.connect_material_expressions(b, ob, n, "B")
    return n


def lerp(m, a, b, alpha, x, y, oalpha=""):
    n = mel.create_material_expression(m, unreal.MaterialExpressionLinearInterpolate, x, y)
    mel.connect_material_expressions(a, "", n, "A")
    mel.connect_material_expressions(b, "", n, "B")
    mel.connect_material_expressions(alpha, oalpha, n, "Alpha")
    return n


def vcol(m, x, y):
    """The colour the Blender scripts painted on each corner, read from UV channels 1 (red, green) and 2 (blue).
    Returns (rgb, r, g, b) nodes."""
    t1 = mel.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, x - 300, y)
    t1.set_editor_property("coordinate_index", 1)
    t2 = mel.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, x - 300, y + 100)
    t2.set_editor_property("coordinate_index", 2)
    chans = []
    for src, (cr, cg) in ((t1, (True, False)), (t1, (False, True)), (t2, (True, False))):
        k = mel.create_material_expression(m, unreal.MaterialExpressionComponentMask, x - 150, y + 60 * len(chans))
        k.set_editor_property("r", cr)
        k.set_editor_property("g", cg)
        k.set_editor_property("b", False)
        k.set_editor_property("a", False)
        mel.connect_material_expressions(src, "", k, "")
        chans.append(k)
    rg = mel.create_material_expression(m, unreal.MaterialExpressionAppendVector, x, y)
    mel.connect_material_expressions(t1, "", rg, "A")
    mel.connect_material_expressions(chans[2], "", rg, "B")
    return rg, chans[0], chans[1], chans[2]


def world_noise(m, scale, x, y):
    wp = mel.create_material_expression(m, unreal.MaterialExpressionWorldPosition, x - 400, y)
    n = mel.create_material_expression(m, unreal.MaterialExpressionNoise, x, y)
    n.set_editor_property("scale", scale)
    n.set_editor_property("output_min", 0.0)
    n.set_editor_property("output_max", 1.0)
    n.set_editor_property("levels", 3)
    mel.connect_material_expressions(wp, "", n, "Position")
    return n


def simple_material(name, colour, rough=0.85, metal=0.0, emissive=None):
    m = new_material(name)
    c = const3(m, colour, -300, 0)
    mel.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(const1(m, rough, -300, 150), "", unreal.MaterialProperty.MP_ROUGHNESS)
    if metal:
        mel.connect_material_property(const1(m, metal, -300, 250), "", unreal.MaterialProperty.MP_METALLIC)
    if emissive is not None:
        e = const3(m, emissive, -300, 350)
        mel.connect_material_property(e, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    return m


# Ground: dry native grass, greener patches, worn dirt beside the trails, grey rock on steep ground.
mg = new_material("M_Park_Ground")
vc, vc_r, vc_g, vc_b = vcol(mg, -1400, 0)
dry = const3(mg, (0.36, 0.27, 0.12), -1100, -300)
green = const3(mg, (0.16, 0.19, 0.07), -1100, -200)
patch = world_noise(mg, 0.004, -1100, -100)
grass = lerp(mg, dry, green, patch, -800, -250)
fine = world_noise(mg, 0.06, -1100, 100)
grass2 = op(mg, unreal.MaterialExpressionMultiply, grass,
            op(mg, unreal.MaterialExpressionAdd, const1(mg, 0.8, -900, 150), op(mg, unreal.MaterialExpressionMultiply, fine, const1(mg, 0.4, -1000, 200), -900, 100), -800, 100), -600, -100)
dirt = const3(mg, (0.30, 0.17, 0.09), -800, 300)
worn = lerp(mg, grass2, dirt, vc_g, -500, 0)
rockc = const3(mg, (0.30, 0.28, 0.25), -500, 300)
steep = op(mg, unreal.MaterialExpressionAdd, op(mg, unreal.MaterialExpressionMultiply, vc_r,
           const1(mg, 1.6, -800, 450), -650, 450), vc_b, -500, 450)
steep_s = mel.create_material_expression(mg, unreal.MaterialExpressionSaturate, -350, 450)
mel.connect_material_expressions(steep, "", steep_s, "")
steep_c = op(mg, unreal.MaterialExpressionSubtract, steep_s, const1(mg, 0.35, -350, 550), -250, 450)
steep_cs = mel.create_material_expression(mg, unreal.MaterialExpressionSaturate, -150, 450)
mel.connect_material_expressions(steep_c, "", steep_cs, "")
base = lerp(mg, worn, rockc, steep_cs, -100, 100)
mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(const1(mg, 0.92, -100, 300), "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.recompile_material(mg)

# Trails: colour by surface type (R * 8 = type), dusty centre line, rougher bits darker.
SURF = [(0.33, 0.19, 0.10),   # dirt
        (0.42, 0.38, 0.32),   # gravel
        (0.36, 0.34, 0.31),   # rock
        (0.26, 0.16, 0.09),   # roots (dark soil)
        (0.40, 0.28, 0.17),   # wood
        (0.47, 0.37, 0.25),   # loose gravel
        (0.40, 0.25, 0.13)]   # hardpack
mt = new_material("M_Park_Trail")
vc, vc_r, vc_g, vc_b = vcol(mt, -1600, 0)
r8 = op(mt, unreal.MaterialExpressionMultiply, vc_r, const1(mt, 8.0, -1500, 100), -1400, 0)
acc = None
for i, c in enumerate(SURF):
    y = -600 + i * 180
    d = op(mt, unreal.MaterialExpressionSubtract, r8, const1(mt, i + 0.24, -1300, y + 60), -1200, y)
    a = mel.create_material_expression(mt, unreal.MaterialExpressionAbs, -1100, y)
    mel.connect_material_expressions(d, "", a, "")
    k = op(mt, unreal.MaterialExpressionSubtract, const1(mt, 1.0, -1000, y + 60), op(mt, unreal.MaterialExpressionMultiply, a, const1(mt, 2.5, -1050, y + 90), -1000, y), -900, y)
    ks = mel.create_material_expression(mt, unreal.MaterialExpressionSaturate, -800, y)
    mel.connect_material_expressions(k, "", ks, "")
    term = op(mt, unreal.MaterialExpressionMultiply, ks, const3(mt, c, -800, y + 80), -700, y)
    acc = term if acc is None else op(mt, unreal.MaterialExpressionAdd, acc, term, -600, y)
dust = op(mt, unreal.MaterialExpressionMultiply, acc, op(mt, unreal.MaterialExpressionAdd, const1(mt, 1.12, -700, 700),
          op(mt, unreal.MaterialExpressionMultiply, vc_b, const1(mt, -0.2, -800, 800), -700, 760), -600, 700), -400, 0)
grain = world_noise(mt, 0.5, -700, 950)
col = op(mt, unreal.MaterialExpressionMultiply, dust, op(mt, unreal.MaterialExpressionAdd, const1(mt, 0.85, -500, 1000), op(mt, unreal.MaterialExpressionMultiply, grain, const1(mt, 0.3, -600, 1050), -500, 950), -400, 950), -200, 0)
mel.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(const1(mt, 0.95, -200, 300), "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.recompile_material(mt)

M = dict(
    rock=simple_material("M_Park_Rock", (0.30, 0.28, 0.25), 0.9),
    wood=simple_material("M_Park_Wood", (0.32, 0.21, 0.12), 0.8),
    wood_light=simple_material("M_Park_WoodLight", (0.45, 0.33, 0.20), 0.8),
    bark=simple_material("M_Park_Bark", (0.22, 0.17, 0.12), 0.9),
    metal=simple_material("M_Park_Metal", (0.55, 0.56, 0.58), 0.35, 1.0),
    dark=simple_material("M_Park_Dark", (0.03, 0.03, 0.035), 0.6),
    concrete=simple_material("M_Park_Concrete", (0.45, 0.44, 0.42), 0.9),
    gravel=simple_material("M_Park_Gravel", (0.40, 0.37, 0.32), 0.95),
    tin=simple_material("M_Park_Tin", (0.38, 0.40, 0.40), 0.5, 0.8),
    cream=simple_material("M_Park_Cream", (0.70, 0.62, 0.48), 0.8),
    white=simple_material("M_Park_White", (0.85, 0.85, 0.82), 0.6),
    green=simple_material("M_Park_SignGreen", (0.02, 0.35, 0.08), 0.5),
    blue=simple_material("M_Park_SignBlue", (0.02, 0.10, 0.55), 0.5),
    black=simple_material("M_Park_SignBlack", (0.02, 0.02, 0.02), 0.5),
    orange=simple_material("M_Park_Orange", (0.85, 0.30, 0.02), 0.5),
    yellow=simple_material("M_Park_Yellow", (0.85, 0.65, 0.05), 0.5),
    rubber=simple_material("M_Park_Rubber", (0.02, 0.02, 0.02), 0.9),
)
CAR_COLOURS = [(0.6, 0.6, 0.62), (0.05, 0.05, 0.06), (0.55, 0.05, 0.03), (0.75, 0.75, 0.72), (0.05, 0.15, 0.35),
               (0.25, 0.30, 0.22)]
CAR_MATS = [simple_material("M_Park_Car%d" % i, c, 0.3, 0.6) for i, c in enumerate(CAR_COLOURS)]
GRADE_MAT = dict(green=M["green"], blue=M["blue"], black=M["black"])
# Trail map board material from the picture.
mm = new_material("M_Park_TrailMap")
ts = mel.create_material_expression(mm, unreal.MaterialExpressionTextureSample, -400, 0)
ts.set_editor_property("texture", map_tex)
mel.connect_material_property(ts, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(const1(mm, 0.7, -300, 200), "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.recompile_material(mm)
M["map"] = mm

# ---------------------------------------------------------------- level
if eal.does_asset_exist(MAP):
    # Re-use the old level and clear it out, for the same reason as the materials.
    levels.load_level(MAP)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for a in actors.get_all_level_actors():
        actors.destroy_actor(a)
else:
    levels.new_level(MAP)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
world.get_world_settings().set_editor_property("default_game_mode", unreal.load_class(None, "/Script/RidgeDrop.RidgeBikeGameMode"))

CUBE = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
CYL = unreal.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
SPHERE = unreal.load_asset("/Engine/BasicShapes/Sphere.Sphere")
CONE = unreal.load_asset("/Engine/BasicShapes/Cone.Cone")


def spawn_mesh(mesh, loc, rot, scale, mat, folder, label=None, collide=True):
    a = actors.spawn_actor_from_object(mesh, loc, rot)
    a.set_actor_scale3d(scale)
    c = a.static_mesh_component
    if mat is not None:
        c.set_material(0, mat)
    if not collide:
        # The profile is what the level saves (set_collision_enabled alone did not stick: such parts still blocked).
        c.set_collision_profile_name("NoCollision")
        c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    a.set_folder_path(folder)
    if label:
        a.set_actor_label(label)
    return a


class Builder:
    """Places parts relative to an origin (park metres) turned by a yaw (degrees, anticlockwise from east)."""

    def __init__(self, x, y, z, yaw, folder):
        self.x, self.y, self.z, self.yaw, self.folder = x, y, z, yaw, folder
        self.c, self.s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))

    def at(self, lx, ly, lz):
        return (self.x + lx * self.c - ly * self.s, self.y + lx * self.s + ly * self.c, self.z + lz)

    def box(self, lx, ly, lz, sx, sy, sz, mat, yaw=0.0, pitch=0.0, roll=0.0, collide=True):
        wx, wy, wz = self.at(lx, ly, lz)
        return spawn_mesh(CUBE, P(wx, wy, wz), R(self.yaw + yaw, pitch, roll), unreal.Vector(sx, sy, sz), mat,
                          self.folder, collide=collide)

    def cyl(self, lx, ly, lz, d, h, mat, yaw=0.0, pitch=0.0, roll=0.0, collide=True, dy=None):
        wx, wy, wz = self.at(lx, ly, lz)
        return spawn_mesh(CYL, P(wx, wy, wz), R(self.yaw + yaw, pitch, roll), unreal.Vector(d, dy or d, h), mat,
                          self.folder, collide=collide)

    def text(self, lx, ly, lz, txt, size=20.0, colour=(255, 255, 255), yaw=0.0):
        wx, wy, wz = self.at(lx, ly, lz)
        a = actors.spawn_actor_from_class(unreal.TextRenderActor, P(wx, wy, wz), R(self.yaw + yaw))
        tr = a.text_render
        tr.set_text(txt)
        tr.set_editor_property("world_size", size)
        tr.set_editor_property("text_render_color", unreal.Color(colour[2], colour[1], colour[0], 255))
        tr.set_editor_property("horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER)
        tr.set_editor_property("vertical_alignment", unreal.VerticalTextAligment.EVRTA_TEXT_CENTER)
        a.set_folder_path(self.folder)
        return a


# Sun, sky, fog: a clear South Australian summer afternoon. The sun sits in the north-west (park +Y is north;
# Unreal yaw 0 points east, so north is yaw -90 and north-west about -135), 40 degrees up.
sun = actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 50000), unreal.Rotator(roll=0, pitch=-40, yaw=45))
sun.set_actor_label("Sun")
sl = sun.light_component
sl.set_editor_property("intensity", 9.0)
sl.set_editor_property("light_color", unreal.Color(242, 250, 255, 255))
sl.set_editor_property("atmosphere_sun_light", True)
sun.set_folder_path("Park/Lighting")
sky = actors.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
sky.set_folder_path("Park/Lighting")
skl = actors.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 20000))
skl.light_component.set_editor_property("real_time_capture", True)
skl.set_folder_path("Park/Lighting")
fog = actors.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0))
fog.component.set_editor_property("fog_density", 0.004)
fog.component.set_editor_property("fog_height_falloff", 0.15)
fog.set_folder_path("Park/Lighting")
ppv = actors.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
ppv.set_editor_property("unbound", True)
ppv.set_folder_path("Park/Lighting")
# Fixed exposure, like a camera set for a sunny afternoon: auto exposure brightened the open ground to white
# whenever a lot of dark tree trunks and leaves filled the view.
pps = ppv.get_editor_property("settings")
pps.set_editor_property("override_auto_exposure_method", True)
pps.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
pps.set_editor_property("override_auto_exposure_bias", True)
pps.set_editor_property("auto_exposure_bias", 0.5)
pps.set_editor_property("override_auto_exposure_apply_physical_camera_exposure", True)
pps.set_editor_property("auto_exposure_apply_physical_camera_exposure", False)
ppv.set_editor_property("settings", pps)

# Ground and trails sit at the world origin: their vertices are already in place.
for m in ground_meshes:
    spawn_mesh(m, unreal.Vector(0, 0, 0), unreal.Rotator(), unreal.Vector(1, 1, 1), mg, "Park/Ground", m.get_name())
for m in trail_meshes:
    spawn_mesh(m, unreal.Vector(0, 0, 0), unreal.Rotator(), unreal.Vector(1, 1, 1), mt, "Park/Trails", m.get_name())

# Rocks, roots and logs along the trails.
for r in props["rocks"]:
    spawn_mesh(rock_meshes[r["variant"] % len(rock_meshes)], P(r["x"], r["y"], r["z"]),
               R(r["yaw"], r["tilt"], r["tilt"] * 0.5), unreal.Vector(r["size"], r["size"], r["size"]), M["rock"],
               "Park/Trail detail/Rocks")
# Roots are only for looks: the bumps you feel come from the trail surface itself (root sections are rougher).
# Solid 2-3 cm roots sometimes stopped the bike dead, because it has no rider to lift the front wheel yet.
for r in props["roots"]:
    spawn_mesh(CYL, P(r["x"], r["y"], r["z"]), R(r["yaw"], 90.0, 0.0),
               unreal.Vector(r["radius"] * 2, r["radius"] * 2, r["length"] / 1.0), M["bark"], "Park/Trail detail/Roots",
               collide=False)
for r in props["logs"]:
    spawn_mesh(CYL, P(r["x"], r["y"], r["z"]), R(r["yaw"], 90.0, 0.0),
               unreal.Vector(r["radius"] * 2, r["radius"] * 2, r["length"]), M["bark"], "Park/Trail detail/Logs")


def trail_sample(key, s):
    t = trails[key]
    i = max(0, min(len(t["s"]) - 1, int(round(s / 0.25))))
    return i, t


# Bridges: posts, rails and beams along the wooden deck sections.
for b in props["bridges"]:
    i0, t = trail_sample(b["trail"], b["s0"])
    i1, _ = trail_sample(b["trail"], b["s1"])
    step = 8  # 2 m
    # Posts and rails stop 2 m short of each end, so a rider coming off the bridge a little wide doesn't meet a post.
    i0, i1 = i0 + step, i1 - step
    for i in range(i0, i1 + 1, step):
        j = min(i + step, i1)
        x0, y0, x1, y1 = t["x"][i], t["y"][i], t["x"][j], t["y"][j]
        hd = math.degrees(math.atan2(y1 - y0, x1 - x0))
        L = math.hypot(x1 - x0, y1 - y0)
        z0 = t["z"][i]
        for side in (-1, 1):
            bl = Builder(x0, y0, z0, hd, "Park/Trail detail/Bridges")
            bl.box(0, side * (b["width"] * 0.5), 0.5, 0.1, 0.1, 1.0, M["wood"])
            if L > 0.3:
                bl.box(L * 0.5, side * (b["width"] * 0.5), 0.95, L, 0.08, 0.1, M["wood_light"],
                       pitch=math.degrees(math.atan2(t["z"][j] - z0, L)))
                bl.box(L * 0.5, side * (b["width"] * 0.45), -0.25, L, 0.15, 0.3, M["wood"],
                       pitch=math.degrees(math.atan2(t["z"][j] - z0, L)), collide=False)
for c in props["culverts"]:
    i, t = trail_sample(c["trail"], c["s"])
    hd = math.degrees(math.atan2(t["y"][min(i + 4, len(t["y"]) - 1)] - t["y"][i], t["x"][min(i + 4, len(t["x"]) - 1)] - t["x"][i]))
    bl = Builder(t["x"][i], t["y"][i], t["z"][i] - 0.9, hd, "Park/Trail detail/Culverts")
    bl.cyl(0, 0, 0, 0.9, 9.0, M["concrete"], roll=90.0, collide=False)
    for side in (-1, 1):
        bl.box(0, side * 4.4, 0.2, 1.6, 0.25, 1.4, M["rock"], collide=False)

# Signs: trail entrance and exit boards in the trail's grade colour, marker posts, junction arrows.
SYMBOL = dict(green="EASY", blue="INTERMEDIATE", black="DIFFICULT")
for sgn in props["signs"]:
    # The board faces along the sign's yaw (towards a rider arriving at that end of the trail): local +x is out of
    # the board's face, and the text sits just in front of it, facing the same way.
    bl = Builder(sgn["x"], sgn["y"], sgn["z"], sgn["yaw"], "Park/Signs/" + sgn["name"])
    bl.box(0, 0, 0.9, 0.12, 0.12, 1.8, M["wood"])
    bl.box(0.08, 0, 1.55, 0.05, 1.3, 0.75, GRADE_MAT[sgn["grade"]])
    bl.box(0.12, 0, 1.85, 0.06, 0.32, 0.32, M["white"], roll=45 if sgn["grade"] == "black" else 0)
    bl.text(0.12, 0, 1.6, sgn["name"].upper(), 13)
    bl.text(0.12, 0, 1.38, ("TRAIL ENTRY - " if sgn["kind"] == "entrance" else "TRAIL EXIT - ") + SYMBOL[sgn["grade"]], 8)
for mk in props["markers"]:
    bl = Builder(mk["x"], mk["y"], mk["z"], mk["yaw"], "Park/Signs/Markers")
    bl.box(0, 0, 0.6, 0.1, 0.1, 1.2, M["wood"])
    bl.box(0, 0, 1.12, 0.11, 0.11, 0.14, GRADE_MAT[mk["grade"]])
    bl.box(0.06, 0, 1.0, 0.01, 0.06, 0.06, M["white"], yaw=0)
for ar in props["arrows"]:
    bl = Builder(ar["x"], ar["y"], ar["z"], ar["yaw"], "Park/Signs/Arrows")
    bl.box(0, 0, 0.7, 0.1, 0.1, 1.4, M["wood"])
    bl.box(0.2, 0.06, 1.25, 0.5, 0.03, 0.14, M["yellow"])
    bl.box(0.5, 0.06, 1.25, 0.18, 0.03, 0.18, M["yellow"], pitch=0, roll=0, yaw=0)

# ---------------------------------------------------------------- the trailhead hub (greybox)


def picnic_table(b):
    b.box(0, 0, 0.74, 1.8, 0.8, 0.05, M["wood_light"])
    for sy in (-0.65, 0.65):
        b.box(0, sy, 0.45, 1.8, 0.28, 0.045, M["wood_light"])
    for sx in (-0.7, 0.7):
        b.box(sx, 0, 0.36, 0.08, 1.6, 0.06, M["wood"])
        b.box(sx, 0, 0.38, 0.08, 0.08, 0.72, M["wood"])


def bench(b):
    b.box(0, 0, 0.45, 1.6, 0.4, 0.05, M["wood_light"])
    b.box(0, -0.2, 0.75, 1.6, 0.05, 0.35, M["wood_light"])
    for sx in (-0.7, 0.7):
        b.box(sx, 0, 0.22, 0.06, 0.4, 0.44, M["metal"])


def board(b, w, h, top, mat, roof=True):
    for sx in (-w * 0.45, w * 0.45):
        b.box(sx, 0, top * 0.5, 0.12, 0.12, top, M["wood"])
    b.box(0, 0.05, top - h * 0.5 - 0.15, w, 0.06, h, mat)
    if roof:
        b.box(0, 0, top + 0.05, w + 0.4, 0.6, 0.06, M["tin"])


for h in props["hub"]:
    k = h["kind"]
    b = Builder(h["x"], h["y"], h["z"], h["yaw"], "Park/Hub/" + k)
    if k == "carpark":
        b.box(0, 0, 0.0, h["sx"], h["sy"], 0.08, M["gravel"])
    elif k == "wheelstop":
        b.box(0, 0, 0.1, 1.8, 0.2, 0.12, M["wood"])
    elif k == "car":
        cm = CAR_MATS[h["colour"] % len(CAR_MATS)]
        b.box(0, 0, 0.62, 4.3, 1.8, 0.75, cm)
        b.box(-0.3, 0, 1.25, 2.3, 1.6, 0.55, cm)
        b.box(-0.3, 0, 1.25, 2.32, 1.5, 0.45, M["dark"])
        for wx in (-1.35, 1.35):
            for wy in (-0.8, 0.8):
                b.cyl(wx, wy, 0.33, 0.66, 0.24, M["rubber"], roll=90)
    elif k == "fencepost":
        b.box(0, 0, 0.45, 0.14, 0.14, 0.9, M["wood"])
        b.box(2.1, 0, 0.75, 4.2, 0.08, 0.1, M["wood"])
    elif k == "info_board":
        board(b, 1.8, 1.1, 2.2, M["cream"])
        b.text(0, 0.1, 1.95, h.get("title", ""), 9, (30, 30, 30), yaw=90)
        b.text(0, 0.1, 1.6, "Ride within your ability. Check trail status.", 6, (30, 30, 30), yaw=90)
        b.text(0, 0.1, 1.4, "Ridge Drop Trail Crew - Gumtree Valley", 5, (30, 30, 30), yaw=90)
    elif k == "trail_map":
        for sx in (-1.9, 0, 1.9):
            b.box(sx, 0, 1.5, 0.18, 0.18, 3.0, M["wood"])
        b.box(0, 0.06, 1.75, 3.6, 0.05, 2.4, M["map"])
        b.box(0, 0, 3.1, 4.4, 0.9, 0.08, M["tin"])
        b.text(0, 0.12, 3.25, "RIDGE DROP BIKE PARK", 26, (240, 230, 200), yaw=90)
    elif k == "grade_legend":
        board(b, 1.2, 1.2, 2.0, M["cream"], roof=False)
        for i, (g, label) in enumerate((("green", "EASY"), ("blue", "INTERMEDIATE"), ("black", "DIFFICULT"))):
            b.box(-0.4, 0.1, 1.6 - i * 0.32, 0.03, 0.2, 0.2, GRADE_MAT[g], roll=45 if g == "black" else 0)
            b.text(0.15, 0.12, 1.6 - i * 0.32, label, 7, (30, 30, 30), yaw=90)
    elif k == "shelter":
        sx, sy = h["sx"], h["sy"]
        for px in (-sx / 2, sx / 2):
            for py in (-sy / 2, sy / 2):
                b.box(px, py, 1.35, 0.16, 0.16, 2.7, M["wood"])
        b.box(0, 0, 2.78, sx + 0.8, sy + 0.8, 0.12, M["tin"], roll=4)
        b.box(0, 0, 0.0, sx, sy, 0.1, M["concrete"])
        picnic_table(Builder(*b.at(-2.0, 0, 0.05), h["yaw"], b.folder))
        picnic_table(Builder(*b.at(2.0, 0, 0.05), h["yaw"], b.folder))
    elif k == "kiosk":
        b.box(0, 0, 1.3, 4.0, 3.0, 2.6, M["cream"])
        b.box(0, 1.52, 1.4, 2.2, 0.05, 0.9, M["dark"])
        b.box(0, 1.65, 0.95, 2.4, 0.35, 0.06, M["wood_light"])
        b.box(0, 0.4, 2.7, 4.6, 4.0, 0.12, M["tin"], roll=-5)
        b.text(0, 1.56, 2.2, h.get("name", "Kiosk"), 22, (60, 30, 10), yaw=90)
    elif k == "water_fountain":
        b.cyl(0, 0, 0.45, 0.3, 0.9, M["concrete"])
        b.cyl(0, 0, 0.95, 0.5, 0.1, M["metal"])
        b.cyl(0.4, 0, 0.3, 0.25, 0.6, M["concrete"])
    elif k == "toilets":
        b.box(0, 0, 1.4, 5.0, 3.0, 2.8, M["cream"])
        b.box(0, 0, 2.85, 5.6, 3.6, 0.12, M["tin"])
        for dx in (-1.2, 1.2):
            b.box(dx, 1.52, 1.0, 0.9, 0.05, 2.0, M["blue"])
        b.text(0, 1.56, 2.4, "TOILETS", 20, (40, 40, 40), yaw=90)
    elif k == "bike_wash":
        b.box(0, 0, 0.0, 4.0, 3.0, 0.1, M["concrete"])
        b.box(0, 0, 0.06, 0.6, 0.6, 0.02, M["dark"])
        for dx in (-1.2, 1.2):
            b.box(dx, -1.2, 0.7, 0.1, 0.1, 1.4, M["metal"])
            b.cyl(dx, -1.1, 1.0, 0.04, 0.9, M["green"], roll=20)
        b.box(0, -1.2, 1.4, 2.6, 0.06, 0.06, M["metal"])
        b.text(0, -1.15, 1.7, "BIKE WASH", 14, (20, 20, 20), yaw=90)
    elif k == "repair_stand":
        b.box(0, 0, 0.02, 0.5, 0.5, 0.04, M["metal"])
        b.cyl(0, 0, 0.65, 0.07, 1.3, M["orange"])
        b.box(0.22, 0, 1.25, 0.45, 0.06, 0.06, M["orange"])
        b.cyl(0.45, 0.4, 0.4, 0.08, 0.8, M["metal"])
        b.text(0, -0.1, 1.55, "REPAIR", 10, (20, 20, 20), yaw=90)
    elif k == "bin":
        b.cyl(0, 0, 0.5, 0.6, 1.0, M["green"])
    elif k == "bike_rack":
        for i in range(4):
            b.box(i * 0.8 - 1.2, -0.25, 0.4, 0.05, 0.05, 0.8, M["metal"])
            b.box(i * 0.8 - 1.2, 0.25, 0.4, 0.05, 0.05, 0.8, M["metal"])
            b.box(i * 0.8 - 1.2, 0, 0.8, 0.05, 0.55, 0.05, M["metal"])
    elif k == "maintenance_shed":
        b.box(0, 0, 1.4, 6.0, 4.0, 2.8, M["tin"])
        b.box(0, -2.02, 1.1, 3.0, 0.05, 2.2, M["dark"])
        b.box(0, 0, 2.9, 6.6, 4.6, 0.1, M["tin"], roll=3)
        b.text(0, -2.06, 2.5, "TRAIL CREW", 18, (240, 240, 240), yaw=-90)
    elif k == "tools":
        b.cyl(0, 0, 0.6, 0.04, 1.2, M["wood_light"], pitch=15)
        b.box(0.18, 0, 0.1, 0.25, 0.03, 0.3, M["metal"], pitch=15)
        b.cyl(0.6, 0.2, 0.7, 0.04, 1.4, M["wood_light"], pitch=12)
        b.box(0.78, 0.2, 1.35, 0.06, 0.4, 0.05, M["metal"])
        b.box(1.6, 0.5, 0.45, 1.0, 0.7, 0.35, M["green"])
        b.cyl(2.2, 0.5, 0.2, 0.4, 0.1, M["rubber"], roll=90)
        spawn_mesh(SPHERE, P(*b.at(-1.5, 1.0, -0.3)), R(), unreal.Vector(2.5, 2.0, 0.9), M["gravel"], b.folder)
    elif k == "spectator_seats":
        for i in range(3):
            b.box(0, i * 0.7, 0.15 + i * 0.4, 4.0, 0.6, 0.3 + i * 0.8, M["wood"])
    elif k == "lookout_sign":
        board(b, 1.6, 0.9, 2.0, M["cream"])
        b.text(0, 0.1, 1.6, h.get("title", "Lookout"), 10, (30, 30, 30), yaw=90)

# ---------------------------------------------------------------- vegetation (stage D)
# Gums, mallee, wattle, grass, ferns, wildflowers, branches, stumps and leaf litter from vegetation.json
# (Scripts/Park/park_vegetation.py), each kind drawn by one RidgeScatter actor as instances of one mesh.
VEG_JSON = os.path.join(SRC, "vegetation.json")
VEG_FBX = os.path.join(SRC, "veg")
if os.path.exists(VEG_JSON) and os.path.isdir(VEG_FBX):
    veg = json.load(open(VEG_JSON))
    veg_meshes = import_fbx([os.path.join(VEG_FBX, n + ".fbx") for n in sorted(veg)], GAME + "/Vegetation",
                            collision_complex=False)
    mv = new_material("M_Park_Veg")
    mv.set_editor_property("two_sided", True)
    vc = vcol(mv, -500, 0)[0]
    mel.connect_material_property(vc, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(const1(mv, 0.85, -500, 200), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mv)
    COLLIDE = ("SM_Veg_GumRed", "SM_Veg_GumString", "SM_Veg_Mallee", "SM_Veg_Stump")
    total = 0
    for m in veg_meshes:
        name = m.get_name()
        m.set_material(0, mv)
        # Plain (not Nanite) meshes: they are low-poly, and the instanced, culled HISM draws them cheaply.
        a = actors.spawn_actor_from_class(unreal.RidgeScatter, unreal.Vector(0, 0, 0))
        a.set_actor_label("Veg_" + name.replace("SM_Veg_", ""))
        a.set_folder_path("Park/Vegetation")
        kind = veg[name]
        small = name in ("SM_Veg_Tussock", "SM_Veg_Flowers", "SM_Veg_Litter", "SM_Veg_Fern")
        a.setup_scatter(m, kind["cull"] * 100.0, name in COLLIDE, not small)
        batch = []
        for x, y, z, yaw, sc, tilt in kind["instances"]:
            batch.append(unreal.Transform(P(x, y, z), R(yaw, tilt, tilt * 0.5), unreal.Vector(sc, sc, sc)))
            if len(batch) >= 5000:
                a.add_plants(batch)
                batch = []
        if batch:
            a.add_plants(batch)
        total += a.get_plant_count()
        log("vegetation %s: %d" % (name, a.get_plant_count()))
    log("vegetation total: %d plants" % total)

# The Sky Gum Lift: stations, towers and cable as plain meshes; RidgeBikeLift moves the carriers and carries the bike.
if "lift" in props:
    L = props["lift"]
    lift = actors.spawn_actor_from_class(unreal.RidgeBikeLift, P(*L["bottom"]), R())
    lift.set_actor_label("Sky Gum Lift")
    lift.set_folder_path("Park/Lift")
    lift.set_editor_property("path", [P(*q) for q in L["path"]])
    lift.set_editor_property("drop_yaw", -L["drop_yaw"])
    lift.set_editor_property("hang_height", L["hang"] * 100.0)
    lift.place_loading_bay()
    yaw = L["yaw"]
    tw = L["towers"]
    for k, t in enumerate(tw):
        b = Builder(t["x"], t["y"], t["z"], yaw, "Park/Lift")
        h = t["top"] - t["z"]
        if k in (0, len(tw) - 1):
            # Station: a concrete pad, two posts and a roof over the bullwheel the cable turns round.
            # The up line runs through the middle (y 0) where riders roll in; the return line is 3 m to the right.
            b.box(0, -1.5, 0.0, 8.0, 9.0, 0.15, M["concrete"], collide=False)
            for sy in (2.2, -5.2):
                b.box(0, sy, h * 0.5 + 0.5, 0.35, 0.35, h + 1.0, M["metal"])
            b.cyl(0, -1.5, h, 3.4, 0.25, M["orange"])
            b.box(0, -1.5, h + 1.0, 5.0, 8.4, 0.12, M["tin"])
        else:
            # Tower beside the lines, its cross-arm reaching over both.
            b.cyl(0, 2.0, h * 0.5, 0.6, h + 0.6, M["metal"])
            b.box(0, -0.5, h + 0.2, 0.3, 5.6, 0.3, M["orange"])
    # The cable: an up line under the path and a return line 3 m to the side, from tower top to tower top.
    for side in (0.0, -3.0):
        for a_, c_ in zip(tw[:-1], tw[1:]):
            Lh = math.hypot(c_["x"] - a_["x"], c_["y"] - a_["y"])
            dz = c_["top"] - a_["top"]
            cb = Builder(a_["x"], a_["y"], a_["top"], yaw, "Park/Lift")
            # Unreal pitch lifts the box's +x end, so a cable rising uphill has positive pitch.
            cb.box(Lh * 0.5, side, dz * 0.5, math.hypot(Lh, dz), 0.05, 0.05, M["dark"],
                   pitch=math.degrees(math.atan2(dz, Lh)), collide=False)
    # Signs at both stations.
    for t, label in ((tw[0], "SKY GUM LIFT - RIDE IN TO LOAD"), (tw[-1], "SKY GUM LIFT - TOP STATION")):
        sb = Builder(t["x"], t["y"], t["z"], yaw + 180, "Park/Lift")
        sb.box(5.0, 3.0, 1.0, 0.12, 0.12, 2.0, M["wood"])
        sb.box(5.08, 3.0, 1.8, 0.05, 2.2, 0.6, M["cream"])
        sb.text(5.12, 3.0, 1.8, label, 9, (30, 30, 30))

# Where you start: at the summit, at the top of Red Gum Drop, facing down it.
sp = props.get("spawn", dict(x=0.0, y=-222.0, z=4.0, yaw=90.0))
start = actors.spawn_actor_from_class(unreal.PlayerStart, P(sp["x"], sp["y"], sp["z"] + 1.2), R(sp["yaw"]))
start.set_folder_path("Park")

levels.save_current_level()
for path in eal.list_assets(GAME, recursive=True, include_folder=False):
    eal.save_asset(path, only_if_is_dirty=True)
log("level saved: " + MAP)

if "-NoQuit" not in unreal.SystemLibrary.get_command_line():
    unreal.SystemLibrary.quit_editor()
