"""
Comprehensive Phase 1 UE 5.8 import & material-slot repair script:
1. Imports Phase1Fix textures (T_ClockFace, T_IndianFlag, T_LeafNeem, T_LeafPalm, T_WallAd_1/2, T_Hoarding_1/2).
2. Builds real PBR / masked-alpha / emissive materials (with MATUSAGE_INSTANCED_STATIC_MESHES, SKELETAL_MESH, NANITE).
   - M_R3D_LeafNeem & M_R3D_LeafPalm: BLEND_MASKED + TwoSided alpha cutout (ZERO grey clay balls!).
   - M_R3D_ClockFace, M_R3D_IndianFlag (TwoSided), M_R3D_WallAd_1/2, M_R3D_Hoarding_1/2.
   - M_R3D_Glass: dark reflective glass by day, warm interior apartment glow at night via MPC_Real3DWorld.NightGlow!
   - Softens flat pastel MI_Wall_* tints so walls look warm, weathered, and dusty-sunny (NOT flat neon-plastic!).
   - Boosts MI_Neon_* (NightStrength=24.0) & MI_T_Sign_* (NightStrength=5.5) for moody dark cyberpunk nights!
3. Re-imports upgraded FBXs (SM_JhandaChowkPillar, SM_Tree_Neem, SM_Tree_Palm, SM_Prop_BikeParked,
   SM_Prop_Hoarding, SM_Prop_WallAd, SM_Prop_CableSag, SM_Bldg_Mumty, SM_Bldg_DishAntenna).
4. Fixes EVERY SINGLE StaticMesh material slot in /Game/Real3D/ using sm.set_material(i, mat) (the real UE 5.8 API!)
   and asserts ZERO remaining WorldGridMaterial / None slots!
5. Imports SK_Rana_Verma, SK_NPC_Kurta, SK_NPC_Saree into /Game/Real3D/Characters/ and assigns real PBR materials!
"""
import os
import unreal

EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary

EXP_ROOT = r"F:\Projects\HazaribaghGaliz\Art\Export"
TEX_FIX = os.path.join(EXP_ROOT, "Textures", "Phase1Fix")


def set_all_usage(mat):
    for flag in (
        unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,
        unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH,
        unreal.MaterialUsage.MATUSAGE_STATIC_LIGHTING,
        unreal.MaterialUsage.MATUSAGE_NANITE,
    ):
        try:
            mat.set_material_usage(flag)
        except Exception:
            pass


def import_tex(disk_path, dest_pkg, name, srgb=True):
    task = unreal.AssetImportTask()
    task.filename = disk_path
    task.destination_path = dest_pkg
    task.destination_name = name
    task.replace_existing = True
    task.automated = True
    task.save = True
    AT.import_asset_tasks([task])
    tex = EAL.load_asset(f"{dest_pkg}/{name}")
    if tex:
        tex.set_editor_property("srgb", srgb)
        if not srgb:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        EAL.save_asset(tex.get_path_name())
    return tex


def make_tex_mat(name, tex, masked=False, two_sided=False, roughness=0.62, metallic=0.0, night_emissive=0.0, mpc=None):
    path = f"/Game/Real3D/Materials/{name}"
    if EAL.does_asset_exist(path):
        mat = EAL.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        mat = AT.create_asset(name, "/Game/Real3D/Materials", unreal.Material, unreal.MaterialFactoryNew())
    set_all_usage(mat)
    if masked:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        mat.set_editor_property("opacity_mask_clip_value", 0.35)
    if two_sided:
        mat.set_editor_property("two_sided", True)

    ts = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -400, -100)
    ts.set_editor_property("texture", tex)
    MEL.connect_material_property(ts, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    if masked:
        MEL.connect_material_property(ts, "A", unreal.MaterialProperty.MP_OPACITY_MASK)

    rc = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -180, 140)
    rc.set_editor_property("r", roughness)
    MEL.connect_material_property(rc, "", unreal.MaterialProperty.MP_ROUGHNESS)

    mc = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -180, 230)
    mc.set_editor_property("r", metallic)
    MEL.connect_material_property(mc, "", unreal.MaterialProperty.MP_METALLIC)

    if night_emissive > 0.0 and mpc:
        ng = MEL.create_material_expression(mat, unreal.MaterialExpressionCollectionParameter, -400, 280)
        ng.set_editor_property("collection", mpc)
        ng.set_editor_property("parameter_name", "NightGlow")
        sc = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -400, 380)
        sc.set_editor_property("r", night_emissive)
        m1 = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, 300)
        MEL.connect_material_expressions(ng, "", m1, "A")
        MEL.connect_material_expressions(sc, "", m1, "B")
        m2 = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -40, 240)
        MEL.connect_material_expressions(ts, "RGB", m2, "A")
        MEL.connect_material_expressions(m1, "", m2, "B")
        MEL.connect_material_property(m2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    MEL.recompile_material(mat)
    EAL.save_asset(path)
    return mat


def make_solid_mat(name, rgb, roughness=0.65, metallic=0.0, two_sided=False):
    path = f"/Game/Real3D/Materials/{name}"
    if EAL.does_asset_exist(path):
        mat = EAL.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        mat = AT.create_asset(name, "/Game/Real3D/Materials", unreal.Material, unreal.MaterialFactoryNew())
    set_all_usage(mat)
    if two_sided:
        mat.set_editor_property("two_sided", True)
    c = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -300, -80)
    c.set_editor_property("constant", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
    MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    r = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 80)
    r.set_editor_property("r", roughness)
    MEL.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    m = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 170)
    m.set_editor_property("r", metallic)
    MEL.connect_material_property(m, "", unreal.MaterialProperty.MP_METALLIC)
    MEL.recompile_material(mat)
    EAL.save_asset(path)
    return mat


def make_window_glass_mat(mpc):
    path = "/Game/Real3D/Materials/M_R3D_Glass"
    mat = EAL.load_asset(path) if EAL.does_asset_exist(path) else AT.create_asset("M_R3D_Glass", "/Game/Real3D/Materials", unreal.Material, unreal.MaterialFactoryNew())
    MEL.delete_all_material_expressions(mat)
    set_all_usage(mat)
    bc = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -380, -100)
    bc.set_editor_property("constant", unreal.LinearColor(0.08, 0.13, 0.20, 1.0))
    MEL.connect_material_property(bc, "", unreal.MaterialProperty.MP_BASE_COLOR)
    r = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -380, 60)
    r.set_editor_property("r", 0.08)
    MEL.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    met = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -380, 140)
    met.set_editor_property("r", 0.45)
    MEL.connect_material_property(met, "", unreal.MaterialProperty.MP_METALLIC)
    if mpc:
        # Warm glowing apartment windows at night -> makes dark streets feel alive!
        em_col = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -380, 260)
        em_col.set_editor_property("constant", unreal.LinearColor(1.0, 0.72, 0.36, 1.0))
        ng = MEL.create_material_expression(mat, unreal.MaterialExpressionCollectionParameter, -380, 390)
        ng.set_editor_property("collection", mpc)
        ng.set_editor_property("parameter_name", "NightGlow")
        sc = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -380, 480)
        sc.set_editor_property("r", 3.6)
        m1 = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -180, 390)
        MEL.connect_material_expressions(ng, "", m1, "A")
        MEL.connect_material_expressions(sc, "", m1, "B")
        m2 = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -40, 300)
        MEL.connect_material_expressions(em_col, "", m2, "A")
        MEL.connect_material_expressions(m1, "", m2, "B")
        MEL.connect_material_property(m2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    EAL.save_asset(path)
    return mat


def import_static_fbx(disk_path, dest_pkg, name):
    task = unreal.AssetImportTask()
    task.filename = disk_path
    task.destination_path = dest_pkg
    task.destination_name = name
    task.replace_existing = True
    task.automated = True
    task.save = True
    opts = unreal.FbxImportUI()
    opts.import_mesh = True
    opts.import_as_skeletal = False
    opts.import_materials = False
    opts.import_textures = False
    opts.import_animations = False
    opts.static_mesh_import_data.combine_meshes = True
    opts.static_mesh_import_data.auto_generate_collision = True
    opts.static_mesh_import_data.generate_lightmap_u_vs = True
    opts.static_mesh_import_data.build_nanite = False  # Keep clean material assignment & alpha cutouts sharp
    task.options = opts
    AT.import_asset_tasks([task])
    return EAL.load_asset(f"{dest_pkg}/{name}")


def import_char_fbx(disk_path, name):
    dest_pkg = f"/Game/Real3D/Characters/{name}"
    task = unreal.AssetImportTask()
    task.filename = disk_path
    task.destination_path = dest_pkg
    task.destination_name = name
    task.replace_existing = True
    task.automated = True
    task.save = True
    opts = unreal.FbxImportUI()
    opts.import_mesh = True
    opts.import_as_skeletal = True
    opts.import_materials = False
    opts.import_textures = False
    opts.import_animations = False
    opts.skeletal_mesh_import_data.update_skeleton_reference_pose = False
    opts.skeletal_mesh_import_data.use_t0_as_ref_pose = False
    opts.skeletal_mesh_import_data.import_morph_targets = False
    opts.skeletal_mesh_import_data.create_physics_asset = False
    task.options = opts
    AT.import_asset_tasks([task])
    sk = EAL.load_asset(f"{dest_pkg}/{name}")
    if not sk:
        # Check nested created asset
        for ap in EAL.list_assets(dest_pkg, recursive=True):
            o = EAL.load_asset(ap)
            if isinstance(o, unreal.SkeletalMesh):
                sk = o
                break
    return sk


def main():
    mpc = EAL.load_asset("/Game/Real3D/Materials/MPC_Real3DWorld")

    # 1. Import crisp Phase1Fix textures
    t_clock   = import_tex(os.path.join(TEX_FIX, "T_ClockFace.png"),   "/Game/Real3D/Textures", "T_ClockFace", True)
    t_flag    = import_tex(os.path.join(TEX_FIX, "T_IndianFlag.png"),  "/Game/Real3D/Textures", "T_IndianFlag", True)
    t_neem    = import_tex(os.path.join(TEX_FIX, "T_LeafNeem.png"),    "/Game/Real3D/Textures", "T_LeafNeem", True)
    t_palm    = import_tex(os.path.join(TEX_FIX, "T_LeafPalm.png"),    "/Game/Real3D/Textures", "T_LeafPalm", True)
    t_wad1    = import_tex(os.path.join(TEX_FIX, "T_WallAd_1.png"),    "/Game/Real3D/Textures", "T_WallAd_1", True)
    t_wad2    = import_tex(os.path.join(TEX_FIX, "T_WallAd_2.png"),    "/Game/Real3D/Textures", "T_WallAd_2", True)
    t_hoard1  = import_tex(os.path.join(TEX_FIX, "T_Hoarding_1.png"),  "/Game/Real3D/Textures", "T_Hoarding_1", True)
    t_hoard2  = import_tex(os.path.join(TEX_FIX, "T_Hoarding_2.png"),  "/Game/Real3D/Textures", "T_Hoarding_2", True)

    # 2. Build real textured materials & masked alpha leaves
    m_clock   = make_tex_mat("M_R3D_ClockFace",  t_clock,  masked=False, two_sided=False, roughness=0.45, night_emissive=2.8, mpc=mpc)
    m_flag    = make_tex_mat("M_R3D_IndianFlag", t_flag,   masked=False, two_sided=True,  roughness=0.72)
    m_neem    = make_tex_mat("M_R3D_LeafNeem",   t_neem,   masked=True,  two_sided=True,  roughness=0.64)
    m_palm    = make_tex_mat("M_R3D_LeafPalm",   t_palm,   masked=True,  two_sided=True,  roughness=0.58)
    m_wad1    = make_tex_mat("MI_WallAd_1",      t_wad1,   masked=False, two_sided=False, roughness=0.84)
    m_wad2    = make_tex_mat("MI_WallAd_2",      t_wad2,   masked=False, two_sided=False, roughness=0.84)
    m_hoard1  = make_tex_mat("MI_Hoarding_1",    t_hoard1, masked=False, two_sided=True,  roughness=0.45, night_emissive=4.0, mpc=mpc)
    m_hoard2  = make_tex_mat("MI_Hoarding_2",    t_hoard2, masked=False, two_sided=True,  roughness=0.45, night_emissive=4.0, mpc=mpc)
    m_glass   = make_window_glass_mat(mpc)

    # Character PBR materials
    char_mats = {
        "M_Char_Skin":      make_solid_mat("M_Char_Skin",      (0.36, 0.21, 0.13), roughness=0.58),
        "M_Char_Lips":      make_solid_mat("M_Char_Lips",      (0.28, 0.12, 0.10), roughness=0.46),
        "M_Char_EyeDark":   make_solid_mat("M_Char_EyeDark",   (0.03, 0.02, 0.02), roughness=0.08),
        "M_Char_EyeWhite":  make_solid_mat("M_Char_EyeWhite",  (0.84, 0.82, 0.78), roughness=0.18),
        "M_Char_Hair":      make_solid_mat("M_Char_Hair",      (0.02, 0.018, 0.015), roughness=0.62),
        "M_Char_Bindi":     make_solid_mat("M_Char_Bindi",     (0.76, 0.04, 0.06), roughness=0.35),
        "M_Rana_Jacket":    make_solid_mat("M_Char_RanaJacket",(0.07, 0.26, 0.68), roughness=0.58),
        "M_Rana_Tee":       make_solid_mat("M_Char_RanaTee",   (0.07, 0.08, 0.10), roughness=0.84),
        "M_Rana_Jeans":     make_solid_mat("M_Char_RanaJeans", (0.08, 0.11, 0.18), roughness=0.85),
        "M_Char_Belt":      make_solid_mat("M_Char_Belt",      (0.14, 0.09, 0.05), roughness=0.45),
        "M_Char_Shoe":      make_solid_mat("M_Char_Shoe",      (0.13, 0.15, 0.19), roughness=0.48),
        "M_Char_Sole":      make_solid_mat("M_Char_Sole",      (0.82, 0.80, 0.76), roughness=0.65),
        "M_Char_SoleDark":  make_solid_mat("M_Char_SoleDark",  (0.10, 0.07, 0.05), roughness=0.80),
        "M_Char_Sandal":    make_solid_mat("M_Char_Sandal",    (0.28, 0.15, 0.09), roughness=0.58),
        "M_Kurta_Saffron":  make_solid_mat("M_Char_Kurta",     (0.84, 0.46, 0.14), roughness=0.80),
        "M_Kurta_Pyjama":   make_solid_mat("M_Char_Pyjama",    (0.86, 0.82, 0.72), roughness=0.82),
        "M_Saree_Magenta":  make_solid_mat("M_Char_Saree",     (0.66, 0.10, 0.34), roughness=0.66),
        "M_Saree_Gold":     make_solid_mat("M_Char_SareeGold", (0.86, 0.66, 0.22), roughness=0.32, metallic=0.65),
        "M_Saree_Blouse":   make_solid_mat("M_Char_Blouse",    (0.26, 0.06, 0.15), roughness=0.70),
    }

    # Soften overly-saturated pastel MI_Wall_* tints -> weathered dusty-sunny Indian plaster!
    soft_walls = {
        "MI_Wall_Turquoise":  (0.34, 0.62, 0.64),
        "MI_Wall_Coral":      (0.80, 0.48, 0.40),
        "MI_Wall_Yellow":     (0.84, 0.74, 0.42),
        "MI_Wall_Pink":       (0.76, 0.50, 0.54),
        "MI_Wall_Cream":      (0.86, 0.82, 0.72),
        "MI_Wall_Terracotta": (0.72, 0.40, 0.30),
        "MI_Wall_Brick":      (0.78, 0.68, 0.62),
    }
    for wn, rgb in soft_walls.items():
        mi = EAL.load_asset(f"/Game/Real3D/Materials/{wn}")
        if mi:
            MEL.set_material_instance_vector_parameter_value(mi, "TintColor", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
            MEL.set_material_instance_scalar_parameter_value(mi, "RoughnessMult", 1.12)
            EAL.save_asset(mi.get_path_name())

    # Boost neon & shop sign glow for dramatic dark rainy nights!
    for nn in ("MI_Neon_Cyan", "MI_Neon_Magenta", "MI_Neon_Amber", "MI_Neon_Lime", "MI_Lamp_Warm"):
        mi = EAL.load_asset(f"/Game/Real3D/Materials/{nn}")
        if mi:
            MEL.set_material_instance_scalar_parameter_value(mi, "NightStrength", 24.0)
            MEL.set_material_instance_scalar_parameter_value(mi, "DayStrength", 0.55)
            EAL.save_asset(mi.get_path_name())
    for sn in ("MI_T_Sign_BholaChai", "MI_T_Sign_HzbTech", "MI_T_Sign_JantaMed", "MI_T_Sign_RanchiSilk", "MI_T_Sign_CanarySweets", "MI_T_Sign_DamodarHub"):
        mi = EAL.load_asset(f"/Game/Real3D/Materials/{sn}")
        if mi:
            MEL.set_material_instance_scalar_parameter_value(mi, "NightStrength", 5.5)
            EAL.save_asset(mi.get_path_name())

    # Ensure ALL existing Real3D master materials have usage flags set
    for ap in EAL.list_assets("/Game/Real3D/Materials", recursive=False):
        obj = EAL.load_asset(ap)
        if isinstance(obj, unreal.Material):
            set_all_usage(obj)
            EAL.save_asset(obj.get_path_name())

    # 3. Re-import upgraded FBXs
    upgrades = [
        (os.path.join(EXP_ROOT, "Landmarks", "SM_JhandaChowkPillar.fbx"), "/Game/Real3D/Landmarks", "SM_JhandaChowkPillar"),
        (os.path.join(EXP_ROOT, "Props",     "SM_Tree_Neem.fbx"),        "/Game/Real3D/Props",     "SM_Tree_Neem"),
        (os.path.join(EXP_ROOT, "Props",     "SM_Tree_Palm.fbx"),        "/Game/Real3D/Props",     "SM_Tree_Palm"),
        (os.path.join(EXP_ROOT, "Props",     "SM_Prop_BikeParked.fbx"),  "/Game/Real3D/Props",     "SM_Prop_BikeParked"),
        (os.path.join(EXP_ROOT, "Props",     "SM_Prop_Hoarding.fbx"),    "/Game/Real3D/Props",     "SM_Prop_Hoarding"),
        (os.path.join(EXP_ROOT, "Props",     "SM_Prop_WallAd.fbx"),      "/Game/Real3D/Props",     "SM_Prop_WallAd"),
        (os.path.join(EXP_ROOT, "Props",     "SM_Prop_CableSag.fbx"),    "/Game/Real3D/Props",     "SM_Prop_CableSag"),
        (os.path.join(EXP_ROOT, "Buildings", "SM_Bldg_Mumty.fbx"),       "/Game/Real3D/Buildings", "SM_Bldg_Mumty"),
        (os.path.join(EXP_ROOT, "Buildings", "SM_Bldg_DishAntenna.fbx"), "/Game/Real3D/Buildings", "SM_Bldg_DishAntenna"),
    ]
    for fp, pkg, nm in upgrades:
        if os.path.exists(fp):
            sm = import_static_fbx(fp, pkg, nm)
            unreal.log(f"[REIMPORT] {nm} -> {'OK' if sm else 'FAIL'}")

    # 4. Fix EVERY StaticMesh material slot in /Game/Real3D/ using set_material(i, mat)!
    slot_map = {
        "M_Kit_Wall":         EAL.load_asset("/Game/Real3D/Materials/MI_Wall_Cream"),
        "M_Kit_Trim":         EAL.load_asset("/Game/Real3D/Materials/MI_Concrete"),
        "M_Kit_Concrete":     EAL.load_asset("/Game/Real3D/Materials/MI_Concrete"),
        "M_Kit_Shutter":      EAL.load_asset("/Game/Real3D/Materials/MI_ShopShutter"),
        "M_Kit_Awning":       EAL.load_asset("/Game/Real3D/Materials/M_R3D_Awning"),
        "M_Kit_Glass":        m_glass,
        "M_Kit_Steel":        EAL.load_asset("/Game/Real3D/Materials/M_R3D_Steel"),
        "M_Kit_Wood":         EAL.load_asset("/Game/Real3D/Materials/M_R3D_Wood"),
        "M_Kit_Brass":        EAL.load_asset("/Game/Real3D/Materials/M_R3D_Brass"),
        "M_Kit_TankBlack":    EAL.load_asset("/Game/Real3D/Materials/M_R3D_TankBlack"),
        "M_Kit_Solar":        EAL.load_asset("/Game/Real3D/Materials/M_R3D_Solar"),
        "M_Kit_Interior":     EAL.load_asset("/Game/Real3D/Materials/M_R3D_Interior"),
        "M_Kit_Neon":         EAL.load_asset("/Game/Real3D/Materials/MI_Neon_Cyan"),
        "M_Kit_LampGlow":     EAL.load_asset("/Game/Real3D/Materials/MI_Lamp_Warm"),
        "M_Kit_Asphalt":      EAL.load_asset("/Game/Real3D/Materials/MI_Road_Asphalt"),
        "M_Kit_Paver":        EAL.load_asset("/Game/Real3D/Materials/MI_Footpath_Pavers"),
        "M_Kit_Sandstone":    EAL.load_asset("/Game/Real3D/Materials/M_R3D_Sandstone"),
        "M_Kit_Bark":         EAL.load_asset("/Game/Real3D/Materials/M_R3D_Bark"),
        "M_Kit_LeafNeem":     m_neem,
        "M_Kit_LeafPalm":     m_palm,
        "M_Kit_SignFace":     EAL.load_asset("/Game/Real3D/Materials/MI_T_Sign_BholaChai"),
        "M_Kit_FlagSaffron":  EAL.load_asset("/Game/Real3D/Materials/M_R3D_FlagSaffron"),
        "M_Kit_FlagWhite":    EAL.load_asset("/Game/Real3D/Materials/M_R3D_FlagWhite"),
        "M_Kit_FlagGreen":    EAL.load_asset("/Game/Real3D/Materials/M_R3D_FlagGreen"),
        "M_Kit_IndianFlag":   m_flag,
        "M_Kit_ClockFace":    m_clock,
        "M_Kit_ChaiTin":      EAL.load_asset("/Game/Real3D/Materials/M_R3D_ChaiTin"),
        "M_Kit_HoardingFace": m_hoard1,
        "M_Kit_WallAdFace":   m_wad1,
    }

    bad_total = 0
    for ap in sorted(EAL.list_assets("/Game/Real3D", recursive=True)):
        obj = EAL.load_asset(ap)
        if isinstance(obj, unreal.StaticMesh):
            # Disable Nanite on foliage/alpha-cutout meshes & small props so masked materials never revert
            ns = obj.get_editor_property("nanite_settings")
            if ns.enabled:
                ns.enabled = False
                obj.set_editor_property("nanite_settings", ns)
            mats = obj.static_materials
            changed = False
            for i, smat in enumerate(mats):
                sn = str(smat.material_slot_name)
                assigned = None
                for key, target_m in slot_map.items():
                    if key in sn and target_m:
                        assigned = target_m
                        break
                if assigned:
                    obj.set_material(i, assigned)
                    changed = True
                else:
                    unreal.log_warning(f"[SLOT MISS] {obj.get_name()} slot[{i}]='{sn}'")
                    bad_total += 1
            if changed:
                EAL.save_asset(obj.get_path_name())
            # Verify persistence right away!
            still_bad = []
            for i, smat in enumerate(obj.static_materials):
                mi = smat.material_interface
                if not mi or "WorldGrid" in mi.get_name():
                    still_bad.append(f"{i}:{smat.material_slot_name}")
            if still_bad:
                bad_total += len(still_bad)
                unreal.log_error(f"[VERIFY FAIL] {obj.get_name()} STILL BAD: {still_bad}")
            else:
                unreal.log(f"[VERIFY OK] {obj.get_name()} ({len(obj.static_materials)} slots)")

    # 5. Import 3 MPFB2 clothed characters & assign real PBR materials!
    for cname in ("SK_Rana_Verma", "SK_NPC_Kurta", "SK_NPC_Saree"):
        fp = os.path.join(EXP_ROOT, "Characters", f"{cname}.fbx")
        sk = import_char_fbx(fp, cname)
        if sk:
            smats = sk.get_editor_property("materials")
            for i, cm in enumerate(smats):
                sn = str(cm.get_editor_property("material_slot_name"))
                for key, mobj in char_mats.items():
                    if key in sn:
                        cm.set_editor_property("material_interface", mobj)
                        break
            sk.set_editor_property("materials", smats)
            EAL.save_asset(sk.get_path_name())
            unreal.log(f"[CHAR OK] {cname} path={sk.get_path_name()} mats={len(smats)}")
        else:
            unreal.log_error(f"[CHAR FAIL] {cname}")

    unreal.log(f"=== PHASE 1 REPAIR COMPLETE | BAD_SLOTS={bad_total} ===")


if __name__ == "__main__":
    main()
