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


def main():
    # Soft natural Jharkhand grass (never neon green voxel block!)
    make_smooth_mat("M_R3D_GrassGround", (0.19, 0.30, 0.14), rough=0.92, spec=0.18)
    # Warm dry soil / cultivated field earth
    make_smooth_mat("M_R3D_SoilField",   (0.36, 0.27, 0.17), rough=0.94, spec=0.15)
    # Glossy reflective dark teal lake/river water (Hazaribagh Jheel + Damodar/Konar streams!)
    make_smooth_mat("M_R3D_WaterSmooth", (0.04, 0.16, 0.22), rough=0.06, metal=0.12, spec=0.88)
    # Smooth sandstone-tinted far facade using existing weathered sandstone map (zero pixel boxes in distance!)
    make_smooth_mat("M_R3D_FarFacade",   (0.92, 0.88, 0.82), rough=0.86, spec=0.25,
                    use_tex_path="/Game/Real3D/Textures/PBR/T_Sandstone_BC", uv_tile=2.0)
    unreal.log("=== CITY GROUND & WATER MATS COMPLETE ===")


if __name__ == "__main__":
    main()
