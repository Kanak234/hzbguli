"""
Imports Art/Export/Characters/SK_Kishu_cm.fbx into /Game/Real3D/Characters/SK_Kishu/SK_Kishu
and creates her 4 SkeletalMesh-flagged PBR materials (Jacket, Tee, Cargo, WristDevice).
"""
import unreal

EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary

def make_mat(pkg, name, rgb, rough=0.6, metal=0.0, emissive_strength=0.0):
    path = f"{pkg}/{name}"
    if EAL.does_asset_exist(path):
        mat = EAL.load_asset(path)
    else:
        mat = AT.create_asset(name, pkg, unreal.Material, unreal.MaterialFactoryNew())
    MEL.delete_all_material_expressions(mat)
    c = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -300, 0)
    c.constant = unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0)
    MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    r = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 140)
    r.r = rough
    MEL.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    m = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 220)
    m.r = metal
    MEL.connect_material_property(m, "", unreal.MaterialProperty.MP_METALLIC)
    if emissive_strength > 0.0:
        ec = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -300, 320)
        ec.constant = unreal.LinearColor(rgb[0] * emissive_strength, rgb[1] * emissive_strength, rgb[2] * emissive_strength, 1.0)
        MEL.connect_material_property(ec, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mat.set_editor_property("used_with_skeletal_mesh", True)
    MEL.recompile_material(mat)
    EAL.save_asset(path)
    unreal.log(f"[KISHU MAT] {path}")
    return mat

def main():
    mp = "/Game/Real3D/Materials"
    make_mat(mp, "M_Char_KishuJacket", (0.09, 0.44, 0.46), rough=0.58)
    make_mat(mp, "M_Char_KishuTee",    (0.11, 0.10, 0.14), rough=0.82)
    make_mat(mp, "M_Char_KishuCargo",  (0.16, 0.17, 0.14), rough=0.85)
    make_mat(mp, "M_Char_KishuWrist",  (0.08, 0.92, 1.00), rough=0.22, metal=0.35, emissive_strength=3.5)

    dest = "/Game/Real3D/Characters/SK_Kishu"
    EAL.make_directory(dest)
    task = unreal.AssetImportTask()
    task.filename = r"F:\Projects\HazaribaghGaliz\Art\Export\Characters\SK_Kishu_cm.fbx"
    task.destination_path = dest
    task.destination_name = "SK_Kishu"
    task.automated = True
    task.replace_existing = True
    task.save = True
    opts = unreal.FbxImportUI()
    opts.import_mesh = True
    opts.import_as_skeletal = True
    opts.import_animations = False
    opts.import_materials = False
    opts.import_textures = False
    opts.create_physics_asset = False
    task.options = opts
    AT.import_asset_tasks([task])

    sm = EAL.load_asset(f"{dest}/SK_Kishu")
    if sm:
        b = sm.get_bounds()
        unreal.log(f"[KISHU IMPORT OK] origin={b.origin} ext={b.box_extent} mats={len(sm.materials)}")
    else:
        unreal.log_error("[KISHU IMPORT FAIL]")

if __name__ == "__main__":
    main()
