# Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.
"""
Imports all 58 Low-Poly Comic Character FBX parts into /Game/Real3D/LowPolyPeople/,
creates M_LP_CharacterBase (tintable matte comic material) + M_LP_EmissiveBase (neon trims),
and builds the Comic Cel-Shading + Distance-Faded Ink Outline post-process material:
  /Game/Real3D/PostProcess/M_ComicPostProcess  (scalar param: ComicEnabled 0/1)

Run headless after verifying no RISHI build is running:
  UnrealEditor-Cmd.exe HazaribaghGaliz.uproject -run=pythonscript -script=Tools/import_lowpoly_and_comic.py -unattended -nopause -nosplash
"""

import os
import unreal

ROOT_DIR = r"F:\Projects\HazaribaghGaliz"
FBX_DIR = os.path.join(ROOT_DIR, "Art", "Export", "LowPolyPeople")
DEST_MESH = "/Game/Real3D/LowPolyPeople"
DEST_PP = "/Game/Real3D/PostProcess"

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary

def ensure_dir(path):
    if not eal.does_directory_exist(path):
        eal.make_directory(path)

def make_lp_base_material(name, is_emissive=False):
    pkg = f"{DEST_MESH}/{name}"
    if eal.does_asset_exist(pkg):
        mat = eal.load_asset(pkg)
    else:
        mat = asset_tools.create_asset(name, DEST_MESH, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(mat)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    tint = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -450, -100)
    tint.set_editor_property("parameter_name", "Tint")
    tint.set_editor_property("default_value", unreal.LinearColor(0.2, 0.45, 0.9, 1.0))

    rough = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -450, 120)
    rough.set_editor_property("r", 0.25 if is_emissive else 0.78)

    spec = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -450, 220)
    spec.set_editor_property("r", 0.35 if is_emissive else 0.18)

    mel.connect_material_property(tint, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)

    if is_emissive:
        mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -180, 60)
        strength = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -450, 320)
        strength.set_editor_property("parameter_name", "EmissiveStrength")
        strength.set_editor_property("default_value", 2.8)
        mel.connect_material_expressions(tint, "", mul, "A")
        mel.connect_material_expressions(strength, "", mul, "B")
        mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    # Ensure works on StaticMesh + ISM cleanly
    try:
        mat.set_editor_property("used_with_instanced_static_meshes", True)
    except Exception:
        pass

    mel.recompile_material(mat)
    eal.save_asset(pkg, only_if_is_dirty=False)
    unreal.log(f"[LP MAT] Saved {pkg}")
    return mat

def make_comic_postprocess_material():
    ensure_dir(DEST_PP)
    pkg = f"{DEST_PP}/M_ComicPostProcess"
    if eal.does_asset_exist(pkg):
        mat = eal.load_asset(pkg)
    else:
        mat = asset_tools.create_asset("M_ComicPostProcess", DEST_PP, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(mat)
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    for attr in ("BL_SCENE_COLOR_AFTER_TONEMAPPING", "BL_AFTER_TONEMAPPING", "BL_SCENE_COLOR_BEFORE_BLOOM"):
        if hasattr(unreal.BlendableLocation, attr):
            mat.set_editor_property("blendable_location", getattr(unreal.BlendableLocation, attr))
            break
    else:
        unreal.log(f"[COMIC PP] Using default blendable_location; available={[x for x in dir(unreal.BlendableLocation) if x.startswith('BL_')]}")

    # Scalar toggle: ComicEnabled (0 = raw scene, 1 = cel steps + ink outlines)
    enabled = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -520, -180)
    enabled.set_editor_property("parameter_name", "ComicEnabled")
    enabled.set_editor_property("default_value", 1.0)

    # Wire explicit SceneTexture nodes so PostProcessInput0, SceneDepth & WorldNormal are ALWAYS bound in Shipping!
    st_color = mel.create_material_expression(mat, unreal.MaterialExpressionSceneTexture, -520, -40)
    st_color.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    st_depth = mel.create_material_expression(mat, unreal.MaterialExpressionSceneTexture, -520, 100)
    st_depth.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_SCENE_DEPTH)
    st_norm = mel.create_material_expression(mat, unreal.MaterialExpressionSceneTexture, -520, 240)
    st_norm.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_WORLD_NORMAL)

    # Custom HLSL node: clean 3-step soft cel shading + distance-faded anti-flicker ink outlines!
    hlsl_code = r"""
float3 BaseCol = SceneCol.rgb;
if (Enabled < 0.01)
{
    return BaseCol;
}

float2 UV = GetDefaultSceneTextureUV(Parameters, 14);
float2 Texel = View.ViewSizeAndInvSize.zw;
float CenterDepth = SceneDepthIn.r;
float3 CenterN = SceneNormIn.rgb;

// Convert depth (cm) to metres
float DistM = CenterDepth * 0.01;

// Soft 3-step luminance banding (keeps colours rich & friendly; skips sky!)
float SkyMask = 1.0 - smoothstep(450.0, 900.0, DistM);
float Lum = dot(BaseCol, float3(0.2126, 0.7152, 0.0722));
float SafeLum = max(Lum, 0.002);
// 3 gentle comic steps with smooth anti-flicker transitions
float Band = (floor(SafeLum * 3.2) + 0.52) / 3.2;
// Preserve neon/bright highlights cleanly so signs & headlights keep glowing!
float HighlightKeep = smoothstep(0.65, 1.15, SafeLum);
float SteppedLum = lerp(lerp(SafeLum, Band, 0.42), SafeLum, HighlightKeep);
float3 CelCol = BaseCol * (SteppedLum / SafeLum);
// Subtle comic saturation pop
float CelLum = dot(CelCol, float3(0.2126, 0.7152, 0.0722));
CelCol = lerp(float3(CelLum, CelLum, CelLum), CelCol, 1.10);
CelCol = lerp(BaseCol, CelCol, SkyMask);

// Distance-faded thin ink outlines: crisp on nearby people & vehicles (0..28m), thinner 28..58m, zero on distant houses!
float OutlineFade = (1.0 - smoothstep(26.0, 58.0, DistM)) * SkyMask;
float Edge = 0.0;
if (OutlineFade > 0.01)
{
    float2 Off = Texel * 1.15;
    float dL = SceneTextureLookup(UV + float2(-Off.x, 0), 1, false).r;
    float dR = SceneTextureLookup(UV + float2( Off.x, 0), 1, false).r;
    float dU = SceneTextureLookup(UV + float2(0, -Off.y), 1, false).r;
    float dD = SceneTextureLookup(UV + float2(0,  Off.y), 1, false).r;
    float DepthDiff = (abs(dL - CenterDepth) + abs(dR - CenterDepth) + abs(dU - CenterDepth) + abs(dD - CenterDepth)) / max(CenterDepth, 120.0);
    float DepthEdge = smoothstep(0.085, 0.22, DepthDiff);

    float3 nL = SceneTextureLookup(UV + float2(-Off.x, 0), 8, false).rgb;
    float3 nR = SceneTextureLookup(UV + float2( Off.x, 0), 8, false).rgb;
    float3 nU = SceneTextureLookup(UV + float2(0, -Off.y), 8, false).rgb;
    float3 nD = SceneTextureLookup(UV + float2(0,  Off.y), 8, false).rgb;
    float NormDiff = length(nL - CenterN) + length(nR - CenterN) + length(nU - CenterN) + length(nD - CenterN);
    float NormEdge = smoothstep(0.82, 1.45, NormDiff);

    Edge = saturate(max(DepthEdge, NormEdge * 0.65)) * OutlineFade;
}

float3 InkCol = float3(0.045, 0.042, 0.068);
float3 FinalCol = lerp(CelCol, InkCol, Edge * 0.72);
return lerp(BaseCol, FinalCol, saturate(Enabled));
"""

    custom = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -140, 0)
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    custom.set_editor_property("description", "ComicCelAndInk")
    custom.set_editor_property("code", hlsl_code)

    inputs = []
    for nm in ("Enabled", "SceneCol", "SceneDepthIn", "SceneNormIn"):
        inp = unreal.CustomInput()
        inp.set_editor_property("input_name", nm)
        inputs.append(inp)
    custom.set_editor_property("inputs", inputs)

    mel.connect_material_expressions(enabled, "", custom, "Enabled")
    mel.connect_material_expressions(st_color, "Color", custom, "SceneCol")
    mel.connect_material_expressions(st_depth, "Color", custom, "SceneDepthIn")
    mel.connect_material_expressions(st_norm, "Color", custom, "SceneNormIn")
    mel.connect_material_property(custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    mel.recompile_material(mat)
    eal.save_asset(pkg, only_if_is_dirty=False)
    unreal.log(f"[COMIC PP] Saved {pkg}")
    return mat

def import_all_fbxs(base_mat, em_mat):
    ensure_dir(DEST_MESH)
    files = sorted([f for f in os.listdir(FBX_DIR) if f.lower().endswith(".fbx")])
    unreal.log(f"[LP IMPORT] Found {len(files)} FBX files in {FBX_DIR}")
    imported = 0
    for fn in files:
        src = os.path.join(FBX_DIR, fn)
        name = os.path.splitext(fn)[0]
        pkg = f"{DEST_MESH}/{name}"

        task = unreal.AssetImportTask()
        task.filename = src
        task.destination_path = DEST_MESH
        task.destination_name = name
        task.automated = True
        task.replace_existing = True
        task.save = True

        opts = unreal.FbxImportUI()
        opts.import_mesh = True
        opts.import_as_skeletal = False
        opts.import_materials = False
        opts.import_textures = False
        opts.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
        opts.static_mesh_import_data.combine_meshes = True
        opts.static_mesh_import_data.generate_lightmap_u_vs = False
        opts.static_mesh_import_data.auto_generate_collision = False
        opts.static_mesh_import_data.convert_scene = True
        opts.static_mesh_import_data.convert_scene_unit = True
        task.options = opts

        asset_tools.import_asset_tasks([task])
        sm = eal.load_asset(pkg)
        if sm and isinstance(sm, unreal.StaticMesh):
            # Assign our clean base comic material to every slot (emissive for M_LP_Neon!)
            sm_mats = sm.get_editor_property("static_materials")
            for idx, mslot in enumerate(sm_mats):
                sname = str(mslot.material_slot_name).lower()
                mslot.material_interface = em_mat if "neon" in sname else base_mat
            sm.set_editor_property("static_materials", sm_mats)
            eal.save_asset(pkg, only_if_is_dirty=False)
            imported += 1
        else:
            unreal.log_warning(f"[LP IMPORT] Failed to load StaticMesh {pkg}")
    unreal.log(f"[LP IMPORT DONE] {imported}/{len(files)} StaticMeshes ready in {DEST_MESH}")

def main():
    ensure_dir(DEST_MESH)
    base_mat = make_lp_base_material("M_LP_CharacterBase", is_emissive=False)
    em_mat = make_lp_base_material("M_LP_EmissiveBase", is_emissive=True)
    make_comic_postprocess_material()
    import_all_fbxs(base_mat, em_mat)
    unreal.log("[LOWPOLY IMPORT COMPLETE]")

if __name__ == "__main__":
    main()
