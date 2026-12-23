"""
Builds original, fictional playable hero KISHU (MPFB2, CC0) in pure Unreal centimeters!
Practical, non-sexualised Indian courier & drone pilot:
  - Warm brown skin, natural face, dark tied hair + ponytail/bun
  - Teal/olive utility jacket over charcoal tee
  - Practical dark cargo trousers & belt
  - Athletic sneakers (matching grounded soles)
  - Subtle 2172 cyan wrist device on left forearm
Exports:
  Art/Export/Characters/SK_Kishu_cm.fbx
  Docs/v2_assets/char_kishu.png
"""
import os
import sys
import bpy
import bmesh
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_phase1_characters as bpc


def build_kishu():
    H = 1.66
    human, arm = bpc.make_base_character(True, H)

    # Distinct teal-magenta 2172 courier palette (matches Kishu's cyan HUD accent!)
    m_jacket = bpc.make_mat("M_Kishu_Jacket", (0.09, 0.44, 0.46), roughness=0.58)
    m_tee    = bpc.make_mat("M_Kishu_Tee",    (0.11, 0.10, 0.14), roughness=0.82)
    m_cargo  = bpc.make_mat("M_Kishu_Cargo",  (0.16, 0.17, 0.14), roughness=0.85)
    m_belt   = bpc.make_mat("M_Char_Belt",    (0.14, 0.09, 0.06), roughness=0.45)
    m_shoe   = bpc.make_mat("M_Char_Shoe",    (0.14, 0.16, 0.20), roughness=0.48)
    m_sole   = bpc.make_mat("M_Char_Sole",    (0.86, 0.85, 0.82), roughness=0.60)
    m_wrist  = bpc.make_mat("M_Kishu_Wrist",  (0.08, 0.90, 1.00), roughness=0.22, metallic=0.35)
    bsdf_w = m_wrist.node_tree.nodes.get("Principled BSDF")
    if bsdf_w and "Emission Color" in bsdf_w.inputs:
        bsdf_w.inputs["Emission Color"].default_value = (0.08, 0.92, 1.0, 1.0)
        bsdf_w.inputs["Emission Strength"].default_value = 3.0

    w_upper = bpc.get_vg_weights(human, ["spine_01", "spine_02", "spine_03", "clavicle_l", "clavicle_r", "upperarm_l", "upperarm_r", "lowerarm_l", "lowerarm_r"])
    w_torso = bpc.get_vg_weights(human, ["pelvis", "spine_01", "spine_02", "spine_03"])
    w_legs  = bpc.get_vg_weights(human, ["pelvis", "thigh_l", "thigh_r", "calf_l", "calf_r"])

    tee = bpc.duplicate_clothing_shell(
        human, "Kishu_Tee", m_tee,
        lambda vidxs, c: sum(w_torso.get(vi, 0) for vi in vidxs) > 0.9 and c.z > H * 0.49 and c.z < H * 0.845,
        offset=0.008, smooth_iters=5
    )
    jacket = bpc.duplicate_clothing_shell(
        human, "Kishu_Jacket", m_jacket,
        lambda vidxs, c: sum(w_upper.get(vi, 0) for vi in vidxs) > 1.0 and c.z > H * 0.525 and c.z < H * 0.855 and not (c.y < -0.055 and abs(c.x) < 0.048 and c.z > H * 0.53),
        offset=0.017, smooth_iters=6
    )
    cargo = bpc.duplicate_clothing_shell(
        human, "Kishu_Cargo", m_cargo,
        lambda vidxs, c: sum(w_legs.get(vi, 0) for vi in vidxs) > 0.9 and c.z > H * 0.045 and c.z < H * 0.555,
        offset=0.014, smooth_iters=5
    )
    belt = bpc.make_lofted_garment("Kishu_Belt", m_belt, [
        (H * 0.525, 0.0, 0.01, 0.155, 0.118),
        (H * 0.552, 0.0, 0.01, 0.153, 0.116),
    ], segs=28)
    bpc.transfer_weights_from_body(belt, human, arm)

    shoes = bpc.add_shoe("Kishu_Shoe_L", m_shoe, m_sole, human, arm, 1.0, True) + bpc.add_shoe("Kishu_Shoe_R", m_shoe, m_sole, human, arm, -1.0, True)
    extras = bpc.add_natural_face_and_hair(arm, human, is_female=True, has_moustache=False)
    # Remove bindi from Kishu to distinguish her courier look cleanly from the saree pedestrian
    for ex in list(extras):
        if ex.name == "Bindi":
            bpy.data.objects.remove(ex, do_unlink=True)
            extras.remove(ex)

    # 2172 sleek cyan wrist device snapped directly onto left wrist vertex bounds (never floating!)
    w_hand_l = bpc.get_vg_weights(human, ["hand_l"])
    w_larm_l = bpc.get_vg_weights(human, ["lowerarm_l"])
    wrist_pts = [
        human.matrix_world @ v.co for v in human.data.vertices
        if w_hand_l.get(v.index, 0.0) > 0.25 and w_larm_l.get(v.index, 0.0) > 0.25
    ]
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

    for m in (tee, jacket, cargo):
        m.parent = arm
    all_meshes = [human, tee, jacket, cargo, belt, wrist] + shoes + extras

    # Render preview in meters first
    bpc.render_preview("char_kishu", H)

    # Apply pure Unreal cm scale (1 unit = 1 cm) identically to fix_mpfb_fbx_scale.py!
    bpy.context.scene.unit_settings.system = 'METRIC'
    bpy.context.scene.unit_settings.scale_length = 0.01
    arm.scale = (100.0, 100.0, 100.0)
    bpy.context.view_layer.update()
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    for m in all_meshes:
        m.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)

    dst = os.path.join(bpc.EXP_DIR, "SK_Kishu_cm.fbx")
    bpy.ops.export_scene.fbx(
        filepath=dst,
        use_selection=True,
        global_scale=1.0,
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
    print(f"[EXPORT KISHU OK] {dst} ({os.path.getsize(dst)} bytes)")


if __name__ == "__main__":
    build_kishu()
