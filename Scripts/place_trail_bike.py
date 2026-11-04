# Frame step N1: puts the trail bike (ARidgeTrailBike, our own frame) in the bike workshop, 2 m to the right of the
# DH bike, standing on its tyres, and hides the DH bike (in game and in the editor; it is not deleted).
# Running it again moves the existing trail bike back into place instead of adding another one.
# Back up Content/Maps/Test/L_BikeWorkshop.umap first: this saves the level.
# Run: UnrealEditor.exe RidgeDrop.uproject -ExecCmds="py C:/path/Scripts/place_trail_bike.py"
import unreal

MAP_PATH = "/Game/Maps/Test/L_BikeWorkshop"
# The bike's origin is its bottom bracket: a 74.4 cm tyre and a 2.5 cm bottom bracket drop put it 34.7 cm up.
TRAIL_BIKE_LOCATION = unreal.Vector(0, 200, 34.7)

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
try:
    if not les.load_level(MAP_PATH):
        raise RuntimeError("Could not open " + MAP_PATH)
    actors = eas.get_all_level_actors()
    trail = [a for a in actors if isinstance(a, unreal.RidgeTrailBike)]
    if trail:
        bike = trail[0]
        bike.set_actor_location(TRAIL_BIKE_LOCATION, False, False)
    else:
        bike = eas.spawn_actor_from_class(unreal.RidgeTrailBike, TRAIL_BIKE_LOCATION, unreal.Rotator(0, 0, 0))
    bike.set_actor_label("TrailBike_OurFrame")
    for old in [a for a in actors if isinstance(a, unreal.RidgeBikeAssembly)]:
        old.set_actor_hidden_in_game(True)
        try:
            old.set_editor_property("hidden_ed", True)
            unreal.log("PLACE hid %s in the editor" % old.get_actor_label())
        except Exception as e:
            unreal.log("PLACE could not hide %s in the editor: %s" % (old.get_actor_label(), e))
        unreal.log("PLACE hid %s in game" % old.get_actor_label())
    les.save_current_level()
    unreal.log("PLACE done: trail bike at %s" % bike.get_actor_location())
except Exception as e:
    unreal.log_error("PLACE failed: %s" % e)
unreal.SystemLibrary.quit_editor()
