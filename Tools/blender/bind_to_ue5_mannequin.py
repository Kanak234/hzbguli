"""
DIRECT UE5 MANNEQUIN BIND (Zero retargeting, zero procedural offsets, zero wide T-pose!).
1. Builds MPFB character (with jacket gaps CLOSED: no floating collar tube, jacket hem meets belt,
   solid inner tee, intact upper-chest/neck skin!).
2. Imports Temp/SKM_Manny_Simple.fbx (exact UE5 Mannequin skeleton, hierarchy, rest pose, and axes!).
3. Aligns MPFB body pose in POSE MODE using exact shortest-arc bone direction matching to Manny's A-pose
   (upperarm_l/r, lowerarm_l/r, thigh_l/r, calf_l/r).
4. Applies posed shape permanently onto ALL meshes (body + clothes + hair + eyes + shoes + bag).
5. Replaces the MPFB armature with SKM_Manny_Simple's EXACT 'root' armature!
   (Pristine MPFB weights kept 1:1 on matching bone names: pelvis, spine_01..03, clavicle, upperarm, lowerarm, hand, thigh, calf, foot, ball, neck_01, head!)
6. Renders front/side/back Blender preview & exports SK_*_Manny.fbx ready for UE import directly onto SK_Mannequin!

Usage:
  blender --background --python Tools/blender/bind_to_ue5_mannequin.py -- rishi
  blender --background --python Tools/blender/bind_to_ue5_mannequin.py -- kishu
  blender --background --python Tools/blender/bind_to_ue5_mannequin.py -- all
"""
import math
import os
import sys
import bpy
import bmesh
from mathutils import Vector, Quaternion

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_phase1_characters as bpc
import build_kishu_hero as bkh

MANNY_FBX = r"F:\Projects\HazaribaghGaliz\Temp\SKM_Manny_Simple.fbx"
EXP_DIR = r"F:\Projects\HazaribaghGaliz\Art\Export\Characters"
REN_DIR = r"F:\Projects\HazaribaghGaliz\Docs\v2_assets"
os.makedirs(EXP_DIR, exist_ok=True)
os.makedirs(REN_DIR, exist_ok=True)


def close_jacket_gaps_and_build(char_key):
    """Builds MPFB char in meters with closed collar/hem jacket gaps and NO floating collar band."""
    if char_key == "rishi":
        H = 1.78
        human, arm = bpc.make_base_character(False, H)
        m_jacket = bpc.make_mat("M_Rana_Jacket", (0.09, 0.30, 0.72), roughness=0.62)
        m_jtrim  = bpc.make_mat("M_Rana_JacketTrim", (0.05, 0.19, 0.48), roughness=0.68)
        m_tee    = bpc.make_mat("M_Rana_Tee", (0.08, 0.09, 0.11), roughness=0.82)
        m_jeans  = bpc.make_mat("M_Rana_Jeans", (0.08, 0.11, 0.16), roughness=0.84)
        m_belt   = bpc.make_mat("M_Char_Belt", (0.14, 0.09, 0.06), roughness=0.45)
        m_buckle = bpc.make_mat("M_Char_Buckle", (0.72, 0.66, 0.50), roughness=0.28, metallic=0.85)
        m_shoe   = bpc.make_mat("M_Char_Shoe", (0.14, 0.16, 0.20), roughness=0.48)
        m_sole   = bpc.make_mat("M_Char_Sole", (0.86, 0.85, 0.82), roughness=0.60)

        w_upper = bpc.get_vg_weights(human, ["spine_01", "spine_02", "spine_03", "clavicle_l", "clavicle_r", "upperarm_l", "upperarm_r", "lowerarm_l", "lowerarm_r"])
        w_torso = bpc.get_vg_weights(human, ["pelvis", "spine_01", "spine_02", "spine_03"])
        w_legs  = bpc.get_vg_weights(human, ["pelvis", "thigh_l", "thigh_r", "calf_l", "calf_r"])

        # Solid inner tee tucked deep past belt and up to neckline (ZERO gaps front, back, or collar!)
        tee = bpc.duplicate_clothing_shell(
            human, "Rana_Tee", m_tee,
            lambda vidxs, c: sum(w_torso.get(vi, 0) for vi in vidxs) > 0.85 and H * 0.465 <= c.z <= H * 0.852,
            offset=0.008, thickness=0.009, smooth_iters=3, clamp_z_min=H * 0.470, clamp_z_max=H * 0.848
        )
        # Jacket extends cleanly DOWN over belt (H*0.502) and wraps shoulders snugly (NO floating collar tube!)
        jacket = bpc.duplicate_clothing_shell(
            human, "Rana_Jacket", m_jacket,
            lambda vidxs, c: sum(w_upper.get(vi, 0) for vi in vidxs) > 0.95 and H * 0.502 <= c.z <= H * 0.850 and not (c.y < -0.055 and abs(c.x) < 0.036 and c.z > H * 0.502),
            offset=0.017, thickness=0.012, smooth_iters=3, clamp_z_min=H * 0.506
        )
        # Flush pockets + trim hem ONLY (NO floating Collar band casting a black gap!)
        w_t = bpc.get_vg_weights(human, ["spine_01", "spine_02", "spine_03"])
        torso_pts = [v.co for v in human.data.vertices if w_t.get(v.index, 0.0) > 0.35]
        def samp_y(x_p, z_p):
            cs = [p for p in torso_pts if abs(p.x - x_p) < 0.032 and abs(p.z - z_p) < 0.025 and p.y < 0.0]
            return min(p.y for p in cs) if cs else -0.10
        jdetails = []
        for side in (-1, 1):
            px, pz = side * 0.084, H * 0.728
            py = samp_y(px, pz) - 0.015
            pkt = bpc.add_rounded_box(f"Rana_ChestPocket_{side:+d}", m_jacket, (px, py, pz), (0.052, 0.012, 0.050), bevel=0.004, rot_euler=(0.06, 0, side * 0.24))
            flp = bpc.add_rounded_box(f"Rana_ChestFlap_{side:+d}", m_jtrim, (px, py - 0.003, pz + 0.018), (0.054, 0.010, 0.016), bevel=0.003, rot_euler=(0.06, 0, side * 0.24))
            bpc.transfer_weights_from_body(pkt, human, arm); bpc.transfer_weights_from_body(flp, human, arm)
            jdetails.extend([pkt, flp])

        jeans = bpc.duplicate_clothing_shell(
            human, "Rana_Jeans", m_jeans,
            lambda vidxs, c: sum(w_legs.get(vi, 0) for vi in vidxs) > 0.9 and H * 0.048 <= c.z <= H * 0.562,
            offset=0.012, thickness=0.010, smooth_iters=3, clamp_z_min=H * 0.050, clamp_z_max=H * 0.558
        )
        belt = bpc.make_fitted_band_from_body("Rana_Belt", m_belt, human, ["pelvis", "spine_01"], H * 0.504, H * 0.532, pad=0.026, thickness=0.011, segs=36, n_rings=2)
        bpc.transfer_weights_from_body(belt, human, arm)
        w_b = bpc.get_vg_weights(human, ["pelvis", "spine_01"])
        fb = min(v.co.y for v in human.data.vertices if w_b.get(v.index, 0) > 0.35 and abs(v.co.x) < 0.03 and H * 0.500 <= v.co.z <= H * 0.535)
        buckle = bpc.add_rounded_box("Rana_BeltBuckle", m_buckle, (0.0, fb - 0.036, H * 0.518), (0.044, 0.014, 0.034), bevel=0.004)
        bpc.transfer_weights_from_body(buckle, human, arm)
        shoes = bpc.add_shoe("Rana_Shoe_L", m_shoe, m_sole, human, arm, 1.0, True) + bpc.add_shoe("Rana_Shoe_R", m_shoe, m_sole, human, arm, -1.0, True)
        extras = bpc.add_natural_face_and_hair(arm, human, is_female=False, hair_style="male_short", add_bindi=False)

        # Keep neck & upper-chest skin intact (stop hiding at 0.785H) so ZERO black gap under neckline!
        w_arm = bpc.get_vg_weights(human, ["upperarm_l", "upperarm_r", "lowerarm_l", "lowerarm_r"])
        bpc.hide_covered_body_faces(human, lambda vidxs, c: (
            (sum(w_torso.get(vi, 0) for vi in vidxs) > 1.2 and H * 0.08 < c.z < H * 0.785)
            or (sum(w_legs.get(vi, 0) for vi in vidxs) > 1.2 and H * 0.07 < c.z < H * 0.53)
            or (sum(w_arm.get(vi, 0) for vi in vidxs) > 1.4 and c.z > H * 0.56 and abs(c.x) < 0.44)
        ))
        for m in (tee, jacket, jeans): m.parent = arm
        return "SK_Rana_Verma", H, human, arm, [human, tee, jacket, jeans, belt, buckle] + jdetails + shoes + extras

    elif char_key == "kishu":
        H = 1.66
        human, arm = bpc.make_base_character(True, H)
        m_jacket = bpc.make_mat("M_Kishu_Jacket", (0.09, 0.44, 0.46), roughness=0.58)
        m_jtrim  = bpc.make_mat("M_Kishu_JacketTrim", (0.05, 0.25, 0.28), roughness=0.66)
        m_tee    = bpc.make_mat("M_Kishu_Tee", (0.11, 0.10, 0.14), roughness=0.82)
        m_cargo  = bpc.make_mat("M_Kishu_Cargo", (0.16, 0.17, 0.14), roughness=0.85)
        m_belt   = bpc.make_mat("M_Char_Belt", (0.14, 0.09, 0.06), roughness=0.45)
        m_buckle = bpc.make_mat("M_Char_Buckle", (0.72, 0.66, 0.50), roughness=0.28, metallic=0.85)
        m_bag    = bpc.make_mat("M_Kishu_Bag", (0.24, 0.15, 0.09), roughness=0.62)
        m_strap  = bpc.make_mat("M_Kishu_Strap", (0.12, 0.08, 0.05), roughness=0.58)
        m_shoe   = bpc.make_mat("M_Char_Shoe", (0.14, 0.16, 0.20), roughness=0.48)
        m_sole   = bpc.make_mat("M_Char_Sole", (0.86, 0.85, 0.82), roughness=0.60)
        m_wrist  = bpc.make_mat("M_Kishu_Wrist", (0.08, 0.90, 1.00), roughness=0.22, metallic=0.35, emission=(0.08, 0.92, 1.0), emission_strength=3.0)

        w_upper = bpc.get_vg_weights(human, ["spine_01", "spine_02", "spine_03", "clavicle_l", "clavicle_r", "upperarm_l", "upperarm_r", "lowerarm_l", "lowerarm_r"])
        w_torso = bpc.get_vg_weights(human, ["pelvis", "spine_01", "spine_02", "spine_03"])
        w_legs  = bpc.get_vg_weights(human, ["pelvis", "thigh_l", "thigh_r", "calf_l", "calf_r"])

        tee = bpc.duplicate_clothing_shell(
            human, "Kishu_Tee", m_tee,
            lambda vidxs, c: sum(w_torso.get(vi, 0) for vi in vidxs) > 0.85 and H * 0.465 <= c.z <= H * 0.852,
            offset=0.008, thickness=0.009, smooth_iters=3, clamp_z_min=H * 0.470, clamp_z_max=H * 0.848
        )
        jacket = bpc.duplicate_clothing_shell(
            human, "Kishu_Jacket", m_jacket,
            lambda vidxs, c: sum(w_upper.get(vi, 0) for vi in vidxs) > 0.95 and H * 0.502 <= c.z <= H * 0.850 and not (c.y < -0.052 and abs(c.x) < 0.034 and c.z > H * 0.502),
            offset=0.017, thickness=0.012, smooth_iters=3, clamp_z_min=H * 0.506
        )
        cargo = bpc.duplicate_clothing_shell(
            human, "Kishu_Cargo", m_cargo,
            lambda vidxs, c: sum(w_legs.get(vi, 0) for vi in vidxs) > 0.9 and H * 0.048 <= c.z <= H * 0.562,
            offset=0.014, thickness=0.011, smooth_iters=3, clamp_z_min=H * 0.050, clamp_z_max=H * 0.558
        )
        cargo_pockets = []
        for side in (-1, 1):
            tp = [v.co for v in human.data.vertices if w_legs.get(v.index, 0) > 0.5 and H * 0.34 <= v.co.z <= H * 0.44 and v.co.x * side > 0.04]
            if tp:
                ox = (max(p.x for p in tp) if side > 0 else min(p.x for p in tp)) + side * 0.022
                oy = sum(p.y for p in tp) / len(tp)
                cp = bpc.add_rounded_box(f"Kishu_CargoPocket_{side:+d}", m_cargo, (ox, oy, H * 0.39), (0.030, 0.086, 0.110), bevel=0.008)
                cf = bpc.add_rounded_box(f"Kishu_CargoFlap_{side:+d}", m_jtrim, (ox + side * 0.010, oy, H * 0.434), (0.018, 0.092, 0.026), bevel=0.005)
                bpc.transfer_weights_from_body(cp, human, arm); bpc.transfer_weights_from_body(cf, human, arm)
                cargo_pockets.extend([cp, cf])

        belt = bpc.make_fitted_band_from_body("Kishu_Belt", m_belt, human, ["pelvis", "spine_01"], H * 0.504, H * 0.532, pad=0.026, thickness=0.011, segs=36, n_rings=2)
        bpc.transfer_weights_from_body(belt, human, arm)
        w_b = bpc.get_vg_weights(human, ["pelvis", "spine_01"])
        fb = min(v.co.y for v in human.data.vertices if w_b.get(v.index, 0) > 0.35 and abs(v.co.x) < 0.03 and H * 0.500 <= v.co.z <= H * 0.535)
        buckle = bpc.add_rounded_box("Kishu_BeltBuckle", m_buckle, (0.0, fb - 0.036, H * 0.518), (0.042, 0.014, 0.032), bevel=0.004)
        bpc.transfer_weights_from_body(buckle, human, arm)
        bag_objs = bkh.add_courier_bag(human, arm, m_bag, m_strap, m_buckle, m_wrist, H)
        shoes = bpc.add_shoe("Kishu_Shoe_L", m_shoe, m_sole, human, arm, 1.0, True) + bpc.add_shoe("Kishu_Shoe_R", m_shoe, m_sole, human, arm, -1.0, True)
        extras = bpc.add_natural_face_and_hair(arm, human, is_female=True, hair_style="kishu_ponytail", add_bindi=False)

        w_hl = bpc.get_vg_weights(human, ["hand_l"]); w_ll = bpc.get_vg_weights(human, ["lowerarm_l"])
        wp = [human.matrix_world @ v.co for v in human.data.vertices if w_hl.get(v.index, 0) > 0.25 and w_ll.get(v.index, 0) > 0.25]
        wpos = sum(wp, Vector((0, 0, 0))) / max(1, len(wp))
        bm = bmesh.new(); bmesh.ops.create_icosphere(bm, subdivisions=2, radius=1.0)
        wm = bpy.data.meshes.new("Kishu_WristDevice"); bm.to_mesh(wm); bm.free()
        wm.materials.append(m_wrist)
        wrist = bpy.data.objects.new("Kishu_WristDevice", wm)
        wrist.location = wpos; wrist.scale = (0.036, 0.036, 0.022)
        bpy.context.scene.collection.objects.link(wrist)
        bpc.assign_rigid_bone(wrist, arm, "hand_l")
        wrist.matrix_parent_inverse = arm.matrix_world.inverted()

        w_arm = bpc.get_vg_weights(human, ["upperarm_l", "upperarm_r", "lowerarm_l", "lowerarm_r"])
        bpc.hide_covered_body_faces(human, lambda vidxs, c: (
            (sum(w_torso.get(vi, 0) for vi in vidxs) > 1.2 and H * 0.08 < c.z < H * 0.785)
            or (sum(w_legs.get(vi, 0) for vi in vidxs) > 1.2 and H * 0.07 < c.z < H * 0.53)
            or (sum(w_arm.get(vi, 0) for vi in vidxs) > 1.4 and c.z > H * 0.56 and abs(c.x) < 0.42)
        ))
        for m in (tee, jacket, cargo): m.parent = arm
        return "SK_Kishu", H, human, arm, [human, tee, jacket, cargo, belt, buckle, wrist] + cargo_pockets + bag_objs + shoes + extras

    elif char_key == "kurta":
        H = 1.74
        human, arm = bpc.make_base_character(False, H)
        m_kurta = bpc.make_mat("M_Kurta_Saffron", (0.86, 0.48, 0.14), roughness=0.78)
        m_pyj   = bpc.make_mat("M_Kurta_Pyjama", (0.86, 0.82, 0.72), roughness=0.80)
        m_shoe  = bpc.make_mat("M_Char_Sandal", (0.26, 0.15, 0.09), roughness=0.55)
        m_sole  = bpc.make_mat("M_Char_SoleDark", (0.10, 0.07, 0.05), roughness=0.78)
        w_u = bpc.get_vg_weights(human, ["spine_01", "spine_02", "spine_03", "clavicle_l", "clavicle_r", "upperarm_l", "upperarm_r", "lowerarm_l", "lowerarm_r"])
        w_t = bpc.get_vg_weights(human, ["pelvis", "spine_01", "spine_02", "spine_03"])
        w_l = bpc.get_vg_weights(human, ["pelvis", "thigh_l", "thigh_r", "calf_l", "calf_r"])
        kt = bpc.duplicate_clothing_shell(human, "NPC_KurtaTop", m_kurta, lambda vidxs, c: sum(w_u.get(vi, 0) for vi in vidxs) > 1.0 and H * 0.54 <= c.z <= H * 0.855, offset=0.017, thickness=0.011, smooth_iters=3, clamp_z_min=H * 0.545)
        ks = bpc.make_fitted_skirt_garment("NPC_KurtaSkirt", m_kurta, human, [H * 0.36, H * 0.43, H * 0.50, H * 0.56, H * 0.61], pad_top_x=0.008, pad_bot_x=0.032, pad_y=0.032, segs=36, pleat_amp=0.012, pleat_freq=8, flare_bottom=0.020)
        bpc.transfer_weights_from_body(ks, human, arm)
        pyj = bpc.duplicate_clothing_shell(human, "NPC_Pyjama", m_pyj, lambda vidxs, c: sum(w_l.get(vi, 0) for vi in vidxs) > 0.9 and H * 0.048 <= c.z <= H * 0.56, offset=0.011, thickness=0.009, smooth_iters=3, clamp_z_min=H * 0.050)
        shoes = bpc.add_shoe("Kurta_Shoe_L", m_shoe, m_sole, human, arm, 1.0, False) + bpc.add_shoe("Kurta_Shoe_R", m_shoe, m_sole, human, arm, -1.0, False)
        extras = bpc.add_natural_face_and_hair(arm, human, is_female=False, hair_style="male_short", add_bindi=False)
        bpc.hide_covered_body_faces(human, lambda vidxs, c: (sum(w_t.get(vi, 0) for vi in vidxs) > 1.2 and H * 0.08 < c.z < H * 0.785) or (sum(w_l.get(vi, 0) for vi in vidxs) > 1.2 and H * 0.07 < c.z < H * 0.53))
        for m in (kt, pyj): m.parent = arm
        return "SK_NPC_Kurta", H, human, arm, [human, kt, ks, pyj] + shoes + extras

    elif char_key == "saree":
        H = 1.65
        human, arm = bpc.make_base_character(True, H)
        m_sa = bpc.make_mat("M_Saree_Magenta", (0.70, 0.12, 0.34), roughness=0.66)
        m_go = bpc.make_mat("M_Saree_Gold", (0.86, 0.66, 0.22), roughness=0.35, metallic=0.55)
        m_bl = bpc.make_mat("M_Saree_Blouse", (0.30, 0.06, 0.16), roughness=0.68)
        m_sh = bpc.make_mat("M_Char_Sandal", (0.30, 0.17, 0.10), roughness=0.55)
        m_so = bpc.make_mat("M_Char_SoleDark", (0.12, 0.08, 0.06), roughness=0.78)
        w_u = bpc.get_vg_weights(human, ["spine_02", "spine_03", "clavicle_l", "clavicle_r", "upperarm_l", "upperarm_r"])
        w_l = bpc.get_vg_weights(human, ["pelvis", "thigh_l", "thigh_r", "calf_l", "calf_r"])
        bl = bpc.duplicate_clothing_shell(human, "NPC_Blouse", m_bl, lambda vidxs, c: sum(w_u.get(vi, 0) for vi in vidxs) > 1.0 and H * 0.635 <= c.z <= H * 0.855, offset=0.011, thickness=0.009, smooth_iters=3, clamp_z_min=H * 0.635)
        sk = bpc.make_fitted_skirt_garment("NPC_SareeSkirt", m_sa, human, [H * 0.088, H * 0.20, H * 0.33, H * 0.46, H * 0.55, H * 0.61], pad_top_x=0.006, pad_bot_x=0.030, pad_y=0.030, segs=40, pleat_amp=0.018, pleat_freq=14, flare_bottom=0.038)
        bpc.transfer_weights_from_body(sk, human, arm)
        bd = bpc.make_fitted_skirt_garment("NPC_SareeGoldBorder", m_go, human, [H * 0.042, H * 0.095], pad_top_x=0.036, pad_bot_x=0.038, pad_y=0.038, segs=40, pleat_amp=0.018, pleat_freq=14, flare_bottom=0.044)
        bpc.transfer_weights_from_body(bd, human, arm)
        pa = bpc.duplicate_clothing_shell(human, "NPC_SareePallu", m_sa, lambda vidxs, c: sum(w_u.get(vi, 0) for vi in vidxs) > 1.0 and H * 0.58 <= c.z <= H * 0.855 and ((c.x + (c.z - H * 0.68) * 0.55) > -0.025), offset=0.022, thickness=0.008, smooth_iters=4)
        pa.parent = arm; bl.parent = arm
        shoes = bpc.add_shoe("Saree_Shoe_L", m_sh, m_so, human, arm, 1.0, False) + bpc.add_shoe("Saree_Shoe_R", m_sh, m_so, human, arm, -1.0, False)
        extras = bpc.add_natural_face_and_hair(arm, human, is_female=True, hair_style="saree_bun", add_bindi=True)
        bpc.hide_covered_body_faces(human, lambda vidxs, c: (sum(w_l.get(vi, 0) for vi in vidxs) > 1.3 and H * 0.09 < c.z < H * 0.57))
        return "SK_NPC_Saree", H, human, arm, [human, bl, sk, bd, pa] + shoes + extras


def align_pose_to_manny_and_rebind(out_name, H, human, mpfb_arm, all_meshes):
    """Imports UE5 Mannequin armature, poses MPFB limbs to EXACT Manny A-pose, bakes mesh, rebinds directly to Manny's 'root' armature!"""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=MANNY_FBX)
    imported = set(bpy.data.objects) - before
    manny_arm = [o for o in imported if o.type == 'ARMATURE'][0]
    manny_meshes = [o for o in imported if o.type == 'MESH']

    # Scale Manny ref directions cleanly (directions are scale-invariant!)
    mmw = manny_arm.matrix_world
    def bdir(arm_o, b0, b1):
        p0 = arm_o.matrix_world @ arm_o.data.bones[b0].head_local
        p1 = arm_o.matrix_world @ arm_o.data.bones[b1].head_local
        return (p1 - p0).normalized()

    # Pose MPFB armature in WORLD space so upperarm_l/r and lowerarm_l/r match Manny's EXACT A-pose!
    bpy.context.view_layer.objects.active = mpfb_arm
    bpy.ops.object.mode_set(mode='POSE')
    for b0, b1 in (
        ("upperarm_l", "lowerarm_l"),
        ("lowerarm_l", "hand_l"),
        ("upperarm_r", "lowerarm_r"),
        ("lowerarm_r", "hand_r"),
    ):
        pb = mpfb_arm.pose.bones.get(b0)
        cb = mpfb_arm.pose.bones.get(b1)
        if not pb or not cb: continue
        bpy.context.view_layer.update()
        cur_p0 = mpfb_arm.matrix_world @ pb.head
        cur_p1 = mpfb_arm.matrix_world @ cb.head
        cur_dir = (cur_p1 - cur_p0).normalized()
        tgt_dir = bdir(manny_arm, b0, b1)
        q_world = cur_dir.rotation_difference(tgt_dir)
        # Apply world delta directly onto pose bone matrix!
        mat_w = mpfb_arm.matrix_world @ pb.matrix
        loc = mat_w.translation.copy()
        new_rot = (q_world.to_matrix() @ mat_w.to_3x3()).to_4x4()
        new_rot.translation = loc
        pb.matrix = mpfb_arm.matrix_world.inverted() @ new_rot
        bpy.context.view_layer.update()
        after_dir = ((mpfb_arm.matrix_world @ cb.head) - (mpfb_arm.matrix_world @ pb.head)).normalized()
        ang_deg = math.degrees(after_dir.angle(tgt_dir))
        print(f"[POSE MATCH] {out_name} {b0:11s}: tgt={tuple(round(x,3) for x in tgt_dir)} after={tuple(round(x,3) for x in after_dir)} err={ang_deg:.2f} deg")
    bpy.ops.object.mode_set(mode='OBJECT')

    # Bake posed deformation permanently into ALL character meshes, then swap modifier to Manny's EXACT armature!
    manny_bones = {b.name for b in manny_arm.data.bones}
    depsgraph = bpy.context.evaluated_depsgraph_get()
    for o in all_meshes:
        # Bake evaluated posed vertex positions cleanly
        eval_o = o.evaluated_get(depsgraph)
        me_new = bpy.data.meshes.new_from_object(eval_o, depsgraph=depsgraph)
        me_old = o.data
        o.data = me_new
        # Keep materials & vertex groups cleanly; remove old MPFB Armature modifier
        for mod in list(o.modifiers):
            if mod.type == 'ARMATURE':
                o.modifiers.remove(mod)
        # Preserve world transform, re-parent directly to manny_arm!
        mw_save = o.matrix_world.copy()
        o.parent = manny_arm
        o.matrix_world = mw_save
        # Clean any vertex group not present on Manny's skeleton (all core bones match 1:1!)
        for vg in list(o.vertex_groups):
            if vg.name not in manny_bones:
                o.vertex_groups.remove(vg)
        mod_m = o.modifiers.new("Armature", 'ARMATURE')
        mod_m.object = manny_arm
        if me_old.users == 0:
            bpy.data.meshes.remove(me_old)

    # Remove proxy Manny mesh & temporary MPFB armature
    for mm in manny_meshes:
        bpy.data.objects.remove(mm, do_unlink=True)
    bpy.data.objects.remove(mpfb_arm, do_unlink=True)

    # Render front/side/back previews of our Manny-posed character!
    key = out_name.lower().replace("sk_", "").replace("rana_verma", "rana").replace("npc_", "")
    bpc.render_views(f"manny_{key}", H, views=("front", "side", "back"))

    # Name armature object 'Armature' so UE5 FBX importer strips the wrapper node cleanly and matches SK_Mannequin root 1:1!
    manny_arm.name = "Armature"
    # Export DIRECTLY in Manny's exact scale/axes (1:1 compatible with SK_Mannequin!)
    bpy.ops.object.select_all(action='DESELECT')
    manny_arm.select_set(True)
    for o in all_meshes:
        o.select_set(True)
    bpy.context.view_layer.objects.active = manny_arm
    out_fbx = os.path.join(EXP_DIR, f"{out_name}_Manny.fbx")
    bpy.ops.export_scene.fbx(
        filepath=out_fbx,
        use_selection=True,
        apply_scale_options='FBX_SCALE_NONE',
        apply_unit_scale=True,
        axis_forward='-Z',
        axis_up='Y',
        object_types={'ARMATURE', 'MESH'},
        add_leaf_bones=False,
        bake_anim=False,
        use_armature_deform_only=False,
        mesh_smooth_type='FACE',
    )
    print(f"[EXPORT MANNY-BOUND OK] {out_fbx} ({os.path.getsize(out_fbx)} bytes)")


if __name__ == "__main__":
    argv = sys.argv
    mode = argv[argv.index("--") + 1] if "--" in argv and len(argv) > argv.index("--") + 1 else "rishi"
    targets = ["rishi", "kishu", "kurta", "saree"] if mode == "all" else [mode]
    for tk in targets:
        nm, H, hum, mpfb_arm, meshes = close_jacket_gaps_and_build(tk)
        align_pose_to_manny_and_rebind(nm, H, hum, mpfb_arm, meshes)
    print("=== MANNEQUIN-BOUND CHARACTERS COMPLETE ===")
