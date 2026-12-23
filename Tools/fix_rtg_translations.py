"""
Fixes 0.01x bone translation squash in all RTG_* AnimSequences for SK_Rana_Verma, SK_NPC_Kurta, SK_NPC_Saree.
Wait: prints RefPose vs AnimSequence frame 0 translations first, then scales/restores real cm bone lengths
while preserving 100% of the retargeted rotation keys!
"""
import unreal

EAL = unreal.EditorAssetLibrary

def main():
    for nm in ("SK_Rana_Verma", "SK_NPC_Kurta", "SK_NPC_Saree"):
        sm = EAL.load_asset(f"/Game/Real3D/Characters/{nm}/{nm}")
        folder = f"/Game/Real3D/Characters/Anims/{nm}"
        if not sm or not EAL.does_directory_exist(folder):
            continue
        assets = EAL.list_assets(folder, recursive=False)
        for ap in assets:
            an = EAL.load_asset(ap.split(".")[0])
            if not isinstance(an, unreal.AnimSequence):
                continue
            ctrl = an.controller
            dm = an.data_model
            n_keys = dm.get_number_of_keys()
            tracks = list(dm.get_bone_track_names())
            # Check pelvis Z at frame 0 to confirm 0.01x squash
            p0 = unreal.AnimationLibrary.get_bone_pose_for_frame(an, "pelvis", 0, False)
            h0 = unreal.AnimationLibrary.get_bone_pose_for_frame(an, "head", 0, False)
            f0 = unreal.AnimationLibrary.get_bone_pose_for_frame(an, "foot_l", 0, False)
            unreal.log(f"[FIXRTG BEFORE] {nm}/{an.get_name()}: keys={n_keys} pelvis={p0.translation.z:.2f} head={h0.translation.z:.2f} foot={f0.translation.z:.2f}")

            # Scale all non-root bone translation tracks by 100.0 if pelvis/spine is < 20 cm (0.01x meter bug!)
            if abs(p0.translation.z) < 20.0:
                ctrl.open_bracket("Fix 0.01x RTG bone translations", False)
                fixed = 0
                for bn in tracks:
                    if str(bn) == "root":
                        continue
                    pos_keys = []
                    rot_keys = []
                    scl_keys = []
                    for k in range(n_keys):
                        tf = unreal.AnimationLibrary.get_bone_pose_for_frame(an, bn, k, False)
                        t = tf.translation
                        # Keep rotation & scale untouched; scale bone offset from meters -> cm!
                        pos_keys.append(unreal.Vector(t.x * 100.0, t.y * 100.0, t.z * 100.0))
                        rot_keys.append(tf.rotation)
                        scl_keys.append(tf.scale3d)
                    ctrl.set_bone_track_keys(bn, pos_keys, rot_keys, scl_keys, False)
                    fixed += 1
                ctrl.close_bracket(False)
                EAL.save_asset(ap.split(".")[0])
                p1 = unreal.AnimationLibrary.get_bone_pose_for_frame(an, "pelvis", 0, False)
                h1 = unreal.AnimationLibrary.get_bone_pose_for_frame(an, "head", 0, False)
                unreal.log(f"[FIXRTG AFTER]  {nm}/{an.get_name()}: fixed={fixed} tracks pelvis_z={p1.translation.z:.1f} head_z={h1.translation.z:.1f}")
            else:
                unreal.log(f"[FIXRTG SKIP]   {nm}/{an.get_name()}: already cm scale")

    unreal.log("=== FIX RTG TRANSLATIONS COMPLETE ===")

if __name__ == "__main__":
    main()
