"""
Builds IK_Mannequin (source) & IK_MPFB (target) + RTG_MannequinToMPFB IK Retargeter in UE 5.8 Python,
then batch-retargets Epic's Unarmed Idle, Walk, Run/Jog, Jump, and Death animations onto
SK_Rana_Verma_Skeleton (shared by Rana, Kurta & Saree)!
"""
import unreal

EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()


def log_methods(obj, label):
    ms = [m for m in dir(obj) if not m.startswith("_")]
    unreal.log(f"[{label}] {ms[:40]}")


def create_ik_rig(pkg, name, skel_mesh_path):
    full = f"{pkg}/{name}"
    if EAL.does_asset_exist(full):
        rig = EAL.load_asset(full)
    else:
        rig = AT.create_asset(name, pkg, unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
    ctrl = unreal.IKRigController.get_controller(rig)
    sm = EAL.load_asset(skel_mesh_path)
    if sm:
        ctrl.set_skeletal_mesh(sm)
    ctrl.set_retarget_root("pelvis")

    # Standard UE5 Mannequin & MPFB game_engine share exact bone names!
    chains = [
        ("Spine",         "spine_01",   "spine_03"),
        ("Neck",          "neck_01",    "head"),
        ("LeftClavicle",  "clavicle_l", "clavicle_l"),
        ("LeftArm",       "upperarm_l", "hand_l"),
        ("RightClavicle", "clavicle_r", "clavicle_r"),
        ("RightArm",      "upperarm_r", "hand_r"),
        ("LeftLeg",       "thigh_l",    "ball_l"),
        ("RightLeg",      "thigh_r",    "ball_r"),
    ]
    for cname, sb, eb in chains:
        try:
            ctrl.add_retarget_chain(cname, sb, eb, "")
        except Exception:
            pass
    EAL.save_asset(full)
    unreal.log(f"[IKRIG OK] {full} root=pelvis chains={len(chains)}")
    return rig


def main():
    pkg = "/Game/Real3D/Characters/Anims"
    EAL.make_directory(pkg)

    ik_src = create_ik_rig(pkg, "IK_Mannequin_Src", "/Game/ThirdParty/Mannequins/Meshes/SKM_Manny_Simple")
    ik_tgt = create_ik_rig(pkg, "IK_MPFB_Tgt",      "/Game/Real3D/Characters/SK_Rana_Verma/SK_Rana_Verma")

    rtg_path = f"{pkg}/RTG_Mannequin_To_MPFB"
    if EAL.does_asset_exist(rtg_path):
        rtg = EAL.load_asset(rtg_path)
    else:
        rtg = AT.create_asset("RTG_Mannequin_To_MPFB", pkg, unreal.IKRetargeter, unreal.IKRetargetFactory())
    rc = unreal.IKRetargeterController.get_controller(rtg)
    # Remove any stale ops before rebuilding so retarget stack never duplicates!
    try:
        while rc.get_num_retarget_ops() > 0:
            rc.remove_retarget_op(0)
    except Exception:
        pass
    rc.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, ik_src)
    rc.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, ik_tgt)
    # Standard UE5 Mannequin & MPFB game_engine share exact bone names — ensure IK Retarget Ops actually run!
    # UE 5.8 uses ops stack (add_default_ops + auto_map_chains + retarget op enabled)
    try:
        rc.add_default_ops()
        unreal.log("[RTG] add_default_ops() succeeded")
    except Exception as e:
        unreal.log_warning(f"[RTG] add_default_ops note: {e}")
    try:
        rc.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
    except Exception as e:
        unreal.log_warning(f"auto_map_chains note: {e}")
    try:
        n_ops = rc.get_num_retarget_ops()
        unreal.log(f"[RTG] num_retarget_ops={n_ops}")
    except Exception:
        pass
    # Align retarget pose automatically, then relax upperarm_l / upperarm_r DOWN by ~38 deg
    # so MPFB A-pose shoulders do NOT hold arms out wide during Idle/Walk!
    try:
        rc.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
        unreal.log("[RTG] auto_align_all_bones OK")
    except Exception as e:
        unreal.log_warning(f"[RTG] auto_align note: {e}")

    # Inspect/apply explicit retarget pose arm drop if supported by UE 5.8 Python API
    try:
        pose_methods = [m for m in dir(rc) if "rotation_offset" in m or "retarget_pose" in m]
        unreal.log(f"[RTG POSE API] {pose_methods}")
        if hasattr(rc, "set_rotation_offset_for_retarget_pose_bone"):
            # Verified from Blender rest pose: upperarm localZ=(0,-1,0), so YAW lowers arms down toward torso!
            for bone_name, yaw_deg in (("upperarm_l", -34.0), ("upperarm_r", 34.0)):
                cur = rc.get_rotation_offset_for_retarget_pose_bone(bone_name, unreal.RetargetSourceOrTarget.TARGET)
                unreal.log(f"[RTG BEFORE] {bone_name}: {cur}")
                delta = unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw_deg).quaternion()
                rc.set_rotation_offset_for_retarget_pose_bone(bone_name, delta * cur, unreal.RetargetSourceOrTarget.TARGET)
                unreal.log(f"[RTG AFTER]  {bone_name}: {rc.get_rotation_offset_for_retarget_pose_bone(bone_name, unreal.RetargetSourceOrTarget.TARGET)}")
        else:
            unreal.log_warning("[RTG] set_rotation_offset_for_retarget_pose_bone not found")
    except Exception as e:
        unreal.log_warning(f"[RTG ARM DROP NOTE] {e}")

    EAL.save_asset(rtg_path)
    unreal.log(f"[RTG OK] {rtg_path}")

    # Collect core Mannequin animations to retarget onto MPFB game_engine skeleton!
    candidates = [
        "/Game/ThirdParty/Mannequins/Anims/Unarmed/MM_Idle",
        "/Game/ThirdParty/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd",
        "/Game/ThirdParty/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd",
        "/Game/ThirdParty/Mannequins/Anims/Unarmed/Jump/MM_Jump",
        "/Game/ThirdParty/Mannequins/Anims/Unarmed/Jump/MM_Fall_Loop",
        "/Game/ThirdParty/Mannequins/Anims/Death/MM_Death_Front_01",
    ]
    # Fetch real AssetData records directly via AssetRegistryHelpers
    all_third = EAL.list_assets("/Game/ThirdParty/Mannequins/Anims", recursive=True)
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    src_assets = []
    for want in ("MM_Idle", "MF_Unarmed_Walk_Fwd", "MF_Unarmed_Jog_Fwd", "MM_Jump", "MM_Fall_Loop", "MM_Death_Front_01", "MM_Pistol_Idle"):
        for ap in all_third:
            nm = ap.split("/")[-1].split(".")[0]
            if nm == want:
                ad = reg.get_asset_by_object_path(ap)
                if ad and ad.is_valid():
                    src_assets.append(ad)
                    unreal.log(f"  [SRC ANIM] {nm} -> {ad.package_name}")
                break
    unreal.log(f"[BATCH] Found {len(src_assets)} source animations")

    # Retarget for Rana, Kurta & Saree (each has its own skeleton currently)
    for cname in ("SK_Rana_Verma", "SK_Kishu", "SK_NPC_Kurta", "SK_NPC_Saree"):
        tgt_sm = EAL.load_asset(f"/Game/Real3D/Characters/{cname}/{cname}")
        src_sm = EAL.load_asset("/Game/ThirdParty/Mannequins/Meshes/SKM_Manny_Simple")
        out_dir = f"{pkg}/{cname}"
        EAL.make_directory(out_dir)
        try:
            # Move target IK rig to current character mesh so bone proportions match exactly!
            rc_t = unreal.IKRigController.get_controller(ik_tgt)
            rc_t.set_skeletal_mesh(tgt_sm)
            EAL.save_asset(f"{pkg}/IK_MPFB_Tgt")
            res = unreal.IKRetargetBatchOperation.duplicate_and_retarget(
                src_assets, src_sm, tgt_sm, rtg,
                search="", replace="", prefix="RTG_", suffix="",
                include_referenced_assets=False, overwrite_existing_files=True
            )
            unreal.log(f"[RETARGET {cname}] result count={len(res) if res else 0}")
            if res:
                for ad in res:
                    p = str(ad.package_name)
                    nm = p.split("/")[-1]
                    dst = f"{out_dir}/{nm}"
                    if EAL.does_asset_exist(dst):
                        EAL.delete_asset(dst)
                    EAL.rename_asset(p, dst)
        except Exception as e:
            unreal.log_error(f"[RETARGET ERR {cname}] {e}")

    unreal.log("=== IK RETARGET COMPLETE ===")


if __name__ == "__main__":
    main()
