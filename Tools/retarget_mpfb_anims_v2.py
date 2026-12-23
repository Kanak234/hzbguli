"""
Clean UE 5.8 IK Retargeter pipeline (no stale manual offsets, no procedural overwrite!).
1. Rebuilds IK_Mannequin_Src and IK_MPFB_Tgt on pure-cm skeletons.
2. Resets TARGET retarget pose cleanly, calls auto_align_all_bones(TARGET) to match MPFB A-pose -> Mannequin A-pose.
3. Prints exact bone rotation offsets so we can verify arm alignment mathematically.
4. Batch-retargets Epic's real Unarmed Idle, Walk, Jog, Jump, Fall, Death, Pistol_Idle onto all 4 characters!
"""
import unreal

EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
REG = unreal.AssetRegistryHelpers.get_asset_registry()


def create_or_update_ik_rig(pkg, name, skel_mesh_path):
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
    return rig


def inspect_pose(rc, label):
    for bn in ("clavicle_l", "upperarm_l", "lowerarm_l", "clavicle_r", "upperarm_r", "lowerarm_r", "thigh_l", "thigh_r"):
        try:
            q = rc.get_rotation_offset_for_retarget_pose_bone(bn, unreal.RetargetSourceOrTarget.TARGET)
            r = q.rotator()
            unreal.log(f"[RTG {label}] {bn:12s}: pitch={r.pitch:7.2f} yaw={r.yaw:7.2f} roll={r.roll:7.2f}")
        except Exception as e:
            unreal.log_warning(f"[RTG {label}] {bn}: {e}")


def main():
    pkg = "/Game/Real3D/Characters/Anims"
    src_sm_path = "/Game/ThirdParty/Mannequins/Meshes/SKM_Manny_Simple"
    src_sm = EAL.load_asset(src_sm_path)
    ik_src = create_or_update_ik_rig(pkg, "IK_Mannequin_Src", src_sm_path)
    ik_tgt = create_or_update_ik_rig(pkg, "IK_MPFB_Tgt", "/Game/Real3D/Characters/SK_Rana_Verma/SK_Rana_Verma")

    rtg_path = f"{pkg}/RTG_Mannequin_To_MPFB"
    rtg = EAL.load_asset(rtg_path) if EAL.does_asset_exist(rtg_path) else AT.create_asset("RTG_Mannequin_To_MPFB", pkg, unreal.IKRetargeter, unreal.IKRetargetFactory())
    rc = unreal.IKRetargeterController.get_controller(rtg)

    # Clear stale ops & reset retarget pose completely before rebuilding
    while rc.get_num_retarget_ops() > 0:
        rc.remove_retarget_op(0)

    rc.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, ik_src)
    rc.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, ik_tgt)
    try:
        rc.reset_retarget_pose(rc.get_current_retarget_pose_name(unreal.RetargetSourceOrTarget.TARGET), [], unreal.RetargetSourceOrTarget.TARGET)
        unreal.log("[RTG] reset_retarget_pose(TARGET) OK")
    except Exception as e:
        unreal.log_warning(f"[RTG] reset_retarget_pose note: {e}")

    # Log available alignment methods in UE 5.8
    rc.add_default_ops()
    rc.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
    unreal.log(f"[RTG] num_retarget_ops={rc.get_num_retarget_ops()}")
    for oi in range(rc.get_num_retarget_ops()):
        unreal.log(f"  op[{oi}]={rc.get_op_name(oi)} enabled={rc.get_retarget_op_enabled(oi)}")

    # Pure UE 5.8 auto-align TARGET A-pose to SOURCE Mannequin A-pose!
    try:
        rc.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
        unreal.log("[RTG] auto_align_all_bones(TARGET) OK")
    except Exception as e:
        unreal.log_warning(f"[RTG] auto_align_all_bones note: {e}")
    inspect_pose(rc, "AUTO_ALIGNED")

    # Apply tiny fallback shoulder drop ONLY if auto_align left upperarm_l/r at exact 0,0,0
    ul = rc.get_rotation_offset_for_retarget_pose_bone("upperarm_l", unreal.RetargetSourceOrTarget.TARGET).rotator()
    if abs(ul.pitch) < 1.0 and abs(ul.yaw) < 1.0 and abs(ul.roll) < 1.0:
        unreal.log_warning("[RTG] auto_align left upperarm_l at zero — check RetargetOp list!")

    EAL.save_asset(rtg_path)

    # Gather source animations
    all_third = EAL.list_assets("/Game/ThirdParty/Mannequins/Anims", recursive=True)
    src_assets = []
    for want in ("MM_Idle", "MF_Unarmed_Walk_Fwd", "MF_Unarmed_Jog_Fwd", "MM_Jump", "MM_Fall_Loop", "MM_Death_Front_01", "MM_Pistol_Idle"):
        for ap in all_third:
            nm = ap.split("/")[-1].split(".")[0]
            if nm == want:
                ad = REG.get_asset_by_object_path(ap)
                if ad and ad.is_valid():
                    src_assets.append(ad)
                    unreal.log(f"  [SRC] {nm} -> {ad.package_name}")
                break

    # Retarget onto all 4 pure-cm skeletons cleanly!
    for cname in ("SK_Rana_Verma", "SK_Kishu", "SK_NPC_Kurta", "SK_NPC_Saree"):
        tgt_sm = EAL.load_asset(f"/Game/Real3D/Characters/{cname}/{cname}")
        if not tgt_sm:
            unreal.log_error(f"[MISSING MESH] {cname}")
            continue
        out_dir = f"{pkg}/{cname}"
        EAL.make_directory(out_dir)

        rc_t = unreal.IKRigController.get_controller(ik_tgt)
        rc_t.set_skeletal_mesh(tgt_sm)
        EAL.save_asset(f"{pkg}/IK_MPFB_Tgt")

        # Update target mesh preview and re-align per-skeleton proportions
        rc.set_preview_mesh(unreal.RetargetSourceOrTarget.TARGET, tgt_sm)
        try:
            rc.reset_retarget_pose(rc.get_current_retarget_pose_name(unreal.RetargetSourceOrTarget.TARGET), [], unreal.RetargetSourceOrTarget.TARGET)
            rc.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
        except Exception:
            pass
        EAL.save_asset(rtg_path)

        res = unreal.IKRetargetBatchOperation.duplicate_and_retarget(
            src_assets, src_sm, tgt_sm, rtg,
            search="", replace="", prefix="RTG_", suffix="",
            include_referenced_assets=False, overwrite_existing_files=True
        )
        unreal.log(f"[RETARGET {cname}] count={len(res) if res else 0}")
        if res:
            for ad in res:
                p = str(ad.package_name)
                nm = p.split("/")[-1]
                dst = f"{out_dir}/{nm}"
                if p != dst:
                    if EAL.does_asset_exist(dst):
                        EAL.delete_asset(dst)
                    EAL.rename_asset(p, dst)
                EAL.save_asset(dst)

    unreal.log("=== RETARGET V2 COMPLETE ===")


if __name__ == "__main__":
    main()
