# Builds the bike workshop test map /Game/Maps/Test/L_BikeWorkshop: a floor, light and sky, one greybox
# wheel (ARidgeWheel) at axle height 60 cm, and a player start beside it looking straight at its side.
# Play gives the free-flying default camera (WASD + mouse, E/Q up/down), not the bike.
# Run it with: UnrealEditor.exe RidgeDrop.uproject -ExecutePythonScript="<path to this file>" -QuitAfterScript
import unreal

MAP_PATH = "/Game/Maps/Test/L_BikeWorkshop"
TEMPLATE = "/Engine/Maps/Templates/Template_Default"
CUBE = "/Engine/BasicShapes/Cube.Cube"

level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
    unreal.log_warning("L_BikeWorkshop already exists, leaving it alone.")
else:
    if not level_subsystem.new_level_from_template(MAP_PATH, TEMPLATE):
        raise RuntimeError("Could not create " + MAP_PATH)

    def has(actor_class):
        return any(isinstance(a, actor_class) for a in actor_subsystem.get_all_level_actors())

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

    # The wheel, axle 60 cm off the floor. It stands in the X-Z plane, so it is seen side-on from the -Y side.
    wheel = actor_subsystem.spawn_actor_from_class(unreal.load_class(None, "/Script/RidgeDrop.RidgeWheel"), unreal.Vector(0, 0, 60), unreal.Rotator(0, 0, 0))
    wheel.set_actor_label("Wheel_29in")

    # One player start, 2.5 m to the side of the wheel and looking at it (yaw 90 = facing +Y).
    for actor in actor_subsystem.get_all_level_actors():
        if isinstance(actor, unreal.PlayerStart):
            actor_subsystem.destroy_actor(actor)
    actor_subsystem.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, -250, 100), unreal.Rotator(0, 0, 90))

    # The plain game mode spawns the free-flying default pawn, whatever the project's default game mode is.
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode", unreal.GameModeBase)

    level_subsystem.save_current_level()
    unreal.log("Created " + MAP_PATH)

# When run from the full editor with -ExecutePythonScript, close it again afterwards.
if "-QuitAfterScript" in unreal.SystemLibrary.get_command_line():
    unreal.SystemLibrary.quit_editor()
