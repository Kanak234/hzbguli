"""
Boosts Devanagari shop sign NightStrength so signs glow like crisp neon at rainy night,
without dimming daytime readability.
"""
import unreal

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary

def main():
    signs = [
        "MI_T_Sign_BholaChai",
        "MI_T_Sign_HzbTech",
        "MI_T_Sign_JantaMed",
        "MI_T_Sign_RanchiSilk",
        "MI_T_Sign_Canary",
        "MI_T_Sign_Sweets",
        "MI_T_Sign_Medical",
    ]
    # Also scan /Game/Real3D/Materials for any MI_T_Sign_* or Sign* material instance
    all_mats = EAL.list_assets("/Game/Real3D/Materials", recursive=True)
    updated = 0
    for ap in all_mats:
        nm = ap.split("/")[-1].split(".")[0]
        if "Sign" in nm or nm in signs:
            mi = EAL.load_asset(ap.split(".")[0])
            if isinstance(mi, unreal.MaterialInstanceConstant):
                MEL.set_material_instance_scalar_parameter_value(mi, "DayStrength", 0.85)
                MEL.set_material_instance_scalar_parameter_value(mi, "NightStrength", 26.0)
                EAL.save_asset(ap.split(".")[0])
                unreal.log(f"[SIGN GLOW] {nm} -> Day=0.85 Night=26.0")
                updated += 1
    unreal.log(f"=== BOOST SIGN GLOW DONE: {updated} instances updated ===")

if __name__ == "__main__":
    main()
