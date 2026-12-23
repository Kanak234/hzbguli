"""
Re-imports upgraded V3 character FBXs (pure cm, hidden covered body, thick clothes, sculpted hair, Kishu courier bag)
+ re-imports moire-free fabric PBR textures (uv_tile=1.5)
+ creates the 6 new SkeletalMesh-flagged materials (JacketTrim, KishuBag, KishuStrap, KishuHairTie, Buckle).
"""
import os
import unreal

EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary

PBR_DIR = r"F:\Projects\HazaribaghGaliz\Art\Export\Textures\PBR"


def set_flags(mat):
    for prop in ("used_with_skeletal_mesh", "used_with_instanced_static_meshes", "used_with_static_lighting"):
        try:
            mat.set_editor_property(prop, True)
        except Exception:
            pass


def import_tex(fp, pkg, name, srgb=True, is_normal=False):
    task = unreal.AssetImportTask()
    task.filename = fp
    task.destination_path = pkg
    task.destination_name = name
    task.replace_existing = True
    task.automated = True
    task.save = True
    AT.import_asset_tasks([task])
    tex = EAL.load_asset(f"{pkg}/{name}")
    if tex:
        tex.set_editor_property("srgb", srgb and not is_normal)
        if is_normal:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        EAL.save_asset(tex.get_path_name())
    return tex


def make_pbr_mat(name, bc_tex=None, n_tex=None, bc_rgb=(0.5, 0.5, 0.5), rough=0.62, metal=0.0, uv_tile=1.5, em_strength=0.0):
    path = f"/Game/Real3D/Materials/{name}"
    mat = EAL.load_asset(path) if EAL.does_asset_exist(path) else AT.create_asset(name, "/Game/Real3D/Materials", unreal.Material, unreal.MaterialFactoryNew())
    MEL.delete_all_material_expressions(mat)
    set_flags(mat)

    uv = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -780, -80)
    uv.set_editor_property("u_tiling", uv_tile)
    uv.set_editor_property("v_tiling", uv_tile)

    if bc_tex:
        tbc = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -480, -140)
        tbc.set_editor_property("texture", bc_tex)
        MEL.connect_material_expressions(uv, "", tbc, "UVs")
        MEL.connect_material_property(tbc, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    else:
        c = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -480, -140)
        c.set_editor_property("constant", unreal.LinearColor(bc_rgb[0], bc_rgb[1], bc_rgb[2], 1.0))
        MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)

    if n_tex:
        tn = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -480, 120)
        tn.set_editor_property("texture", n_tex)
        tn.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        MEL.connect_material_expressions(uv, "", tn, "UVs")
        MEL.connect_material_property(tn, "RGB", unreal.MaterialProperty.MP_NORMAL)

    rc = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -220, 260)
    rc.set_editor_property("r", rough)
    MEL.connect_material_property(rc, "", unreal.MaterialProperty.MP_ROUGHNESS)

    mc = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -220, 340)
    mc.set_editor_property("r", metal)
    MEL.connect_material_property(mc, "", unreal.MaterialProperty.MP_METALLIC)

    if em_strength > 0.0:
        ec = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -220, 420)
        ec.set_editor_property("constant", unreal.LinearColor(bc_rgb[0] * em_strength, bc_rgb[1] * em_strength, bc_rgb[2] * em_strength, 1.0))
        MEL.connect_material_property(ec, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    MEL.recompile_material(mat)
    EAL.save_asset(path)
    unreal.log(f"[MAT OK] {path}")
    return mat


def reimport_char(nm):
    fbx = rf"F:\Projects\HazaribaghGaliz\Art\Export\Characters\{nm}_cm.fbx"
    dest_path = f"/Game/Real3D/Characters/{nm}"
    EAL.make_directory(dest_path)
    task = unreal.AssetImportTask()
    task.filename = fbx
    task.destination_path = dest_path
    task.destination_name = nm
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
    sm = EAL.load_asset(f"{dest_path}/{nm}")
    if sm:
        b = sm.get_bounds()
        unreal.log(f"[REIMPORT V3 OK] {nm}: origin={b.origin} ext={b.box_extent} mats={len(sm.materials)}")
    else:
        unreal.log_error(f"[REIMPORT V3 FAIL] {nm}")


def main():
    tp = "/Game/Real3D/Textures/PBR"
    t_cn = import_tex(os.path.join(PBR_DIR, "T_Cloth_N.png"), tp, "T_Cloth_N", False, True)
    t_jk = import_tex(os.path.join(PBR_DIR, "T_Cloth_Jacket.png"), tp, "T_Cloth_Jacket", True, False)
    t_dn = import_tex(os.path.join(PBR_DIR, "T_Cloth_Denim.png"), tp, "T_Cloth_Denim", True, False)
    t_ku = import_tex(os.path.join(PBR_DIR, "T_Cloth_Kurta.png"), tp, "T_Cloth_Kurta", True, False)
    t_sa = import_tex(os.path.join(PBR_DIR, "T_Cloth_Saree.png"), tp, "T_Cloth_Saree", True, False)

    # Rebuild fabric materials at smooth low tiling (uv_tile=1.4 -> ZERO moire!)
    make_pbr_mat("M_Char_RanaJacket", t_jk, t_cn, rough=0.64, uv_tile=1.4)
    make_pbr_mat("M_Char_RanaJeans",  t_dn, t_cn, rough=0.84, uv_tile=1.6)
    make_pbr_mat("M_Char_Kurta",      t_ku, t_cn, rough=0.78, uv_tile=1.4)
    make_pbr_mat("M_Char_Saree",      t_sa, t_cn, rough=0.64, uv_tile=1.5)

    # New trim/detail materials (ALL SkeletalMesh-flagged!)
    make_pbr_mat("M_Char_RanaJacketTrim",  bc_rgb=(0.05, 0.19, 0.48), rough=0.68)
    make_pbr_mat("M_Char_KishuJacketTrim", bc_rgb=(0.05, 0.25, 0.28), rough=0.66)
    make_pbr_mat("M_Char_KishuBag",        bc_rgb=(0.24, 0.15, 0.09), rough=0.62)
    make_pbr_mat("M_Char_KishuStrap",      bc_rgb=(0.12, 0.08, 0.05), rough=0.58)
    make_pbr_mat("M_Char_KishuHairTie",    bc_rgb=(0.08, 0.80, 0.90), rough=0.42)
    make_pbr_mat("M_Char_Buckle",          bc_rgb=(0.72, 0.66, 0.50), rough=0.28, metal=0.85)

    for nm in ("SK_Rana_Verma", "SK_Kishu", "SK_NPC_Kurta", "SK_NPC_Saree"):
        reimport_char(nm)
    unreal.log("=== REIMPORT ALL CHARS V3 COMPLETE ===")


if __name__ == "__main__":
    main()
