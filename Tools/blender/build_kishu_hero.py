"""
Builds upgraded playable hero KISHU (MPFB2, CC0) in pure Unreal centimeters (165 cm)!
Distinct silhouette from front, side, and ESPECIALLY back:
  - Sculpted full dark hair + side-swept bangs + tied curved ponytail w/ cyan hair tie
  - Thick teal utility jacket with structured collar, lapel trim, chest/waist pockets, clean hem
  - Charcoal tee, fitted contoured waist belt with buckle
  - Practical dark cargo trousers with sculpted thigh cargo pockets
  - Cross-body courier satchel bag on lower-back/hip with thick diagonal strap & subtle cyan LED strip
  - Athletic sneakers + glowing cyan 2172 wrist device
  - Covered body faces REMOVED (zero clipping!)
Exports:
  Art/Export/Characters/SK_Kishu_cm.fbx
  Docs/v2_assets/char_kishu_{front,side,back}.png
"""
import math
import os
import sys
import bpy
import bmesh
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_phase1_characters as bpc


def add_courier_bag(body_obj, arm_obj, m_bag, m_strap, m_metal, m_glow, H):
    """Sculpts a bold, unmistakably recognizable cross-body courier satchel + diagonal strap."""
    out = []
    w_t = bpc.get_vg_weights(body_obj, ["pelvis", "spine_01", "spine_02", "spine_03"])
    torso_pts = [v.co for v in body_obj.data.vertices if w_t.get(v.index, 0.0) > 0.35]

    # Sample back surface at waist/hip for snug satchel placement (zero floating gap!)
    back_hip_pts = [p for p in torso_pts if H * 0.50 <= p.z <= H * 0.64 and p.y > 0.0]
    back_y = max(p.y for p in back_hip_pts) if back_hip_pts else 0.125

    bag_center = Vector((0.065, back_y + 0.040, H * 0.560))
    bag_rot = (0.14, -0.06, -0.18)

    # Main satchel body + overhanging top flap + twin buckles + cyan courier strip
    body = bpc.add_rounded_box("Kishu_BagBody", m_bag, bag_center, (0.245, 0.095, 0.185), bevel=0.018, rot_euler=bag_rot)
    flap = bpc.add_rounded_box("Kishu_BagFlap", m_strap, bag_center + Vector((0.0, 0.018, 0.044)), (0.254, 0.104, 0.096), bevel=0.014, rot_euler=bag_rot)
    strip = bpc.add_rounded_box("Kishu_BagGlow", m_glow, bag_center + Vector((0.0, 0.058, 0.005)), (0.205, 0.010, 0.012), bevel=0.003, rot_euler=bag_rot)
    out.extend([body, flap, strip])

    for sx in (-0.072, 0.072):
        bk = bpc.add_rounded_box(f"Kishu_BagBuckle_{sx:+.2f}", m_metal, bag_center + Vector((sx, 0.060, -0.012)), (0.022, 0.014, 0.032), bevel=0.004, rot_euler=bag_rot)
        out.append(bk)

    # Smooth hugging diagonal strap curving over left shoulder across chest & back to satchel
    bm = bmesh.new()
    segs = 26
    width = 0.038
    thick = 0.012
    prev_ring = None
    for i in range(segs + 1):
        t = i / segs
        # Loop around torso: back-right bag -> up across back -> over left shoulder -> down front -> under right hip back to bag
        ang = t * 2.0 * math.pi
        z = H * (0.688 + 0.155 * math.sin(ang))
        x = -0.105 * math.sin(ang) + 0.065 * math.cos(ang) * 0.45
        # Sample real body radius near (x, z) so strap hugs jacket tightly!
        side_sign = -1.0 if math.cos(ang) < 0 else 1.0
        cands = [p for p in torso_pts if abs(p.z - z) < 0.045 and abs(p.x - x) < 0.060 and (p.y * side_sign) >= -0.01]
        if cands:
            y = (min(p.y for p in cands) - 0.034) if side_sign < 0 else (max(p.y for p in cands) + 0.034)
        else:
            y = side_sign * 0.135
        # Gently lift right at top of shoulder so it clears collar cleanly
        if math.sin(ang) > 0.80:
            z += 0.026
            y *= 0.60
        pos = Vector((x, y, z))
        # Build flat strap cross-section aligned roughly radially
        out_dir = Vector((0.0, side_sign, 0.25 if math.sin(ang) > 0.8 else 0.0)).normalized()
        lat_dir = Vector((1.0, 0.0, 0.0))
        ring = [
            bm.verts.new(pos - lat_dir * (width * 0.5) - out_dir * (thick * 0.5)),
            bm.verts.new(pos + lat_dir * (width * 0.5) - out_dir * (thick * 0.5)),
            bm.verts.new(pos + lat_dir * (width * 0.5) + out_dir * (thick * 0.5)),
            bm.verts.new(pos - lat_dir * (width * 0.5) + out_dir * (thick * 0.5)),
        ]
        if prev_ring:
            for k in range(4):
                kn = (k + 1) % 4
                bm.faces.new((prev_ring[k], prev_ring[kn], ring[kn], ring[k]))
        prev_ring = ring
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    sm = bpy.data.meshes.new("Kishu_BagStrap")
    bm.to_mesh(sm)
    bm.free()
    for p in sm.polygons:
        p.use_smooth = True
    sm.materials.append(m_strap)
    strap = bpy.data.objects.new("Kishu_BagStrap", sm)
    bpy.context.scene.collection.objects.link(strap)
    out.append(strap)

    for obj in out:
        bpc.transfer_weights_from_body(obj, body_obj, arm_obj)
    return out


def build_kishu():
    H = 1.65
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
        lambda vidxs, c: sum(w_torso.get(vi, 0) for vi in vidxs) > 0.9 and H * 0.48 <= c.z <= H * 0.838,
        offset=0.008, thickness=0.008, smooth_iters=3, clamp_z_min=H * 0.485, clamp_z_max=H * 0.832
    )
    jacket = bpc.duplicate_clothing_shell(
        human, "Kishu_Jacket", m_jacket,
        lambda vidxs, c: sum(w_upper.get(vi, 0) for vi in vidxs) > 1.0 and H * 0.520 <= c.z <= H * 0.848 and not (c.y < -0.052 and abs(c.x) < 0.034 and c.z > H * 0.520),
        offset=0.017, thickness=0.011, smooth_iters=3, clamp_z_min=H * 0.524
    )
    jdetails = bpc.add_jacket_details("Kishu", human, arm, m_jacket, m_jtrim, m_buckle, H, is_utility=True)

    cargo = bpc.duplicate_clothing_shell(
        human, "Kishu_Cargo", m_cargo,
        lambda vidxs, c: sum(w_legs.get(vi, 0) for vi in vidxs) > 0.9 and H * 0.048 <= c.z <= H * 0.558,
        offset=0.014, thickness=0.011, smooth_iters=3, clamp_z_min=H * 0.050, clamp_z_max=H * 0.554
    )

    # Real sculpted thigh cargo pockets on left & right legs!
    cargo_pockets = []
    for side in (-1, 1):
        thigh_pts = [v.co for v in human.data.vertices if w_legs.get(v.index, 0) > 0.5 and H * 0.34 <= v.co.z <= H * 0.44 and v.co.x * side > 0.04]
        if thigh_pts:
            ox = (max(p.x for p in thigh_pts) if side > 0 else min(p.x for p in thigh_pts)) + side * 0.024
            oy = sum(p.y for p in thigh_pts) / len(thigh_pts)
            oz = H * 0.390
            cp = bpc.add_rounded_box(f"Kishu_CargoPocket_{side:+d}", m_cargo, (ox, oy, oz), (0.032, 0.088, 0.112), bevel=0.008)
            cf = bpc.add_rounded_box(f"Kishu_CargoFlap_{side:+d}", m_jtrim, (ox + side * 0.010, oy, oz + 0.044), (0.020, 0.094, 0.028), bevel=0.005)
            for p_o in (cp, cf):
                bpc.transfer_weights_from_body(p_o, human, arm)
                cargo_pockets.append(p_o)

    # Contoured waist belt + metal buckle
    belt = bpc.make_fitted_band_from_body("Kishu_Belt", m_belt, human, ["pelvis", "spine_01"], H * 0.514, H * 0.542, pad=0.015, thickness=0.010, segs=36, n_rings=2)
    bpc.transfer_weights_from_body(belt, human, arm)
    w_t = bpc.get_vg_weights(human, ["pelvis", "spine_01"])
    front_b = min(v.co.y for v in human.data.vertices if w_t.get(v.index, 0) > 0.35 and abs(v.co.x) < 0.03 and H * 0.51 <= v.co.z <= H * 0.545)
    buckle = bpc.add_rounded_box("Kishu_BeltBuckle", m_buckle, (0.0, front_b - 0.025, H * 0.528), (0.042, 0.014, 0.032), bevel=0.004)
    bpc.transfer_weights_from_body(buckle, human, arm)

    # Cross-body courier satchel bag!
    bag_objs = add_courier_bag(human, arm, m_bag, m_strap, m_buckle, m_wrist, H)

    shoes = bpc.add_shoe("Kishu_Shoe_L", m_shoe, m_sole, human, arm, 1.0, True) + bpc.add_shoe("Kishu_Shoe_R", m_shoe, m_sole, human, arm, -1.0, True)
    extras = bpc.add_natural_face_and_hair(arm, human, is_female=True, hair_style="kishu_ponytail", add_bindi=False)

    # 2172 sleek cyan wrist device snapped onto left wrist vertex bounds
    w_hand_l = bpc.get_vg_weights(human, ["hand_l"])
    w_larm_l = bpc.get_vg_weights(human, ["lowerarm_l"])
    wrist_pts = [human.matrix_world @ v.co for v in human.data.vertices if w_hand_l.get(v.index, 0.0) > 0.25 and w_larm_l.get(v.index, 0.0) > 0.25]
    if not wrist_pts:
        wrist_pts = [human.matrix_world @ v.co for v in human.data.vertices if w_hand_l.get(v.index, 0.0) > 0.5]
    wrist_pos = sum(wrist_pts, Vector((0, 0, 0))) / max(1, len(wrist_pts))
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=2, radius=1.0)
    wm = bpy.data.meshes.new("Kishu_WristDevice")
    bm.to_mesh(wm)
    bm.free()
    for p in wm.polygons:
        p.use_smooth = True
    wm.materials.append(m_wrist)
    wrist = bpy.data.objects.new("Kishu_WristDevice", wm)
    wrist.location = wrist_pos
    wrist.scale = (0.036, 0.036, 0.022)
    bpy.context.scene.collection.objects.link(wrist)
    bpc.assign_rigid_bone(wrist, arm, "hand_l")
    wrist.matrix_parent_inverse = arm.matrix_world.inverted()

    # DELETE ALL COVERED BODY POLYGONS (ZERO lower-back/torso/leg clipping!)
    w_arm = bpc.get_vg_weights(human, ["upperarm_l", "upperarm_r", "lowerarm_l", "lowerarm_r"])
    bpc.hide_covered_body_faces(
        human,
        lambda vidxs, c: (
            (sum(w_torso.get(vi, 0) for vi in vidxs) > 1.2 and H * 0.08 < c.z < H * 0.815)
            or (sum(w_legs.get(vi, 0) for vi in vidxs) > 1.2 and H * 0.07 < c.z < H * 0.53)
            or (sum(w_arm.get(vi, 0) for vi in vidxs) > 1.4 and c.z > H * 0.56 and abs(c.x) < 0.42)
        )
    )

    for m in (tee, jacket, cargo):
        m.parent = arm
    all_meshes = [human, tee, jacket, cargo, belt, buckle, wrist] + jdetails + cargo_pockets + bag_objs + shoes + extras
    bpc.render_views("char_kishu", H, views=("front", "side", "back"))
    bpc.export_character_cm_fbx(arm, all_meshes, "SK_Kishu")


if __name__ == "__main__":
    build_kishu()
