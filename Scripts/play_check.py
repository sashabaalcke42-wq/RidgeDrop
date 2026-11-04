# Play check for Scripts/check.ps1. Opens L_BikeWorkshop, optionally takes screenshots of the drivetrain and the shock
# (coil and air, at rest and full compression), then plays, switches the shock to air and back as the T key does, stops Play (as Esc
# does) and quits. Nothing is saved. check.ps1 reads the log between the CHECK markers for warnings.
# Run: UnrealEditor.exe RidgeDrop.uproject -ExecCmds="py C:/path/Scripts/play_check.py shots"   ("shots" is optional)
import os
import sys
import unreal

TAKE_SHOTS = "shots" in sys.argv[1:]
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
les.load_level("/Game/Maps/Test/L_BikeWorkshop")
bike = [a for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
        if isinstance(a, unreal.RidgeBikeAssembly)][0]
try:
    les.editor_set_viewport_realtime(True)
except Exception as e:
    unreal.log_warning("realtime: %s" % e)

# Behind other windows the editor slows right down and screenshots come late (or not at all), so keep it at full
# speed while this runs. Only the setting in memory changes; it is put back before quitting.
perf = unreal.find_object(None, "/Script/UnrealEd.Default__EditorPerformanceSettings")
try:
    throttle = perf.get_editor_property("throttle_cpu_when_not_foreground")
    perf.set_editor_property("throttle_cpu_when_not_foreground", False)
except Exception as e:
    perf = None
    unreal.log("CHECK could not keep the editor at full speed in the background: %s" % e)
shot_dir = unreal.Paths.screen_shot_dir()


def shot_count():
    return len([f for f in os.listdir(shot_dir) if f.endswith(".png")]) if os.path.isdir(shot_dir) else 0

# Cameras around the shock (bike frame space, cm): left side, right side, and a 3/4 view from the front left.
LEFT = (unreal.Vector(5.6, -62, 56), unreal.Rotator(pitch=-3, yaw=90, roll=0))
RIGHT = (unreal.Vector(5.6, 62, 56), unreal.Rotator(pitch=-3, yaw=-90, roll=0))
ANGLE = (unreal.Vector(48, -58, 80), unreal.Rotator(pitch=-22, yaw=128, roll=0))
# Close up on the reservoir and the upper link, from the left and a little in front.
CLOSE = (unreal.Vector(14, -26, 64.3), unreal.Rotator(pitch=-8.5, yaw=103.2, roll=0))
# The drivetrain (B6) from the right: the whole chain, the derailleur and chainring close up, and from behind.
DRIVE = (unreal.Vector(-22, 80, 36), unreal.Rotator(pitch=-2, yaw=-90, roll=0))
DERAILLEUR = (unreal.Vector(-40, 30, 31), unreal.Rotator(pitch=-5, yaw=-100, roll=0))
CHAINRING = (unreal.Vector(3, 32, 40), unreal.Rotator(pitch=-8, yaw=-95, roll=0))
REAR_ANGLE = (unreal.Vector(-85, 45, 55), unreal.Rotator(pitch=-24, yaw=-44, roll=0))
# The brake hoses: the whole bike from the left (rear hose), and the front end from the front left (front hose).
HOSES_LEFT = (unreal.Vector(10, -170, 60), unreal.Rotator(pitch=-5, yaw=90, roll=0))
HOSE_FRONT = (unreal.Vector(110, -70, 95), unreal.Rotator(pitch=-18, yaw=150, roll=0))
# Name, shock, rear compression, camera and (drivetrain shots) crank angle. The drivetrain ones go first: on the home PC
# only the first few screenshots come reliably.
SHOTS = [
    ("hoses_left", "COIL", 0.0, HOSES_LEFT, 30.0),
    ("hose_front", "COIL", 0.0, HOSE_FRONT, 30.0),
    ("drive_right_rest", "COIL", 0.0, DRIVE, 30.0),
    ("drive_right_full", "COIL", 1.0, DRIVE, 30.0),
    ("derailleur_close", "COIL", 0.0, DERAILLEUR, 30.0),
    ("chainring_close", "COIL", 0.0, CHAINRING, 30.0),
    ("drive_rear_angle", "COIL", 0.0, REAR_ANGLE, 30.0),
    ("air_left_rest", "AIR", 0.0, LEFT),
    ("air_left_full", "AIR", 1.0, LEFT),
    ("air_right_full", "AIR", 1.0, RIGHT),
    ("air_angle_rest", "AIR", 0.0, ANGLE),
    ("air_closeup_15", "AIR", 0.15, CLOSE),
    ("coil_left_full", "COIL", 1.0, LEFT),
] if TAKE_SHOTS else []

state = {"i": 0, "wait": 120, "phase": "pose", "play": 0, "count": 0}


def game_bike():
    world = ues.get_game_world()
    bikes = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.RidgeBikeAssembly) if world else []
    return bikes[0] if bikes else None


def shoot():
    name, kind, rear, cam = SHOTS[state["i"]][:4]
    crank = SHOTS[state["i"]][4] if len(SHOTS[state["i"]]) > 4 else 0.0
    if state["phase"] == "pose":
        bike.set_shock_type(getattr(unreal.RidgeShockType, kind))
        bike.set_editor_property("rear_compression", rear)
        bike.set_editor_property("crank_angle", crank)
        bike.update_pose()
        ues.set_level_viewport_camera_info(cam[0], cam[1])
        state["phase"], state["wait"] = "shoot", 40
    elif state["phase"] == "shoot":
        state["count"] = shot_count()
        unreal.SystemLibrary.execute_console_command(None, "HighResShot 1600x900")
        state["phase"], state["wait"], state["saving"] = "saving", 10, 0
    else:
        # Wait (up to about 10 s) until the picture is written, so check.ps1 pairs each file with the right name.
        state["saving"] += 1
        if shot_count() > state["count"] or state["saving"] > 600:
            unreal.log("CHECK shot " + name)
            state["phase"], state["i"], state["wait"] = "pose", state["i"] + 1, 60


def play():
    state["play"] += 1
    t = state["play"]
    if t == 1:
        bike.set_shock_type(unreal.RidgeShockType.COIL)
        bike.set_editor_property("rear_compression", 0.0)
        bike.set_editor_property("crank_angle", 0.0)
        bike.update_pose()
    elif t == 30:
        unreal.log("CHECK begin play")
        les.editor_request_begin_play()
    elif t in (250, 420):
        b = game_bike()
        if b:
            b.toggle_shock_type()
            unreal.log("CHECK toggled to %s" % b.get_editor_property("shock_type"))
        else:
            unreal.log_error("CHECK no bike in Play")
    elif t == 500:
        unreal.log("CHECK end play")
        les.editor_request_end_play()
    elif t == 650:
        unreal.log("CHECK quit")
        unreal.unregister_slate_post_tick_callback(handle)
        if perf:
            perf.set_editor_property("throttle_cpu_when_not_foreground", throttle)
        unreal.SystemLibrary.quit_editor()


def tick(dt):
    if state["wait"] > 0:
        state["wait"] -= 1
    elif state["i"] < len(SHOTS):
        shoot()
    else:
        play()


handle = unreal.register_slate_post_tick_callback(tick)
