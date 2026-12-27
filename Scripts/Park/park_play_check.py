# Play check for the bike park: opens L_BikePark, presses Play, waits 15 seconds, stops Play (as Esc does) and quits.
# Nothing is saved. Read the log between "CHECK begin play" and "CHECK end play" for warnings.
# Run: UnrealEditor.exe RidgeDrop.uproject -ExecCmds="py D:/Unreal/Dev/RidgeDrop/Scripts/Park/park_play_check.py"
import unreal

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
les.load_level("/Game/Maps/Park/L_BikePark")
perf = unreal.find_object(None, "/Script/UnrealEd.Default__EditorPerformanceSettings")
try:
    perf.set_editor_property("throttle_cpu_when_not_foreground", False)
except Exception:
    pass

state = {"phase": "warm", "wait": 600}


def tick(dt):
    if state["wait"] > 0:
        state["wait"] -= 1
        return
    if state["phase"] == "warm":
        unreal.log("CHECK begin play")
        les.editor_request_begin_play()
        state["phase"], state["wait"] = "playing", 30
    elif state["phase"] == "playing":
        if ues.get_game_world() is None:
            state["wait"] = 10
            return
        state["phase"], state["wait"] = "riding", 900  # about 15 s
    elif state["phase"] == "riding":
        world = ues.get_game_world()
        pawn = unreal.GameplayStatics.get_player_pawn(world, 0) if world else None
        unreal.log("CHECK pawn %s at %s" % (pawn.get_class().get_name() if pawn else None,
                                             pawn.get_actor_location() if pawn else None))
        les.editor_request_end_play()
        state["phase"], state["wait"] = "stopping", 120
    elif state["phase"] == "stopping":
        unreal.log("CHECK end play")
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(tick)
