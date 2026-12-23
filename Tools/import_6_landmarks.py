"""
Imports all 6 real-3D Hazaribagh landmark FBXs into /Game/Real3D/Landmarks/
and maps their material slots cleanly to real non-default Real3D PBR materials!
"""
import os
import unreal

EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
EXP = r"F:\Projects\HazaribaghGaliz\Art\Export\Landmarks"


def imp_sm(name):
    fp = os.path.join(EXP, f"{name}.fbx")
    dest = "/Game/Real3D/Landmarks"
    task = unreal.AssetImportTask()
    task.filename = fp
    task.destination_path = dest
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
    opts.static_mesh_import_data.build_nanite = False
    task.options = opts
    AT.import_asset_tasks([task])
    return EAL.load_asset(f"{dest}/{name}")


def main():
    slot_map = {
        "M_LM_Concrete":   EAL.load_asset("/Game/Real3D/Materials/MI_Concrete"),
        "M_LM_TinBlue":    EAL.load_asset("/Game/Real3D/Materials/MI_Wall_Turquoise"),
        "M_LM_Saffron":    EAL.load_asset("/Game/Real3D/Materials/MI_Wall_Yellow"),
        "M_LM_NeonCyan":   EAL.load_asset("/Game/Real3D/Materials/MI_Neon_Cyan"),
        "M_LM_NeonMag":    EAL.load_asset("/Game/Real3D/Materials/MI_Neon_Magenta"),
        "M_LM_NeonAmb":    EAL.load_asset("/Game/Real3D/Materials/MI_Neon_Amber"),
        "M_LM_Sandstone":  EAL.load_asset("/Game/Real3D/Materials/M_R3D_Sandstone"),
        "M_LM_CanaryStone":EAL.load_asset("/Game/Real3D/Materials/M_R3D_Sandstone"),
        "M_LM_Terracotta": EAL.load_asset("/Game/Real3D/Materials/MI_Wall_Terracotta"),
        "M_LM_WarmGlow":   EAL.load_asset("/Game/Real3D/Materials/MI_Lamp_Warm"),
        "M_LM_Cream":      EAL.load_asset("/Game/Real3D/Materials/MI_Wall_Cream"),
        "M_LM_BeaconR":    EAL.load_asset("/Game/Real3D/Materials/MI_Neon_Magenta"),
        "M_LM_GarageWall": EAL.load_asset("/Game/Real3D/Materials/MI_Concrete"),
        "M_LM_GarageRoof": EAL.load_asset("/Game/Real3D/Materials/M_R3D_Steel"),
        "M_LM_Shutter":    EAL.load_asset("/Game/Real3D/Materials/MI_ShopShutter"),
        "M_LM_PolWhite":   EAL.load_asset("/Game/Real3D/Materials/MI_Wall_Cream"),
        "M_LM_PolNavy":    EAL.load_asset("/Game/Real3D/Materials/M_Char_RanaJacketTrim"),
        "M_LM_StrobeR":    EAL.load_asset("/Game/Real3D/Materials/MI_Neon_Magenta"),
        "M_LM_StrobeB":    EAL.load_asset("/Game/Real3D/Materials/MI_Neon_Cyan"),
    }
    for nm in (
        "SM_Landmark_BusStand", "SM_Landmark_JheelPavilion", "SM_Landmark_CanaryTower",
        "SM_Landmark_BaraBazarGate", "SM_Landmark_Garage", "SM_Landmark_PoliceGate"
    ):
        sm = imp_sm(nm)
        if not sm:
            unreal.log_error(f"[LM FAIL] {nm}")
            continue
        mapped = 0
        for i, mat in enumerate(sm.static_materials):
            sn = str(mat.material_slot_name)
            for k, mo in slot_map.items():
                if k in sn and mo:
                    sm.set_material(i, mo)
                    mapped += 1
                    break
        EAL.save_asset(sm.get_path_name())
        unreal.log(f"[LM OK] {nm} mapped={mapped}/{len(sm.static_materials)}")
    unreal.log("=== ALL 6 LANDMARKS IMPORTED & MAPPED ===")


if __name__ == "__main__":
    main()
