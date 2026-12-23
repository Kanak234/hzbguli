"""
Imports SK_Rana_Verma, SK_NPC_Kurta, SK_NPC_Saree into /Game/Real3D/Characters/
and assigns real PBR materials to every slot (ZERO bare mannequins!).
"""
import os
import unreal

EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()

EXP_CHARS = r"F:\Projects\HazaribaghGaliz\Art\Export\Characters"

CHAR_MAT_MAP = {
    "M_Char_Skin":     "/Game/Real3D/Materials/M_Char_Skin",
    "M_Char_Lips":     "/Game/Real3D/Materials/M_Char_Lips",
    "M_Char_EyeDark":  "/Game/Real3D/Materials/M_Char_EyeDark",
    "M_Char_EyeWhite": "/Game/Real3D/Materials/M_Char_EyeWhite",
    "M_Char_Hair":     "/Game/Real3D/Materials/M_Char_Hair",
    "M_Char_Bindi":    "/Game/Real3D/Materials/M_Char_Bindi",
    "M_Rana_Jacket":   "/Game/Real3D/Materials/M_Char_RanaJacket",
    "M_Rana_Tee":      "/Game/Real3D/Materials/M_Char_RanaTee",
    "M_Rana_Jeans":    "/Game/Real3D/Materials/M_Char_RanaJeans",
    "M_Char_Belt":     "/Game/Real3D/Materials/M_Char_Belt",
    "M_Char_Shoe":     "/Game/Real3D/Materials/M_Char_Shoe",
    "M_Char_Sole":     "/Game/Real3D/Materials/M_Char_Sole",
    "M_Char_SoleDark": "/Game/Real3D/Materials/M_Char_SoleDark",
    "M_Char_Sandal":   "/Game/Real3D/Materials/M_Char_Sandal",
    "M_Kurta_Saffron": "/Game/Real3D/Materials/M_Char_Kurta",
    "M_Kurta_Pyjama":  "/Game/Real3D/Materials/M_Char_Pyjama",
    "M_Saree_Magenta": "/Game/Real3D/Materials/M_Char_Saree",
    "M_Saree_Gold":    "/Game/Real3D/Materials/M_Char_SareeGold",
    "M_Saree_Blouse":  "/Game/Real3D/Materials/M_Char_Blouse",
}


def import_char(name):
    fp = os.path.join(EXP_CHARS, f"{name}.fbx")
    dest = f"/Game/Real3D/Characters/{name}"
    task = unreal.AssetImportTask()
    task.filename = fp
    task.destination_path = dest
    task.destination_name = name
    task.replace_existing = True
    task.automated = True
    task.save = True
    opts = unreal.FbxImportUI()
    opts.import_mesh = True
    opts.import_as_skeletal = True
    opts.import_materials = False
    opts.import_textures = False
    opts.import_animations = False
    opts.create_physics_asset = False
    task.options = opts
    AT.import_asset_tasks([task])

    sk = None
    for ap in EAL.list_assets(dest, recursive=True):
        o = EAL.load_asset(ap)
        if isinstance(o, unreal.SkeletalMesh):
            sk = o
            break
    if not sk:
        unreal.log_error(f"[CHAR FAIL] {name} not found in {dest}")
        return

    smats = sk.get_editor_property("materials")
    assigned = 0
    for cm in smats:
        sn = str(cm.get_editor_property("material_slot_name"))
        found = None
        for key, mpath in CHAR_MAT_MAP.items():
            if key in sn:
                found = EAL.load_asset(mpath)
                break
        if found:
            cm.set_editor_property("material_interface", found)
            assigned += 1
        else:
            unreal.log_warning(f"[CHAR SLOT MISS] {name} slot='{sn}'")
    sk.set_editor_property("materials", smats)
    EAL.save_asset(sk.get_path_name())
    b = sk.get_bounds()
    unreal.log(f"[CHAR OK] {name} path={sk.get_path_name()} mats={assigned}/{len(smats)} ext=({b.box_extent.x:.1f},{b.box_extent.y:.1f},{b.box_extent.z:.1f})")


for nm in ("SK_Rana_Verma", "SK_NPC_Kurta", "SK_NPC_Saree"):
    import_char(nm)
unreal.log("=== CHAR IMPORT DONE ===")
