# Fixes Review-2 items cleanly and checks whether saved PA exists for SK_AutoRickshaw_V2.
import unreal
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary

for p in ("/Game/Vehicles/SK_AutoRickshaw_V2/SK_AutoRickshaw/SkeletalMeshes/SK_AutoRickshaw",
          "/Game/Vehicles/SK_AutoRickshaw_V2/SK_AutoRickshaw"):
    sk = EAL.load_asset(p)
    if sk:
        pa = sk.get_editor_property("physics_asset")
        skel = sk.get_editor_property("skeleton")
        unreal.log(f"[AUTO V2] {p} | PA={pa.get_path_name() if pa else 'NONE'} | Skel={skel.get_path_name() if skel else 'NONE'}")

# Also double-check every single character material slot & flag
for cname in ("SK_Rana_Verma", "SK_NPC_Kurta", "SK_NPC_Saree"):
    sk = EAL.load_asset(f"/Game/Real3D/Characters/{cname}/{cname}")
    if not sk:
        continue
    for i, sm in enumerate(sk.get_editor_property("materials")):
        mi = sm.get_editor_property("material_interface")
        sn = str(sm.get_editor_property("material_slot_name"))
        if mi and isinstance(mi, unreal.Material):
            ok = mi.get_editor_property("used_with_skeletal_mesh")
            if not ok:
                mi.set_editor_property("used_with_skeletal_mesh", True)
                MEL.recompile_material(mi)
                EAL.save_asset(mi.get_path_name())
                unreal.log(f"[CHAR FLAG FIXED] {mi.get_name()}")
        unreal.log(f"  [CHAR SLOT] {cname}[{i}] '{sn}' -> {mi.get_name() if mi else 'NULL'}")
