"""Create the sample's only material. Run from UE's PythonScript commandlet."""
import unreal as ue

path = "/Game/ArcLane/M_Ink"
assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
if not assets.does_asset_exist(path):
    mat = ue.AssetToolsHelpers.get_asset_tools().create_asset(
        "M_Ink", "/Game/ArcLane", ue.Material, ue.MaterialFactoryNew())
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
    edit = ue.MaterialEditingLibrary
    col = edit.create_material_expression(mat, ue.MaterialExpressionVertexColor, -380, 20)
    if not edit.connect_material_property(col, "", ue.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("Failed to connect the vertex color node")
    edit.recompile_material(mat)
    if not assets.save_loaded_asset(mat):
        raise RuntimeError("Could not save M_Ink")
ue.log("ARCLANE_MATERIAL_READY")
