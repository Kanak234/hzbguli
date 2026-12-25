# Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.
"""
Updates ONLY material instance parameters (zero geometry/texture changes!) for the
bold retro-future Hazaribagh 2172 look:
- 6 strong contrasting house wall tones (so the city is NOT all beige!)
- Slightly cooler/darker slate road asphalt & footpath pavers so walls pop clearly
- Slightly brighter night shop signs & neon tubes for readable indigo/magenta nights
- Rebuilds ONLY M_ComicPostProcess (skips re-importing the 60 already-clean people FBXs).
"""

import os
import sys
import unreal

sys.path.insert(0, os.path.join(r"F:\Projects\HazaribaghGaliz", "Tools"))
import import_lowpoly_and_comic as ilp

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary

def main():
    # 1. Rebuild M_ComicPostProcess with 3-palette retro-future grading + anti-noise outlines
    ilp.make_comic_postprocess_material()

    # 2. Bold retro-future house front tones (material parameters ONLY — clear contrast against road!)
    bold_walls = {
        "MI_Wall_Turquoise":  (0.08, 0.66, 0.72), # vibrant turquoise
        "MI_Wall_Coral":      (0.92, 0.34, 0.24), # vivid vermilion/coral
        "MI_Wall_Yellow":     (0.96, 0.74, 0.14), # bold marigold yellow
        "MI_Wall_Pink":       (0.88, 0.24, 0.50), # bright rani-pink
        "MI_Wall_Cream":      (0.95, 0.90, 0.78), # crisp warm chalk cream
        "MI_Wall_Terracotta": (0.20, 0.32, 0.68), # bold indigo-cobalt accent block
        "MI_Wall_Brick":      (0.76, 0.42, 0.30), # warm spiced brick
    }
    for wn, rgb in bold_walls.items():
        mi = EAL.load_asset(f"/Game/Real3D/Materials/{wn}")
        if mi:
            MEL.set_material_instance_vector_parameter_value(mi, "TintColor", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
            MEL.set_material_instance_scalar_parameter_value(mi, "RoughnessMult", 1.02)
            EAL.save_asset(mi.get_path_name(), only_if_is_dirty=False)
            unreal.log(f"[BOLD WALL] {wn} -> {rgb}")

    # 3. Separate road & pavers cleanly from walls (cooler darker slate tone!)
    road_mi = EAL.load_asset("/Game/Real3D/Materials/MI_Road_Asphalt")
    if road_mi:
        MEL.set_material_instance_vector_parameter_value(road_mi, "TintColor", unreal.LinearColor(0.28, 0.32, 0.40, 1.0))
        EAL.save_asset(road_mi.get_path_name(), only_if_is_dirty=False)
        unreal.log("[ROAD TINT] Updated MI_Road_Asphalt to cool slate")

    paver_mi = EAL.load_asset("/Game/Real3D/Materials/MI_Footpath_Pavers")
    if paver_mi:
        MEL.set_material_instance_vector_parameter_value(paver_mi, "TintColor", unreal.LinearColor(0.62, 0.56, 0.52, 1.0))
        EAL.save_asset(paver_mi.get_path_name(), only_if_is_dirty=False)
        unreal.log("[PAVER TINT] Updated MI_Footpath_Pavers")

    # 4. Crisp night neon & warm shop light glow (08_neon_night fix!)
    for nn in ("MI_Neon_Cyan", "MI_Neon_Magenta", "MI_Neon_Amber", "MI_Neon_Lime", "MI_Lamp_Warm"):
        mi = EAL.load_asset(f"/Game/Real3D/Materials/{nn}")
        if mi:
            MEL.set_material_instance_scalar_parameter_value(mi, "NightStrength", 28.0)
            MEL.set_material_instance_scalar_parameter_value(mi, "DayStrength", 0.70)
            EAL.save_asset(mi.get_path_name(), only_if_is_dirty=False)
    for sn in ("MI_T_Sign_BholaChai", "MI_T_Sign_HzbTech", "MI_T_Sign_JantaMed", "MI_T_Sign_RanchiSilk", "MI_T_Sign_CanarySweets", "MI_T_Sign_DamodarHub"):
        mi = EAL.load_asset(f"/Game/Real3D/Materials/{sn}")
        if mi:
            MEL.set_material_instance_scalar_parameter_value(mi, "NightStrength", 8.5)
            EAL.save_asset(mi.get_path_name(), only_if_is_dirty=False)

    unreal.log("[BOLD PALETTES DONE]")

if __name__ == "__main__":
    main()
