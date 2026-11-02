# Imports the third-party V10 reference model (Reference/V10_model/source/v10 final.fbx) into /Game/ThirdParty/V10Ref,
# one static mesh per part with its materials and textures. The parts are attached to the greybox bike's pivots by
# ARidgeBikeAssembly (bUseReferenceMeshes). Third-party content: Content/ThirdParty/ is git-ignored and must be
# replaced by our own models before the game is shared.
# Run it with: UnrealEditor.exe RidgeDrop.uproject -ExecutePythonScript="<path to this file>" -QuitAfterScript
import os
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
FBX = os.path.join(PROJECT, "Reference", "V10_model", "source", "v10 final.fbx")
DEST = "/Game/ThirdParty/V10Ref"

if not os.path.exists(FBX):
    raise RuntimeError("Reference model not found: " + FBX)

options = unreal.FbxImportUI()
options.import_mesh = True
options.import_as_skeletal = False
options.import_materials = True
options.import_textures = True
options.import_animations = False
options.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
# Keep every part separate, and keep them all in the model's own space, so one transform places them all.
options.static_mesh_import_data.combine_meshes = False
options.static_mesh_import_data.transform_vertex_to_absolute = True
options.static_mesh_import_data.bake_pivot_in_vertex = False
options.static_mesh_import_data.convert_scene = True
options.static_mesh_import_data.convert_scene_unit = True
options.static_mesh_import_data.auto_generate_collision = False
options.static_mesh_import_data.generate_lightmap_u_vs = False

task = unreal.AssetImportTask()
task.filename = FBX
task.destination_path = DEST
task.automated = True
task.replace_existing = True
task.save = True
task.options = options

unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
unreal.log("Imported %d assets into %s" % (len(task.imported_object_paths), DEST))

# When run from the full editor with -ExecutePythonScript, close it again afterwards.
if "-QuitAfterScript" in unreal.SystemLibrary.get_command_line():
    unreal.SystemLibrary.quit_editor()
