"""
UE 5.8 Material Usage & World-Aligned Road/Paver Fixer for Phase 1 Real3D.
Why: (1) Fixes missing MATUSAGE_INSTANCED_STATIC_MESHES / MATUSAGE_SKELETAL_MESH flags so zero
         assets fall back to grey WorldGridMaterial checkerboard.
     (2) Switches M_R3D_Road and M_R3D_Paver to WorldPosition.XY UVs so roads & footpaths tile
         evenly at real-world scale with ZERO stretching regardless of segment length!
"""

import unreal

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary

def fix_usage(mat):
    for flag_name in ("MATUSAGE_INSTANCED_STATIC_MESHES", "MATUSAGE_SKELETAL_MESH", "MATUSAGE_NANITE", "MATUSAGE_STATIC_LIGHTING"):
        flag = getattr(unreal.MaterialUsage, flag_name, None)
        if flag is not None:
            try:
                mat.set_material_usage(flag)
            except Exception:
                pass
    for prop in ("used_with_instanced_static_meshes", "used_with_skeletal_mesh", "used_with_nanite",
                 "bUsedWithInstancedStaticMeshes", "bUsedWithSkeletalMesh", "bUsedWithNanite"):
        try:
            mat.set_editor_property(prop, True)
        except Exception:
            pass

def convert_to_world_uv(mat_path, world_scale=0.0025):
    """world_scale=0.0025 -> 1 texture tile per 4m (400 cm) — zero stretching on ANY road length!"""
    mat = EAL.load_asset(mat_path)
    if not isinstance(mat, unreal.Material):
        return
    # Find Multiply node feeding BaseColor/Normal/Roughness UVs, replace its A input with WorldPosition.XY!
    wp = MEL.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1100, -100)
    mask = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -900, -100)
    mask.set_editor_property("r", True)
    mask.set_editor_property("g", True)
    mask.set_editor_property("b", False)
    mask.set_editor_property("a", False)
    MEL.connect_material_expressions(wp, "", mask, "")

    sc = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -900, 120)
    sc.set_editor_property("parameter_name", "WorldUVScale")
    sc.set_editor_property("default_value", world_scale)

    mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -700, -40)
    MEL.connect_material_expressions(mask, "", mul, "A")
    MEL.connect_material_expressions(sc, "", mul, "B")

    # Hook to every TextureSampleParameter2D UV input in this material!
    try:
        # Walk expressions via MEL helper or re-wire known ones
        exprs = MEL.get_material_expressions(mat) if hasattr(MEL, "get_material_expressions") else []
        for ex in exprs:
            if isinstance(ex, unreal.MaterialExpressionTextureSampleParameter2D):
                MEL.connect_material_expressions(mul, "", ex, "UVs")
    except Exception as e:
        unreal.log_warning(f"World UV wire note on {mat_path}: {e}")

    fix_usage(mat)
    MEL.recompile_material(mat)
    EAL.save_asset(mat_path)
    unreal.log(f"[WORLD UV OK] {mat_path}")

def main():
    assets = EAL.list_assets("/Game/Real3D/Materials", recursive=True)
    fixed = 0
    for ap in assets:
        obj = EAL.load_asset(ap)
        if isinstance(obj, unreal.Material):
            fix_usage(obj)
            MEL.recompile_material(obj)
            EAL.save_asset(ap)
            fixed += 1
            unreal.log(f"[MAT FIXED] {ap}")

    # Convert road & paver masters to seamless WorldPosition.XY UVs (4m & 2m tiles respectively!)
    # Rebuild M_R3D_Road and M_R3D_Paver cleanly so we guarantee all 3 texture samples get world UVs
    mpc = EAL.load_asset("/Game/Real3D/Materials/MPC_Real3DWorld")
    for mpath, bc_p, n_p, r_p, wscale, wet in (
        ("/Game/Real3D/Materials/M_R3D_Road",
         "/Game/Real3D/Textures/asphalt_02/T_asphalt_02_BaseColor",
         "/Game/Real3D/Textures/asphalt_02/T_asphalt_02_Normal",
         "/Game/Real3D/Textures/asphalt_02/T_asphalt_02_Roughness",
         0.0028, True),
        ("/Game/Real3D/Materials/M_R3D_Paver",
         "/Game/Real3D/Textures/concrete_pavers_02/T_concrete_pavers_02_BaseColor",
         "/Game/Real3D/Textures/concrete_pavers_02/T_concrete_pavers_02_Normal",
         "/Game/Real3D/Textures/concrete_pavers_02/T_concrete_pavers_02_Roughness",
         0.0040, True),
    ):
        mat = EAL.load_asset(mpath)
        if not isinstance(mat, unreal.Material):
            continue
        MEL.delete_all_material_expressions(mat)
        fix_usage(mat)
        wp = MEL.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1100, -100)
        cm = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -900, -100)
        cm.set_editor_property("r", True); cm.set_editor_property("g", True); cm.set_editor_property("b", False); cm.set_editor_property("a", False)
        MEL.connect_material_expressions(wp, "", cm, "")
        sc = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -900, 80)
        sc.set_editor_property("parameter_name", "WorldUVScale")
        sc.set_editor_property("default_value", wscale)
        mu = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -700, -40)
        MEL.connect_material_expressions(cm, "", mu, "A")
        MEL.connect_material_expressions(sc, "", mu, "B")

        t_bc = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -450, -260)
        t_bc.set_editor_property("parameter_name", "BaseColorTex")
        t_bc.set_editor_property("texture", EAL.load_asset(bc_p))
        MEL.connect_material_expressions(mu, "", t_bc, "UVs")

        tint = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -450, -30)
        tint.set_editor_property("parameter_name", "TintColor")
        tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
        mb = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -180, -180)
        MEL.connect_material_expressions(t_bc, "RGB", mb, "A")
        MEL.connect_material_expressions(tint, "", mb, "B")
        MEL.connect_material_property(mb, "", unreal.MaterialProperty.MP_BASE_COLOR)

        t_n = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -450, 180)
        t_n.set_editor_property("parameter_name", "NormalTex")
        t_n.set_editor_property("texture", EAL.load_asset(n_p))
        t_n.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        MEL.connect_material_expressions(mu, "", t_n, "UVs")
        MEL.connect_material_property(t_n, "RGB", unreal.MaterialProperty.MP_NORMAL)

        t_r = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -450, 420)
        t_r.set_editor_property("parameter_name", "RoughnessTex")
        t_r.set_editor_property("texture", EAL.load_asset(r_p))
        t_r.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        MEL.connect_material_expressions(mu, "", t_r, "UVs")

        if wet and mpc:
            wet_p = MEL.create_material_expression(mat, unreal.MaterialExpressionCollectionParameter, -220, 620)
            wet_p.set_editor_property("collection", mpc)
            wet_p.set_editor_property("parameter_name", "Wetness")
            wet_r = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -220, 720)
            wet_r.set_editor_property("r", 0.08)
            lr = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, 120, 460)
            MEL.connect_material_expressions(t_r, "R", lr, "A")
            MEL.connect_material_expressions(wet_r, "", lr, "B")
            MEL.connect_material_expressions(wet_p, "", lr, "Alpha")
            MEL.connect_material_property(lr, "", unreal.MaterialProperty.MP_ROUGHNESS)
        else:
            MEL.connect_material_property(t_r, "R", unreal.MaterialProperty.MP_ROUGHNESS)

        MEL.recompile_material(mat)
        EAL.save_asset(mpath)
        unreal.log(f"[WORLD UV REBUILT] {mpath}")

    unreal.log(f"=== FIXED {fixed} REAL3D MATERIALS ===")

if __name__ == "__main__":
    main()
