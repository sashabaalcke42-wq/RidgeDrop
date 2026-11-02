# Builds the greybox C++ test map /Game/Maps/Test/L_CppTest: a big floor, two ramps and a player start.
# Run it with: UnrealEditor.exe RidgeDrop.uproject -ExecutePythonScript="<path to this file>" -QuitAfterScript
# (the -run=pythonscript commandlet crashes in new_level_from_template, it needs the full editor)
import unreal

MAP_PATH = "/Game/Maps/Test/L_CppTest"
TEMPLATE = "/Engine/Maps/Templates/Template_Default"
CUBE = "/Engine/BasicShapes/Cube.Cube"

level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
    unreal.log_warning("L_CppTest already exists, leaving it alone.")
else:
    if not level_subsystem.new_level_from_template(MAP_PATH, TEMPLATE):
        raise RuntimeError("Could not create " + MAP_PATH)

    cube = unreal.load_asset(CUBE)

    def add_block(label, location, rotation, scale):
        actor = actor_subsystem.spawn_actor_from_object(cube, location, rotation)
        actor.set_actor_label(label)
        actor.set_actor_scale3d(scale)
        return actor

    # A 200 m square floor whose top sits at height 0.
    add_block("Floor", unreal.Vector(0, 0, -50), unreal.Rotator(0, 0, 0), unreal.Vector(200, 200, 1))
    # Two ramps ahead of the start, one gentle and one steep.
    add_block("Ramp_Gentle", unreal.Vector(2000, 0, 150), unreal.Rotator(0, 12, 0), unreal.Vector(20, 8, 0.5))
    add_block("Ramp_Steep", unreal.Vector(2000, 1500, 250), unreal.Rotator(0, 25, 0), unreal.Vector(15, 8, 0.5))

    has_start = any(isinstance(a, unreal.PlayerStart) for a in actor_subsystem.get_all_level_actors())
    if not has_start:
        actor_subsystem.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, 0, 150), unreal.Rotator(0, 0, 0))

    # Ride the C++ bike on this map whatever the project's default game mode is.
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode", unreal.load_class(None, "/Script/RidgeDrop.RidgeBikeGameMode"))

    level_subsystem.save_current_level()
    unreal.log("Created " + MAP_PATH)

# When run from the full editor with -ExecutePythonScript, close it again afterwards.
if "-QuitAfterScript" in unreal.SystemLibrary.get_command_line():
    unreal.SystemLibrary.quit_editor()
