# Takes screenshots of the bike park from set cameras, then quits. Nothing is saved.
# Run: UnrealEditor.exe RidgeDrop.uproject -ExecCmds="py D:/Unreal/Dev/RidgeDrop/Scripts/Park/park_shots.py [set]"
# Pictures go to Saved/Checks/park_<name>.png. Cameras are in park metres (+Y north): position, then the point to look at.
import json, math, os, sys
import unreal

SET = sys.argv[1] if len(sys.argv) > 1 else "a"
OUT = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Saved", "Checks")
SHOTS = {
    "a": [
        ("overview", (-40, -420, 160), (40, 0, 30)),
        ("overview_east", (420, -300, 140), (120, -60, 30)),
        ("hub", (-12, -268, 20), (5, -222, 3)),
        ("hub_close", (12, -250, 6), (5, -210, 3)),
        ("carpark", (-15, -285, 14), (-40, -248, 4)),
        ("summit", (60, 100, 140), (116, 166, 118)),
    ],
    "b": [
        ("jumps_top", (240, -95, 34), (170, -170, 12)),
        ("jumps_side", (110, -150, 26), (185, -185, 10)),
        ("flow", (310, -40, 75), (240, -30, 40)),
        ("dh_top", (90, 140, 128), (20, 140, 100)),
        ("dh_mid", (40, 10, 70), (-40, 0, 45)),
    ],
    "c": [
        ("xc_climb", (-300, -160, 60), (-210, -80, 20)),
        ("xc_traverse", (40, -20, 90), (0, 50, 75)),
        ("tech", (-80, -60, 55), (-135, -60, 30)),
    ],
}


def rider_view(name, key, s, ahead=18.0, height=1.8):
    """A camera at a rider's eye on trail `key`, s metres along it, looking down the trail."""
    t = json.load(open(os.path.join(OUT, "..", "..", "SourceArt", "Park", "trails.json")))["trails"][key]
    i, j = int(s / 0.25), min(int((s + ahead) / 0.25), len(t["s"]) - 1)
    return (name, (t["x"][i], t["y"][i], t["z"][i] + height), (t["x"][j], t["y"][j], t["z"][j] + 0.8))


SHOTS["d"] = [
    rider_view("ride_dh_forest", "dh", 230),
    rider_view("ride_dh_lower", "dh", 560),
    rider_view("ride_flow", "flow", 120),
    rider_view("ride_xc", "xc", 420),
    rider_view("ride_jumps", "jump_blue", 20, ahead=25, height=2.5),
    ("woodland", (-150, -120, 40), (-90, -40, 20)),
]
SHOTS["all"] = SHOTS["a"] + SHOTS["b"] + SHOTS["c"] + SHOTS["d"]
# Exposure check: the same two views at several fixed exposures (4th value = exposure bias).
SHOTS["exposure"] = [(f"exp{b:+.1f}_" + n, a, c, b) for b in (-3.0, -2.0, -1.0, 0.0, 1.0)
                     for n, a, c in (SHOTS["a"][2], SHOTS["d"][0])]
# The rideable bike (with the Talus model) parked on the trail at the trailhead, seen from both sides.
BIKE_AT = (4.0, -214.0)
SHOTS["bike"] = [("bike_side", (4.0, -217.2, 1.2), (4.0, -214.0, 0.7)),
                 ("bike_front", (7.0, -212.0, 1.6), (4.0, -214.0, 0.6))]
SHOTS["bridge"] = [("bridge_end", (150.0, 47.0, 69.0), (160.5, 37.5, 65.2)), ("bridge_end_low", (157.0, 41.0, 66.3), (161.5, 36.5, 65.0))]
# The lift, a trail sign and the summit start (props.json from park_design.py).
_props = json.load(open(os.path.join(OUT, "..", "..", "SourceArt", "Park", "props.json")))
if "lift" in _props:
    _L = _props["lift"]
    bx, by, bz = _L["bottom"]
    tx_, ty_, tz_ = _L["top"]
    _a = math.radians(_L["yaw"])
    _sg = [g for g in _props["signs"] if g["trail"] == "jump_green"][0]
    _sa = math.radians(_sg["yaw"])
    _sp = _props["spawn"]
    SHOTS["fixes"] = [
        ("lift_bottom", (bx - 14 * math.cos(_a) + 6 * math.sin(_a), by - 14 * math.sin(_a) - 6 * math.cos(_a), bz + 4),
         (bx, by, bz + 3)),
        ("lift_line", (bx - 10 * math.cos(_a), by - 10 * math.sin(_a), bz + 6), (bx + 120 * math.cos(_a), by + 120 * math.sin(_a), bz + 45)),
        ("lift_top", (tx_ - 18 * math.cos(_a) + 8 * math.sin(_a), ty_ - 18 * math.sin(_a) - 8 * math.cos(_a), tz_ + 3), (tx_, ty_, tz_ + 2)),
        ("sign", (_sg["x"] + 4.5 * math.cos(_sa), _sg["y"] + 4.5 * math.sin(_sa), _sg["z"] + 1.6), (_sg["x"], _sg["y"], _sg["z"] + 1.5)),
        ("summit_start", (_sp["x"] - 8 * math.cos(math.radians(_sp["yaw"])), _sp["y"] - 8 * math.sin(math.radians(_sp["yaw"])), _sp["z"] + 3),
         (_sp["x"] + 20 * math.cos(math.radians(_sp["yaw"])), _sp["y"] + 20 * math.sin(math.radians(_sp["yaw"])), _sp["z"] - 2)),
        ("jumps_edge", (150, -205, 8), (180, -180, 4)),
    ]
SHOTS = SHOTS[SET]

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/Park/L_BikePark")
try:
    les.editor_set_viewport_realtime(True)
except Exception:
    pass
if SET == "bike":
    # Ground height at BIKE_AT, from SourceArt/Park/terrain.npy (the trailhead is flat there).
    gz = 4.45
    top = unreal.Vector(BIKE_AT[0] * 100.0, -BIKE_AT[1] * 100.0, 0.0)
    bike = actors.spawn_actor_from_class(unreal.RidgeBike, unreal.Vector(top.x, top.y, gz * 100.0 + 54.0),
                                         unreal.Rotator(roll=0, pitch=0, yaw=0))
    # Cameras are relative to the ground here.
    SHOTS = [(n, (a[0], a[1], a[2] + gz), (b[0], b[1], b[2] + gz)) for n, a, b in SHOTS]
perf = unreal.find_object(None, "/Script/UnrealEd.Default__EditorPerformanceSettings")
try:
    perf.set_editor_property("throttle_cpu_when_not_foreground", False)
except Exception:
    pass


def P(x, y, z):
    return unreal.Vector(x * 100.0, -y * 100.0, z * 100.0)


state = dict(i=0, wait=600, cam=None, phase="warm")


def look(a, b):
    d = (b[0] - a[0], -(b[1] - a[1]), b[2] - a[2])
    yaw = math.degrees(math.atan2(d[1], d[0]))
    pitch = math.degrees(math.atan2(d[2], math.hypot(d[0], d[1])))
    return unreal.Rotator(roll=0, pitch=pitch, yaw=yaw)


def tick(dt):
    if state["wait"] > 0:
        state["wait"] -= 1
        return
    if state["phase"] == "warm":
        state["phase"] = "shoot"
    i = state["i"]
    if state["cam"] is not None:
        actors.destroy_actor(state["cam"])
        state["cam"] = None
    if i >= len(SHOTS):
        unreal.log("PARKSHOTS done")
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.SystemLibrary.quit_editor()
        return
    name, a, b = SHOTS[i][:3]
    if len(SHOTS[i]) > 3:
        for v in actors.get_all_level_actors():
            if isinstance(v, unreal.PostProcessVolume):
                st = v.get_editor_property("settings")
                st.set_editor_property("override_auto_exposure_method", True)
                st.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
                st.set_editor_property("override_auto_exposure_bias", True)
                st.set_editor_property("auto_exposure_bias", SHOTS[i][3])
                st.set_editor_property("override_auto_exposure_apply_physical_camera_exposure", True)
                st.set_editor_property("auto_exposure_apply_physical_camera_exposure", False)
                v.set_editor_property("settings", st)
    cam = actors.spawn_actor_from_class(unreal.CameraActor, P(*a), look(a, b))
    cam.camera_component.set_editor_property("field_of_view", 70.0)
    state["cam"] = cam
    unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(P(*a), look(a, b))
    unreal.AutomationLibrary.take_high_res_screenshot(1600, 900, os.path.join(OUT, "park_" + name + ".png"), cam)
    unreal.log("PARKSHOTS shot " + name)
    state["i"] = i + 1
    state["wait"] = 240


handle = unreal.register_slate_post_tick_callback(tick)
