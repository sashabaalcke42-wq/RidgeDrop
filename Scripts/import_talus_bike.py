# Imports the Talus bike (our own fictional enduro bike, made in Blender) into /Game/Bikes/Talus.
# Each moving group is one FBX with its origin on its pivot; RidgeBikeModel.cpp hangs them on the riding bike.
# Run: UnrealEditor.exe RidgeDrop.uproject -ExecCmds="py D:/Unreal/Dev/RidgeDrop/Scripts/import_talus_bike.py"
import glob, os
import unreal

SRC = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "SourceArt", "Bikes", "Talus")
DEST = "/Game/Bikes/Talus"

# The old FBX importer keeps our pivots and lets us scale Blender metres to Unreal centimetres.
unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
tasks = []
for f in sorted(glob.glob(os.path.join(SRC, "*.fbx"))):
    t = unreal.AssetImportTask()
    t.filename = f
    t.destination_path = DEST
    t.automated = True
    t.replace_existing = True
    t.save = True
    o = unreal.FbxImportUI()
    o.import_mesh = True
    o.import_as_skeletal = False
    o.import_materials = True
    o.import_textures = False
    o.import_animations = False
    o.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    sm = o.static_mesh_import_data
    sm.combine_meshes = True
    sm.auto_generate_collision = False
    sm.generate_lightmap_u_vs = False
    sm.import_uniform_scale = 100.0  # Blender metres -> Unreal centimetres
    t.options = o
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
n = 0
for f in sorted(glob.glob(os.path.join(SRC, "*.fbx"))):
    name = os.path.splitext(os.path.basename(f))[0]
    m = unreal.load_asset(DEST + "/" + name)
    if m is None:
        unreal.log_error("TALUS could not import " + name)
        continue
    b = m.get_bounds()
    unreal.log("TALUS %s size %.1f x %.1f x %.1f cm" % (name, b.box_extent.x * 2, b.box_extent.y * 2, b.box_extent.z * 2))
    n += 1
unreal.EditorAssetLibrary.save_directory(DEST)
unreal.log("TALUS imported %d meshes" % n)
if "-NoQuit" not in unreal.SystemLibrary.get_command_line():
    unreal.SystemLibrary.quit_editor()
