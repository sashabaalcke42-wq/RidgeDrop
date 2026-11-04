# Screenshots of the trail bike (frame step N1) in L_BikeWorkshop: drive side at rest and at full travel, a 3/4 view
# from the front right, and the linkage close up. Nothing is saved: the DH bike is only hidden for the pictures.
# Pictures go to Saved/Screenshots/WindowsEditor; the log names them in order ("SHOT <name>").
# Run: UnrealEditor.exe RidgeDrop.uproject -ExecCmds="py C:/path/Scripts/trail_bike_shots.py"
import os
import unreal

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/Test/L_BikeWorkshop")
actors = eas.get_all_level_actors()
bike = [a for a in actors if isinstance(a, unreal.RidgeTrailBike)][0]
for old in [a for a in actors if isinstance(a, unreal.RidgeBikeAssembly)]:
    old.set_is_temporarily_hidden_in_editor(True)
try:
    les.editor_set_viewport_realtime(True)
except Exception as e:
    unreal.log_warning("realtime: %s" % e)
perf = unreal.find_object(None, "/Script/UnrealEd.Default__EditorPerformanceSettings")
try:
    throttle = perf.get_editor_property("throttle_cpu_when_not_foreground")
    perf.set_editor_property("throttle_cpu_when_not_foreground", False)
except Exception:
    perf = None
shot_dir = unreal.Paths.screen_shot_dir()

B = bike.get_actor_location()


def at(x, y, z):
    return unreal.Vector(B.x + x, B.y + y, B.z + z)

# Name, rear compression, camera position (from the bottom bracket, cm) and rotation.
SHOTS = [
    ("trail_side_rest", 0.0, at(18, 150, 30), unreal.Rotator(pitch=0, yaw=-90, roll=0)),
    ("trail_side_full", 1.0, at(18, 150, 30), unreal.Rotator(pitch=0, yaw=-90, roll=0)),
    ("trail_three_quarter", 0.0, at(130, 130, 85), unreal.Rotator(pitch=-20.5, yaw=-131.5, roll=0)),
    ("trail_linkage_close", 0.3, at(-4, 62, 20), unreal.Rotator(pitch=-4, yaw=-90, roll=0)),
]
state = {"i": 0, "wait": 200, "phase": "pose", "count": 0, "saving": 0}


def shot_count():
    return len([f for f in os.listdir(shot_dir) if f.endswith(".png")]) if os.path.isdir(shot_dir) else 0


def tick(dt):
    if state["wait"] > 0:
        state["wait"] -= 1
        return
    if state["i"] >= len(SHOTS):
        unreal.log("SHOT done")
        unreal.unregister_slate_post_tick_callback(handle)
        if perf:
            perf.set_editor_property("throttle_cpu_when_not_foreground", throttle)
        unreal.SystemLibrary.quit_editor()
        return
    name, rear, pos, rot = SHOTS[state["i"]]
    if state["phase"] == "pose":
        bike.set_editor_property("rear_compression", rear)
        bike.update_pose()
        ues.set_level_viewport_camera_info(pos, rot)
        state["phase"], state["wait"] = "shoot", 40
    elif state["phase"] == "shoot":
        state["count"] = shot_count()
        unreal.SystemLibrary.execute_console_command(None, "HighResShot 1600x1200")
        state["phase"], state["wait"], state["saving"] = "saving", 10, 0
    else:
        state["saving"] += 1
        if shot_count() > state["count"] or state["saving"] > 600:
            unreal.log("SHOT " + name)
            state["phase"], state["i"], state["wait"] = "pose", state["i"] + 1, 60


handle = unreal.register_slate_post_tick_callback(tick)
