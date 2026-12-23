"""
Re-imports SK_{Rana_Verma,NPC_Kurta,NPC_Saree}_cm.fbx into their exact existing UE asset paths
so bone RefPose translations are pure Unreal centimeters (zero 0.01x squash!).
"""
import unreal

EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()

def reimport_char(nm):
    fbx = rf"F:\Projects\HazaribaghGaliz\Art\Export\Characters\{nm}_cm.fbx"
    dest_path = f"/Game/Real3D/Characters/{nm}"
    # Remove old retargeted anims referencing the 0.01x skeleton first so delete succeeds cleanly!
    anim_dir = f"/Game/Real3D/Characters/Anims/{nm}"
    if EAL.does_directory_exist(anim_dir):
        EAL.delete_directory(anim_dir)
    # Delete existing mesh/skeleton/pa so Interchange creates clean pure-cm RefBonePose!
    for suf in (f"{nm}", f"{nm}_Skeleton", f"{nm}_PhysicsAsset"):
        ap = f"{dest_path}/{suf}"
        if EAL.does_asset_exist(ap):
            EAL.delete_asset(ap)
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
        unreal.log(f"[REIMPORT CM OK] {nm}: origin={b.origin} ext={b.box_extent} mats={len(sm.materials)}")
    else:
        unreal.log_error(f"[REIMPORT CM FAIL] {nm}")

def main():
    for nm in ("SK_Rana_Verma", "SK_NPC_Kurta", "SK_NPC_Saree"):
        reimport_char(nm)
    unreal.log("=== REIMPORT CHARS CM COMPLETE ===")

if __name__ == "__main__":
    main()
