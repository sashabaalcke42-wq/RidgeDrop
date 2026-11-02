# Builds or updates the bike workshop test map /Game/Maps/Test/L_BikeWorkshop: a floor, light and sky,
# the greybox bike (ARidgeBikeAssembly) standing on its wheels, and a player start looking at its left
# (brake rotor) side.
# Play gives the free-flying default camera (WASD + mouse, E/Q up/down), not the bike.
# Running it again on an existing map replaces only the bike, loose wheels, labels and player start; anything else is kept.
# Run it with: UnrealEditor.exe RidgeDrop.uproject -ExecutePythonScript="<path to this file>" -QuitAfterScript
import unreal

MAP_PATH = "/Game/Maps/Test/L_BikeWorkshop"
TEMPLATE = "/Engine/Maps/Templates/Template_Default"
CUBE = "/Engine/BasicShapes/Cube.Cube"

# The bike's origin is its bottom bracket, 1.9 cm below the front axle. With a 75 cm front tyre that puts it
# 35.55 cm off the floor, the reference bike's BB height.
BIKE_HEIGHT = 35.55

level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def has(actor_class):
    return any(isinstance(a, actor_class) for a in actor_subsystem.get_all_level_actors())


if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
    if not level_subsystem.load_level(MAP_PATH):
        raise RuntimeError("Could not open " + MAP_PATH)
else:
    if not level_subsystem.new_level_from_template(MAP_PATH, TEMPLATE):
        raise RuntimeError("Could not create " + MAP_PATH)

    # A 40 m square floor whose top sits at height 0.
    floor = actor_subsystem.spawn_actor_from_object(unreal.load_asset(CUBE), unreal.Vector(0, 0, -50), unreal.Rotator(0, 0, 0))
    floor.set_actor_label("Floor")
    floor.set_actor_scale3d(unreal.Vector(40, 40, 1))

    # The template normally brings the sun and sky; add them only if it did not.
    if not has(unreal.DirectionalLight):
        actor_subsystem.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 500), unreal.Rotator(0, -45, 30))
    if not has(unreal.SkyAtmosphere):
        actor_subsystem.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    if not has(unreal.SkyLight):
        sky_light = actor_subsystem.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 300), unreal.Rotator(0, 0, 0))
        sky_light.light_component.set_editor_property("real_time_capture", True)

    # The plain game mode spawns the free-flying default pawn, whatever the project's default game mode is.
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode", unreal.GameModeBase)

# Clear out the old bike, wheels, labels and player start before placing new ones.
for actor in actor_subsystem.get_all_level_actors():
    # The bike's own wheels go with the bike, so only loose wheels are removed by themselves.
    if isinstance(actor, unreal.RidgeWheel) and actor.get_attach_parent_actor():
        continue
    if isinstance(actor, (unreal.RidgeBikeAssembly, unreal.RidgeWheel, unreal.PlayerStart, unreal.TextRenderActor)):
        actor_subsystem.destroy_actor(actor)

bike = actor_subsystem.spawn_actor_from_class(unreal.RidgeBikeAssembly, unreal.Vector(0, 0, BIKE_HEIGHT), unreal.Rotator(0, 0, 0))
bike.set_actor_label("Bike_Greybox")

# One player start, 3 m out on the bike's left and looking at it (yaw 90 = facing +Y).
actor_subsystem.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(20, -300, 100), unreal.Rotator(0, 0, 90))

level_subsystem.save_current_level()
unreal.log("Built " + MAP_PATH)

# When run from the full editor with -ExecutePythonScript, close it again afterwards.
if "-QuitAfterScript" in unreal.SystemLibrary.get_command_line():
    unreal.SystemLibrary.quit_editor()
