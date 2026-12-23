"""
Creates 4 smooth, non-voxel, ISM-flagged materials for the whole-city Real 3D rollout (RELEASE_PUSH Step 2):
  - M_R3D_GrassGround  (lush smooth grass for rural/park/forest sectors)
  - M_R3D_SoilField    (warm dry earth / farmland for field sectors)
  - M_R3D_WaterSmooth  (glossy reflective teal-blue water for Hazaribagh Jheel & rivers)
  - M_R3D_FarFacade    (subtle multi-floor window grid texture for zero-pop distant buildings!)
"""
import os
import unreal

EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary


def make_smooth_mat(name, rgb, rough=0.88, metal=0.0, spec=0.35, use_tex_path=None, uv_tile=1.0):
    path = f"/Game/Real3D/Materials/{name}"
    mat = EAL.load_asset(path) if EAL.does_asset_exist(path) else AT.create_asset(name, "/Game/Real3D/Materials", unreal.Material, unreal.MaterialFactoryNew())
    MEL.delete_all_material_expressions(mat)
    for prop in ("used_with_instanced_static_meshes", "used_with_static_lighting", "used_with_skeletal_mesh"):
        try:
            mat.set_editor_property(prop, True)
        except Exception:
            pass

    if use_tex_path and EAL.does_asset_exist(use_tex_path):
        tex = EAL.load_asset(use_tex_path)
        uv = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -640, -100)
        uv.set_editor_property("u_tiling", uv_tile)
        uv.set_editor_property("v_tiling", uv_tile)
        ts = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -400, -100)
        ts.set_editor_property("texture", tex)
        MEL.connect_material_expressions(uv, "", ts, "UVs")
        tint = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -400, 120)
        tint.set_editor_property("constant", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
        mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -180, -40)
        MEL.connect_material_expressions(ts, "RGB", mul, "A")
        MEL.connect_material_expressions(tint, "", mul, "B")
        MEL.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    else:
        c = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -300, -60)
        c.set_editor_property("constant", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
        MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)

    r = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -220, 180)
    r.r = rough
    MEL.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)

    m = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -220, 260)
    m.r = metal
    MEL.connect_material_property(m, "", unreal.MaterialProperty.MP_METALLIC)

    s = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -220, 340)
    s.r = spec
    MEL.connect_material_property(s, "", unreal.MaterialProperty.MP_SPECULAR)

    MEL.recompile_material(mat)
    EAL.save_asset(path)
    unreal.log(f"[CITY MAT OK] {path}")


def import_tex(png_name):
    src = rf"F:\Projects\HazaribaghGaliz\Art\Export\Textures\PBR\{png_name}.png"
    dst = f"/Game/Real3D/Textures/PBR/{png_name}"
    if not os.path.exists(src):
        return None
    task = unreal.AssetImportTask()
    task.filename = src
    task.destination_path = "/Game/Real3D/Textures/PBR"
    task.destination_name = png_name
    task.automated = True
    task.replace_existing = True
    task.save = True
    AT.import_asset_tasks([task])
    return dst


def main():
    g_tex = import_tex("T_Grass_Var")
    s_tex = import_tex("T_Soil_Var")
    w_tex = import_tex("T_FarFacade_Windows")

    # Deep natural Jharkhand grass with mottled noise variation (never washed-out white-green!)
    make_smooth_mat("M_R3D_GrassGround", (0.76, 0.80, 0.72), rough=0.93, spec=0.14,
                    use_tex_path=g_tex, uv_tile=1.8)
    # Rich dry soil / cultivated field earth with subtle furrow variation
    make_smooth_mat("M_R3D_SoilField",   (0.78, 0.72, 0.66), rough=0.95, spec=0.12,
                    use_tex_path=s_tex, uv_tile=2.0)
    # Glossy mirror-reflective deep teal-blue lake/river water (Hazaribagh Jheel + Damodar/Konar streams!)
    make_smooth_mat("M_R3D_WaterSmooth", (0.03, 0.16, 0.28), rough=0.04, metal=0.25, spec=1.0)
    # Far building facade with multi-floor window grid texture (ZERO flat boxes in distance!)
    make_smooth_mat("M_R3D_FarFacade",   (0.95, 0.92, 0.88), rough=0.84, spec=0.28,
                    use_tex_path=w_tex, uv_tile=2.5)
    unreal.log("=== CITY GROUND & WATER MATS COMPLETE ===")


if __name__ == "__main__":
    main()
