import unreal
EAL = unreal.EditorAssetLibrary
for nm in ("SK_Rana_Verma", "SK_NPC_Kurta", "SK_NPC_Saree"):
    sk = EAL.load_asset(f"/Game/Real3D/Characters/{nm}/{nm}")
    if sk:
        smats = sk.get_editor_property("materials")
        info = [(i, str(m.get_editor_property("material_slot_name")), m.get_editor_property("material_interface").get_name() if m.get_editor_property("material_interface") else "NONE") for i, m in enumerate(smats)]
        unreal.log(f"[CHAR SLOTS] {nm}: {info}")
m = EAL.load_asset("/Game/Real3D/Materials/M_Char_Skin")
if m:
    unreal.log(f"[MAT FLAG] M_Char_Skin used_with_skeletal_mesh={m.get_editor_property('used_with_skeletal_mesh')}")
