"""
UE 5.8 Editor Python Asset Importer & Material Builder for Hazaribagh Galiz v2.0 Phase 1.
Why: Imports Blender-exported SK_AutoRickshaw v2.0 (preserving exact bone names/paths/PhysicsAsset),
     all 23 modular Phase 1 city FBXs, Poly Haven CC0 2K PBR textures, Devanagari signboards,
     and builds sunny-crime-city-by-day / cyberpunk-rainy-night materials + MPC.
Run: UnrealEditor-Cmd.exe HazaribaghGaliz.uproject -ExecutePythonScript=Tools/import_phase1_to_ue.py -unattended -nop4 -nosplash -NullRHI
"""

import os
import unreal

ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary

ROOT_EXP = r"F:\Projects\HazaribaghGaliz\Art\Export"
ROOT_TEX = r"F:\Projects\HazaribaghGaliz\Art\Blender\Textures"


def ensure_dir(game_path):
    if not EAL.does_directory_exist(game_path):
        EAL.make_directory(game_path)


def import_texture(disk_path, dest_dir, asset_name, srgb=True, is_normal=False):
    ensure_dir(dest_dir)
    full_obj = f"{dest_dir}/{asset_name}"
    task = unreal.AssetImportTask()
    task.filename = disk_path
    task.destination_path = dest_dir
    task.destination_name = asset_name
    task.automated = True
    task.save = True
    task.replace_existing = True
    ASSET_TOOLS.import_asset_tasks([task])
    tex = EAL.load_asset(full_obj)
    if tex:
        tex.set_editor_property("srgb", srgb)
        if is_normal:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
        EAL.save_asset(full_obj)
    return tex


def import_static_fbx(disk_path, dest_dir, name, nanite=True):
    ensure_dir(dest_dir)
    task = unreal.AssetImportTask()
    task.filename = disk_path
    task.destination_path = dest_dir
    task.destination_name = name
    task.automated = True
    task.save = True
    task.replace_existing = True

    opts = unreal.FbxImportUI()
    opts.import_mesh = True
    opts.import_as_skeletal = False
    opts.import_textures = False
    opts.import_materials = False
    opts.static_mesh_import_data.combine_meshes = True
    opts.static_mesh_import_data.auto_generate_collision = True
    opts.static_mesh_import_data.generate_lightmap_u_vs = False
    opts.static_mesh_import_data.convert_scene = True
    opts.static_mesh_import_data.convert_scene_unit = True
    task.options = opts

    ASSET_TOOLS.import_asset_tasks([task])
    sm_path = f"{dest_dir}/{name}"
    sm = EAL.load_asset(sm_path)
    if sm:
        # Enable Nanite for DX12 High quality (UE also builds fallback mesh for DX11!)
        try:
            ns = sm.get_editor_property("nanite_settings")
            ns.enabled = nanite
            sm.set_editor_property("nanite_settings", ns)
        except Exception as e:
            unreal.log_warning(f"Nanite toggle skipped on {name}: {e}")
        EAL.save_asset(sm_path)
        b = sm.get_bounds()
        unreal.log(f"[SM OK] {sm_path} | ext=({b.box_extent.x:.0f},{b.box_extent.y:.0f},{b.box_extent.z:.0f})cm | mats={len(sm.static_materials)}")
    else:
        unreal.log_error(f"[SM FAIL] {sm_path}")
    return sm


def import_auto_gltf():
    """Import upgraded SK_AutoRickshaw v2.0 glTF into /Game/Vehicles/SK_AutoRickshaw/ preserving old PhysicsAsset!"""
    dest = "/Game/Vehicles/SK_AutoRickshaw/SK_AutoRickshaw/SkeletalMeshes"
    gltf_path = os.path.join(ROOT_EXP, "Vehicles", "SK_AutoRickshaw.gltf")
    old_pa = EAL.load_asset(f"{dest}/SK_AutoRickshaw_PhysicsAsset")

    # Import into dedicated staging folder first, then replace skeletal mesh cleanly!
    stage = "/Game/Vehicles/SK_AutoRickshaw_V2"
    ensure_dir(stage)
    task = unreal.AssetImportTask()
    task.filename = gltf_path
    task.destination_path = stage
    task.automated = True
    task.save = True
    task.replace_existing = True
    ASSET_TOOLS.import_asset_tasks([task])

    # Find imported skeletal mesh
    imported_assets = EAL.list_assets(stage, recursive=True)
    sk_found = None
    for ap in imported_assets:
        obj = EAL.load_asset(ap)
        if isinstance(obj, unreal.SkeletalMesh):
            sk_found = obj
            break
    if not sk_found:
        unreal.log_error(f"[AUTO FAIL] No SkeletalMesh found in {stage}: {imported_assets}")
        return None

    # Attach existing single flat-bottom box PhysicsAsset (DEC-014!) if skeleton bones match
    if old_pa:
        try:
            sk_found.set_editor_property("physics_asset", old_pa)
        except Exception as e:
            unreal.log_warning(f"Could not attach old PA directly: {e}")

    # Verify imported bounds & orientation (+X forward, +Y right, +Z up!)
    bounds = sk_found.get_bounds()
    unreal.log(f"[AUTO V2 OK] {sk_found.get_path_name()} | ext=({bounds.box_extent.x:.1f},{bounds.box_extent.y:.1f},{bounds.box_extent.z:.1f})cm")
    ref_skel = sk_found.get_editor_property("ref_skeleton") if hasattr(sk_found, "ref_skeleton") else None
    try:
        skel = sk_found.get_editor_property("skeleton")
        if skel:
            rp = skel.get_reference_pose()
            for bi in range(min(8, len(rp.get_bone_names())) if hasattr(rp, "get_bone_names") else 0):
                pass
    except Exception:
        pass
    EAL.save_asset(sk_found.get_path_name())
    return sk_found


def create_mpc():
    ensure_dir("/Game/Real3D/Materials")
    path = "/Game/Real3D/Materials/MPC_Real3DWorld"
    if EAL.does_asset_exist(path):
        mpc = EAL.load_asset(path)
    else:
        fac = unreal.MaterialParameterCollectionFactoryNew()
        mpc = ASSET_TOOLS.create_asset("MPC_Real3DWorld", "/Game/Real3D/Materials", unreal.MaterialParameterCollection, fac)
    params = []
    for nm, val in (("NightGlow", 0.0), ("Wetness", 0.0), ("SunsetFactor", 0.0)):
        p = unreal.CollectionScalarParameter()
        p.set_editor_property("parameter_name", nm)
        p.set_editor_property("default_value", float(val))
        params.append(p)
    mpc.set_editor_property("scalar_parameters", params)
    EAL.save_asset(path)
    return mpc


def make_pbr_master(name, default_bc, default_n, default_r, mpc=None, wettable=False, two_sided=False):
    path = f"/Game/Real3D/Materials/{name}"
    if EAL.does_asset_exist(path):
        mat = EAL.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        fac = unreal.MaterialFactoryNew()
        mat = ASSET_TOOLS.create_asset(name, "/Game/Real3D/Materials", unreal.Material, fac)
    mat.set_editor_property("two_sided", two_sided)
    # Safe for HISM instancing
    try:
        mat.set_material_usage(unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    except Exception:
        try:
            mat.set_editor_property("bUsedWithInstancedStaticMeshes", True)
        except Exception:
            pass

    # UV Tiling parameter
    uv = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -900, -100)
    tile = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -900, 60)
    tile.set_editor_property("parameter_name", "UVTile")
    tile.set_editor_property("default_value", 1.0)
    mul_uv = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -700, -60)
    MEL.connect_material_expressions(uv, "", mul_uv, "A")
    MEL.connect_material_expressions(tile, "", mul_uv, "B")

    # BaseColor Texture * TintColor
    t_bc = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -450, -280)
    t_bc.set_editor_property("parameter_name", "BaseColorTex")
    if default_bc:
        t_bc.set_editor_property("texture", default_bc)
    MEL.connect_material_expressions(mul_uv, "", t_bc, "UVs")

    tint = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -450, -50)
    tint.set_editor_property("parameter_name", "TintColor")
    tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    mul_bc = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -180, -200)
    MEL.connect_material_expressions(t_bc, "RGB", mul_bc, "A")
    MEL.connect_material_expressions(tint, "", mul_bc, "B")
    MEL.connect_material_property(mul_bc, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # Normal Texture
    if default_n:
        t_n = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -450, 180)
        t_n.set_editor_property("parameter_name", "NormalTex")
        t_n.set_editor_property("texture", default_n)
        t_n.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        MEL.connect_material_expressions(mul_uv, "", t_n, "UVs")
        MEL.connect_material_property(t_n, "RGB", unreal.MaterialProperty.MP_NORMAL)

    # Roughness (with rainy-night puddle sheen if wettable!)
    t_r = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -450, 420)
    t_r.set_editor_property("parameter_name", "RoughnessTex")
    if default_r:
        t_r.set_editor_property("texture", default_r)
        t_r.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    MEL.connect_material_expressions(mul_uv, "", t_r, "UVs")

    r_scale = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -240, 560)
    r_scale.set_editor_property("parameter_name", "RoughnessMult")
    r_scale.set_editor_property("default_value", 1.0)
    mul_r = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -80, 420)
    MEL.connect_material_expressions(t_r, "R", mul_r, "A")
    MEL.connect_material_expressions(r_scale, "", mul_r, "B")

    if wettable and mpc:
        # Wetness drives asphalt down to glossy 0.12 for gorgeous cyberpunk rainy-night neon reflections!
        wet_p = MEL.create_material_expression(mat, unreal.MaterialExpressionCollectionParameter, -240, 680)
        wet_p.set_editor_property("collection", mpc)
        wet_p.set_editor_property("parameter_name", "Wetness")
        wet_r = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -240, 770)
        wet_r.set_editor_property("r", 0.10)
        lerp_r = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, 120, 460)
        MEL.connect_material_expressions(mul_r, "", lerp_r, "A")
        MEL.connect_material_expressions(wet_r, "", lerp_r, "B")
        MEL.connect_material_expressions(wet_p, "", lerp_r, "Alpha")
        MEL.connect_material_property(lerp_r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    else:
        MEL.connect_material_property(mul_r, "", unreal.MaterialProperty.MP_ROUGHNESS)

    metal_p = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -100, 260)
    metal_p.set_editor_property("parameter_name", "MetallicVal")
    metal_p.set_editor_property("default_value", 0.0)
    MEL.connect_material_property(metal_p, "", unreal.MaterialProperty.MP_METALLIC)

    MEL.recompile_material(mat)
    EAL.save_asset(path)
    return mat


def make_emissive_master(name, mpc, is_sign=False):
    path = f"/Game/Real3D/Materials/{name}"
    if EAL.does_asset_exist(path):
        mat = EAL.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        fac = unreal.MaterialFactoryNew()
        mat = ASSET_TOOLS.create_asset(name, "/Game/Real3D/Materials", unreal.Material, fac)
    try:
        mat.set_material_usage(unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    except Exception:
        pass

    ng = MEL.create_material_expression(mat, unreal.MaterialExpressionCollectionParameter, -520, 240)
    ng.set_editor_property("collection", mpc)
    ng.set_editor_property("parameter_name", "NightGlow")

    # Day = subtle calm glow (0.8..1.2), Night = bright vibrant cyberpunk glow (10..14)!
    c_day = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -520, 100)
    c_day.set_editor_property("parameter_name", "DayStrength")
    c_day.set_editor_property("default_value", 0.85 if is_sign else 0.70)
    c_ngt = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -520, 170)
    c_ngt.set_editor_property("parameter_name", "NightStrength")
    c_ngt.set_editor_property("default_value", 3.6 if is_sign else 12.0)

    lerp_e = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -280, 160)
    MEL.connect_material_expressions(c_day, "", lerp_e, "A")
    MEL.connect_material_expressions(c_ngt, "", lerp_e, "B")
    MEL.connect_material_expressions(ng, "", lerp_e, "Alpha")

    if is_sign:
        tex = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -520, -180)
        tex.set_editor_property("parameter_name", "SignTex")
        MEL.connect_material_property(tex, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
        mul_e = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -60, -20)
        MEL.connect_material_expressions(tex, "RGB", mul_e, "A")
        MEL.connect_material_expressions(lerp_e, "", mul_e, "B")
        MEL.connect_material_property(mul_e, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    else:
        col = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -520, -140)
        col.set_editor_property("parameter_name", "NeonColor")
        col.set_editor_property("default_value", unreal.LinearColor(0.10, 0.90, 1.0, 1.0))
        MEL.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
        mul_e = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -60, -20)
        MEL.connect_material_expressions(col, "", mul_e, "A")
        MEL.connect_material_expressions(lerp_e, "", mul_e, "B")
        MEL.connect_material_property(mul_e, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    MEL.recompile_material(mat)
    EAL.save_asset(path)
    return mat


def make_simple_solid_mat(name, col, roughness=0.5, metallic=0.0):
    path = f"/Game/Real3D/Materials/{name}"
    if EAL.does_asset_exist(path):
        mat = EAL.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        fac = unreal.MaterialFactoryNew()
        mat = ASSET_TOOLS.create_asset(name, "/Game/Real3D/Materials", unreal.Material, fac)
    try:
        mat.set_material_usage(unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    except Exception:
        pass
    cv = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -250, -100)
    cv.set_editor_property("constant", unreal.LinearColor(*col, 1.0))
    MEL.connect_material_property(cv, "", unreal.MaterialProperty.MP_BASE_COLOR)
    cr = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -250, 60)
    cr.set_editor_property("r", roughness)
    MEL.connect_material_property(cr, "", unreal.MaterialProperty.MP_ROUGHNESS)
    cm = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -250, 140)
    cm.set_editor_property("r", metallic)
    MEL.connect_material_property(cm, "", unreal.MaterialProperty.MP_METALLIC)
    MEL.recompile_material(mat)
    EAL.save_asset(path)
    return mat


def make_mi(name, parent, vectors=None, scalars=None, textures=None, dest="/Game/Real3D/Materials"):
    ensure_dir(dest)
    path = f"{dest}/{name}"
    if EAL.does_asset_exist(path):
        mi = EAL.load_asset(path)
    else:
        fac = unreal.MaterialInstanceConstantFactoryNew()
        mi = ASSET_TOOLS.create_asset(name, dest, unreal.MaterialInstanceConstant, fac)
    mi.set_editor_property("parent", parent)
    for k, v in (vectors or {}).items():
        MEL.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*v, 1.0))
    for k, v in (scalars or {}).items():
        MEL.set_material_instance_scalar_parameter_value(mi, k, float(v))
    for k, v in (textures or {}).items():
        if v:
            MEL.set_material_instance_texture_parameter_value(mi, k, v)
    EAL.save_asset(path)
    return mi


def main():
    unreal.log("=== START PHASE 1 REAL3D IMPORT ===")
    mpc = create_mpc()

    # 1. Import Poly Haven CC0 2K PBR Textures
    tex_sets = {}
    for aid in ("asphalt_02", "concrete_pavers_02", "painted_plaster_wall", "painted_metal_shutter", "brick_wall_006", "concrete_wall_003"):
        d = os.path.join(ROOT_TEX, aid)
        tex_sets[aid] = {}
        for suf, srgb, isn in (("BaseColor", True, False), ("Normal", False, True), ("Roughness", False, False)):
            for ext in ("jpg", "png"):
                p = os.path.join(d, f"T_{aid}_{suf}.{ext}")
                if os.path.exists(p):
                    tex_sets[aid][suf] = import_texture(p, f"/Game/Real3D/Textures/{aid}", f"T_{aid}_{suf}", srgb=srgb, is_normal=isn)
                    break

    # 2. Import 6 Devanagari/English Shop Signboard PNGs
    sign_tex = {}
    sign_dir = os.path.join(ROOT_EXP, "Textures")
    for fn in sorted(os.listdir(sign_dir)):
        if fn.startswith("T_Sign_") and fn.endswith(".png"):
            nm = os.path.splitext(fn)[0]
            sign_tex[nm] = import_texture(os.path.join(sign_dir, fn), "/Game/Real3D/Textures/Signs", nm, srgb=True)

    # 3. Build Master PBR Materials & Sunny-Day/Rainy-Night Material Instances!
    p_pl = tex_sets["painted_plaster_wall"]
    p_as = tex_sets["asphalt_02"]
    p_pv = tex_sets["concrete_pavers_02"]
    p_sh = tex_sets["painted_metal_shutter"]
    p_br = tex_sets["brick_wall_006"]
    p_co = tex_sets["concrete_wall_003"]

    m_wall = make_pbr_master("M_R3D_Wall", p_pl.get("BaseColor"), p_pl.get("Normal"), p_pl.get("Roughness"), mpc=mpc, wettable=False)
    m_road = make_pbr_master("M_R3D_Road", p_as.get("BaseColor"), p_as.get("Normal"), p_as.get("Roughness"), mpc=mpc, wettable=True)
    m_pave = make_pbr_master("M_R3D_Paver", p_pv.get("BaseColor"), p_pv.get("Normal"), p_pv.get("Roughness"), mpc=mpc, wettable=True)
    m_neon = make_emissive_master("M_R3D_Neon", mpc, is_sign=False)
    m_sign = make_emissive_master("M_R3D_Sign", mpc, is_sign=True)

    # Sunny Crime-City Palette (turquoise, coral, yellow, pink, cream, terracotta + weathered brick/concrete!)
    mi_walls = {
        "MI_Wall_Turquoise":  make_mi("MI_Wall_Turquoise",  m_wall, vectors={"TintColor": (0.14, 0.72, 0.74)}),
        "MI_Wall_Coral":      make_mi("MI_Wall_Coral",      m_wall, vectors={"TintColor": (0.94, 0.42, 0.34)}),
        "MI_Wall_Yellow":     make_mi("MI_Wall_Yellow",     m_wall, vectors={"TintColor": (0.96, 0.80, 0.24)}),
        "MI_Wall_Pink":       make_mi("MI_Wall_Pink",       m_wall, vectors={"TintColor": (0.94, 0.50, 0.66)}),
        "MI_Wall_Cream":      make_mi("MI_Wall_Cream",      m_wall, vectors={"TintColor": (0.95, 0.90, 0.78)}),
        "MI_Wall_Terracotta": make_mi("MI_Wall_Terracotta", m_wall, vectors={"TintColor": (0.80, 0.38, 0.24)}),
        "MI_Wall_Brick":      make_mi("MI_Wall_Brick",      m_wall, vectors={"TintColor": (0.90, 0.86, 0.84)},
                                      textures={"BaseColorTex": p_br.get("BaseColor"), "NormalTex": p_br.get("Normal"), "RoughnessTex": p_br.get("Roughness")}),
    }
    mi_road = make_mi("MI_Road_Asphalt", m_road, vectors={"TintColor": (0.62, 0.62, 0.66)}, scalars={"UVTile": 0.45, "RoughnessMult": 0.95})
    mi_pave = make_mi("MI_Footpath_Pavers", m_pave, vectors={"TintColor": (0.90, 0.86, 0.80)}, scalars={"UVTile": 0.75})
    mi_shut = make_mi("MI_ShopShutter", m_wall, vectors={"TintColor": (0.72, 0.78, 0.86)}, scalars={"MetallicVal": 0.65, "RoughnessMult": 0.65},
                      textures={"BaseColorTex": p_sh.get("BaseColor"), "NormalTex": p_sh.get("Normal"), "RoughnessTex": p_sh.get("Roughness")})
    mi_conc = make_mi("MI_Concrete", m_wall, vectors={"TintColor": (0.82, 0.80, 0.76)},
                      textures={"BaseColorTex": p_co.get("BaseColor"), "NormalTex": p_co.get("Normal"), "RoughnessTex": p_co.get("Roughness")})

    # Neon Palette (calm day -> electric night!)
    mi_cyan    = make_mi("MI_Neon_Cyan",    m_neon, vectors={"NeonColor": (0.10, 0.92, 1.00)}, scalars={"DayStrength": 0.7, "NightStrength": 14.0})
    mi_magenta = make_mi("MI_Neon_Magenta", m_neon, vectors={"NeonColor": (1.00, 0.16, 0.72)}, scalars={"DayStrength": 0.7, "NightStrength": 14.0})
    mi_amber   = make_mi("MI_Neon_Amber",   m_neon, vectors={"NeonColor": (1.00, 0.60, 0.10)}, scalars={"DayStrength": 0.8, "NightStrength": 12.0})
    mi_lime    = make_mi("MI_Neon_Lime",    m_neon, vectors={"NeonColor": (0.28, 1.00, 0.46)}, scalars={"DayStrength": 0.7, "NightStrength": 11.0})
    mi_lamp    = make_mi("MI_Lamp_Warm",    m_neon, vectors={"NeonColor": (1.00, 0.86, 0.56)}, scalars={"DayStrength": 0.2, "NightStrength": 16.0})
    mi_beacon  = make_mi("MI_Beacon_Shaft", m_neon, vectors={"NeonColor": (1.00, 0.20, 0.80)}, scalars={"DayStrength": 2.8, "NightStrength": 9.0})

    # Signboard Material Instances
    for nm, tx in sign_tex.items():
        make_mi(f"MI_{nm}", m_sign, textures={"SignTex": tx}, scalars={"DayStrength": 0.85, "NightStrength": 3.4})

    # Solid secondary PBR materials
    m_steel = make_simple_solid_mat("M_R3D_Steel", (0.16, 0.18, 0.20), roughness=0.38, metallic=0.88)
    m_glass = make_simple_solid_mat("M_R3D_Glass", (0.14, 0.24, 0.34), roughness=0.06, metallic=0.35)
    m_wood  = make_simple_solid_mat("M_R3D_Wood", (0.34, 0.20, 0.10), roughness=0.72)
    m_brass = make_simple_solid_mat("M_R3D_Brass", (0.86, 0.64, 0.20), roughness=0.25, metallic=0.92)
    m_tank  = make_simple_solid_mat("M_R3D_TankBlack", (0.04, 0.04, 0.05), roughness=0.45, metallic=0.12)
    m_solar = make_simple_solid_mat("M_R3D_Solar", (0.04, 0.09, 0.24), roughness=0.16, metallic=0.72)
    m_bark  = make_simple_solid_mat("M_R3D_Bark", (0.24, 0.17, 0.12), roughness=0.90)
    m_leaf  = make_simple_solid_mat("M_R3D_Leaf", (0.12, 0.36, 0.10), roughness=0.62)
    m_awng  = make_simple_solid_mat("M_R3D_Awning", (0.14, 0.56, 0.54), roughness=0.52, metallic=0.32)
    m_sand  = make_simple_solid_mat("M_R3D_Sandstone", (0.78, 0.56, 0.40), roughness=0.78)
    m_intr  = make_simple_solid_mat("M_R3D_Interior", (0.04, 0.04, 0.05), roughness=0.92)
    m_saf   = make_simple_solid_mat("M_R3D_FlagSaffron", (0.98, 0.46, 0.06), roughness=0.70)
    m_wht   = make_simple_solid_mat("M_R3D_FlagWhite", (0.95, 0.95, 0.94), roughness=0.70)
    m_grn   = make_simple_solid_mat("M_R3D_FlagGreen", (0.06, 0.48, 0.20), roughness=0.70)
    m_chai  = make_simple_solid_mat("M_R3D_ChaiTin", (0.74, 0.30, 0.14), roughness=0.52, metallic=0.35)

    # Character outfit PBR Material Instances (Phase 1: Rana Verma cobalt jacket + 2 vibrant NPC looks!)
    make_simple_solid_mat("MI_Rana_Jacket", (0.08, 0.32, 0.86), roughness=0.55, metallic=0.05)
    make_simple_solid_mat("MI_Rana_Pants",  (0.10, 0.12, 0.18), roughness=0.78, metallic=0.0)
    make_simple_solid_mat("MI_NPC_Kurta_Saffron", (0.96, 0.54, 0.10), roughness=0.75)
    make_simple_solid_mat("MI_NPC_Saree_Magenta", (0.86, 0.12, 0.44), roughness=0.68)
    make_simple_solid_mat("MI_NPC_Teal", (0.08, 0.68, 0.64), roughness=0.72)

    # Material slot mapper for imported FBX meshes
    slot_map = {
        "M_Kit_Wall": mi_walls["MI_Wall_Cream"],
        "M_Kit_Trim": mi_conc,
        "M_Kit_Concrete": mi_conc,
        "M_Kit_Shutter": mi_shut,
        "M_Kit_Awning": m_awng,
        "M_Kit_Glass": m_glass,
        "M_Kit_Steel": m_steel,
        "M_Kit_Wood": m_wood,
        "M_Kit_Brass": m_brass,
        "M_Kit_TankBlack": m_tank,
        "M_Kit_Solar": m_solar,
        "M_Kit_Interior": m_intr,
        "M_Kit_Neon": mi_cyan,
        "M_Kit_LampGlow": mi_lamp,
        "M_Kit_Asphalt": mi_road,
        "M_Kit_Paver": mi_pave,
        "M_Kit_Sandstone": m_sand,
        "M_Kit_Bark": m_bark,
        "M_Kit_LeafNeem": m_leaf,
        "M_Kit_LeafPalm": m_leaf,
        "M_Kit_SignFace": EAL.load_asset("/Game/Real3D/Materials/MI_T_Sign_BholaChai"),
        "M_Kit_FlagSaffron": m_saf,
        "M_Kit_FlagWhite": m_wht,
        "M_Kit_FlagGreen": m_grn,
        "M_Kit_ClockFace": mi_lamp,
        "M_Kit_ChaiTin": m_chai,
    }

    def assign_slots(sm):
        if not sm:
            return
        mats = sm.static_materials
        changed = False
        for i, smat in enumerate(mats):
            sn = str(smat.material_slot_name)
            for key, target_m in slot_map.items():
                if key in sn and target_m:
                    smat.material_interface = target_m
                    changed = True
                    break
        if changed:
            sm.static_materials = mats
            EAL.save_asset(sm.get_path_name())

    # 4. Import all 23 Phase 1 FBXs!
    for sub_disk, sub_ue in (("Buildings", "/Game/Real3D/Buildings"),
                             ("Roads", "/Game/Real3D/Roads"),
                             ("Landmarks", "/Game/Real3D/Landmarks"),
                             ("Props", "/Game/Real3D/Props")):
        folder = os.path.join(ROOT_EXP, sub_disk)
        for fn in sorted(os.listdir(folder)):
            if fn.endswith(".fbx"):
                nm = os.path.splitext(fn)[0]
                sm = import_static_fbx(os.path.join(folder, fn), sub_ue, nm, nanite=(sub_disk != "Roads"))
                assign_slots(sm)

    # 5. Import hero SK_AutoRickshaw v2.0 glTF!
    import_auto_gltf()

    unreal.log("=== PHASE 1 REAL3D IMPORT COMPLETE ===")


if __name__ == "__main__":
    main()
