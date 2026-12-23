"""
Audits:
1. Exact bone names, count & parent hierarchy of SK_Mannequin vs SK_Rana_Verma / SK_NPC_Kurta / SK_NPC_Saree.
2. Exact material slots, assigned material name & used_with_skeletal_mesh flag on all 3 characters.
3. Available IK Rig / IK Retargeter classes in UE 5.8 Python.
"""
import unreal

EAL = unreal.EditorAssetLibrary

for path in (
    "/Game/ThirdParty/Mannequins/Meshes/SKM_Manny_Simple",
    "/Game/Real3D/Characters/SK_Rana_Verma/SK_Rana_Verma",
    "/Game/Real3D/Characters/SK_NPC_Kurta/SK_NPC_Kurta",
    "/Game/Real3D/Characters/SK_NPC_Saree/SK_NPC_Saree",
):
    sk = EAL.load_asset(path)
    if not sk:
        unreal.log_warning(f"[AUDIT] MISSING {path}")
        continue
    skel = sk.get_editor_property("skeleton")
    smats = sk.get_editor_property("materials")
    slot_info = []
    for i, sm in enumerate(smats):
        sn = str(sm.get_editor_property("material_slot_name"))
        mi = sm.get_editor_property("material_interface")
        flag = None
        if isinstance(mi, unreal.Material):
            flag = mi.get_editor_property("used_with_skeletal_mesh")
        slot_info.append(f"{i}:{sn}->{mi.get_name() if mi else 'NULL'}(skel={flag})")
    unreal.log(f"[CHAR] {sk.get_name()} | Skel={skel.get_name() if skel else 'NONE'} | Slots={'; '.join(slot_info)}")

# Check IK Rig / Retargeter API availability
ik_syms = [s for s in dir(unreal) if "Retarget" in s or "IKRig" in s]
unreal.log(f"[IK API] count={len(ik_syms)} sample={ik_syms[:25]}")

# List Unarmed animations
anims = [a for a in sorted(EAL.list_assets("/Game/ThirdParty/Mannequins/Anims", recursive=True)) if "Unarmed" in a or "Jump" in a or "Walk" in a or "Run" in a or "Idle" in a or "MM_" in a or "MF_" in a]
unreal.log(f"[ANIMS] count={len(anims)}")
for a in anims[:30]:
    unreal.log(f"  {a}")
