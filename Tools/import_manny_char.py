"""
Imports Manny-bound SK_*_Manny.fbx directly onto Epic's /Game/ThirdParty/Mannequins/Meshes/SK_Mannequin skeleton!
Usage: UnrealEditor-Cmd.exe ... -ExecutePythonScript=Tools/import_manny_char.py -- rishi|all
"""
import sys
import unreal

EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()

CHAR_MAP = {
    "rishi": "SK_Rana_Verma",
    "kishu": "SK_Kishu",
    "kurta": "SK_NPC_Kurta",
    "saree": "SK_NPC_Saree",
}

def imp_one(nm):
    fbx = rf"F:\Projects\HazaribaghGaliz\Art\Export\Characters\{nm}_Manny.fbx"
    dest = f"/Game/Real3D/Characters/{nm}"
    manny_skel = EAL.load_asset("/Game/ThirdParty/Mannequins/Meshes/SK_Mannequin")
    if not manny_skel:
        unreal.log_error("[FATAL] Could not load SK_Mannequin!")
        return
    # Remove old mesh & stale custom skeleton so UE binds cleanly onto SK_Mannequin!
    for suf in (f"{nm}", f"{nm}_Skeleton"):
        if EAL.does_asset_exist(f"{dest}/{suf}"):
            EAL.delete_asset(f"{dest}/{suf}")

    task = unreal.AssetImportTask()
    task.filename = fbx
    task.destination_path = dest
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
    opts.skeleton = manny_skel
    task.options = opts

    AT.import_asset_tasks([task])
    sm = EAL.load_asset(f"{dest}/{nm}")
    if sm:
        b = sm.get_bounds()
        unreal.log(f"[MANNY IMPORT OK] {nm} skel={sm.skeleton.get_name() if sm.skeleton else 'NONE'} ext={b.box_extent} mats={len(sm.materials)}")
    else:
        unreal.log_error(f"[MANNY IMPORT FAIL] {nm}")


def main():
    # Support env var or default rishi for single-hero verification first
    import os
    mode = os.environ.get("HG_MANNY_MODE", "rishi")
    keys = ["rishi", "kishu", "kurta", "saree"] if mode == "all" else [mode]
    for k in keys:
        imp_one(CHAR_MAP[k])
    unreal.log("=== MANNY CHAR IMPORT COMPLETE ===")


if __name__ == "__main__":
    main()
