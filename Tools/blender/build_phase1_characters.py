"""
Builds upgraded Phase 1 characters from MPFB2 (CC0) in PURE Unreal centimeters (*_cm.fbx):
  1. SK_Rana_Verma_cm.fbx (Rishi) — 175 cm athletic Indian male, sculpted layered dark hair,
     thick cobalt jacket with collar/zip/pockets/clean hems, dark tee, fitted waist belt,
     dark jeans, sneakers. Covered body faces REMOVED (zero lower-back clipping!).
  2. SK_NPC_Kurta_cm.fbx          — 172 cm Indian male, sculpted hair, saffron kurta + clean hem,
     cream pyjama, leather shoes. Covered body faces REMOVED.
  3. SK_NPC_Saree_cm.fbx          — 163 cm Indian female, sculpted hair + bun, bindi, maroon blouse,
     pleated magenta saree skirt + gold border + pallu, sandals. Covered body faces REMOVED.

Renders front / side / back previews to Docs/v2_assets/.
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


def make_mat(name, color, roughness=0.65, metallic=0.0, emission=None, emission_strength=0.0):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    m = bpy.data.materials.new(name=name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes.get("Principled BSDF")
    if bsdf:
        bsdf.inputs["Base Color"].default_value = (*color, 1.0)
        bsdf.inputs["Roughness"].default_value = roughness
        bsdf.inputs["Metallic"].default_value = metallic
        if emission and "Emission Color" in bsdf.inputs:
            bsdf.inputs["Emission Color"].default_value = (*emission, 1.0)
            bsdf.inputs["Emission Strength"].default_value = emission_strength
    return m


def transfer_weights_from_body(target_obj, body_obj, arm_obj):
    """Transfers smooth bone weights from the intact MPFB2 body mesh onto any sculpted garment."""
    target_obj.parent = arm_obj
    mod_dt = target_obj.modifiers.new("WT", 'DATA_TRANSFER')
    mod_dt.object = body_obj
    mod_dt.use_vert_data = True
    mod_dt.data_types_verts = {'VGROUP_WEIGHTS'}
    mod_dt.vert_mapping = 'NEAREST'
    bpy.context.view_layer.objects.active = target_obj
    bpy.ops.object.datalayout_transfer(modifier=mod_dt.name)
    bpy.ops.object.modifier_apply(modifier=mod_dt.name)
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


def hide_covered_body_faces(body_obj, hide_fn):
    """Permanently deletes body polygons strictly hidden inside garments so zero skin clips through."""
    bm = bmesh.new()
    bm.from_mesh(body_obj.data)
    bm.faces.ensure_lookup_table()
    to_del = [f for f in bm.faces if hide_fn([v.index for v in f.verts], f.calc_center_median())]
    removed = len(to_del)
    if to_del:
        bmesh.ops.delete(bm, geom=to_del, context='FACES')
        loose = [v for v in bm.verts if not v.link_faces]
        if loose:
            bmesh.ops.delete(bm, geom=loose, context='VERTS')
    bm.to_mesh(body_obj.data)
    bm.free()
    body_obj.data.update()
    print(f"[HIDE BODY] removed {removed} covered polygons from {body_obj.name}")


def make_lofted_garment(name, mat, rings_spec, segs=32, pleat_amp=0.0, pleat_freq=10, thickness=0.009):
    bm = bmesh.new()
    rings = []
    for (z, cx, cy, rx, ry) in rings_spec:
        ring = []
        for s in range(segs):
            a = 2.0 * math.pi * s / segs
            pleat = 1.0 + pleat_amp * math.sin(a * pleat_freq)
            ring.append(bm.verts.new((cx + math.cos(a) * rx * pleat, cy + math.sin(a) * ry * pleat, z)))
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
    sol = obj.modifiers.new("Solidify", 'SOLIDIFY')
    sol.solidify_mode = 'EXTRUDE'
    sol.thickness = thickness
    sol.offset = 1.0
    sol.use_rim = True
    sol.use_even_offset = False
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier=sol.name)
    return obj


def make_fitted_band_from_body(name, mat, body_obj, vg_names, z_min, z_max, pad=0.006, thickness=0.011, segs=36, n_rings=3):
    """Builds a snug, closed, contoured ring (belt / collar / waistband) hugging exact body radial bounds per angle."""
    w_idx = {body_obj.vertex_groups[n].index for n in vg_names if n in body_obj.vertex_groups}
    pts = [v.co for v in body_obj.data.vertices if any(g.group in w_idx and g.weight > 0.35 for g in v.groups) and (z_min - 0.03) <= v.co.z <= (z_max + 0.03)]
    if not pts:
        pts = [v.co for v in body_obj.data.vertices if (z_min - 0.03) <= v.co.z <= (z_max + 0.03)]
    cx = sum(p.x for p in pts) / len(pts)
    cy = sum(p.y for p in pts) / len(pts)

    bm = bmesh.new()
    rings = []
    for ri in range(n_rings):
        t = ri / max(1, n_rings - 1)
        z = z_min + (z_max - z_min) * t
        band = [p for p in pts if abs(p.z - z) < max(0.022, (z_max - z_min) * 0.65)]
        if not band:
            band = pts
        # Measure max radius in angular sector bins around (cx, cy) so belt hugs front/back/sides tightly!
        radii = []
        for s in range(segs):
            a = 2.0 * math.pi * s / segs
            da = 2.0 * math.pi / segs * 1.6
            best = 0.0
            for p in band:
                ang = math.atan2(p.y - cy, p.x - cx)
                diff = abs((ang - a + math.pi) % (2.0 * math.pi) - math.pi)
                if diff <= da:
                    r = math.hypot(p.x - cx, p.y - cy)
                    if r > best:
                        best = r
            radii.append(best)
        # Fallback interpolation for empty bins + circular smoothing
        nz = [r for r in radii if r > 0.01]
        avg_r = sum(nz) / max(1, len(nz))
        radii = [r if r > 0.01 else avg_r for r in radii]
        for _ in range(3):
            radii = [0.25 * radii[(i - 1) % segs] + 0.5 * radii[i] + 0.25 * radii[(i + 1) % segs] for i in range(segs)]
        ring = []
        for s in range(segs):
            a = 2.0 * math.pi * s / segs
            r = radii[s] + pad
            ring.append(bm.verts.new((cx + math.cos(a) * r, cy + math.sin(a) * r, z)))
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
    sol = obj.modifiers.new("Solidify", 'SOLIDIFY')
    sol.solidify_mode = 'EXTRUDE'
    sol.thickness = thickness
    sol.offset = 1.0
    sol.use_rim = True
    sol.use_even_offset = False
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier=sol.name)
    return obj


def duplicate_clothing_shell(src_obj, name, mat, keep_fn, offset=0.014, thickness=0.010, smooth_iters=3, clamp_z_min=None, clamp_z_max=None):
    """Duplicates a body region with THICK solid walls, crisp flat hems (no torn edges!), and smooth normals."""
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

    # Smooth jagged cutout boundary BEFORE inflating, and snap torso hem verts flat to clamp_z_min / clamp_z_max
    boundary_verts = [v for v in bm.verts if v.is_boundary]
    for v in bm.verts:
        v.co = v.co + v.normal * offset
    if clamp_z_min is not None:
        for v in boundary_verts:
            if abs(v.co.z - clamp_z_min) < 0.036:
                v.co.z = clamp_z_min
    if clamp_z_max is not None:
        for v in boundary_verts:
            if abs(v.co.z - clamp_z_max) < 0.036:
                v.co.z = clamp_z_max
    bm.to_mesh(copy_obj.data)
    bm.free()

    # Temporarily remove Armature modifier so Smooth/Solidify apply cleanly FIRST with zero warnings!
    arm_mod_obj = None
    for mod in list(copy_obj.modifiers):
        if mod.type == 'ARMATURE':
            arm_mod_obj = mod.object
            copy_obj.modifiers.remove(mod)

    if smooth_iters > 0:
        sm = copy_obj.modifiers.new("Smooth", 'SMOOTH')
        sm.factor = 0.45
        sm.iterations = smooth_iters
        bpy.context.view_layer.objects.active = copy_obj
        bpy.ops.object.modifier_apply(modifier=sm.name)

    if clamp_z_min is not None:
        for v in copy_obj.data.vertices:
            if v.co.z < clamp_z_min:
                v.co.z = clamp_z_min
    copy_obj.data.update()

    # SAFE Solidify: use_even_offset=False prevents corner-miter spikes on open garment/hair shells!
    sol = copy_obj.modifiers.new("Solidify", 'SOLIDIFY')
    sol.solidify_mode = 'EXTRUDE'
    sol.thickness = thickness
    sol.offset = 0.85
    sol.use_rim = True
    sol.use_even_offset = False
    bpy.context.view_layer.objects.active = copy_obj
    bpy.ops.object.modifier_apply(modifier=sol.name)

    if arm_mod_obj is not None:
        new_arm = copy_obj.modifiers.new("Armature", 'ARMATURE')
        new_arm.object = arm_mod_obj

    for p in copy_obj.data.polygons:
        p.use_smooth = True
    return copy_obj


def add_rounded_box(name, mat, center, size, bevel=0.008, rot_euler=(0, 0, 0)):
    """Helper for clean pockets, buckles, straps, satchel bags, and trim strips."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co.x *= size[0]
        v.co.y *= size[1]
        v.co.z *= size[2]
    bmesh.ops.bevel(bm, geom=list(bm.edges), offset=min(bevel, min(size) * 0.35), segments=2, affect='EDGES', clamp_overlap=True)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    for p in mesh.polygons:
        p.use_smooth = True
    mesh.materials.append(mat)
    obj = bpy.data.objects.new(name, mesh)
    obj.location = center
    obj.rotation_euler = rot_euler
    bpy.context.scene.collection.objects.link(obj)
    return obj


def add_jacket_details(prefix, body_obj, arm_obj, m_jacket, m_trim, m_metal, H, is_utility=False):
    """Adds tailored slim collar, body-hugging pockets, and crisp bottom hem (zero floating tubes/bars!)."""
    out = []
    # Tailored slim collar hugging base of neck cleanly
    collar = make_fitted_band_from_body(f"{prefix}_Collar", m_trim, body_obj, ["neck_01", "spine_03"], H * 0.815, H * 0.838, pad=0.011, thickness=0.007, segs=32, n_rings=3)
    transfer_weights_from_body(collar, body_obj, arm_obj)
    out.append(collar)

    # Sample actual front torso surface at chest & waist
    w_t = get_vg_weights(body_obj, ["spine_01", "spine_02", "spine_03"])
    torso_pts = [v.co for v in body_obj.data.vertices if w_t.get(v.index, 0.0) > 0.35]

    def sample_front_y(x_pos, z_pos):
        cands = [p for p in torso_pts if abs(p.x - x_pos) < 0.032 and abs(p.z - z_pos) < 0.025 and p.y < 0.0]
        if cands:
            return min(p.y for p in cands)
        return -0.100

    # Chest flap pockets flush on curved chest surface (zero floating gap!)
    pw = 0.062 if is_utility else 0.052
    ph = 0.064 if is_utility else 0.050
    for side in (-1, 1):
        px = side * (0.086 if is_utility else 0.084)
        pz = H * 0.728
        py = sample_front_y(px, pz) - 0.015
        pkt = add_rounded_box(f"{prefix}_ChestPocket_{side:+d}", m_jacket, (px, py, pz), (pw, 0.012, ph), bevel=0.004, rot_euler=(0.06, 0, side * 0.24))
        transfer_weights_from_body(pkt, body_obj, arm_obj)
        out.append(pkt)
        flap = add_rounded_box(f"{prefix}_ChestFlap_{side:+d}", m_trim, (px, py - 0.003, pz + ph * 0.36), (pw * 1.04, 0.010, 0.016), bevel=0.003, rot_euler=(0.06, 0, side * 0.24))
        transfer_weights_from_body(flap, body_obj, arm_obj)
        out.append(flap)
        if is_utility:
            btn = add_rounded_box(f"{prefix}_ChestBtn_{side:+d}", m_metal, (px, py - 0.008, pz + ph * 0.32), (0.009, 0.005, 0.009), bevel=0.002)
            transfer_weights_from_body(btn, body_obj, arm_obj)
            out.append(btn)

    # Lower waist hip pockets flush against jacket
    for side in (-1, 1):
        px = side * 0.100
        pz = H * 0.592
        py = sample_front_y(px, pz) - 0.014
        hp = add_rounded_box(f"{prefix}_WaistPocket_{side:+d}", m_trim if is_utility else m_jacket, (px, py, pz), (0.062, 0.012, 0.056), bevel=0.004, rot_euler=(0.04, 0, side * 0.32))
        transfer_weights_from_body(hp, body_obj, arm_obj)
        out.append(hp)

    # Crisp slim tailored hem band sealing jacket bottom cleanly all the way around!
    hem = make_fitted_band_from_body(f"{prefix}_Hem", m_trim, body_obj, ["pelvis", "spine_01"], H * 0.526, H * 0.548, pad=0.013, thickness=0.007, segs=36, n_rings=2)
    transfer_weights_from_body(hem, body_obj, arm_obj)
    out.append(hem)
    return out


def make_fitted_skirt_garment(name, mat, body_obj, z_levels, pad_top_x=-0.020, pad_bot_x=0.020, pad_y=0.020, segs=36, pleat_amp=0.012, pleat_freq=12, flare_bottom=0.015):
    w_leg_idx = {body_obj.vertex_groups[n].index for n in ("pelvis", "thigh_l", "thigh_r", "calf_l", "calf_r") if n in body_obj.vertex_groups}
    leg_verts = [v.co for v in body_obj.data.vertices if any(g.group in w_leg_idx and g.weight > 0.45 for g in v.groups)]
    rings = []
    n = len(z_levels)
    for idx, z in enumerate(z_levels):
        t = (n - 1 - idx) / max(1, n - 1)
        band = [p for p in leg_verts if abs(p.z - z) < 0.030]
        if not band:
            band = [p for p in leg_verts if abs(p.z - z) < 0.075]
        xmin = min(p.x for p in band); xmax = max(p.x for p in band)
        ymin = min(p.y for p in band); ymax = max(p.y for p in band)
        cx = (xmin + xmax) * 0.5
        cy = (ymin + ymax) * 0.5
        s = math.pow(t, 0.45)
        rx = (xmax - xmin) * 0.5 * (0.86 + 0.14 * s) + (pad_bot_x + flare_bottom) * s
        ry = (ymax - ymin) * 0.5 * (0.86 + 0.14 * s) + (pad_y + flare_bottom * 0.55) * s
        rings.append((z, cx, cy, max(0.095, rx), max(0.080, ry)))
    return make_lofted_garment(name, mat, rings, segs=segs, pleat_amp=pleat_amp, pleat_freq=pleat_freq, thickness=0.010)


def add_shoe(name, mat_upper, mat_sole, body_obj, arm_obj, side_sign, is_sneaker=True):
    mw = body_obj.matrix_world
    foot_verts = [mw @ v.co for v in body_obj.data.vertices if (mw @ v.co).z < 0.070 and ((mw @ v.co).x * side_sign) > 0.04]
    xmin = min(p.x for p in foot_verts); xmax = max(p.x for p in foot_verts)
    ymin = min(p.y for p in foot_verts); ymax = max(p.y for p in foot_verts)
    cx = (xmin + xmax) * 0.5
    cy = (ymin + ymax) * 0.5
    rx = max(0.056, (xmax - xmin) * 0.62)
    ry = max(0.132, (ymax - ymin) * 0.58)
    h_top = 0.088 if is_sneaker else 0.058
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
        'age': 0.44 if not is_female else 0.40,
        'muscle': 0.34 if is_female else 0.62,
        'weight': 0.46 if is_female else 0.46,
        'proportions': 0.52,
        'height': 0.55,
        'cupsize': 0.42 if is_female else 0.0,
        'firmness': 0.65,
        'race': {'asian': 0.48, 'caucasian': 0.34, 'african': 0.18},
    }
    human = HumanService.create_human(mask_helpers=True, detailed_helpers=False, macro_detail_dict=macro)
    bpy.context.view_layer.objects.active = human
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
    bmesh.ops.create_uvsphere(bm, u_segments=16, v_segments=12, radius=1.0)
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


def add_sculpted_hair(arm, human, eye_z, hx, front_y, hz_max, style="male_short", m_hair=None):
    """Sculpts FULL, volumetric, stylized-realistic hair (NEVER a tight bald scalp cap!)."""
    extras = []
    head_pts = [human.matrix_world @ v.co for v in human.data.vertices if (human.matrix_world @ v.co).z > eye_z - 0.04]
    cx = sum(p.x for p in head_pts) / len(head_pts)
    cy = sum(p.y for p in head_pts) / len(head_pts)
    xmin = min(p.x for p in head_pts); xmax = max(p.x for p in head_pts)
    ymin = min(p.y for p in head_pts); ymax = max(p.y for p in head_pts)
    rx = (xmax - xmin) * 0.54
    ry = (ymax - ymin) * 0.54
    cz = (eye_z + hz_max) * 0.5 + 0.015

    # Thick sculpted base hair volume hugging crown/sides/back (keeps face & eyes 100% clear!)
    scalp_w = get_vg_weights(human, ["scalp"])
    hair_base = duplicate_clothing_shell(
        human, "Hair_Volume", m_hair,
        lambda vidxs, c: (
            (sum(scalp_w.get(vi, 0.0) for vi in vidxs) > 0.8 and c.z > eye_z + 0.022)
            or (c.y > cy + 0.018 and c.z > eye_z - 0.020)
        ),
        offset=0.012, thickness=0.012, smooth_iters=5
    )
    hair_base.parent = arm
    extras.append(hair_base)

    # Sleek, natural skull-hugging hair (zero mushroom bulge or bald cap!)
    if style == "male_short":
        tuft = add_sphere("Hair_Crown", m_hair, (cx, cy + 0.014, hz_max - 0.062), (rx * 0.90, ry * 0.88, 0.058), arm, "head")
        fringe = add_sphere("Hair_Fringe", m_hair, (cx + 0.006, ymin + 0.052, eye_z + 0.062), (rx * 0.72, 0.028, 0.022), arm, "head")
        fringe.rotation_euler = (0.35, -0.06, 0.08)
        back = add_sphere("Hair_Back", m_hair, (cx, ymax - 0.044, eye_z + 0.018), (rx * 0.82, 0.036, 0.058), arm, "head")
        sides = [
            add_sphere("Hair_SideL", m_hair, (xmin + 0.024, cy + 0.026, eye_z + 0.032), (0.016, ry * 0.48, 0.040), arm, "head"),
            add_sphere("Hair_SideR", m_hair, (xmax - 0.024, cy + 0.026, eye_z + 0.032), (0.016, ry * 0.48, 0.040), arm, "head"),
        ]
        for o in [tuft, fringe, back] + sides:
            o.matrix_parent_inverse = arm.matrix_world.inverted()
            extras.append(o)

    elif style == "kishu_ponytail":
        crown = add_sphere("Hair_Crown", m_hair, (cx, cy + 0.016, hz_max - 0.062), (rx * 0.92, ry * 0.90, 0.058), arm, "head")
        # Natural sleek side-swept bangs lying flat against upper forehead
        bang_l = add_sphere("Hair_BangL", m_hair, (cx - rx * 0.34, ymin + 0.050, eye_z + 0.060), (0.038, 0.022, 0.018), arm, "head")
        bang_l.rotation_euler = (0.30, 0.22, -0.35)
        bang_r = add_sphere("Hair_BangR", m_hair, (cx + rx * 0.34, ymin + 0.050, eye_z + 0.058), (0.040, 0.022, 0.019), arm, "head")
        bang_r.rotation_euler = (0.30, -0.24, 0.35)
        sides = [
            add_sphere("Hair_SideL", m_hair, (xmin + 0.022, cy + 0.028, eye_z + 0.026), (0.018, ry * 0.52, 0.044), arm, "head"),
            add_sphere("Hair_SideR", m_hair, (xmax - 0.022, cy + 0.028, eye_z + 0.026), (0.018, ry * 0.52, 0.044), arm, "head"),
        ]
        # Hair-tie band + real curved lofted ponytail hanging clearly behind head & shoulders!
        m_tie = make_mat("M_Kishu_HairTie", (0.08, 0.80, 0.90), roughness=0.42)
        tie = add_sphere("Hair_Tie", m_tie, (cx, ymax - 0.002, eye_z + 0.048), (0.028, 0.022, 0.028), arm, "head")
        bm = bmesh.new()
        pts_spec = [
            (0.000, 0.000, 0.048, 0.022, 0.022),
            (0.000, 0.042, 0.042, 0.038, 0.034),
            (0.000, 0.072, 0.006, 0.044, 0.036),
            (0.000, 0.084, -0.058, 0.040, 0.032),
            (0.000, 0.088, -0.128, 0.030, 0.024),
            (0.000, 0.086, -0.188, 0.014, 0.012),
        ]
        segs = 18
        rings = []
        for ox, oy, oz, rxx, ryy in pts_spec:
            ring = []
            for s in range(segs):
                a = 2.0 * math.pi * s / segs
                ring.append(bm.verts.new((cx + ox + math.cos(a) * rxx, ymax + oy + math.sin(a) * ryy * 0.65, eye_z + oz)))
            rings.append(ring)
        for r0, r1 in zip(rings[:-1], rings[1:]):
            for s in range(segs):
                sn = (s + 1) % segs
                bm.faces.new((r0[s], r0[sn], r1[sn], r1[s]))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        pm = bpy.data.meshes.new("Hair_Ponytail")
        bm.to_mesh(pm)
        bm.free()
        for p in pm.polygons:
            p.use_smooth = True
        pm.materials.append(m_hair)
        ptail = bpy.data.objects.new("Hair_Ponytail", pm)
        bpy.context.scene.collection.objects.link(ptail)
        assign_rigid_bone(ptail, arm, "head")
        for o in [crown, bang_l, bang_r, tie, ptail] + sides:
            o.matrix_parent_inverse = arm.matrix_world.inverted()
            extras.append(o)

    elif style == "saree_bun":
        crown = add_sphere("Hair_Crown", m_hair, (cx, cy + 0.016, hz_max - 0.062), (rx * 0.92, ry * 0.90, 0.058), arm, "head")
        bun = add_sphere("Hair_Bun", m_hair, (cx, ymax + 0.014, eye_z + 0.014), (0.056, 0.050, 0.054), arm, "head")
        for o in (crown, bun):
            o.matrix_parent_inverse = arm.matrix_world.inverted()
            extras.append(o)

    return extras


def add_natural_face_and_hair(arm, human, is_female=False, hair_style="male_short", add_bindi=False):
    bpy.context.view_layer.update()
    H = max((human.matrix_world @ v.co).z for v in human.data.vertices)
    head_pts = [human.matrix_world @ v.co for v in human.data.vertices if (human.matrix_world @ v.co).z > H * 0.87]
    hx = sum(p.x for p in head_pts) / len(head_pts)
    hz_min = min(p.z for p in head_pts); hz_max = max(p.z for p in head_pts)
    eye_z = hz_max - 0.122 * (H / 1.72)
    front_pts = [p for p in head_pts if abs(p.x - hx) < 0.045 and abs(p.z - eye_z) < 0.018]
    front_y = min(p.y for p in front_pts) if front_pts else min(p.y for p in head_pts)
    print(f"[FACE] style={hair_style} H={H:.3f} hz=({hz_min:.3f},{hz_max:.3f}) eye_z={eye_z:.3f} front_y={front_y:.3f}")

    m_dark = make_mat("M_Char_EyeDark", (0.04, 0.025, 0.02), roughness=0.08)
    m_white = make_mat("M_Char_EyeWhite", (0.86, 0.84, 0.80), roughness=0.16)
    m_hair = make_mat("M_Char_Hair", (0.025, 0.02, 0.018), roughness=0.52)
    extras = []

    eye_sx = 0.030 * (H / 1.72)
    for sx in (-eye_sx, eye_sx):
        o_ey = add_sphere(f"Eye_{sx:+.2f}", m_white, (hx + sx, front_y + 0.022, eye_z), (0.010, 0.006, 0.005), arm, "head")
        o_pu = add_sphere(f"Pupil_{sx:+.2f}", m_dark, (hx + sx, front_y + 0.017, eye_z), (0.005, 0.0035, 0.005), arm, "head")
        o_br = add_sphere(f"Brow_{sx:+.2f}", m_hair, (hx + sx, front_y + 0.008, eye_z + 0.020), (0.019, 0.006, 0.0034), arm, "head")
        for o in (o_ey, o_pu, o_br):
            o.matrix_parent_inverse = arm.matrix_world.inverted()
        extras.extend([o_ey, o_pu, o_br])

    if add_bindi:
        m_bindi = make_mat("M_Char_Bindi", (0.76, 0.04, 0.06), roughness=0.32)
        o_bi = add_sphere("Bindi", m_bindi, (hx, front_y + 0.004, eye_z + 0.024), (0.0038, 0.0025, 0.0038), arm, "head")
        o_bi.matrix_parent_inverse = arm.matrix_world.inverted()
        extras.append(o_bi)

    extras.extend(add_sculpted_hair(arm, human, eye_z, hx, front_y, hz_max, style=hair_style, m_hair=m_hair))
    return extras


def render_views(name, target_h, views=("front", "side", "back")):
    scene = bpy.context.scene
    scene.render.engine = 'BLENDER_EEVEE'
    scene.render.resolution_x = 560
    scene.render.resolution_y = 780
    scene.render.image_settings.file_format = 'PNG'
    scene.view_settings.view_transform = 'Standard'
    if not scene.world:
        scene.world = bpy.data.worlds.new("W")
    scene.world.use_nodes = True
    bg = scene.world.node_tree.nodes.get("Background")
    if bg:
        bg.inputs["Color"].default_value = (0.18, 0.20, 0.24, 1.0)
        bg.inputs["Strength"].default_value = 0.90

    for nm, loc, energy, col in [
        ("Key", (2.6, -3.0, 2.8), 220, (1.0, 0.95, 0.88)),
        ("Fill", (-2.6, -1.6, 2.0), 110, (0.78, 0.88, 1.0)),
        ("Rim", (0.2, 2.8, 2.5), 140, (0.95, 0.90, 1.0)),
    ]:
        ld = bpy.data.lights.new(nm, 'AREA')
        ld.energy = energy
        ld.size = 1.8
        ld.color = col
        lo = bpy.data.objects.new(nm, ld)
        lo.location = loc
        lo.rotation_euler = (Vector((0, 0, target_h * 0.5)) - lo.location).to_track_quat('-Z', 'Y').to_euler()
        scene.collection.objects.link(lo)

    cam_data = bpy.data.cameras.new("Cam")
    cam_data.lens = 50
    cam = bpy.data.objects.new("Cam", cam_data)
    scene.collection.objects.link(cam)
    scene.camera = cam

    locs = {
        "front": (0.22, -3.10, target_h * 0.53),
        "side":  (3.05, 0.0, target_h * 0.53),
        "back":  (0.20, 3.10, target_h * 0.53),
    }
    for v in views:
        cam.location = locs[v]
        cam.rotation_euler = (Vector((0.0, 0.0, target_h * 0.50)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
        out_png = os.path.join(REN_DIR, f"{name}_{v}.png")
        scene.render.filepath = out_png
        bpy.ops.render.render(write_still=True)


def export_character_cm_fbx(arm, meshes, out_name):
    """Exports directly in pure Unreal centimeters (1 unit = 1 cm) with FBX_SCALE_NONE!"""
    bpy.context.scene.unit_settings.system = 'METRIC'
    bpy.context.scene.unit_settings.scale_length = 0.01
    arm.scale = (100.0, 100.0, 100.0)
    bpy.context.view_layer.update()

    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    for m in meshes:
        m.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)

    b_head = arm.data.bones.get("head")
    b_foot = arm.data.bones.get("foot_l")
    z_all = [(m.matrix_world @ v.co).z for m in meshes for v in m.data.vertices]
    print(f"[STATS {out_name}] head.z={b_head.head_local.z:.1f} cm foot.z={b_foot.head_local.z:.1f} cm meshZ=({min(z_all):.1f},{max(z_all):.1f}) cm totalH={max(z_all)-min(z_all):.1f} cm")

    out_path = os.path.join(EXP_DIR, f"{out_name}_cm.fbx")
    bpy.ops.export_scene.fbx(
        filepath=out_path,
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
    print(f"[EXPORT CHAR CM] {out_path} ({os.path.getsize(out_path)} bytes)")


# ==============================================================================
# 1. RISHI (175 cm — Cobalt Jacket w/ collar+pockets+hem, Dark Tee, Fitted Belt, Dark Jeans)
# ==============================================================================
def build_rana():
    H = 1.75
    human, arm = make_base_character(False, H)
    m_jacket = make_mat("M_Rana_Jacket", (0.09, 0.30, 0.72), roughness=0.62)
    m_jtrim  = make_mat("M_Rana_JacketTrim", (0.05, 0.19, 0.48), roughness=0.68)
    m_tee    = make_mat("M_Rana_Tee", (0.08, 0.09, 0.11), roughness=0.82)
    m_jeans  = make_mat("M_Rana_Jeans", (0.08, 0.11, 0.16), roughness=0.84)
    m_belt   = make_mat("M_Char_Belt", (0.14, 0.09, 0.06), roughness=0.45)
    m_buckle = make_mat("M_Char_Buckle", (0.72, 0.66, 0.50), roughness=0.28, metallic=0.85)
    m_shoe   = make_mat("M_Char_Shoe", (0.14, 0.16, 0.20), roughness=0.48)
    m_sole   = make_mat("M_Char_Sole", (0.86, 0.85, 0.82), roughness=0.60)

    w_upper = get_vg_weights(human, ["spine_01", "spine_02", "spine_03", "clavicle_l", "clavicle_r", "upperarm_l", "upperarm_r", "lowerarm_l", "lowerarm_r"])
    w_torso = get_vg_weights(human, ["pelvis", "spine_01", "spine_02", "spine_03"])
    w_legs  = get_vg_weights(human, ["pelvis", "thigh_l", "thigh_r", "calf_l", "calf_r"])

    tee = duplicate_clothing_shell(
        human, "Rana_Tee", m_tee,
        lambda vidxs, c: sum(w_torso.get(vi, 0) for vi in vidxs) > 0.9 and H * 0.48 <= c.z <= H * 0.838,
        offset=0.008, thickness=0.008, smooth_iters=3, clamp_z_min=H * 0.485, clamp_z_max=H * 0.832
    )
    jacket = duplicate_clothing_shell(
        human, "Rana_Jacket", m_jacket,
        lambda vidxs, c: sum(w_upper.get(vi, 0) for vi in vidxs) > 1.0 and H * 0.520 <= c.z <= H * 0.848 and not (c.y < -0.055 and abs(c.x) < 0.036 and c.z > H * 0.520),
        offset=0.017, thickness=0.011, smooth_iters=3, clamp_z_min=H * 0.524
    )
    jdetails = add_jacket_details("Rana", human, arm, m_jacket, m_jtrim, m_buckle, H, is_utility=False)

    jeans = duplicate_clothing_shell(
        human, "Rana_Jeans", m_jeans,
        lambda vidxs, c: sum(w_legs.get(vi, 0) for vi in vidxs) > 0.9 and H * 0.048 <= c.z <= H * 0.558,
        offset=0.012, thickness=0.010, smooth_iters=3, clamp_z_min=H * 0.050, clamp_z_max=H * 0.554
    )
    belt = make_fitted_band_from_body("Rana_Belt", m_belt, human, ["pelvis", "spine_01"], H * 0.512, H * 0.540, pad=0.015, thickness=0.010, segs=36, n_rings=2)
    transfer_weights_from_body(belt, human, arm)
    w_t = get_vg_weights(human, ["pelvis", "spine_01"])
    front_b = min(v.co.y for v in human.data.vertices if w_t.get(v.index, 0) > 0.35 and abs(v.co.x) < 0.03 and H * 0.51 <= v.co.z <= H * 0.545)
    buckle = add_rounded_box("Rana_BeltBuckle", m_buckle, (0.0, front_b - 0.025, H * 0.526), (0.044, 0.014, 0.034), bevel=0.004)
    transfer_weights_from_body(buckle, human, arm)

    shoes = add_shoe("Rana_Shoe_L", m_shoe, m_sole, human, arm, 1.0, True) + add_shoe("Rana_Shoe_R", m_shoe, m_sole, human, arm, -1.0, True)
    extras = add_natural_face_and_hair(arm, human, is_female=False, hair_style="male_short", add_bindi=False)

    # DELETE ALL BODY POLYGONS HIDDEN INSIDE SHIRT/JACKET/JEANS (ZERO lower-back or waist clipping!)
    w_arm = get_vg_weights(human, ["upperarm_l", "upperarm_r", "lowerarm_l", "lowerarm_r"])
    hide_covered_body_faces(
        human,
        lambda vidxs, c: (
            (sum(w_torso.get(vi, 0) for vi in vidxs) > 1.2 and H * 0.08 < c.z < H * 0.815)
            or (sum(w_legs.get(vi, 0) for vi in vidxs) > 1.2 and H * 0.07 < c.z < H * 0.53)
            or (sum(w_arm.get(vi, 0) for vi in vidxs) > 1.4 and c.z > H * 0.56 and abs(c.x) < 0.44)
        )
    )

    for m in (tee, jacket, jeans):
        m.parent = arm
    all_meshes = [human, tee, jacket, jeans, belt, buckle] + jdetails + shoes + extras
    render_views("char_rana", H, views=("front", "side", "back"))
    export_character_cm_fbx(arm, all_meshes, "SK_Rana_Verma")


# ==============================================================================
# 2. MALE KURTA PEDESTRIAN (172 cm)
# ==============================================================================
def build_npc_kurta():
    H = 1.72
    human, arm = make_base_character(False, H)
    m_kurta  = make_mat("M_Kurta_Saffron", (0.86, 0.48, 0.14), roughness=0.78)
    m_pyjama = make_mat("M_Kurta_Pyjama", (0.86, 0.82, 0.72), roughness=0.80)
    m_shoe   = make_mat("M_Char_Sandal", (0.26, 0.15, 0.09), roughness=0.55)
    m_sole   = make_mat("M_Char_SoleDark", (0.10, 0.07, 0.05), roughness=0.78)

    w_upper = get_vg_weights(human, ["spine_01", "spine_02", "spine_03", "clavicle_l", "clavicle_r", "upperarm_l", "upperarm_r", "lowerarm_l", "lowerarm_r"])
    w_torso = get_vg_weights(human, ["pelvis", "spine_01", "spine_02", "spine_03"])
    w_legs  = get_vg_weights(human, ["pelvis", "thigh_l", "thigh_r", "calf_l", "calf_r"])

    kurta_top = duplicate_clothing_shell(
        human, "NPC_KurtaTop", m_kurta,
        lambda vidxs, c: sum(w_upper.get(vi, 0) for vi in vidxs) > 1.0 and H * 0.555 <= c.z <= H * 0.855,
        offset=0.017, thickness=0.011, smooth_iters=3, clamp_z_min=H * 0.555
    )
    collar = make_fitted_band_from_body("Kurta_Collar", m_kurta, human, ["neck_01", "spine_03"], H * 0.818, H * 0.852, pad=0.015, thickness=0.011, segs=30, n_rings=2)
    transfer_weights_from_body(collar, human, arm)
    kurta_skirt = make_fitted_skirt_garment(
        "NPC_KurtaSkirt", m_kurta, human,
        [H * 0.36, H * 0.43, H * 0.50, H * 0.565, H * 0.61],
        pad_top_x=0.008, pad_bot_x=0.032, pad_y=0.032, segs=36, pleat_amp=0.012, pleat_freq=8, flare_bottom=0.020
    )
    transfer_weights_from_body(kurta_skirt, human, arm)
    pyjama = duplicate_clothing_shell(
        human, "NPC_Pyjama", m_pyjama,
        lambda vidxs, c: sum(w_legs.get(vi, 0) for vi in vidxs) > 0.9 and H * 0.048 <= c.z <= H * 0.56,
        offset=0.011, thickness=0.009, smooth_iters=3, clamp_z_min=H * 0.050
    )
    shoes = add_shoe("Kurta_Shoe_L", m_shoe, m_sole, human, arm, 1.0, False) + add_shoe("Kurta_Shoe_R", m_shoe, m_sole, human, arm, -1.0, False)
    extras = add_natural_face_and_hair(arm, human, is_female=False, hair_style="male_short", add_bindi=False)

    hide_covered_body_faces(
        human,
        lambda vidxs, c: (
            (sum(w_torso.get(vi, 0) for vi in vidxs) > 1.2 and H * 0.08 < c.z < H * 0.815)
            or (sum(w_legs.get(vi, 0) for vi in vidxs) > 1.2 and H * 0.07 < c.z < H * 0.53)
        )
    )
    for m in (kurta_top, pyjama):
        m.parent = arm
    all_meshes = [human, kurta_top, collar, kurta_skirt, pyjama] + shoes + extras
    render_views("char_kurta", H, views=("front",))
    export_character_cm_fbx(arm, all_meshes, "SK_NPC_Kurta")


# ==============================================================================
# 3. FEMALE SAREE PEDESTRIAN (163 cm)
# ==============================================================================
def build_npc_saree():
    H = 1.63
    human, arm = make_base_character(True, H)
    m_saree  = make_mat("M_Saree_Magenta", (0.70, 0.12, 0.34), roughness=0.66)
    m_gold   = make_mat("M_Saree_Gold", (0.86, 0.66, 0.22), roughness=0.35, metallic=0.55)
    m_blouse = make_mat("M_Saree_Blouse", (0.30, 0.06, 0.16), roughness=0.68)
    m_shoe   = make_mat("M_Char_Sandal", (0.30, 0.17, 0.10), roughness=0.55)
    m_sole   = make_mat("M_Char_SoleDark", (0.12, 0.08, 0.06), roughness=0.78)

    w_upper = get_vg_weights(human, ["spine_02", "spine_03", "clavicle_l", "clavicle_r", "upperarm_l", "upperarm_r"])
    w_legs  = get_vg_weights(human, ["pelvis", "thigh_l", "thigh_r", "calf_l", "calf_r"])
    blouse = duplicate_clothing_shell(
        human, "NPC_Blouse", m_blouse,
        lambda vidxs, c: sum(w_upper.get(vi, 0) for vi in vidxs) > 1.0 and H * 0.635 <= c.z <= H * 0.855,
        offset=0.011, thickness=0.009, smooth_iters=3, clamp_z_min=H * 0.635
    )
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
    pallu = duplicate_clothing_shell(
        human, "NPC_SareePallu", m_saree,
        lambda vidxs, c: sum(w_upper.get(vi, 0) for vi in vidxs) > 1.0 and H * 0.58 <= c.z <= H * 0.855 and ((c.x + (c.z - H * 0.68) * 0.55) > -0.025),
        offset=0.022, thickness=0.008, smooth_iters=4
    )
    pallu.parent = arm
    blouse.parent = arm
    shoes = add_shoe("Saree_Shoe_L", m_shoe, m_sole, human, arm, 1.0, False) + add_shoe("Saree_Shoe_R", m_shoe, m_sole, human, arm, -1.0, False)
    extras = add_natural_face_and_hair(arm, human, is_female=True, hair_style="saree_bun", add_bindi=True)

    hide_covered_body_faces(
        human,
        lambda vidxs, c: (sum(w_legs.get(vi, 0) for vi in vidxs) > 1.3 and H * 0.09 < c.z < H * 0.57)
    )
    all_meshes = [human, blouse, skirt, border, pallu] + shoes + extras
    render_views("char_saree", H, views=("front",))
    export_character_cm_fbx(arm, all_meshes, "SK_NPC_Saree")


if __name__ == "__main__":
    build_rana()
    build_npc_kurta()
    build_npc_saree()
    print("=== PHASE 1 CHARACTERS V3 (CM, HIDDEN BODY, THICK CLOTHES, SCULPTED HAIR) COMPLETE ===")
