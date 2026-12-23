import unreal
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
for name in ("M_R3D_LeafNeem", "M_R3D_LeafPalm", "MI_WallAd_1", "MI_WallAd_2", "M_R3D_ClockFace", "M_R3D_IndianFlag"):
    m = EAL.load_asset(f"/Game/Real3D/Materials/{name}")
    if m and isinstance(m, unreal.Material):
        for flag in (unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, unreal.MaterialUsage.MATUSAGE_STATIC_LIGHTING):
            try:
                m.set_material_usage(flag)
            except Exception as e:
                unreal.log_warning(f"{name} flag err: {e}")
        m.set_editor_property("used_with_instanced_static_meshes", True)
        MEL.recompile_material(m)
        EAL.save_asset(m.get_path_name())
        unreal.log(f"[FIXED ISM] {name}")
