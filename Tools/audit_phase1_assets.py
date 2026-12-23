"""
Diagnostic audit of SK_AutoRickshaw_V2 bones/PhysicsAsset AND every StaticMesh material slot in /Game/Real3D/.
"""
import unreal

EAL = unreal.EditorAssetLibrary

# 1. Inspect SK_AutoRickshaw_V2 vs old SK_AutoRickshaw
for path in (
    "/Game/Vehicles/SK_AutoRickshaw/SK_AutoRickshaw/SkeletalMeshes/SK_AutoRickshaw",
    "/Game/Vehicles/SK_AutoRickshaw_V2/SK_AutoRickshaw/SkeletalMeshes/SK_AutoRickshaw",
):
    sk = EAL.load_asset(path)
    if not sk:
        unreal.log(f"[AUDIT] Missing {path}")
        continue
    b = sk.get_bounds()
    pa = sk.get_editor_property("physics_asset")
    skel = sk.get_editor_property("skeleton")
    unreal.log(f"[SK] {path} | origin=({b.origin.x:.1f},{b.origin.y:.1f},{b.origin.z:.1f}) ext=({b.box_extent.x:.1f},{b.box_extent.y:.1f},{b.box_extent.z:.1f}) | PA={pa.get_path_name() if pa else 'NONE'} | Skel={skel.get_path_name() if skel else 'NONE'}")

# Inspect PhysicsAsset bodies via C++ or safe reflection
for pa_path in ("/Game/Vehicles/SK_AutoRickshaw/SK_AutoRickshaw/SkeletalMeshes/SK_AutoRickshaw_PhysicsAsset",):
    pa = EAL.load_asset(pa_path)
    if pa:
        unreal.log(f"[PA] {pa_path} props={[a for a in dir(pa) if 'body' in a.lower() or 'geom' in a.lower() or 'setup' in a.lower()]}")
        try:
            for bs in pa.skeletal_body_setups:
                unreal.log(f"  [PA BODY] {bs}")
        except Exception as e:
            unreal.log(f"  [PA INFO] cannot read skeletal_body_setups in Python: {e}")

# 2. Inspect EVERY StaticMesh material slot in /Game/Real3D/
for ap in sorted(EAL.list_assets("/Game/Real3D", recursive=True)):
    obj = EAL.load_asset(ap)
    if isinstance(obj, unreal.StaticMesh):
        mats = obj.static_materials
        ns = obj.get_editor_property("nanite_settings")
        bad = []
        slots = []
        for i, sm in enumerate(mats):
            mi = sm.material_interface
            mn = mi.get_name() if mi else "NULL_DEFAULT"
            slots.append(f"[{i}:{sm.material_slot_name}->{mn}]")
            if not mi or "WorldGrid" in mn or "Default" in mn:
                bad.append(f"{i}:{sm.material_slot_name}")
        unreal.log(f"[SM] {obj.get_name()} (nanite={ns.enabled}) | {' '.join(slots)}" + (f" | BAD={bad}" if bad else ""))
