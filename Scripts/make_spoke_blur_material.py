# Makes /Game/Bike/Materials/M_SpokeBlur: a see-through material for the blur disc a fast-spinning wheel shows in
# place of its spokes (ARidgeWheel). Parameters: Color (the spokes' colour) and Opacity (0 = clear).
# Run: UnrealEditor.exe RidgeDrop.uproject -ExecutePythonScript=C:/path/Scripts/make_spoke_blur_material.py
import unreal

PATH = "/Game/Bike/Materials"
NAME = "M_SpokeBlur"
tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary

if unreal.EditorAssetLibrary.does_asset_exist(PATH + "/" + NAME):
    unreal.EditorAssetLibrary.delete_asset(PATH + "/" + NAME)
mat = tools.create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property("two_sided", True)
color = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -400, 0)
color.set_editor_property("parameter_name", "Color")
color.set_editor_property("default_value", unreal.LinearColor(0.35, 0.35, 0.38, 1.0))
opacity = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -400, 250)
opacity.set_editor_property("parameter_name", "Opacity")
opacity.set_editor_property("default_value", 0.3)
mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)
mel.recompile_material(mat)
unreal.EditorAssetLibrary.save_asset(PATH + "/" + NAME)
unreal.log("SPOKEBLUR made " + mat.get_path_name())
unreal.SystemLibrary.quit_editor()
