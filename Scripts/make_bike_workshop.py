# Builds or updates the bike workshop test map /Game/Maps/Test/L_BikeWorkshop: a floor, light and sky,
# a front and a rear greybox wheel (ARidgeWheel) side by side at axle height 60 cm with a label over each,
# and a player start in front of them looking at their left (brake rotor) side.
# Play gives the free-flying default camera (WASD + mouse, E/Q up/down), not the bike.
# Running it again on an existing map replaces only the wheels, labels and player start; anything else is kept.
# Run it with: UnrealEditor.exe RidgeDrop.uproject -ExecutePythonScript="<path to this file>" -QuitAfterScript
import unreal

MAP_PATH = "/Game/Maps/Test/L_BikeWorkshop"
TEMPLATE = "/Engine/Maps/Templates/Template_Default"
CUBE = "/Engine/BasicShapes/Cube.Cube"

# Label, position along X, front or rear. 130 cm apart is about a DH bike's wheelbase.
WHEELS = [
    ("Wheel_Front", 65, unreal.RidgeWheelPosition.FRONT, "FRONT"),
    ("Wheel_Rear", -65, unreal.RidgeWheelPosition.REAR, "REAR"),
]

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

# Clear out the old wheels, labels and player start before placing new ones.
for actor in actor_subsystem.get_all_level_actors():
    if isinstance(actor, (unreal.RidgeWheel, unreal.PlayerStart, unreal.TextRenderActor)):
        actor_subsystem.destroy_actor(actor)

for label, x, position, caption in WHEELS:
    # The wheels stand in the X-Z plane, so they are seen side-on from the -Y (left) side.
    wheel = actor_subsystem.spawn_actor_from_class(unreal.RidgeWheel, unreal.Vector(x, 0, 60), unreal.Rotator(0, 0, 0))
    wheel.set_actor_label(label)
    # Setting Position runs the wheel's construction again, which applies the front or rear hub preset.
    wheel.set_editor_property("position", position)

    text = actor_subsystem.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(x, 0, 120), unreal.Rotator(0, 0, -90))
    text.set_actor_label(label + "_Label")
    text_render = text.get_editor_property("text_render")
    text_render.set_text(caption)
    text_render.set_editor_property("world_size", 12.0)
    text_render.set_editor_property("text_render_color", unreal.Color(r=20, g=20, b=20, a=255))
    text_render.set_editor_property("horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER)

# One player start, 3 m out on the left of the wheels and looking at them (yaw 90 = facing +Y).
actor_subsystem.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, -300, 100), unreal.Rotator(0, 0, 90))

level_subsystem.save_current_level()
unreal.log("Built " + MAP_PATH)

# When run from the full editor with -ExecutePythonScript, close it again afterwards.
if "-QuitAfterScript" in unreal.SystemLibrary.get_command_line():
    unreal.SystemLibrary.quit_editor()
