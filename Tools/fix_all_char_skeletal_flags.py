import unreal
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary

count = 0
for ap in sorted(EAL.list_assets("/Game/Real3D/Materials", recursive=False)):
    m = EAL.load_asset(ap)
    if isinstance(m, unreal.Material):
        m.set_editor_property("used_with_skeletal_mesh", True)
        m.set_editor_property("used_with_instanced_static_meshes", True)
        MEL.recompile_material(m)
        EAL.save_asset(m.get_path_name())
        unreal.log(f"[FLAGGED OK] {m.get_name()}")
        count += 1
unreal.log(f"=== FLAGGED {count} MASTER MATERIALS (SkeletalMesh + ISM) ===")
