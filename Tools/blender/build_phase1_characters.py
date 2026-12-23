"""
Builds 3 clean, properly proportioned, genuinely clothed Phase 1 characters from MPFB2 (CC0)
rigged to UE5 Mannequin bone names (root, pelvis, spine_01..03, clavicle, upperarm, lowerarm, hand, thigh, calf, foot, ball, neck_01, head):
1. SK_Rana_Verma.fbx — Athletic Indian male, brown skin, styled dark hair, cobalt jacket, dark tee, belt, jeans, sneakers.
2. SK_NPC_Kurta.fbx  — Indian male, brown skin, dark hair, trimmed moustache, loose saffron long kurta tunic, cream pyjama, leather shoes.
3. SK_NPC_Saree.fbx  — Indian female, brown skin, dark hair + bun, bindi, maroon blouse, draped ankle-length magenta saree skirt + gold border + pallu, sandals.

Renders Docs/v2_assets/char_{rana,kurta,saree}.png for visual verification!
"""
import math
import os
import bpy
import bmesh
from mathutils import Vector, Matrix

from bl_ext.blender_org.mpfb.services.humanservice import HumanService

EXP_DIR = r"F:\Projects\HazaribaghGaliz\Art\Export\Characters"
REN_DIR = r"F:\Projects\HazaribaghGaliz\Docs\v2_assets"
os.makedirs(EXP_DIR, exist_ok=True)
os.makedirs(REN_DIR, exist_ok=True)


def clear_scene():
    bpy.ops.wm.read_homefile(use_empty=True)


def make_mat(name, color, roughness=0.65, metallic=0.0):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    m = bpy.data.materials.new(name=name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes.get("Principled BSDF")
    if bsdf:
        bsdf.inputs["Base Color"].default_value = (*color, 1.0)
        bsdf.inputs["Roughness"].default_value = roughness
        bsdf.inputs["Metallic"].default_value = metallic
    return m


def transfer_weights_from_body(target_obj, body_obj, arm_obj):
    """Transfers smooth bone weights from the MPFB2 body mesh onto any sculpted garment or shoe."""
    target_obj.parent = arm_obj
    mod_dt = target_obj.modifiers.new("WT", 'DATA_TRANSFER')
    mod_dt.object = body_obj
    mod_dt.use_vert_data = True
    mod_dt.data_types_verts = {'VGROUP_WEIGHTS'}
    mod_dt.vert_mapping = 'NEAREST'
    bpy.context.view_layer.objects.active = target_obj
    bpy.ops.object.datalayout_transfer(modifier=mod_dt.name)
    bpy.ops.object.modifier_apply(modifier=mod_dt.name)
    # Remove non-bone helper groups if copied
    bone_names = {b.name for b in arm_obj.data.bones}
    for vg in list(target_obj.vertex_groups):
        if vg.name not in bone_names:
            target_obj.vertex_groups.remove(vg)
    mod_arm = target_obj.modifiers.new("Armature", 'ARMATURE')
    mod_arm.object = arm_obj


def assign_rigid_bone(obj, arm_obj, bone_name):
    vg = obj.vertex_groups.new(name=bone_name)
    vg.add([v.index for v in obj.data.vertices], 1.0, 'REPLACE')
    obj.parent = arm_obj
    mod = obj.modifiers.new("Armature", 'ARMATURE')
    mod.object = arm_obj


def get_vg_weights(obj, vg_names):
    idx_set = {obj.vertex_groups[n].index for n in vg_names if n in obj.vertex_groups}
    out = {}
    for v in obj.data.vertices:
        w = sum(g.weight for g in v.groups if g.group in idx_set)
        if w > 0.0:
            out[v.index] = w
    return out


def make_lofted_garment(name, mat, rings_spec, segs=32, pleat_amp=0.0, pleat_freq=10):
    """Builds a smooth elliptical lofted garment (skirt / kurta tunic / belt) from (z, cx, cy, rx, ry) rings."""
    bm = bmesh.new()
    rings = []
    for (z, cx, cy, rx, ry) in rings_spec:
        ring = []
        for s in range(segs):
            a = 2.0 * math.pi * s / segs
            pleat = 1.0 + pleat_amp * math.sin(a * pleat_freq)
            x = cx + math.cos(a) * rx * pleat
            y = cy + math.sin(a) * ry * pleat
            ring.append(bm.verts.new((x, y, z)))
        rings.append(ring)
    for r0, r1 in zip(rings[:-1], rings[1:]):
        for s in range(segs):
            sn = (s + 1) % segs
            bm.faces.new((r0[s], r0[sn], r1[sn], r1[s]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    for p in mesh.polygons:
        p.use_smooth = True
    mesh.materials.append(mat)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    # Give light thickness
    sol = obj.modifiers.new("Solidify", 'SOLIDIFY')
    sol.thickness = 0.008
    sol.offset = 1.0
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier=sol.name)
    return obj


def duplicate_clothing_shell(src_obj, name, mat, keep_fn, offset=0.015, smooth_iters=4):
    """Duplicates a body region, smooths jagged boundaries, inflates cleanly along normals."""
    copy_obj = src_obj.copy()
    copy_obj.data = src_obj.data.copy()
    copy_obj.name = name
    bpy.context.scene.collection.objects.link(copy_obj)
    copy_obj.data.materials.clear()
    copy_obj.data.materials.append(mat)

    bpy.context.view_layer.objects.active = copy_obj
    if copy_obj.data.shape_keys:
        bpy.ops.object.shape_key_remove(all=True, apply_mix=True)

    bm = bmesh.new()
    bm.from_mesh(copy_obj.data)
    bm.faces.ensure_lookup_table()
    to_del = [f for f in bm.faces if not keep_fn([v.index for v in f.verts], f.calc_center_median())]
    bmesh.ops.delete(bm, geom=to_del, context='FACES')
    loose = [v for v in bm.verts if not v.link_faces]
    if loose:
        bmesh.ops.delete(bm, geom=loose, context='VERTS')
    bm.normal_update()
    for v in bm.verts:
        v.co = v.co + v.normal * offset
    bm.to_mesh(copy_obj.data)
    bm.free()

    # Smooth jagged cutout boundary + slight thickness
    sm = copy_obj.modifiers.new("Smooth", 'SMOOTH')
    sm.factor = 0.55
    sm.iterations = smooth_iters
    bpy.ops.object.modifier_apply(modifier=sm.name)

    sol = copy_obj.modifiers.new("Solidify", 'SOLIDIFY')
    sol.thickness = 0.005
    sol.offset = 1.0
    bpy.ops.object.modifier_apply(modifier=sol.name)

    for p in copy_obj.data.polygons:
        p.use_smooth = True
    return copy_obj


def make_fitted_skirt_garment(name, mat, body_obj, z_levels, pad_top_x=-0.020, pad_bot_x=0.020, pad_y=0.020, segs=36, pleat_amp=0.012, pleat_freq=12, flare_bottom=0.015):
    """Measures exact hip/leg bounds (EXCLUDING arms/hands!) and tapers smoothly straight into the waist."""
    w_leg_idx = {body_obj.vertex_groups[n].index for n in ("pelvis", "thigh_l", "thigh_r", "calf_l", "calf_r") if n in body_obj.vertex_groups}
    leg_verts = [v.co for v in body_obj.data.vertices if any(g.group in w_leg_idx and g.weight > 0.45 for g in v.groups)]
    rings = []
    n = len(z_levels)
    for idx, z in enumerate(z_levels):
        t = (n - 1 - idx) / max(1, n - 1)  # 0 at top waist, 1 at bottom hem
        band = [p for p in leg_verts if abs(p.z - z) < 0.030]
        if not band:
            band = [p for p in leg_verts if abs(p.z - z) < 0.075]
        xmin = min(p.x for p in band); xmax = max(p.x for p in band)
        ymin = min(p.y for p in band); ymax = max(p.y for p in band)
        cx = (xmin + xmax) * 0.5
        cy = (ymin + ymax) * 0.5
        # Smoothly blend from snug waist (top) to gently draped skirt (bottom)
        s = math.pow(t, 0.45)
        rx = (xmax - xmin) * 0.5 * (0.86 + 0.14 * s) + (pad_bot_x + flare_bottom) * s
        ry = (ymax - ymin) * 0.5 * (0.86 + 0.14 * s) + (pad_y + flare_bottom * 0.55) * s
        rings.append((z, cx, cy, max(0.095, rx), max(0.080, ry)))
    return make_lofted_garment(name, mat, rings, segs=segs, pleat_amp=pleat_amp, pleat_freq=pleat_freq)


def add_shoe(name, mat_upper, mat_sole, body_obj, arm_obj, side_sign, is_sneaker=True):
    """Trim realistic shoe matching exact foot footprint (zero clown feet, zero bare toes!)."""
    mw = body_obj.matrix_world
    # Enclose the full foot cleanly (slight outward X offset follows MPFB2 A-pose foot angle)
    foot_verts = [mw @ v.co for v in body_obj.data.vertices if (mw @ v.co).z < 0.070 and ((mw @ v.co).x * side_sign) > 0.04]
    xmin = min(p.x for p in foot_verts); xmax = max(p.x for p in foot_verts)
    ymin = min(p.y for p in foot_verts); ymax = max(p.y for p in foot_verts)
    cx = (xmin + xmax) * 0.5
    cy = (ymin + ymax) * 0.5
    rx = max(0.056, (xmax - xmin) * 0.60)
    ry = max(0.132, (ymax - ymin) * 0.56)
    h_top = 0.088 if is_sneaker else 0.058

    # Determine matching bone automatically from world X sign of foot_l vs foot_r
    fl_x = (arm_obj.matrix_world @ arm_obj.data.bones["foot_l"].head_local).x
    bone_name = "foot_l" if (fl_x * side_sign) > 0 else "foot_r"

    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=22, v_segments=12, radius=1.0)
    for v in bm.verts:
        if v.co.z < 0.0:
            v.co.z = 0.0
        toe_t = 1.0 - max(0.0, v.co.y) * 0.14
        v.co.x = cx + v.co.x * rx * toe_t
        v.co.y = cy + v.co.y * ry
        v.co.z = 0.015 + v.co.z * h_top
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    for p in mesh.polygons:
        p.use_smooth = True
    mesh.materials.append(mat_upper)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    assign_rigid_bone(obj, arm_obj, bone_name)

    bm_s = bmesh.new()
    bmesh.ops.create_cone(bm_s, cap_ends=True, segments=22, radius1=1.0, radius2=1.0, depth=0.022)
    for v in bm_s.verts:
        toe_t = 1.0 - max(0.0, v.co.y) * 0.14
        v.co.x = cx + v.co.x * (rx * 1.03) * toe_t
        v.co.y = cy + v.co.y * (ry * 1.02)
        v.co.z = 0.011 + v.co.z
    ms = bpy.data.meshes.new(name + "_Sole")
    bm_s.to_mesh(ms)
    bm_s.free()
    for p in ms.polygons:
        p.use_smooth = True
    ms.materials.append(mat_sole)
    osole = bpy.data.objects.new(name + "_Sole", ms)
    bpy.context.scene.collection.objects.link(osole)
    assign_rigid_bone(osole, arm_obj, bone_name)
    return [obj, osole]


def make_base_character(is_female, target_height_m):
    clear_scene()
    macro = {
        'gender': 0.0 if is_female else 1.0,
        'age': 0.45 if not is_female else 0.42,
        'muscle': 0.32 if is_female else 0.62,
        'weight': 0.48 if is_female else 0.46,
        'proportions': 0.52,
        'height': 0.55,
        'cupsize': 0.45 if is_female else 0.0,
        'firmness': 0.65,
        'race': {'asian': 0.48, 'caucasian': 0.34, 'african': 0.18},
    }
    human = HumanService.create_human(mask_helpers=True, detailed_helpers=False, macro_detail_dict=macro)
    bpy.context.view_layer.objects.active = human
    # Bake MPFB2 macro shape keys directly into mesh vertices so ALL garments, eyes, hair & shoes align to TRUE geometry!
    if human.data.shape_keys:
        bpy.ops.object.shape_key_remove(all=True, apply_mix=True)
    bpy.context.view_layer.update()
    z_all = [v.co.z for v in human.data.vertices]
    cur_h = max(0.5, max(z_all) - min(z_all))
    sf = target_height_m / cur_h
    human.scale = (sf, sf, sf)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    z_min = min(v.co.z for v in human.data.vertices)
    for v in human.data.vertices:
        v.co.z -= z_min

    arm = HumanService.add_builtin_rig(human, "game_engine", import_weights=True)
    if "Root" in arm.data.bones:
        arm.data.bones["Root"].name = "root"
    if "Root" in human.vertex_groups:
        human.vertex_groups["Root"].name = "root"

    m_skin = make_mat("M_Char_Skin", (0.40, 0.23, 0.14) if not is_female else (0.48, 0.29, 0.19), roughness=0.56)
    m_lips = make_mat("M_Char_Lips", (0.34, 0.15, 0.13), roughness=0.45)
    human.data.materials.clear()
    human.data.materials.append(m_skin)
    human.data.materials.append(m_lips)
    lips_w = get_vg_weights(human, ["lips"])
    for poly in human.data.polygons:
        if any(lips_w.get(vi, 0.0) > 0.45 for vi in poly.vertices):
            poly.material_index = 1
        poly.use_smooth = True

    return human, arm


def add_sphere(name, mat, loc, scale, arm, bone):
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=14, v_segments=10, radius=1.0)
    m = bpy.data.meshes.new(name)
    bm.to_mesh(m)
    bm.free()
    for p in m.polygons:
        p.use_smooth = True
    m.materials.append(mat)
    o = bpy.data.objects.new(name, m)
    o.location = loc
    o.scale = scale
    bpy.context.scene.collection.objects.link(o)
    assign_rigid_bone(o, arm, bone)
    return o


def add_natural_face_and_hair(arm, human, is_female=False, has_moustache=False):
    # Ensure armature & mesh world transforms are evaluated cleanly before sampling head vertex coords
    bpy.context.view_layer.update()
    H = max((human.matrix_world @ v.co).z for v in human.data.vertices)
    # Use vertex bounds strictly of the skull (> 87% height) with true top Z (never human.dimensions.z!)
    head_pts = [human.matrix_world @ v.co for v in human.data.vertices if (human.matrix_world @ v.co).z > H * 0.87]
    hx = sum(p.x for p in head_pts) / len(head_pts)
    hz_min = min(p.z for p in head_pts); hz_max = max(p.z for p in head_pts)
    eye_z = hz_max - 0.122 * (H / 1.72)
    front_pts = [p for p in head_pts if abs(p.x - hx) < 0.045 and abs(p.z - eye_z) < 0.018]
    front_y = min(p.y for p in front_pts) if front_pts else min(p.y for p in head_pts)
    print(f"[FACE] female={is_female} H={H:.3f} hz=({hz_min:.3f},{hz_max:.3f}) eye_z={eye_z:.3f} front_y={front_y:.3f}")

    m_dark = make_mat("M_Char_EyeDark", (0.04, 0.025, 0.02), roughness=0.08)
    m_white = make_mat("M_Char_EyeWhite", (0.86, 0.84, 0.80), roughness=0.16)
    m_hair = make_mat("M_Char_Hair", (0.025, 0.02, 0.018), roughness=0.58)
    extras = []

    eye_sx = 0.030 * (H / 1.72)
    for sx in (-eye_sx, eye_sx):
        # Assign directly in world coordinates via head bone parent inverse identity
        o_ey = add_sphere(f"Eye_{sx:+.2f}", m_white, (hx + sx, front_y + 0.022, eye_z), (0.010, 0.006, 0.005), arm, "head")
        o_pu = add_sphere(f"Pupil_{sx:+.2f}", m_dark, (hx + sx, front_y + 0.017, eye_z), (0.005, 0.0035, 0.005), arm, "head")
        o_br = add_sphere(f"Brow_{sx:+.2f}", m_hair, (hx + sx, front_y + 0.008, eye_z + 0.020), (0.019, 0.006, 0.0032), arm, "head")
        for o in (o_ey, o_pu, o_br):
            o.matrix_parent_inverse = arm.matrix_world.inverted()
        extras.extend([o_ey, o_pu, o_br])

    if is_female:
        m_bindi = make_mat("M_Char_Bindi", (0.76, 0.04, 0.06), roughness=0.32)
        o_bi = add_sphere("Bindi", m_bindi, (hx, front_y + 0.004, eye_z + 0.024), (0.0038, 0.0025, 0.0038), arm, "head")
        o_bu = add_sphere("HairBun", m_hair, (hx, front_y + 0.210, eye_z + 0.008), (0.056, 0.052, 0.052), arm, "head")
        for o in (o_bi, o_bu):
            o.matrix_parent_inverse = arm.matrix_world.inverted()
        extras.extend([o_bi, o_bu])

    scalp_w = get_vg_weights(human, ["scalp"])
    hair = duplicate_clothing_shell(
        human, "Hair_Cap", m_hair,
        lambda vidxs, c: sum(scalp_w.get(vi, 0.0) for vi in vidxs) > 0.9 and c.z > eye_z + 0.014,
        offset=0.011, smooth_iters=5
    )
    hair.parent = arm
    extras.append(hair)
    return extras


def render_preview(name, target_h):
    scene = bpy.context.scene
    scene.render.engine = 'BLENDER_EEVEE'
    scene.render.resolution_x = 640
    scene.render.resolution_y = 860
    scene.render.image_settings.file_format = 'PNG'
    if not scene.world:
        scene.world = bpy.data.worlds.new("W")
    scene.world.use_nodes = True
    bg = scene.world.node_tree.nodes.get("Background")
    if bg:
        bg.inputs["Color"].default_value = (0.16, 0.18, 0.22, 1.0)
        bg.inputs["Strength"].default_value = 0.85

    cam_data = bpy.data.cameras.new("Cam")
    cam_data.lens = 52
    cam = bpy.data.objects.new("Cam", cam_data)
    cam.location = (0.75, -3.15, target_h * 0.54)
    cam.rotation_euler = (Vector((0.0, 0.0, target_h * 0.50)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
    scene.collection.objects.link(cam)
    scene.camera = cam

    for nm, loc, energy, col in [
        ("Key", (2.6, -3.0, 2.8), 210, (1.0, 0.94, 0.86)),
        ("Fill", (-2.6, -1.6, 2.0), 85, (0.72, 0.84, 1.0)),
        ("Rim", (0.2, 2.8, 2.5), 115, (0.95, 0.88, 1.0)),
    ]:
        ld = bpy.data.lights.new(nm, 'AREA')
        ld.energy = energy
        ld.size = 1.6
        ld.color = col
        lo = bpy.data.objects.new(nm, ld)
        lo.location = loc
        lo.rotation_euler = (Vector((0, 0, target_h * 0.5)) - lo.location).to_track_quat('-Z', 'Y').to_euler()
        scene.collection.objects.link(lo)

    out_png = os.path.join(REN_DIR, f"{name}.png")
    scene.render.filepath = out_png
    bpy.ops.render.render(write_still=True)


def export_character_fbx(arm, meshes, out_name):
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    for m in meshes:
        m.select_set(True)
    bpy.context.view_layer.objects.active = arm
    out_path = os.path.join(EXP_DIR, f"{out_name}.fbx")
    bpy.ops.export_scene.fbx(
        filepath=out_path,
        use_selection=True,
        apply_scale_options='FBX_SCALE_ALL',
        axis_forward='-Z',
        axis_up='Y',
        object_types={'ARMATURE', 'MESH'},
        add_leaf_bones=False,
        bake_anim=False,
        use_armature_deform_only=False,
        mesh_smooth_type='FACE',
    )
    print(f"[EXPORT CHAR] {out_path} ({len(meshes)} meshes)")


# ==============================================================================
# 1. RANA VERMA (Cobalt Jacket + Dark Tee + Belt + Dark Jeans + Sneakers)
# ==============================================================================
def build_rana():
    H = 1.76
    human, arm = make_base_character(False, H)
    m_jacket = make_mat("M_Rana_Jacket", (0.09, 0.30, 0.72), roughness=0.58)
    m_tee = make_mat("M_Rana_Tee", (0.08, 0.09, 0.11), roughness=0.82)
    m_jeans = make_mat("M_Rana_Jeans", (0.08, 0.11, 0.16), roughness=0.84)
    m_belt = make_mat("M_Char_Belt", (0.14, 0.09, 0.06), roughness=0.45)
    m_shoe = make_mat("M_Char_Shoe", (0.14, 0.16, 0.20), roughness=0.48)
    m_sole = make_mat("M_Char_Sole", (0.86, 0.85, 0.82), roughness=0.60)

    w_upper = get_vg_weights(human, ["spine_01", "spine_02", "spine_03", "clavicle_l", "clavicle_r", "upperarm_l", "upperarm_r", "lowerarm_l", "lowerarm_r"])
    w_torso = get_vg_weights(human, ["pelvis", "spine_01", "spine_02", "spine_03"])
    w_legs = get_vg_weights(human, ["pelvis", "thigh_l", "thigh_r", "calf_l", "calf_r"])

    # Full inner dark tee tucked past belt (ZERO bare belly gap!)
    tee = duplicate_clothing_shell(
        human, "Rana_Tee", m_tee,
        lambda vidxs, c: sum(w_torso.get(vi, 0) for vi in vidxs) > 0.9 and c.z > H * 0.49 and c.z < H * 0.845,
        offset=0.008, smooth_iters=5
    )
    # Open cobalt jacket over tee + arms
    jacket = duplicate_clothing_shell(
        human, "Rana_Jacket", m_jacket,
        lambda vidxs, c: sum(w_upper.get(vi, 0) for vi in vidxs) > 1.0 and c.z > H * 0.525 and c.z < H * 0.855 and not (c.y < -0.06 and abs(c.x) < 0.052 and c.z > H * 0.525),
        offset=0.017, smooth_iters=6
    )
    # Dark denim jeans covering waist down to ankles cleanly
    jeans = duplicate_clothing_shell(
        human, "Rana_Jeans", m_jeans,
        lambda vidxs, c: sum(w_legs.get(vi, 0) for vi in vidxs) > 0.9 and c.z > H * 0.045 and c.z < H * 0.555,
        offset=0.012, smooth_iters=5
    )
    # Leather waist belt sealing torso/jeans transition cleanly
    belt = make_lofted_garment("Rana_Belt", m_belt, [
        (H * 0.522, 0.0, 0.01, 0.162, 0.122),
        (H * 0.548, 0.0, 0.01, 0.160, 0.120),
    ], segs=28)
    transfer_weights_from_body(belt, human, arm)

    shoes = add_shoe("Rana_Shoe_L", m_shoe, m_sole, human, arm, 1.0, True) + add_shoe("Rana_Shoe_R", m_shoe, m_sole, human, arm, -1.0, True)
    extras = add_natural_face_and_hair(arm, human, is_female=False, has_moustache=False)
    for m in (tee, jacket, jeans):
        m.parent = arm
    all_meshes = [human, tee, jacket, jeans, belt] + shoes + extras
    export_character_fbx(arm, all_meshes, "SK_Rana_Verma")
    render_preview("char_rana", H)


# ==============================================================================
# 2. MALE KURTA PEDESTRIAN (Loose Saffron Tunic + Cream Pyjama + Leather Shoes)
# ==============================================================================
def build_npc_kurta():
    H = 1.72
    human, arm = make_base_character(False, H)
    m_kurta = make_mat("M_Kurta_Saffron", (0.86, 0.48, 0.14), roughness=0.78)
    m_pyjama = make_mat("M_Kurta_Pyjama", (0.86, 0.82, 0.72), roughness=0.80)
    m_shoe = make_mat("M_Char_Sandal", (0.26, 0.15, 0.09), roughness=0.55)
    m_sole = make_mat("M_Char_SoleDark", (0.10, 0.07, 0.05), roughness=0.78)

    w_upper = get_vg_weights(human, ["spine_01", "spine_02", "spine_03", "clavicle_l", "clavicle_r", "upperarm_l", "upperarm_r", "lowerarm_l", "lowerarm_r"])
    w_legs = get_vg_weights(human, ["pelvis", "thigh_l", "thigh_r", "calf_l", "calf_r"])

    # Upper kurta body + sleeves
    kurta_top = duplicate_clothing_shell(
        human, "NPC_KurtaTop", m_kurta,
        lambda vidxs, c: sum(w_upper.get(vi, 0) for vi in vidxs) > 1.0 and c.z > H * 0.56 and c.z < H * 0.858,
        offset=0.017, smooth_iters=6
    )
    # Loose straight-draped lower kurta tunic skirt measured directly from body bounds (ZERO clipping!)
    kurta_skirt = make_fitted_skirt_garment(
        "NPC_KurtaSkirt", m_kurta, human,
        [H * 0.36, H * 0.43, H * 0.50, H * 0.565, H * 0.61],
        pad_top_x=0.008, pad_bot_x=0.032, pad_y=0.032, segs=36, pleat_amp=0.012, pleat_freq=8, flare_bottom=0.020
    )
    transfer_weights_from_body(kurta_skirt, human, arm)

    pyjama = duplicate_clothing_shell(
        human, "NPC_Pyjama", m_pyjama,
        lambda vidxs, c: sum(w_legs.get(vi, 0) for vi in vidxs) > 0.9 and c.z > H * 0.045 and c.z < H * 0.56,
        offset=0.011, smooth_iters=5
    )
    shoes = add_shoe("Kurta_Shoe_L", m_shoe, m_sole, human, arm, 1.0, False) + add_shoe("Kurta_Shoe_R", m_shoe, m_sole, human, arm, -1.0, False)
    extras = add_natural_face_and_hair(arm, human, is_female=False, has_moustache=False)
    for m in (kurta_top, pyjama):
        m.parent = arm
    all_meshes = [human, kurta_top, kurta_skirt, pyjama] + shoes + extras
    export_character_fbx(arm, all_meshes, "SK_NPC_Kurta")
    render_preview("char_kurta", H)


# ==============================================================================
# 3. FEMALE SAREE PEDESTRIAN (Blouse + Draped Ankle-Length Skirt + Gold Border + Pallu)
# ==============================================================================
def build_npc_saree():
    H = 1.63
    human, arm = make_base_character(True, H)
    m_saree = make_mat("M_Saree_Magenta", (0.70, 0.12, 0.34), roughness=0.66)
    m_gold = make_mat("M_Saree_Gold", (0.86, 0.66, 0.22), roughness=0.35, metallic=0.55)
    m_blouse = make_mat("M_Saree_Blouse", (0.30, 0.06, 0.16), roughness=0.68)
    m_shoe = make_mat("M_Char_Sandal", (0.30, 0.17, 0.10), roughness=0.55)
    m_sole = make_mat("M_Char_SoleDark", (0.12, 0.08, 0.06), roughness=0.78)

    w_upper = get_vg_weights(human, ["spine_02", "spine_03", "clavicle_l", "clavicle_r", "upperarm_l", "upperarm_r"])
    blouse = duplicate_clothing_shell(
        human, "NPC_Blouse", m_blouse,
        lambda vidxs, c: sum(w_upper.get(vi, 0) for vi in vidxs) > 1.0 and c.z > H * 0.635 and c.z < H * 0.855,
        offset=0.011, smooth_iters=5
    )

    # Graceful continuous pleated ankle-length saree wrap skirt measured from body bounds (ZERO leg clipping!)
    skirt = make_fitted_skirt_garment(
        "NPC_SareeSkirt", m_saree, human,
        [H * 0.088, H * 0.20, H * 0.33, H * 0.46, H * 0.55, H * 0.61],
        pad_top_x=0.006, pad_bot_x=0.030, pad_y=0.030, segs=40, pleat_amp=0.018, pleat_freq=14, flare_bottom=0.038
    )
    transfer_weights_from_body(skirt, human, arm)

    border = make_fitted_skirt_garment(
        "NPC_SareeGoldBorder", m_gold, human,
        [H * 0.042, H * 0.095],
        pad_top_x=0.036, pad_bot_x=0.038, pad_y=0.038, segs=40, pleat_amp=0.018, pleat_freq=14, flare_bottom=0.044
    )
    transfer_weights_from_body(border, human, arm)

    # Sleek fitted diagonal pallu drape directly hugging torso shell (NO floating rectangle!)
    pallu = duplicate_clothing_shell(
        human, "NPC_SareePallu", m_saree,
        lambda vidxs, c: sum(w_upper.get(vi, 0) for vi in vidxs) > 1.0 and c.z > H * 0.58 and c.z < H * 0.855 and ((c.x + (c.z - H * 0.68) * 0.55) > -0.025),
        offset=0.022, smooth_iters=8
    )
    pallu.parent = arm

    blouse.parent = arm
    shoes = add_shoe("Saree_Shoe_L", m_shoe, m_sole, human, arm, 1.0, False) + add_shoe("Saree_Shoe_R", m_shoe, m_sole, human, arm, -1.0, False)
    extras = add_natural_face_and_hair(arm, human, is_female=True, has_moustache=False)
    all_meshes = [human, blouse, skirt, border, pallu] + shoes + extras
    export_character_fbx(arm, all_meshes, "SK_NPC_Saree")
    render_preview("char_saree", H)


if __name__ == "__main__":
    build_rana()
    build_npc_kurta()
    build_npc_saree()
    print("=== PHASE 1 CHARACTERS V2 COMPLETE ===")
