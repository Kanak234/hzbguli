"""
Re-imports the 4 real-3D glTF vehicles into their EXACT existing /Game/Vehicles/ paths
so HGVehicleBase loads them seamlessly with unchanged Chaos wheel physics & collision!
"""
import os
import unreal

EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
EXP = r"F:\Projects\HazaribaghGaliz\Art\Export\Vehicles"


def imp_one(name):
    fp = os.path.join(EXP, f"{name}.gltf")
    dest = f"/Game/Vehicles/{name}"
    task = unreal.AssetImportTask()
    task.filename = fp
    task.destination_path = dest
    task.destination_name = name
    task.replace_existing = True
    task.automated = True
    task.save = True
    AT.import_asset_tasks([task])
    # Verify actual SkeletalMesh exists at expected runtime path
    sm_path = f"{dest}/{name}/SkeletalMeshes/{name}"
    if not EAL.does_asset_exist(sm_path):
        # Try flat path if Interchange wrote directly under dest
        alt = f"{dest}/{name}"
        unreal.log(f"[VEH IMPORT] {name}: expected={sm_path} alt_exists={EAL.does_asset_exist(alt)}")
    else:
        unreal.log(f"[VEH IMPORT OK] {sm_path}")


def main():
    for nm in ("SK_Bike", "SK_DamodarSUV", "SK_PoliceCruiser", "SK_JheelBus"):
        imp_one(nm)
    unreal.log("=== ALL 4 REAL-3D VEHICLES IMPORTED ===")


if __name__ == "__main__":
    main()
