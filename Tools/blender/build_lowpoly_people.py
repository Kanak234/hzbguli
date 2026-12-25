# Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.
"""
Hazaribagh Galiz v2.1 — Low-Poly Comic People Kit Builder (Blender 5.3, Pass 3)

Fixes all owner review items before Unreal import:
- Seamless continuous arms (shoulder tucked inside chest loft, ZERO floating balls!)
- Upper arm + forearm parented with exact matching elbow radius (zero pinch/gap in any pose)
- Sculpted comic hands sized to face height (~14 cm): palm + thumb + finger blocks
  in three variants: LP_Hand (open), LP_Hand_Fist, LP_Hand_Grip (wheel/weapon)
- Rishi jacket: NO cross! Single clean diagonal neon cyan accent line + matte dark zip
- Women (Kishu, Sari, Salwar, Dupatta): narrower shoulders, softer sculpted face/jaw/brows,
  clearly visible front-framing hair (high side ponytail, bun+gajra, over-shoulder braid,
  soft dupatta drape)
- ALL clothes parts contoured directly to the torso loft (NO floating chest/back plates!)
- Continuous lofted cloth drapes for Sari pallu (diagonal hip->shoulder->back) and Dupatta
- Renders front lineup, heroes front/side/back, women close-up, AND walk/aim/sitting poses!
"""

import bpy
import bmesh
import math
import os
from mathutils import Vector, Matrix, Euler

ROOT_DIR = r"F:\Projects\HazaribaghGaliz"
OUT_FBX = os.path.join(ROOT_DIR, "Art", "Export", "LowPolyPeople")
OUT_IMG = os.path.join(ROOT_DIR, "Docs", "lowpoly")
os.makedirs(OUT_FBX, exist_ok=True)
os.makedirs(OUT_IMG, exist_ok=True)

MAT_DEFS = {
    "M_LP_Primary":   (0.10, 0.30, 0.80, 1.0, 0.58, 0.0),
    "M_LP_Secondary": (0.88, 0.90, 0.94, 1.0, 0.55, 0.0),
    "M_LP_Accent":    (0.95, 0.72, 0.16, 1.0, 0.45, 0.15),
    "M_LP_Skin":      (0.58, 0.36, 0.24, 1.0, 0.65, 0.0),
    "M_LP_Hair":      (0.05, 0.04, 0.04, 1.0, 0.72, 0.0),
    "M_LP_Pants":     (0.10, 0.13, 0.22, 1.0, 0.70, 0.0),
    "M_LP_Shoe":      (0.12, 0.13, 0.16, 1.0, 0.62, 0.0),
    "M_LP_Sole":      (0.84, 0.82, 0.78, 1.0, 0.75, 0.0),
    "M_LP_EyeWhite":  (0.97, 0.97, 0.99, 1.0, 0.28, 0.0),
    "M_LP_EyeDark":   (0.04, 0.04, 0.05, 1.0, 0.20, 0.0),
    "M_LP_Mouth":     (0.56, 0.24, 0.21, 1.0, 0.52, 0.0),
    "M_LP_Neon":      (0.08, 0.92, 1.00, 1.0, 0.25, 0.0),
    "M_LP_Metal":     (0.76, 0.66, 0.26, 1.0, 0.32, 0.85),
    "M_LP_Leather":   (0.32, 0.16, 0.07, 1.0, 0.58, 0.05),
}

MAT_CACHE = {}

def get_mat(name, color_override=None, emit=0.0):
    key = (name, color_override, emit)
    if key in MAT_CACHE:
        return MAT_CACHE[key]
    mat = bpy.data.materials.new(name=name if color_override is None else f"{name}_p")
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    r, g, b, a, rough, metal = MAT_DEFS[name]
    if color_override is not None:
        r, g, b = color_override
    bsdf.inputs["Base Color"].default_value = (r, g, b, a)
    bsdf.inputs["Roughness"].default_value = rough
    bsdf.inputs["Metallic"].default_value = metal
    if name == "M_LP_Neon" or emit > 0.0:
        if "Emission Color" in bsdf.inputs:
            bsdf.inputs["Emission Color"].default_value = (r, g, b, 1.0)
            bsdf.inputs["Emission Strength"].default_value = emit if emit > 0.0 else 2.2
    MAT_CACHE[key] = mat
    return mat

def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    MAT_CACHE.clear()

# ----------------------------------------------------------------------------
# BMesh Low-Poly Sculpting Primitives (+X forward, +Y right, +Z up, metres)
# ----------------------------------------------------------------------------

def assign_mat_to_faces(faces, mat_idx):
    for f in faces:
        f.material_index = mat_idx

def add_loft(bm, rings, mat_idx=0, cap_bottom=True, cap_top=True, smooth=True):
    ring_verts = []
    for r in rings:
        if len(r) == 2 and isinstance(r[1], list):
            vs = [bm.verts.new(Vector(p)) for p in r[1]]
        else:
            cx, cy, cz = r[0]
            rx, ry = r[1], r[2]
            segs = r[3]
            rotx = math.radians(r[4]) if len(r) > 4 else 0.0
            roty = math.radians(r[5]) if len(r) > 5 else 0.0
            m = Euler((rotx, roty, 0.0), 'XYZ').to_matrix()
            c = Vector((cx, cy, cz))
            vs = []
            for i in range(segs):
                ang = (2.0 * math.pi * i) / segs
                p = Vector((math.cos(ang) * rx, math.sin(ang) * ry, 0.0))
                vs.append(bm.verts.new(c + m @ p))
        ring_verts.append(vs)

    created = []
    for k in range(len(ring_verts) - 1):
        r0, r1 = ring_verts[k], ring_verts[k + 1]
        n = len(r0)
        for i in range(n):
            j = (i + 1) % n
            try:
                f = bm.faces.new((r0[i], r0[j], r1[j], r1[i]))
                f.material_index = mat_idx
                f.smooth = smooth
                created.append(f)
            except ValueError:
                pass
    if cap_bottom and len(ring_verts[0]) >= 3:
        try:
            f = bm.faces.new(list(reversed(ring_verts[0])))
            f.material_index = mat_idx
            f.smooth = smooth
            created.append(f)
        except ValueError:
            pass
    if cap_top and len(ring_verts[-1]) >= 3:
        try:
            f = bm.faces.new(ring_verts[-1])
            f.material_index = mat_idx
            f.smooth = smooth
            created.append(f)
        except ValueError:
            pass
    return created

def add_ribbon_drape(bm, spine_pts, mat_idx=0, closed_ends=True, smooth=True):
    """
    Continuous thick cloth ribbon lofted along a 3D spine with optional subtle pleating!
    spine_pts: list of (center_vec, width_vec, normal_vec, half_width, half_thick, pleat_amp)
    """
    rings = []
    for pt in spine_pts:
        c, wdir, ndir, hw, ht = pt[0], pt[1], pt[2], pt[3], pt[4]
        pleat = pt[5] if len(pt) > 5 else 0.0
        w = wdir.normalized()
        n = ndir.normalized()
        # 8-point cross-section around front & back faces (pleat ripples gently)
        top = [(-1.0, 1.0, 0.0), (-0.33, 1.0, pleat), (0.33, 1.0, -pleat * 0.8), (1.0, 1.0, 0.0)]
        bot = [(1.0, -1.0, 0.0), (0.33, -1.0, -pleat * 0.5), (-0.33, -1.0, pleat * 0.5), (-1.0, -1.0, 0.0)]
        vs = []
        for u, s, pl in top + bot:
            pos = c + w * (u * hw) + n * (s * ht + pl)
            vs.append(bm.verts.new(pos))
        rings.append(vs)

    created = []
    for k in range(len(rings) - 1):
        r0, r1 = rings[k], rings[k + 1]
        m = len(r0)
        for i in range(m):
            j = (i + 1) % m
            try:
                f = bm.faces.new((r0[i], r0[j], r1[j], r1[i]))
                f.material_index = mat_idx
                f.smooth = smooth
                created.append(f)
            except ValueError:
                pass
    if closed_ends:
        try:
            f0 = bm.faces.new(list(reversed(rings[0])))
            f0.material_index = mat_idx; f0.smooth = smooth; created.append(f0)
            f1 = bm.faces.new(rings[-1])
            f1.material_index = mat_idx; f1.smooth = smooth; created.append(f1)
        except ValueError:
            pass
    return created

def add_body_band(bm, profile_fn, z0, z1, inflate, mat_idx=0, ang_start=0.0, ang_end=2*math.pi, segs=12, thickness=0.012, z_steps=2):
    """
    Creates a flush contoured cloth shell or strap wrapping the exact torso ellipse!
    Never floats or sticks out as a flat box.
    """
    full_circle = abs((ang_end - ang_start) - 2 * math.pi) < 1e-3
    if full_circle:
        rings = []
        for zi in range(z_steps + 1):
            t = zi / z_steps
            z = z0 + (z1 - z0) * t
            cx, rx, ry = profile_fn(z)
            rings.append(((cx, 0.0, z), rx + inflate, ry + inflate, segs))
        return add_loft(bm, rings, mat_idx=mat_idx, cap_bottom=True, cap_top=True, smooth=True)
    else:
        # Partial wrap arc with real inner/outer thickness
        verts_outer = []
        verts_inner = []
        for zi in range(z_steps + 1):
            t = zi / z_steps
            z = z0 + (z1 - z0) * t
            cx, rx, ry = profile_fn(z)
            ro = []
            ri = []
            for i in range(segs + 1):
                a = ang_start + (ang_end - ang_start) * (i / segs)
                ca, sa = math.cos(a), math.sin(a)
                ro.append(bm.verts.new(Vector((cx + ca * (rx + inflate), sa * (ry + inflate), z))))
                ri.append(bm.verts.new(Vector((cx + ca * (rx + inflate - thickness), sa * (ry + inflate - thickness), z))))
            verts_outer.append(ro)
            verts_inner.append(ri)
        created = []
        for zi in range(z_steps):
            for i in range(segs):
                try:
                    fo = bm.faces.new((verts_outer[zi][i], verts_outer[zi][i+1], verts_outer[zi+1][i+1], verts_outer[zi+1][i]))
                    fo.material_index = mat_idx; fo.smooth = True; created.append(fo)
                    fi = bm.faces.new((verts_inner[zi][i+1], verts_inner[zi][i], verts_inner[zi+1][i], verts_inner[zi+1][i+1]))
                    fi.material_index = mat_idx; fi.smooth = True; created.append(fi)
                except ValueError:
                    pass
        # Stitch side borders, top and bottom
        for zi in range(z_steps):
            for idx_pair in ((0, True), (segs, False)):
                idx, rev = idx_pair
                try:
                    quad = (verts_inner[zi][idx], verts_outer[zi][idx], verts_outer[zi+1][idx], verts_inner[zi+1][idx])
                    f = bm.faces.new(quad if not rev else list(reversed(quad)))
                    f.material_index = mat_idx; f.smooth = True; created.append(f)
                except ValueError:
                    pass
        for i in range(segs):
            try:
                fb = bm.faces.new((verts_inner[0][i], verts_inner[0][i+1], verts_outer[0][i+1], verts_outer[0][i]))
                fb.material_index = mat_idx; fb.smooth = True; created.append(fb)
                ft = bm.faces.new((verts_outer[-1][i], verts_outer[-1][i+1], verts_inner[-1][i+1], verts_inner[-1][i]))
                ft.material_index = mat_idx; ft.smooth = True; created.append(ft)
            except ValueError:
                pass
        return created

def add_torso_strip(bm, profile_fn, z_ang_pts, half_width_rad=0.08, inflate=0.008, half_thick=0.009, mat_idx=0):
    """
    Wraps a clean curved stripe/strap flush around the torso surface along (z, angle_rad) waypoints!
    Used for Rishi's diagonal neon line, Kishu's courier strap, Sachin's strap, etc.
    """
    spine = []
    for k, (z, ang) in enumerate(z_ang_pts):
        cx, rx, ry = profile_fn(z)
        px = cx + math.cos(ang) * (rx + inflate)
        py = math.sin(ang) * (ry + inflate)
        p = Vector((px, py, z))
        # Outward surface normal on ellipse
        nx = math.cos(ang) / max(rx, 0.01)
        ny = math.sin(ang) / max(ry, 0.01)
        n = Vector((nx, ny, 0.0)).normalized()
        # Tangent along strip direction
        if k < len(z_ang_pts) - 1:
            z2, a2 = z_ang_pts[k + 1]
            cx2, rx2, ry2 = profile_fn(z2)
            p2 = Vector((cx2 + math.cos(a2) * (rx2 + inflate), math.sin(a2) * (ry2 + inflate), z2))
            tvec = p2 - p
        else:
            z0, a0 = z_ang_pts[k - 1]
            cx0, rx0, ry0 = profile_fn(z0)
            p0 = Vector((cx0 + math.cos(a0) * (rx0 + inflate), math.sin(a0) * (ry0 + inflate), z0))
            tvec = p - p0
        wdir = n.cross(tvec)
        if wdir.length < 1e-4:
            wdir = Vector((0, 1, 0))
        spine.append((p, wdir, n, half_width_rad, half_thick, 0.0))
    return add_ribbon_drape(bm, spine, mat_idx=mat_idx, closed_ends=True, smooth=True)

def add_capsule(bm, p0, p1, r0, r1=None, segs=10, mat_idx=0, cap_rings=1, smooth=True):
    if r1 is None:
        r1 = r0
    v0, v1 = Vector(p0), Vector(p1)
    axis = v1 - v0
    if axis.length < 1e-4:
        return []
    zdir = axis.normalized()
    up = Vector((1, 0, 0)) if abs(zdir.z) > 0.9 else Vector((0, 0, 1))
    xdir = up.cross(zdir).normalized()
    ydir = zdir.cross(xdir).normalized()

    def make_ring(center, radius):
        return [bm.verts.new(center + (xdir * math.cos(2*math.pi*i/segs) + ydir * math.sin(2*math.pi*i/segs)) * radius)
                for i in range(segs)]

    rings = []
    if cap_rings >= 1:
        rings.append(make_ring(v0 - zdir * r0 * 0.25, r0 * 0.80))
    rings.append(make_ring(v0, r0))
    rings.append(make_ring(v1, r1))
    if cap_rings >= 1:
        rings.append(make_ring(v1 + zdir * r1 * 0.25, r1 * 0.80))

    created = []
    for k in range(len(rings) - 1):
        a, b = rings[k], rings[k + 1]
        for i in range(segs):
            j = (i + 1) % segs
            try:
                f = bm.faces.new((a[i], a[j], b[j], b[i]))
                f.material_index = mat_idx; f.smooth = smooth; created.append(f)
            except ValueError:
                pass
    try:
        fb = bm.faces.new(list(reversed(rings[0])))
        fb.material_index = mat_idx; fb.smooth = smooth; created.append(fb)
        ft = bm.faces.new(rings[-1])
        ft.material_index = mat_idx; ft.smooth = smooth; created.append(ft)
    except ValueError:
        pass
    return created

def add_round_box(bm, center, size, bevel_w=0.012, mat_idx=0, rot=(0,0,0), segs=1, smooth=True):
    sx, sy, sz = size
    m = Matrix.Translation(Vector(center)) @ Euler([math.radians(a) for a in rot], 'XYZ').to_matrix().to_4x4() @ Matrix.Diagonal((sx, sy, sz, 1.0))
    ret = bmesh.ops.create_cube(bm, size=1.0, matrix=m)
    verts = ret["verts"]
    edges = list({e for v in verts for e in v.link_edges})
    faces = list({f for v in verts for f in v.link_faces})
    assign_mat_to_faces(faces, mat_idx)
    if bevel_w > 0.0:
        b = bmesh.ops.bevel(bm, geom=edges, offset=bevel_w, segments=segs, affect='EDGES', clamp_overlap=True)
        for f in b["faces"]:
            f.material_index = mat_idx; f.smooth = smooth
    for f in faces:
        if f.is_valid:
            f.smooth = smooth
    return verts

def add_uv_ellipsoid(bm, center, radii, u_segs=10, v_segs=7, mat_idx=0, rot=(0,0,0), smooth=True):
    m = Matrix.Translation(Vector(center)) @ Euler([math.radians(a) for a in rot], 'XYZ').to_matrix().to_4x4() @ Matrix.Diagonal((radii[0], radii[1], radii[2], 1.0))
    ret = bmesh.ops.create_uvsphere(bm, u_segments=u_segs, v_segments=v_segs, radius=1.0, matrix=m)
    faces = list({f for v in ret["verts"] for f in v.link_faces})
    for f in faces:
        f.material_index = mat_idx; f.smooth = smooth
    return ret["verts"]

def finalize_mesh(name, bm, mat_names, export_fbx=True):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    for mn in mat_names:
        mesh.materials.append(get_mat(mn))
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    tris = sum(max(0, len(p.vertices) - 2) for p in obj.data.polygons)
    if export_fbx:
        bpy.ops.object.select_all(action='DESELECT')
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        fp = os.path.join(OUT_FBX, f"{name}.fbx")
        bpy.ops.export_scene.fbx(
            filepath=fp,
            use_selection=True,
            axis_forward='-Z',
            axis_up='Y',
            apply_unit_scale=True,
            apply_scale_options='FBX_SCALE_ALL',
            object_types={'MESH'},
            mesh_smooth_type='FACE',
        )
        print(f"[LP EXPORT] {name:28s} | tris={tris:4d} | mats={mat_names}")
    return obj, tris

# ----------------------------------------------------------------------------
# Build Modular Parts (local origin = UE pivot!)
# ----------------------------------------------------------------------------

def build_head(variant):
    """
    Pivot = base of head / chin junction.
    Variant 1 = Kishu / soft feminine head (rounder cheeks, gentler jaw, arched thin brows, soft lips).
    """
    bm = bmesh.new()
    profiles = [
        # (jaw_w, cheek_w, fore_w, depth_x, height, nose_l, jaw_fwd, ear_s, mouth_w, brow_t, neck_r)
        (0.088, 0.112, 0.114, 0.122, 0.258, 0.030, 0.012, 0.026, 0.054, 0.016, 0.064), # 0 Rishi
        (0.072, 0.104, 0.106, 0.112, 0.244, 0.020, 0.005, 0.022, 0.048, 0.010, 0.052), # 1 Woman/Kishu (softer!)
        (0.098, 0.120, 0.118, 0.124, 0.250, 0.028, 0.010, 0.027, 0.056, 0.016, 0.066), # 2 Round
        (0.082, 0.108, 0.112, 0.120, 0.264, 0.034, 0.011, 0.030, 0.052, 0.017, 0.060), # 3 Elder
        (0.100, 0.118, 0.120, 0.128, 0.262, 0.032, 0.015, 0.028, 0.058, 0.020, 0.068), # 4 Square
        (0.080, 0.106, 0.108, 0.112, 0.236, 0.022, 0.006, 0.022, 0.046, 0.011, 0.052), # 5 Youth
    ]
    jw, cw, fw, dx, h, nl, jf, es, mw, bt, nr = profiles[variant]
    segs = 12
    add_loft(bm, [
        ((0.0, 0.0, -0.10), nr * 1.05, nr * 1.05, 10),
        ((0.0, 0.0,  0.03), nr * 0.94, nr * 0.96, 10),
    ], mat_idx=0, cap_bottom=True, cap_top=False)

    rings = [
        ((jf * 0.8, 0.0, 0.012), dx * 0.54, jw * 0.56, segs),
        ((jf * 0.5, 0.0, 0.052), dx * 0.86, jw,        segs),
        ((0.006,    0.0, 0.105), dx * 1.00, cw,        segs),
        ((0.003,    0.0, 0.165), dx * 0.99, fw,        segs),
        ((-0.004,   0.0, 0.215), dx * 0.86, fw * 0.89, segs),
        ((-0.006,   0.0, h),     dx * 0.48, fw * 0.50, segs),
    ]
    add_loft(bm, rings, mat_idx=0, cap_bottom=True, cap_top=True, smooth=True)

    for sy in (-1.0, 1.0):
        add_uv_ellipsoid(bm, (-0.008, sy * (cw + es * 0.22), 0.128), (es * 0.65, es * 0.48, es * 1.25), u_segs=6, v_segs=5, mat_idx=0)
        # Small warm gold earring stud for woman variant (subtle, respectful!)
        if variant == 1:
            add_uv_ellipsoid(bm, (-0.006, sy * (cw + es * 0.36), 0.098), (0.009, 0.009, 0.009), u_segs=6, v_segs=4, mat_idx=3)

    # Nose
    add_loft(bm, [
        ((dx * 0.96, 0.0, 0.130), 0.011, 0.012, 6),
        ((dx + nl * 0.88, 0.0, 0.098), 0.016, 0.018, 6),
        ((dx * 0.96, 0.0, 0.090), 0.009, 0.015, 6),
    ], mat_idx=0, cap_bottom=True, cap_top=True)

    # Friendly smile mouth
    mouth_z = 0.062 if variant == 1 else 0.058
    add_round_box(bm, (dx * 0.90 + jf * 0.2, 0.0, mouth_z), (0.016, mw, 0.012 if variant == 1 else 0.014), bevel_w=0.004, mat_idx=1)
    if variant == 1:
        # Soft subtle corner lift + tiny upper lash line above eyes
        for sy in (-1.0, 1.0):
            add_round_box(bm, (dx * 0.98, sy * 0.043, 0.140), (0.012, 0.044, 0.006), bevel_w=0.002, mat_idx=2, rot=(sy * -6.0, 0, sy * 8.0))

    # Expressive brows (gentle friendly arch on woman variant, zero angry slant!)
    brow_z = 0.160 if variant == 1 else (0.148 if variant == 5 else 0.154)
    brow_tilt = 7.0 if variant == 4 else (5.5 if variant == 1 else (2.5 if variant == 0 else -1.5))
    for sy in (-1.0, 1.0):
        add_round_box(bm, (dx * 0.95, sy * 0.043, brow_z), (0.018, 0.048, 0.008 if variant == 1 else bt), bevel_w=0.003,
                      mat_idx=2, rot=(brow_tilt * -sy, 0, sy * 8.0))

    mats = ["M_LP_Skin", "M_LP_Mouth", "M_LP_Hair", "M_LP_Metal"] if variant == 1 else ["M_LP_Skin", "M_LP_Mouth", "M_LP_Hair"]
    return bm, mats

def build_eyes():
    bm = bmesh.new()
    ex = 0.106
    ez = 0.125
    for sy in (-1.0, 1.0):
        add_uv_ellipsoid(bm, (ex, sy * 0.042, ez), (0.015, 0.025, 0.021), u_segs=8, v_segs=6, mat_idx=0)
        add_uv_ellipsoid(bm, (ex + 0.009, sy * 0.041, ez), (0.010, 0.017, 0.017), u_segs=8, v_segs=5, mat_idx=1)
        add_uv_ellipsoid(bm, (ex + 0.016, sy * 0.036, ez + 0.006), (0.005, 0.006, 0.006), u_segs=6, v_segs=4, mat_idx=0)
    return bm, ["M_LP_EyeWhite", "M_LP_EyeDark"]

def build_hair(style_name):
    """All women's hairstyles are unmistakably visible from FRONT, SIDE, and BACK!"""
    bm = bmesh.new()
    mats = ["M_LP_Hair", "M_LP_Accent", "M_LP_Metal"]

    if style_name == "RishiShort":
        add_uv_ellipsoid(bm, (-0.010, 0.0, 0.198), (0.134, 0.130, 0.098), u_segs=10, v_segs=6, mat_idx=0)
        add_uv_ellipsoid(bm, (-0.056, 0.0, 0.145), (0.094, 0.118, 0.088), u_segs=10, v_segs=6, mat_idx=0)
        add_round_box(bm, (0.068, -0.022, 0.256), (0.115, 0.138, 0.056), bevel_w=0.018, mat_idx=0, rot=(0, -18, 10))
        add_round_box(bm, (0.042,  0.054, 0.244), (0.096, 0.086, 0.050), bevel_w=0.016, mat_idx=0, rot=(10, -12, -16))
        add_round_box(bm, (-0.020, 0.000, 0.268), (0.132, 0.148, 0.048), bevel_w=0.018, mat_idx=0, rot=(0, 8, 0))

    elif style_name == "KishuPonytail":
        # Rich fuller crown + framing side-locks visible from front + HIGH side-swept ponytail peeking clearly past neck!
        add_uv_ellipsoid(bm, (-0.012, 0.0, 0.198), (0.132, 0.130, 0.098), u_segs=10, v_segs=6, mat_idx=0)
        add_uv_ellipsoid(bm, (-0.058, 0.0, 0.140), (0.096, 0.120, 0.088), u_segs=10, v_segs=6, mat_idx=0)
        # Side-swept bangs & face-framing locks (clearly feminine from front!)
        add_round_box(bm, (0.064,  0.056, 0.214), (0.105, 0.086, 0.058), bevel_w=0.018, mat_idx=0, rot=(16, -16, -24))
        add_round_box(bm, (0.056, -0.060, 0.218), (0.100, 0.082, 0.054), bevel_w=0.018, mat_idx=0, rot=(-16, -14, 24))
        # Delicate cheek-framing locks hugging hairline cleanly
        for sy in (-1.0, 1.0):
            add_capsule(bm, (0.036, sy * 0.100, 0.178), (0.044, sy * 0.094, 0.092), 0.020, 0.012, segs=7, mat_idx=0)
        # High bright cyan scrunchie + sweeping ponytail visible over right/left shoulder from FRONT!
        add_uv_ellipsoid(bm, (-0.118, 0.032, 0.228), (0.036, 0.042, 0.040), u_segs=8, v_segs=5, mat_idx=1)
        pts = [
            (Vector((-0.128, 0.042, 0.226)), Vector((1,0,0)), Vector((0,1,0)), 0.048, 0.044, 0.0),
            (Vector((-0.165, 0.112, 0.195)), Vector((1,0,0)), Vector((0,1,0)), 0.056, 0.048, 0.0),
            (Vector((-0.135, 0.155, 0.085)), Vector((1,0,0)), Vector((0,1,0)), 0.046, 0.038, 0.0),
            (Vector((-0.095, 0.160, -0.030)), Vector((1,0,0)), Vector((0,1,0)), 0.022, 0.020, 0.0),
        ]
        add_ribbon_drape(bm, pts, mat_idx=0, closed_ends=True, smooth=True)

    elif style_name == "SidePart":
        add_uv_ellipsoid(bm, (-0.010, 0.0, 0.194), (0.132, 0.128, 0.094), u_segs=10, v_segs=6, mat_idx=0)
        add_uv_ellipsoid(bm, (-0.056, 0.0, 0.145), (0.092, 0.116, 0.088), u_segs=10, v_segs=6, mat_idx=0)
        add_round_box(bm, (0.042, 0.024, 0.244), (0.118, 0.162, 0.048), bevel_w=0.018, mat_idx=0, rot=(-6, -6, 0))

    elif style_name == "Bun":
        # Fuller classic middle-parted hair wrapping cheeks/temples + VISIBLE high juda bun with gajra accent ring!
        add_uv_ellipsoid(bm, (-0.012, 0.0, 0.192), (0.134, 0.134, 0.098), u_segs=10, v_segs=6, mat_idx=0)
        add_uv_ellipsoid(bm, (-0.058, 0.0, 0.138), (0.100, 0.128, 0.092), u_segs=10, v_segs=6, mat_idx=0)
        # Temple puffs clearly visible from front
        for sy in (-1.0, 1.0):
            add_uv_ellipsoid(bm, (0.032, sy * 0.098, 0.175), (0.072, 0.046, 0.068), u_segs=8, v_segs=5, mat_idx=0)
        # Raised bun so its silhouette & warm floral gajra band clearly peek behind the crown!
        add_uv_ellipsoid(bm, (-0.122, 0.0, 0.215), (0.076, 0.084, 0.074), u_segs=9, v_segs=6, mat_idx=0)
        add_loft(bm, [
            ((-0.106, 0.0, 0.215), 0.032, 0.088, 10, 0, 72),
            ((-0.130, 0.0, 0.215), 0.028, 0.084, 10, 0, 72),
        ], mat_idx=1, cap_bottom=True, cap_top=True)

    elif style_name == "Braid":
        # Soft parted hair + LONG braid draped cleanly FORWARD over left shoulder (unmistakable from FRONT & SIDE!)
        add_uv_ellipsoid(bm, (-0.012, 0.0, 0.192), (0.134, 0.132, 0.096), u_segs=10, v_segs=6, mat_idx=0)
        add_uv_ellipsoid(bm, (-0.058, 0.0, 0.140), (0.098, 0.124, 0.090), u_segs=10, v_segs=6, mat_idx=0)
        for sy in (-1.0, 1.0):
            add_uv_ellipsoid(bm, (0.030, sy * 0.096, 0.172), (0.068, 0.042, 0.066), u_segs=8, v_segs=5, mat_idx=0)
        pts = [
            (-0.085, -0.088, 0.10),
            (-0.045, -0.122, 0.03),
            ( 0.025, -0.132, -0.04),
            ( 0.082, -0.120, -0.12),
            ( 0.098, -0.108, -0.20),
            ( 0.104, -0.104, -0.27),
        ]
        for i, p in enumerate(pts):
            r = 0.042 - i * 0.004
            add_uv_ellipsoid(bm, p, (r, r * 0.92, r * 1.15), u_segs=7, v_segs=5, mat_idx=0)
        # Bright gold/ribbon hair tie + tassel
        add_uv_ellipsoid(bm, (0.104, -0.104, -0.315), (0.024, 0.024, 0.030), u_segs=6, v_segs=4, mat_idx=1)

    elif style_name == "Pagri":
        add_uv_ellipsoid(bm, (-0.005, 0.0, 0.220), (0.156, 0.152, 0.115), u_segs=12, v_segs=7, mat_idx=1)
        add_round_box(bm, (0.055, 0.0, 0.195), (0.180, 0.245, 0.065), bevel_w=0.024, mat_idx=1, rot=(0, -10, 0))
        add_round_box(bm, (-0.015, 0.0, 0.268), (0.215, 0.225, 0.058), bevel_w=0.024, mat_idx=1, rot=(6, 4, 0))
        add_uv_ellipsoid(bm, (0.146, 0.0, 0.226), (0.016, 0.022, 0.026), u_segs=6, v_segs=4, mat_idx=2)

    elif style_name == "DupattaWrap":
        # Graceful contoured headscarf framing the ENTIRE face cleanly (zero forehead clipping!)
        # Crown dome sits slightly back so face/brows/eyes stay completely clear
        add_uv_ellipsoid(bm, (-0.024, 0.0, 0.204), (0.136, 0.140, 0.102), u_segs=12, v_segs=7, mat_idx=1)
        # Smooth continuous hood wrap framing sides & back of neck, open generously in front
        add_loft(bm, [
            ((-0.042, 0.0, 0.165), 0.128, 0.144, 12),
            ((-0.048, 0.0, 0.068), 0.124, 0.142, 12),
            ((-0.048, 0.0, -0.040), 0.124, 0.158, 12),
            ((-0.038, 0.0, -0.135), 0.120, 0.184, 12),
        ], mat_idx=1, cap_bottom=True, cap_top=False, smooth=True)
        # Gold border trim arched cleanly high across forehead hairline (above brows!)
        add_round_box(bm, (0.088, 0.0, 0.228), (0.022, 0.176, 0.016), bevel_w=0.005, mat_idx=2, rot=(0, -24, 0))

    elif style_name == "PoliceCap":
        add_uv_ellipsoid(bm, (-0.048, 0.0, 0.148), (0.096, 0.116, 0.072), u_segs=10, v_segs=5, mat_idx=0)
        add_loft(bm, [
            ((0.0, 0.0, 0.195), 0.132, 0.130, 10),
            ((0.008, 0.0, 0.238), 0.148, 0.150, 10),
            ((0.010, 0.0, 0.264), 0.142, 0.142, 10),
        ], mat_idx=1, cap_bottom=True, cap_top=True)
        add_round_box(bm, (0.118, 0.0, 0.192), (0.135, 0.200, 0.018), bevel_w=0.006, mat_idx=0, rot=(0, 8, 0))
        add_uv_ellipsoid(bm, (0.138, 0.0, 0.238), (0.014, 0.024, 0.028), u_segs=6, v_segs=4, mat_idx=2)

    elif style_name == "CombineHelmet":
        add_uv_ellipsoid(bm, (-0.008, 0.0, 0.186), (0.142, 0.138, 0.115), u_segs=10, v_segs=6, mat_idx=1)
        add_round_box(bm, (-0.048, 0.0, 0.115), (0.172, 0.246, 0.120), bevel_w=0.024, mat_idx=1)
        add_round_box(bm, (0.118, 0.0, 0.168), (0.072, 0.210, 0.036), bevel_w=0.008, mat_idx=2, rot=(0, 10, 0))

    elif style_name == "HardHat":
        add_uv_ellipsoid(bm, (-0.004, 0.0, 0.205), (0.144, 0.138, 0.098), u_segs=12, v_segs=6, mat_idx=1)
        add_round_box(bm, (0.0, 0.0, 0.285), (0.190, 0.044, 0.032), bevel_w=0.010, mat_idx=1)
        add_round_box(bm, (0.032, 0.0, 0.192), (0.315, 0.278, 0.020), bevel_w=0.008, mat_idx=1)
        add_round_box(bm, (-0.068, 0.0, 0.138), (0.105, 0.206, 0.072), bevel_w=0.020, mat_idx=0)

    elif style_name == "Curly":
        add_uv_ellipsoid(bm, (-0.008, 0.0, 0.202), (0.132, 0.132, 0.096), u_segs=10, v_segs=6, mat_idx=0)
        for ox, oy, oz, r in [
            (0.06,0.06,0.23,0.056), (0.06,-0.06,0.23,0.056), (0.08,0.0,0.24,0.058),
            (-0.06,0.07,0.21,0.056), (-0.06,-0.07,0.21,0.056), (-0.09,0.0,0.18,0.062),
            (0.0,0.09,0.22,0.052), (0.0,-0.09,0.22,0.052), (-0.02,0.0,0.27,0.060),
        ]:
            add_uv_ellipsoid(bm, (ox, oy, oz), (r, r, r * 0.9), u_segs=6, v_segs=4, mat_idx=0)

    return bm, mats

def make_torso_profile(is_slim):
    """Returns interpolated (center_x, rx_depth, ry_half_width) at height z inside torso local space."""
    if is_slim:
        pts = [
            (-0.22, 0.0,   0.094, 0.148),
            (-0.11, 0.0,   0.106, 0.168),
            (-0.02, 0.0,   0.094, 0.136), # graceful waist taper
            ( 0.08, 0.004, 0.106, 0.146),
            ( 0.20, 0.012, 0.120, 0.174), # softer feminine bust/chest
            ( 0.275, 0.003, 0.104, 0.168), # narrower rounded shoulders!
            ( 0.312, 0.001, 0.084, 0.126), # natural shoulder slope to neck
            ( 0.34, 0.0,   0.062, 0.068),
        ]
    else:
        pts = [
            (-0.22, 0.0,   0.108, 0.162),
            (-0.11, 0.0,   0.122, 0.182),
            (-0.02, 0.0,   0.118, 0.170),
            ( 0.08, 0.004, 0.128, 0.184),
            ( 0.20, 0.008, 0.138, 0.214),
            ( 0.275, 0.003, 0.118, 0.204),
            ( 0.312, 0.001, 0.096, 0.150), # natural shoulder slope to neck
            ( 0.34, 0.0,   0.072, 0.078),
        ]

    def fn(z):
        if z <= pts[0][0]:
            return pts[0][1], pts[0][2], pts[0][3]
        if z >= pts[-1][0]:
            return pts[-1][1], pts[-1][2], pts[-1][3]
        for i in range(len(pts) - 1):
            z0, cx0, rx0, ry0 = pts[i]
            z1, cx1, rx1, ry1 = pts[i + 1]
            if z0 <= z <= z1:
                t = (z - z0) / (z1 - z0)
                return (cx0 + (cx1 - cx0)*t, rx0 + (rx1 - rx0)*t, ry0 + (ry1 - ry0)*t)
        return pts[-1][1], pts[-1][2], pts[-1][3]

    return pts, fn

def build_top(style_name):
    bm = bmesh.new()
    # Mats: 0=Primary, 1=Secondary, 2=Accent, 3=Pants(hips), 4=Neon, 5=Metal, 6=Leather
    mats = ["M_LP_Primary", "M_LP_Secondary", "M_LP_Accent", "M_LP_Pants", "M_LP_Neon", "M_LP_Metal", "M_LP_Leather"]

    is_slim = style_name in ("KishuJacket", "SariBlouse", "SalwarKameez")
    pts, prof = make_torso_profile(is_slim)
    segs = 12

    # Rounded pelvis/hips in pants color
    add_loft(bm, [
        ((0.0, 0.0, -0.22), pts[0][2] * 0.96, pts[0][3] * 0.96, segs),
        ((0.0, 0.0, -0.11), pts[1][2] * 1.00, pts[1][3] * 1.00, segs),
        ((0.0, 0.0, -0.02), pts[2][2] * 0.96, pts[2][3] * 0.96, segs),
    ], mat_idx=3, cap_bottom=True, cap_top=False, smooth=True)

    # Core rounded human torso built straight from profile
    torso_rings = [((cx, 0.0, z), rx, ry, segs) for (z, cx, rx, ry) in pts[1:]]
    add_loft(bm, torso_rings, mat_idx=0, cap_bottom=True, cap_top=True, smooth=True)

    # Subtle internal rounded shoulder caps inside primary color so arms seat seamlessly!
    sh_y = 0.146 if is_slim else 0.180
    sh_r = 0.064 if is_slim else 0.072
    for sy in (-1.0, 1.0):
        add_uv_ellipsoid(bm, (0.002, sy * sh_y, 0.252), (sh_r * 1.15, sh_r * 0.95, sh_r * 0.92), u_segs=8, v_segs=6, mat_idx=0)

    # Belt ring + flush buckle (wrapped right on torso profile!)
    if style_name not in ("Kurta", "SariBlouse", "SalwarKameez"):
        bz = -0.105
        add_body_band(bm, prof, bz - 0.022, bz + 0.022, 0.008, mat_idx=6, segs=12, z_steps=1)
        cx, rx, _ = prof(bz)
        add_round_box(bm, (cx + rx + 0.010, 0.0, bz), (0.016, 0.056, 0.042), bevel_w=0.005, mat_idx=5)

    # --- Per-style details (ALL contoured to torso profile, zero floating plates!) ---
    if style_name == "RishiJacket":
        # High bomber collar
        add_loft(bm, [
            ((0.0, 0.0, 0.295), 0.092, 0.104, segs),
            ((0.0, 0.0, 0.358), 0.084, 0.096, segs),
        ], mat_idx=1, cap_bottom=False, cap_top=True)
        # Clean matte dark central jacket zip (NOT neon -> NO cross!)
        add_torso_strip(bm, prof, [(z, 0.0) for z in (-0.08, 0.02, 0.12, 0.22, 0.29)], half_width_rad=0.015, inflate=0.005, half_thick=0.006, mat_idx=1)
        # Single sleek diagonal 2172 neon cyan line sweeping across front chest & hem (zero cross!)
        add_torso_strip(bm, prof, [
            (-0.07, -0.78),
            ( 0.02, -0.52),
            ( 0.11, -0.22),
            ( 0.20,  0.14),
            ( 0.28,  0.48),
        ], half_width_rad=0.016, inflate=0.009, half_thick=0.007, mat_idx=4)
        # Clean matching diagonal neon stripe on the back shoulder blade
        add_torso_strip(bm, prof, [
            (-0.05, math.pi + 0.65),
            ( 0.07, math.pi + 0.25),
            ( 0.18, math.pi - 0.18),
            ( 0.27, math.pi - 0.56),
        ], half_width_rad=0.015, inflate=0.009, half_thick=0.007, mat_idx=4)

    elif style_name == "KishuJacket":
        # Cropped teal courier jacket with collar & subtle curved front hem
        add_loft(bm, [
            ((0.0, 0.0, 0.292), 0.080, 0.092, segs),
            ((0.0, 0.0, 0.354), 0.074, 0.086, segs),
        ], mat_idx=2, cap_bottom=False, cap_top=True)
        # Matte dark zipper line + crisp flush pockets
        add_torso_strip(bm, prof, [(z, 0.0) for z in (-0.08, 0.04, 0.16, 0.28)], half_width_rad=0.013, inflate=0.005, half_thick=0.006, mat_idx=1)
        # Single asymmetric cyan courier accent piping on right side
        add_torso_strip(bm, prof, [(0.02, 0.58), (0.12, 0.54), (0.22, 0.44), (0.28, 0.36)], half_width_rad=0.012, inflate=0.008, half_thick=0.006, mat_idx=4)
        # Flush back courier stripe
        add_torso_strip(bm, prof, [(0.19, math.pi - 0.65), (0.19, math.pi), (0.19, math.pi + 0.65)], half_width_rad=0.014, inflate=0.008, half_thick=0.006, mat_idx=4)
        # Flush waist pockets
        for sy in (-1.0, 1.0):
            add_body_band(bm, prof, -0.02, 0.045, 0.009, mat_idx=1, ang_start=sy*0.32 if sy>0 else -0.78, ang_end=0.78 if sy>0 else -0.32, segs=3, thickness=0.008, z_steps=1)

    elif style_name == "Roshan":
        # Friendly open utility vest CONTOURED tightly over cream tee (zero floating rectangular box!)
        add_body_band(bm, prof, -0.08, 0.275, 0.013, mat_idx=0, ang_start=0.34, ang_end=2*math.pi - 0.34, segs=14, thickness=0.012, z_steps=4)
        # Cream inner shirt front panel (clean crisp opening)
        add_body_band(bm, prof, -0.08, 0.295, 0.009, mat_idx=1, ang_start=-0.38, ang_end=0.38, segs=5, thickness=0.010, z_steps=3)
        # Flush utility pockets hugging lower front vest
        add_body_band(bm, prof, -0.02, 0.065, 0.019, mat_idx=2, ang_start=0.40, ang_end=0.84, segs=3, thickness=0.009, z_steps=1)
        add_body_band(bm, prof, -0.02, 0.065, 0.019, mat_idx=2, ang_start=-0.84, ang_end=-0.40, segs=3, thickness=0.009, z_steps=1)
        add_loft(bm, [((0,0,0.29),0.088,0.102,segs), ((0,0,0.342),0.082,0.094,segs)], mat_idx=1)

    elif style_name == "Sachin":
        # Contoured street hoodie with neatly tucked collar hood & snug curved chest strap
        add_loft(bm, [
            ((-0.020, 0.0, 0.285), 0.102, 0.118, segs),
            ((-0.048, 0.0, 0.340), 0.108, 0.124, segs),
        ], mat_idx=2, cap_bottom=True, cap_top=True)
        # Matte red center seam
        add_torso_strip(bm, prof, [(z, 0.0) for z in (-0.08, 0.04, 0.16, 0.28)], half_width_rad=0.014, inflate=0.006, half_thick=0.006, mat_idx=2)
        # Snug diagonal leather strap hugging front AND back torso cleanly!
        add_torso_strip(bm, prof, [
            (-0.08,  0.55),
            ( 0.06,  0.22),
            ( 0.20, -0.18),
            ( 0.29, -0.68),
            ( 0.29, -2.10),
            ( 0.18, -2.65),
            ( 0.04, -3.05),
            (-0.08,  2.70),
        ], half_width_rad=0.018, inflate=0.010, half_thick=0.008, mat_idx=6)
        add_torso_strip(bm, prof, [(0.14, math.pi - 0.55), (0.14, math.pi), (0.14, math.pi + 0.55)], half_width_rad=0.012, inflate=0.008, half_thick=0.006, mat_idx=4)

    elif style_name == "Kurta":
        add_loft(bm, [
            ((0.0, 0.0, -0.34), pts[0][2] * 1.40, pts[0][3] * 1.32, segs),
            ((0.0, 0.0, -0.18), pts[1][2] * 1.24, pts[1][3] * 1.18, segs),
            ((0.0, 0.0, -0.04), pts[2][2] * 1.06, pts[2][3] * 1.06, segs),
        ], mat_idx=0, cap_bottom=True, cap_top=False, smooth=True)
        add_loft(bm, [((0,0,0.295),0.082,0.096,segs), ((0,0,0.352),0.078,0.090,segs)], mat_idx=2)
        add_torso_strip(bm, prof, [(0.08, 0.0), (0.18, 0.0), (0.28, 0.0)], half_width_rad=0.018, inflate=0.006, half_thick=0.006, mat_idx=2)

    elif style_name == "SariBlouse":
        # Fitted cropped sari blouse + wrapped hip skirt top + TRUE SCULPTED DIAGONAL PLEATED PALLU!
        # Subtle warm midriff skin band right below blouse hem? Keep tasteful & modest: clean gold sari waistband wrap!
        add_loft(bm, [
            ((0.0, 0.0, -0.22), pts[0][2] * 1.16, pts[0][3] * 1.12, segs),
            ((0.0, 0.0, -0.09), pts[1][2] * 1.08, pts[1][3] * 1.06, segs),
            ((0.0, 0.0, -0.01), pts[2][2] * 1.02, pts[2][3] * 1.02, segs),
        ], mat_idx=1, cap_bottom=True, cap_top=True, smooth=True)
        # Gold zari waistband trim
        add_body_band(bm, prof, -0.065, -0.032, 0.012, mat_idx=2, segs=segs, z_steps=1)
        # Continuous sculpted diagonal pallu draping smoothly from right hip -> across bust -> over left shoulder -> trailing gracefully down back!
        pallu_spine = [
            (Vector((0.045,  0.156, -0.080)), Vector((0.3, -0.2, 1.0)), Vector((0.8, 0.6, 0.0)),  0.078, 0.011, 0.006),
            (Vector((0.118,  0.085,  0.025)), Vector((0.2, -0.3, 0.9)), Vector((0.92, 0.35, 0.0)), 0.086, 0.012, 0.008),
            (Vector((0.140,  0.000,  0.135)), Vector((0.0, -0.4, 0.9)), Vector((0.98, 0.0, 0.1)),  0.092, 0.012, 0.009),
            (Vector((0.120, -0.078,  0.238)), Vector((-0.2, -0.4, 0.9)), Vector((0.92, -0.3, 0.25)), 0.082, 0.012, 0.007),
            (Vector((0.055, -0.116,  0.295)), Vector((0.0,  1.0, 0.0)), Vector((0.35, 0.0, 0.94)), 0.072, 0.012, 0.005),
            (Vector((-0.025,-0.120,  0.300)), Vector((0.0,  1.0, 0.0)), Vector((-0.2, 0.0, 0.98)), 0.074, 0.012, 0.006),
            (Vector((-0.110,-0.112,  0.252)), Vector((0.0,  1.0, 0.0)), Vector((-0.88,-0.25, 0.38)), 0.082, 0.012, 0.008),
            (Vector((-0.140,-0.106,  0.135)), Vector((0.0,  1.0, 0.0)), Vector((-0.98,-0.12, 0.0)), 0.092, 0.012, 0.009),
            (Vector((-0.136,-0.104, -0.010)), Vector((0.0,  1.0, 0.0)), Vector((-0.99,-0.08, 0.0)), 0.098, 0.012, 0.010),
            (Vector((-0.132,-0.102, -0.175)), Vector((0.0,  1.0, 0.0)), Vector((-0.99,-0.06, 0.0)), 0.104, 0.012, 0.010),
        ]
        add_ribbon_drape(bm, pallu_spine, mat_idx=1, closed_ends=True, smooth=True)
        # Rich gold zari border along back pallu hem
        hem_spine = [
            (Vector((-0.132,-0.102, -0.172)), Vector((0.0, 1.0, 0.0)), Vector((-0.99,-0.06,0.0)), 0.106, 0.014, 0.006),
            (Vector((-0.132,-0.102, -0.228)), Vector((0.0, 1.0, 0.0)), Vector((-0.99,-0.06,0.0)), 0.108, 0.014, 0.006),
        ]
        add_ribbon_drape(bm, hem_spine, mat_idx=2, closed_ends=True, smooth=True)

    elif style_name == "SalwarKameez":
        # Graceful tapered kameez + continuous draped dupatta curving smoothly front -> shoulders -> back!
        add_loft(bm, [
            ((0.0, 0.0, -0.38), pts[0][2] * 1.38, pts[0][3] * 1.30, segs),
            ((0.0, 0.0, -0.18), pts[1][2] * 1.24, pts[1][3] * 1.18, segs),
            ((0.0, 0.0, -0.04), pts[2][2] * 1.08, pts[2][3] * 1.08, segs),
        ], mat_idx=0, cap_bottom=True, cap_top=False, smooth=True)
        # Continuous graceful dupatta U-drape curving smoothly across chest & over BOTH shoulders down back!
        dup_spine = [
            (Vector((-0.132, -0.112, -0.150)), Vector((0.0, 1.0, 0.0)), Vector((-1.0, 0.0, 0.0)), 0.048, 0.011, 0.005),
            (Vector((-0.128, -0.112,  0.100)), Vector((0.0, 1.0, 0.0)), Vector((-1.0, 0.0, 0.0)), 0.050, 0.011, 0.005),
            (Vector((-0.092, -0.116,  0.262)), Vector((0.0, 1.0, 0.0)), Vector((-0.7, 0.0, 0.7)), 0.052, 0.011, 0.004),
            (Vector(( 0.008, -0.120,  0.296)), Vector((0.0, 1.0, 0.0)), Vector(( 0.1, 0.0, 0.99)), 0.050, 0.011, 0.004),
            (Vector(( 0.112, -0.102,  0.228)), Vector((0.15, 0.95, -0.25)), Vector((0.92,-0.25,0.2)), 0.054, 0.011, 0.005),
            (Vector(( 0.138, -0.058,  0.172)), Vector((0.1,  0.98, -0.15)), Vector((0.97,-0.15,0.1)), 0.060, 0.011, 0.006),
            (Vector(( 0.142,  0.000,  0.152)), Vector((0.0,  1.0,  0.0)),  Vector((1.0,  0.0,  0.0)), 0.064, 0.011, 0.006),
            (Vector(( 0.138,  0.058,  0.172)), Vector((-0.1, 0.98,  0.15)), Vector((0.97, 0.15,0.1)), 0.060, 0.011, 0.006),
            (Vector(( 0.112,  0.102,  0.228)), Vector((-0.15,0.95,  0.25)), Vector((0.92, 0.25,0.2)), 0.054, 0.011, 0.005),
            (Vector(( 0.008,  0.120,  0.296)), Vector((0.0, 1.0, 0.0)), Vector(( 0.1, 0.0, 0.99)), 0.050, 0.011, 0.004),
            (Vector((-0.092,  0.116,  0.262)), Vector((0.0, 1.0, 0.0)), Vector((-0.7, 0.0, 0.7)), 0.052, 0.011, 0.004),
            (Vector((-0.128,  0.112,  0.100)), Vector((0.0, 1.0, 0.0)), Vector((-1.0, 0.0, 0.0)), 0.050, 0.011, 0.005),
            (Vector((-0.132,  0.112, -0.150)), Vector((0.0, 1.0, 0.0)), Vector((-1.0, 0.0, 0.0)), 0.048, 0.011, 0.005),
        ]
        add_ribbon_drape(bm, dup_spine, mat_idx=2, closed_ends=True, smooth=True)

    elif style_name == "Shirt":
        add_loft(bm, [((0,0,0.295),0.090,0.104,segs), ((0,0,0.346),0.086,0.098,segs)], mat_idx=1)
        add_body_band(bm, prof, 0.13, 0.20, 0.009, mat_idx=2, ang_start=0.35, ang_end=0.72, segs=3, thickness=0.008, z_steps=1)
        add_torso_strip(bm, prof, [(z, 0.0) for z in (-0.08, 0.05, 0.18, 0.29)], half_width_rad=0.014, inflate=0.005, half_thick=0.005, mat_idx=2)

    elif style_name == "SchoolUniform":
        add_loft(bm, [((0,0,0.295),0.088,0.102,segs), ((0,0,0.350),0.086,0.098,segs)], mat_idx=1)
        add_torso_strip(bm, prof, [(0.02, 0.0), (0.14, 0.0), (0.28, 0.0)], half_width_rad=0.020, inflate=0.007, half_thick=0.006, mat_idx=2)
        add_body_band(bm, prof, 0.14, 0.20, 0.009, mat_idx=2, ang_start=0.36, ang_end=0.68, segs=3, thickness=0.008, z_steps=1)

    elif style_name == "Shopkeeper":
        # Clean shirt collar + contoured waist apron hugging lower hips flush (no floating shelf!)
        add_loft(bm, [((0,0,0.295),0.088,0.104,segs), ((0,0,0.346),0.084,0.098,segs)], mat_idx=0)
        add_body_band(bm, prof, -0.22, -0.05, 0.012, mat_idx=1, ang_start=-1.85, ang_end=1.85, segs=10, thickness=0.010, z_steps=2)
        # Hanging skirt tail of apron smoothly flared below hip pivot
        add_loft(bm, [
            ((0.0, 0.0, -0.34), pts[0][2] * 1.18, pts[0][3] * 1.08, segs),
            ((0.0, 0.0, -0.21), pts[0][2] * 1.08, pts[0][3] * 1.02, segs),
        ], mat_idx=1, cap_bottom=True, cap_top=True, smooth=True)
        add_body_band(bm, prof, -0.18, -0.10, 0.018, mat_idx=2, ang_start=-0.52, ang_end=0.52, segs=4, thickness=0.008, z_steps=1)

    elif style_name == "Worker":
        # Contoured high-visibility reflective vest hugging exact torso curve (zero floating box!)
        add_body_band(bm, prof, -0.08, 0.28, 0.013, mat_idx=2, segs=14, thickness=0.012, z_steps=4)
        for zbar in (0.01, 0.13):
            add_body_band(bm, prof, zbar - 0.018, zbar + 0.018, 0.019, mat_idx=1, segs=14, thickness=0.009, z_steps=1)

    elif style_name == "Police":
        add_loft(bm, [((0,0,0.295),0.092,0.106,segs), ((0,0,0.350),0.088,0.100,segs)], mat_idx=0)
        for sy in (-1.0, 1.0):
            add_round_box(bm, (0.0, sy * 0.140, 0.300), (0.068, 0.098, 0.022), bevel_w=0.005, mat_idx=1, rot=(sy * -16.0, 0, 0))
        add_body_band(bm, prof, 0.12, 0.195, 0.010, mat_idx=0, ang_start=0.32, ang_end=0.76, segs=3, thickness=0.009, z_steps=1)
        add_body_band(bm, prof, 0.12, 0.195, 0.010, mat_idx=0, ang_start=-0.76, ang_end=-0.32, segs=3, thickness=0.009, z_steps=1)
        add_body_band(bm, prof, 0.185, 0.205, 0.014, mat_idx=5, ang_start=0.30, ang_end=0.78, segs=3, thickness=0.007, z_steps=1)
        add_body_band(bm, prof, 0.185, 0.205, 0.014, mat_idx=5, ang_start=-0.78, ang_end=-0.30, segs=3, thickness=0.007, z_steps=1)
        cx, rx, _ = prof(0.235)
        add_uv_ellipsoid(bm, (cx + rx + 0.008, -0.092, 0.235), (0.012, 0.022, 0.024), u_segs=6, v_segs=4, mat_idx=5)

    elif style_name == "Combine":
        # Flush contoured dark tactical chest armor + sloped crimson shoulder guards (zero floating boxes!)
        add_body_band(bm, prof, -0.04, 0.27, 0.016, mat_idx=1, segs=14, thickness=0.014, z_steps=4)
        # Flush crimson tactical collar/chest edge
        add_body_band(bm, prof, 0.23, 0.29, 0.020, mat_idx=2, segs=14, thickness=0.012, z_steps=1)
        # Glowing core visor strips front & back
        add_body_band(bm, prof, 0.145, 0.180, 0.022, mat_idx=4, ang_start=-0.35, ang_end=0.35, segs=4, thickness=0.008, z_steps=1)
        add_body_band(bm, prof, 0.125, 0.160, 0.022, mat_idx=4, ang_start=math.pi-0.45, ang_end=math.pi+0.45, segs=4, thickness=0.008, z_steps=1)
        # Sleek contoured shoulder pauldrons hugging shoulder top cleanly
        for sy in (-1.0, 1.0):
            add_uv_ellipsoid(bm, (0.002, sy * 0.190, 0.272), (0.104, 0.088, 0.068), u_segs=9, v_segs=6, mat_idx=2, rot=(sy * 18.0, 0, 0))

    return bm, mats

# Seamless Continuous Arms: exact matching elbow radius 0.048!
ELBOW_R = 0.048

def build_upper_arm():
    """
    Pivot = shoulder seated INSIDE chest socket (0,0,0 -> hangs -Z to elbow -0.255).
    ZERO bulging shoulder ball! Continuous tapered cylinder from smooth rounded cap inside torso
    down to EXACT elbow radius 0.048.
    """
    bm = bmesh.new()
    add_loft(bm, [
        ((0.0, 0.0, -0.255), ELBOW_R,        ELBOW_R,        10),
        ((0.0, 0.0, -0.175), ELBOW_R * 1.04, ELBOW_R * 1.04, 10),
        ((0.0, 0.0, -0.075), 0.056,          0.056,          10),
        ((0.0, 0.0,  0.005), 0.058,          0.058,          10),
        ((0.0, 0.0,  0.042), 0.046,          0.048,          10),
    ], mat_idx=0, cap_bottom=True, cap_top=True, smooth=True)
    # Rounded elbow hemisphere at exact ELBOW_R so forearm bending at 90 deg NEVER opens a crack!
    add_uv_ellipsoid(bm, (0.0, 0.0, -0.255), (ELBOW_R, ELBOW_R, ELBOW_R), u_segs=10, v_segs=6, mat_idx=0)
    return bm, ["M_LP_Primary"]

def build_forearm(sleeved=True):
    """
    Pivot = elbow (0,0,0 -> hangs -Z to wrist -0.225).
    Starts with EXACT radius ELBOW_R matching upper arm bottom!
    Sleeved version adds a neat tailored wrist cuff.
    """
    bm = bmesh.new()
    r_w = 0.036 if sleeved else 0.033
    add_loft(bm, [
        ((0.0, 0.0, -0.225), r_w,     r_w,     10),
        ((0.0, 0.0, -0.125), 0.043,   0.042,   10),
        ((0.0, 0.0, -0.030), ELBOW_R, ELBOW_R, 10),
        ((0.0, 0.0,  0.000), ELBOW_R, ELBOW_R, 10),
    ], mat_idx=0, cap_bottom=True, cap_top=False, smooth=True)
    # Match exact rounded elbow hemisphere so bent arms read as ONE continuous tube!
    add_uv_ellipsoid(bm, (0.0, 0.0, 0.0), (ELBOW_R * 0.99, ELBOW_R * 0.99, ELBOW_R * 0.99), u_segs=10, v_segs=6, mat_idx=0)
    if sleeved:
        add_loft(bm, [
            ((0.0, 0.0, -0.230), r_w * 1.12, r_w * 1.12, 10),
            ((0.0, 0.0, -0.195), r_w * 1.12, r_w * 1.12, 10),
        ], mat_idx=0, cap_bottom=True, cap_top=True, smooth=True)
    return bm, ["M_LP_Primary" if sleeved else "M_LP_Skin"]

def build_hand(pose="open"):
    """
    Pivot = wrist (0,0,0 -> fingertips ~-0.140, matching face chin-to-brow height!).
    Wrist stem rises +0.025 INSIDE the sleeve/forearm cuff -> ZERO floating gap!
    Three silhouettes:
      - open: friendly relaxed comic palm + articulated thumb + index + grouped 3 fingers
      - fist: compact curled fist with knuckle ridge & thumb wrap
      - grip: C-curved hand ready for handlebars, steering wheel & Bijli pistol
    """
    bm = bmesh.new()
    # Wrist stem seated inside forearm cuff
    add_loft(bm, [
        ((0.0, 0.0, -0.015), 0.029, 0.024, 8),
        ((0.0, 0.0,  0.032), 0.031, 0.027, 8),
    ], mat_idx=0, cap_bottom=False, cap_top=True, smooth=True)

    if pose == "fist":
        add_round_box(bm, (0.006, 0.0, -0.048), (0.068, 0.046, 0.072), bevel_w=0.013, mat_idx=0)
        # Curled fingers knuckle block
        add_round_box(bm, (0.028, 0.0, -0.062), (0.040, 0.052, 0.050), bevel_w=0.012, mat_idx=0, rot=(0, -14, 0))
        # Wrapped thumb across front
        add_capsule(bm, (0.032, -0.016, -0.028), (0.048, 0.018, -0.056), 0.014, 0.013, segs=6, mat_idx=0)
    elif pose == "grip":
        # Open C-shape palm for handlebar / pistol grip
        add_round_box(bm, (0.004, 0.0, -0.044), (0.064, 0.036, 0.070), bevel_w=0.011, mat_idx=0)
        # Curved index + 3-finger block wrapping forward + inward
        add_round_box(bm, (0.034, 0.0, -0.082), (0.054, 0.032, 0.046), bevel_w=0.010, mat_idx=0, rot=(0, 32, 0))
        # Thumb closing opposite side
        add_capsule(bm, (0.028, -0.012, -0.024), (0.062, -0.010, -0.062), 0.014, 0.012, segs=6, mat_idx=0)
    else: # open (relaxed comic hand!)
        # Sculpted palm (~7.2 cm long)
        add_round_box(bm, (0.004, 0.0, -0.046), (0.066, 0.032, 0.074), bevel_w=0.011, mat_idx=0)
        # Index finger block (slightly separated for crisp readable silhouette!)
        add_capsule(bm, (0.022, 0.0, -0.074), (0.026, 0.0, -0.132), 0.013, 0.010, segs=6, mat_idx=0)
        # Grouped middle/ring/pinky finger block (slightly curled inward)
        add_round_box(bm, (-0.008, 0.003, -0.104), (0.046, 0.026, 0.068), bevel_w=0.009, mat_idx=0, rot=(-10, 6, 0))
        # Articulated angled thumb
        add_capsule(bm, (0.026, 0.0, -0.026), (0.054, -0.004, -0.062), 0.014, 0.012, segs=6, mat_idx=0)
        add_capsule(bm, (0.054, -0.004, -0.062), (0.060, -0.006, -0.088), 0.012, 0.009, segs=6, mat_idx=0)

    return bm, ["M_LP_Skin"]

def build_thigh(style_name):
    bm = bmesh.new()
    if style_name == "Shorts":
        add_capsule(bm, (0.0, 0.0, 0.0), (0.0, 0.0, -0.20), 0.082, 0.074, segs=8, mat_idx=0)
        add_capsule(bm, (0.0, 0.0, -0.19), (0.0, 0.0, -0.34), 0.060, 0.052, segs=8, mat_idx=1)
        return bm, ["M_LP_Pants", "M_LP_Skin"]
    if style_name == "Sari":
        # Gently flared pleated sari drape panel (reads as wrapped sari cloth, not tight trousers!)
        add_loft(bm, [
            ((0.0, 0.0, -0.34), 0.098, 0.094, 10),
            ((0.0, 0.0, -0.16), 0.096, 0.096, 10),
            ((0.0, 0.0,  0.00), 0.094, 0.094, 10),
        ], mat_idx=0, cap_bottom=True, cap_top=True, smooth=True)
        return bm, ["M_LP_Pants", "M_LP_Accent"]
    r_top = 0.092 if style_name in ("Dhoti", "Salwar") else 0.078
    r_bot = 0.074 if style_name in ("Dhoti",) else (0.066 if style_name == "Cargo" else 0.060)
    add_capsule(bm, (0.0, 0.0, 0.0), (0.0, 0.0, -0.34), r_top, r_bot, segs=9, mat_idx=0)
    if style_name == "Cargo":
        add_round_box(bm, (0.012, 0.054, -0.17), (0.080, 0.040, 0.100), bevel_w=0.010, mat_idx=0)
    elif style_name == "Tactical":
        add_round_box(bm, (0.054, 0.0, -0.32), (0.040, 0.084, 0.080), bevel_w=0.010, mat_idx=1)
    return bm, ["M_LP_Pants", "M_LP_Shoe"]

def build_shin(style_name):
    bm = bmesh.new()
    if style_name == "Shorts":
        add_capsule(bm, (0.0, 0.0, 0.0), (0.0, 0.0, -0.33), 0.052, 0.039, segs=8, mat_idx=1)
        return bm, ["M_LP_Pants", "M_LP_Skin"]
    if style_name == "Sari":
        # Continuous graceful sari skirt ankle flare with rich gold zari border hem!
        add_loft(bm, [
            ((0.0, 0.0, -0.31), 0.104, 0.096, 10),
            ((0.0, 0.0, -0.16), 0.098, 0.094, 10),
            ((0.0, 0.0,  0.00), 0.096, 0.092, 10),
        ], mat_idx=0, cap_bottom=True, cap_top=True, smooth=True)
        add_loft(bm, [
            ((0.0, 0.0, -0.325), 0.107, 0.099, 10),
            ((0.0, 0.0, -0.275), 0.105, 0.097, 10),
        ], mat_idx=1, cap_bottom=True, cap_top=True, smooth=True)
        return bm, ["M_LP_Pants", "M_LP_Accent"]
    r_top = 0.072 if style_name == "Dhoti" else 0.060
    r_bot = 0.066 if style_name == "Dhoti" else 0.042
    add_capsule(bm, (0.0, 0.0, 0.0), (0.0, 0.0, -0.33), r_top, r_bot, segs=8, mat_idx=0)
    return bm, ["M_LP_Pants", "M_LP_Skin"]

def build_shoe(style_name):
    bm = bmesh.new()
    if style_name == "Sandal":
        add_round_box(bm, (0.046, 0.0, -0.065), (0.205, 0.098, 0.026), bevel_w=0.008, mat_idx=1)
        add_round_box(bm, (0.058, 0.0, -0.036), (0.080, 0.094, 0.036), bevel_w=0.008, mat_idx=0)
    elif style_name == "Boot":
        add_round_box(bm, (0.052, 0.0, -0.030), (0.228, 0.106, 0.088), bevel_w=0.018, mat_idx=0)
        add_round_box(bm, (0.002, 0.0,  0.032), (0.118, 0.106, 0.092), bevel_w=0.016, mat_idx=0)
        add_round_box(bm, (0.052, 0.0, -0.072), (0.238, 0.112, 0.028), bevel_w=0.006, mat_idx=1)
    else:
        add_round_box(bm, (0.054, 0.0, -0.035), (0.222, 0.102, 0.072), bevel_w=0.020, mat_idx=0)
        add_round_box(bm, (0.054, 0.0, -0.070), (0.232, 0.110, 0.026), bevel_w=0.006, mat_idx=1)
    return bm, ["M_LP_Shoe", "M_LP_Sole"]

def build_courier_bag():
    """Kishu's contoured crossbody leather satchel with snug torso-hugging strap!"""
    bm = bmesh.new()
    _, prof = make_torso_profile(True)
    # Strap hugs torso curve smoothly front -> left shoulder -> back
    add_torso_strip(bm, prof, [
        (-0.12,  0.82),
        ( 0.02,  0.34),
        ( 0.18, -0.14),
        ( 0.28, -0.58),
        ( 0.28, -2.28),
        ( 0.16, -2.74),
        ( 0.02,  2.88),
        (-0.12,  2.38),
    ], half_width_rad=0.020, inflate=0.012, half_thick=0.007, mat_idx=0)
    # Satchel resting neatly against right hip/back
    add_round_box(bm, (-0.068, 0.180, -0.125), (0.210, 0.095, 0.205), bevel_w=0.020, mat_idx=0, rot=(0, 6, -12))
    add_round_box(bm, (-0.068, 0.206, -0.058), (0.216, 0.068, 0.088), bevel_w=0.014, mat_idx=0, rot=(0, 6, -12))
    add_round_box(bm, (-0.068, 0.240, -0.098), (0.044, 0.020, 0.034), bevel_w=0.005, mat_idx=1, rot=(0, 6, -12))
    return bm, ["M_LP_Leather", "M_LP_Metal"]

def build_face_accessory(acc_name):
    bm = bmesh.new()
    if acc_name == "Mustache":
        for sy in (-1.0, 1.0):
            add_round_box(bm, (0.114, sy * 0.025, 0.080), (0.020, 0.046, 0.016), bevel_w=0.005, mat_idx=0, rot=(sy * 12, 0, 0))
        return bm, ["M_LP_Hair"]
    elif acc_name == "Beard":
        add_loft(bm, [
            ((0.022, 0.0, 0.002), 0.068, 0.072, 10),
            ((0.032, 0.0, 0.055), 0.102, 0.096, 10),
        ], mat_idx=0, cap_bottom=True, cap_top=True)
        return bm, ["M_LP_Hair"]
    elif acc_name == "Glasses":
        for sy in (-1.0, 1.0):
            cy = sy * 0.043
            add_round_box(bm, (0.126, cy, 0.148), (0.010, 0.054, 0.007), bevel_w=0.002, mat_idx=0)
            add_round_box(bm, (0.126, cy, 0.102), (0.010, 0.054, 0.007), bevel_w=0.002, mat_idx=0)
            add_round_box(bm, (0.126, cy - 0.025, 0.125), (0.010, 0.007, 0.048), bevel_w=0.002, mat_idx=0)
            add_round_box(bm, (0.126, cy + 0.025, 0.125), (0.010, 0.007, 0.048), bevel_w=0.002, mat_idx=0)
        add_round_box(bm, (0.127, 0.0, 0.135), (0.008, 0.026, 0.007), bevel_w=0.002, mat_idx=0)
        return bm, ["M_LP_Metal"]
    else: # Bindi
        add_uv_ellipsoid(bm, (0.114, 0.0, 0.168), (0.008, 0.011, 0.011), u_segs=6, v_segs=4, mat_idx=0)
        return bm, ["M_LP_Accent"]

def build_bijli_pistol():
    bm = bmesh.new()
    add_round_box(bm, (0.0, 0.0, -0.055), (0.068, 0.042, 0.125), bevel_w=0.008, mat_idx=0, rot=(0, -14, 0))
    add_round_box(bm, (0.125, 0.0, 0.030), (0.310, 0.054, 0.072), bevel_w=0.012, mat_idx=0)
    add_round_box(bm, (0.145, 0.0, 0.060), (0.255, 0.034, 0.026), bevel_w=0.006, mat_idx=1)
    add_round_box(bm, (0.278, 0.0, 0.030), (0.042, 0.064, 0.064), bevel_w=0.008, mat_idx=2)
    return bm, ["M_LP_Shoe", "M_LP_Neon", "M_LP_Metal"]

# ----------------------------------------------------------------------------
# Showcase Assembly & Rendering (true parent-child joints = matches UE rig!)
# ----------------------------------------------------------------------------

def spawn_part(parent, name, mesh_data, loc, colors, rot_deg=(0,0,0), scale=(1,1,1), emit_neon=2.6):
    src_obj = mesh_data
    dup = src_obj.copy()
    dup.data = src_obj.data.copy()
    dup.name = name
    for i, slot in enumerate(dup.data.materials):
        mname = slot.name
        col = colors.get(mname, None)
        em = emit_neon if mname == "M_LP_Neon" else 0.0
        dup.data.materials[i] = get_mat(mname, color_override=col, emit=em)
    dup.parent = parent
    dup.location = Vector(loc)
    dup.rotation_euler = Euler([math.radians(a) for a in rot_deg], 'XYZ')
    dup.scale = Vector(scale)
    bpy.context.collection.objects.link(dup)
    return dup

def assemble_character(parts, label, world_pos, yaw_deg, spec, total_tris_out, pose="idle"):
    """
    Uses exact parent-child joints (Torso -> Shoulder -> Elbow -> Wrist; Hip -> Knee -> Ankle)
    identical to how Unreal animates them, proving zero gaps in idle, walk, aim, and sitting!
    """
    root = bpy.data.objects.new(f"Char_{label}", None)
    root.location = Vector(world_pos)
    root.rotation_euler = Euler((0, 0, math.radians(yaw_deg)), 'XYZ')
    bpy.context.collection.objects.link(root)

    h_scale = spec.get("height", 1.0)
    root.scale = Vector((h_scale, h_scale, h_scale))

    cols = spec["colors"]
    tris = 0
    def addp(parent, key, loc, rot=(0,0,0), extra_scale=(1,1,1)):
        nonlocal tris
        obj = parts[key][0]
        tris += parts[key][1]
        return spawn_part(parent, f"{label}_{key}", obj, loc, cols, rot_deg=rot, scale=extra_scale)

    is_slim = spec["top"] in ("KishuJacket", "SariBlouse", "SalwarKameez")
    # Shoulder tucked right INSIDE torso shoulder curve -> zero doll joint gap!
    sh_y = 0.168 if is_slim else 0.198
    sh_z = 1.155
    arm_sx = 0.90 if is_slim else 1.0
    leg_y = 0.094 if is_slim else 0.106

    # Pose angles: (hip_L, knee_L, hip_R, knee_R, sh_L_p, sh_L_r, elb_L, sh_R_p, sh_R_r, elb_R, hand_pose, root_dz)
    if pose == "walk":
        pose_cfg = (-26, 22, 24, 10,  22, -4, -18, -28,  4, -22, "open", -0.02)
    elif pose == "aim":
        pose_cfg = (-8, 8, 8, 8,     -16, -6, -34, -88,  2,  -6, "grip", -0.01)
    elif pose == "sit":
        pose_cfg = (-88, 88, -88, 88, -58, -8, -28, -58,  8, -28, "grip", -0.26)
    else: # idle — arms close to body, subtle natural elbow bend!
        pose_cfg = (0, 2, 0, 2,        3, -4, -13,   3,  4, -13, "open", 0.0)

    hl_p, kl_p, hr_p, kr_p, sl_p, sl_r, el_p, sr_p, sr_r, er_p, hpose, dz = pose_cfg
    body_z = dz

    addp(root, f"LP_Top_{spec['top']}", (0, 0, 0.90 + body_z))
    addp(root, f"LP_Head_{spec['head']}", (0, 0, 1.29 + body_z))
    addp(root, "LP_Eyes", (0, 0, 1.29 + body_z))
    addp(root, f"LP_Hair_{spec['hair']}", (0, 0, 1.29 + body_z))
    for acc in spec.get("acc", []):
        if acc == "CourierBag":
            addp(root, "LP_Acc_CourierBag", (0, 0, 0.90 + body_z))
        else:
            addp(root, f"LP_Acc_{acc}", (0, 0, 1.29 + body_z))

    # Seamless parent-child arm chains!
    hand_mesh = "LP_Hand_Grip" if hpose == "grip" else ("LP_Hand_Fist" if hpose == "fist" else "LP_Hand")
    for side, sy, sp, sr, ep in (("L", -1.0, sl_p, sl_r, el_p), ("R", 1.0, sr_p, sr_r, er_p)):
        ua = addp(root, "LP_UpperArm", (0, sy * sh_y, sh_z + body_z), rot=(sr, sp, 0.0), extra_scale=(arm_sx, arm_sx, 1.0))
        fa = addp(ua, "LP_Forearm_Sleeve" if spec.get("sleeved", True) else "LP_Forearm_Bare", (0, 0, -0.255), rot=(0.0, ep, 0.0))
        hm = addp(fa, hand_mesh, (0, 0, -0.222), rot=(0.0, 0.0, 0.0))
        if pose == "aim" and side == "R":
            addp(hm, "LP_Weapon_Bijli", (0.032, 0.0, -0.072), rot=(0.0, 88.0, 0.0))

    bot = spec["bot"]
    shoe = spec.get("shoe", "Sneaker")
    for sy, hp, kp in ((-1.0, hl_p, kl_p), (1.0, hr_p, kr_p)):
        th = addp(root, f"LP_Thigh_{bot}", (0, sy * leg_y, 0.74 + body_z), rot=(0.0, hp, 0.0))
        sh = addp(th, f"LP_Shin_{bot}", (0, 0, -0.34), rot=(0.0, kp, 0.0))
        addp(sh, f"LP_Shoe_{shoe}", (0, 0, -0.33), rot=(0.0, 0.0, 0.0))

    total_tris_out.append((label, tris))
    return root

def render_sheet(objs_to_hide, cam_pos, look_at, out_path, res_x=1920, res_y=1080, lens=42):
    all_hidden = []
    for o in objs_to_hide:
        if not o.hide_render:
            o.hide_render = True
            all_hidden.append(o)
    scene = bpy.context.scene
    scene.render.engine = 'BLENDER_EEVEE'
    scene.render.resolution_x = res_x
    scene.render.resolution_y = res_y
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = 'PNG'
    scene.render.filepath = out_path
    scene.view_settings.view_transform = 'Standard'
    scene.view_settings.look = 'None'
    scene.view_settings.exposure = 0.0

    cam_data = bpy.data.cameras.new("Cam")
    cam_data.lens = lens
    cam_obj = bpy.data.objects.new("Cam", cam_data)
    bpy.context.collection.objects.link(cam_obj)
    cam_obj.location = Vector(cam_pos)
    direction = Vector(look_at) - cam_obj.location
    cam_obj.rotation_euler = direction.to_track_quat('-Z', 'Y').to_euler()
    scene.camera = cam_obj

    bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(cam_obj, do_unlink=True)
    for o in all_hidden:
        o.hide_render = False
    print(f"[RENDER OK] {out_path}")

def gather_tree(root_name):
    o = bpy.data.objects.get(root_name)
    if not o:
        return []
    return [o] + list(o.children_recursive)

def main():
    clear_scene()
    parts = {}

    for v in range(6):
        bm, mats = build_head(v)
        parts[f"LP_Head_{v}"] = finalize_mesh(f"LP_Head_{v}", bm, mats)

    bm, mats = build_eyes()
    parts["LP_Eyes"] = finalize_mesh("LP_Eyes", bm, mats)

    hair_styles = ["RishiShort", "KishuPonytail", "SidePart", "Bun", "Braid", "Pagri",
                   "DupattaWrap", "PoliceCap", "CombineHelmet", "HardHat", "Curly"]
    for hs in hair_styles:
        bm, mats = build_hair(hs)
        parts[f"LP_Hair_{hs}"] = finalize_mesh(f"LP_Hair_{hs}", bm, mats)

    top_styles = ["RishiJacket", "KishuJacket", "Roshan", "Sachin", "Kurta", "SariBlouse",
                  "SalwarKameez", "Shirt", "SchoolUniform", "Shopkeeper", "Worker", "Police", "Combine"]
    for ts in top_styles:
        bm, mats = build_top(ts)
        parts[f"LP_Top_{ts}"] = finalize_mesh(f"LP_Top_{ts}", bm, mats)

    bm, mats = build_upper_arm()
    parts["LP_UpperArm"] = finalize_mesh("LP_UpperArm", bm, mats)
    bm, mats = build_forearm(True)
    parts["LP_Forearm_Sleeve"] = finalize_mesh("LP_Forearm_Sleeve", bm, mats)
    bm, mats = build_forearm(False)
    parts["LP_Forearm_Bare"] = finalize_mesh("LP_Forearm_Bare", bm, mats)

    bm, mats = build_hand("open")
    parts["LP_Hand"] = finalize_mesh("LP_Hand", bm, mats)
    bm, mats = build_hand("fist")
    parts["LP_Hand_Fist"] = finalize_mesh("LP_Hand_Fist", bm, mats)
    bm, mats = build_hand("grip")
    parts["LP_Hand_Grip"] = finalize_mesh("LP_Hand_Grip", bm, mats)

    bot_styles = ["Jeans", "Cargo", "Sari", "Salwar", "Dhoti", "Shorts", "Tactical"]
    for bs in bot_styles:
        bm, mats = build_thigh(bs)
        parts[f"LP_Thigh_{bs}"] = finalize_mesh(f"LP_Thigh_{bs}", bm, mats)
        bm, mats = build_shin(bs)
        parts[f"LP_Shin_{bs}"] = finalize_mesh(f"LP_Shin_{bs}", bm, mats)

    for sh in ("Sneaker", "Boot", "Sandal"):
        bm, mats = build_shoe(sh)
        parts[f"LP_Shoe_{sh}"] = finalize_mesh(f"LP_Shoe_{sh}", bm, mats)

    bm, mats = build_courier_bag()
    parts["LP_Acc_CourierBag"] = finalize_mesh("LP_Acc_CourierBag", bm, mats)
    for acc in ("Mustache", "Beard", "Glasses", "Bindi"):
        bm, mats = build_face_accessory(acc)
        parts[f"LP_Acc_{acc}"] = finalize_mesh(f"LP_Acc_{acc}", bm, mats)

    bm, mats = build_bijli_pistol()
    parts["LP_Weapon_Bijli"] = finalize_mesh("LP_Weapon_Bijli", bm, mats)

    proto_objs = [v[0] for v in parts.values()]

    # Studio lighting
    world = bpy.data.worlds.new("Studio")
    bpy.context.scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    bg.inputs["Color"].default_value = (0.72, 0.78, 0.88, 1.0)
    bg.inputs["Strength"].default_value = 0.85

    sun = bpy.data.lights.new("Sun", 'SUN')
    sun.energy = 3.0
    sun.color = (1.0, 0.96, 0.90)
    sun_obj = bpy.data.objects.new("Sun", sun)
    sun_obj.rotation_euler = Euler((math.radians(48), math.radians(12), math.radians(32)), 'XYZ')
    bpy.context.collection.objects.link(sun_obj)

    fill = bpy.data.lights.new("Fill", 'SUN')
    fill.energy = 1.05
    fill.color = (0.68, 0.80, 1.0)
    fill_obj = bpy.data.objects.new("Fill", fill)
    fill_obj.rotation_euler = Euler((math.radians(65), 0, math.radians(-145)), 'XYZ')
    bpy.context.collection.objects.link(fill_obj)

    bpy.ops.mesh.primitive_plane_add(size=50.0, location=(0, 0, 0))
    ground = bpy.context.active_object
    gmat = bpy.data.materials.new("Floor")
    gmat.use_nodes = True
    gmat.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.86, 0.84, 0.80, 1.0)
    gmat.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.85
    ground.data.materials.append(gmat)

    SKIN_L = (0.68, 0.46, 0.32)
    SKIN_M = (0.56, 0.36, 0.23)
    SKIN_D = (0.40, 0.25, 0.16)
    BLACK  = (0.04, 0.03, 0.03)
    SILVER = (0.62, 0.62, 0.64)

    rishi_spec = {"head":0,"hair":"RishiShort","top":"RishiJacket","bot":"Jeans","shoe":"Sneaker","height":1.02,"colors":{"M_LP_Primary":(0.04,0.22,0.78),"M_LP_Secondary":(0.07,0.10,0.18),"M_LP_Pants":(0.08,0.12,0.24),"M_LP_Skin":SKIN_M,"M_LP_Hair":BLACK,"M_LP_Neon":(0.08,0.92,1.0),"M_LP_Shoe":(0.14,0.16,0.22)}}
    kishu_spec = {"head":1,"hair":"KishuPonytail","top":"KishuJacket","bot":"Cargo","shoe":"Sneaker","height":0.97,"acc":["CourierBag"],"colors":{"M_LP_Primary":(0.03,0.48,0.52),"M_LP_Secondary":(0.06,0.28,0.32),"M_LP_Accent":(0.08,0.92,0.96),"M_LP_Pants":(0.18,0.22,0.14),"M_LP_Skin":SKIN_M,"M_LP_Hair":BLACK,"M_LP_Neon":(0.08,0.95,1.0),"M_LP_Leather":(0.38,0.18,0.08)}}
    sari_spec  = {"head":1,"hair":"Bun","top":"SariBlouse","bot":"Sari","shoe":"Sandal","height":0.96,"acc":["Bindi"],"colors":{"M_LP_Primary":(0.32,0.06,0.18),"M_LP_Secondary":(0.86,0.22,0.34),"M_LP_Accent":(0.96,0.78,0.22),"M_LP_Pants":(0.84,0.20,0.32),"M_LP_Skin":SKIN_M,"M_LP_Hair":BLACK}}

    roster = [
        ("Rishi",      (0.4, -3.5, 0), rishi_spec),
        ("Kishu",      (0.4, -2.1, 0), kishu_spec),
        ("Roshan",     (0.4, -0.7, 0), {"head":2,"hair":"Curly","top":"Roshan","bot":"Jeans","shoe":"Sneaker","height":1.03,"acc":["Mustache"],"colors":{"M_LP_Primary":(0.14,0.44,0.28),"M_LP_Secondary":(0.92,0.88,0.76),"M_LP_Accent":(0.88,0.56,0.16),"M_LP_Pants":(0.12,0.16,0.24),"M_LP_Skin":SKIN_D,"M_LP_Hair":BLACK}}),
        ("Sachin",     (0.4,  0.7, 0), {"head":4,"hair":"SidePart","top":"Sachin","bot":"Cargo","shoe":"Boot","height":1.04,"acc":["Glasses"],"colors":{"M_LP_Primary":(0.16,0.18,0.24),"M_LP_Secondary":(0.76,0.18,0.18),"M_LP_Accent":(0.84,0.22,0.16),"M_LP_Pants":(0.10,0.12,0.14),"M_LP_Skin":SKIN_L,"M_LP_Hair":BLACK,"M_LP_Neon":(1.0,0.38,0.12)}}),
        ("Police",     (0.4,  2.1, 0), {"head":4,"hair":"PoliceCap","top":"Police","bot":"Tactical","shoe":"Boot","height":1.02,"acc":["Mustache"],"colors":{"M_LP_Primary":(0.62,0.50,0.28),"M_LP_Secondary":(0.10,0.16,0.30),"M_LP_Accent":(0.10,0.16,0.30),"M_LP_Pants":(0.50,0.40,0.22),"M_LP_Skin":SKIN_M,"M_LP_Hair":BLACK,"M_LP_Metal":(0.92,0.76,0.22)}}),
        ("Combine",    (0.4,  3.5, 0), {"head":4,"hair":"CombineHelmet","top":"Combine","bot":"Tactical","shoe":"Boot","height":1.05,"colors":{"M_LP_Primary":(0.62,0.10,0.12),"M_LP_Secondary":(0.10,0.10,0.14),"M_LP_Accent":(0.88,0.14,0.14),"M_LP_Pants":(0.09,0.09,0.12),"M_LP_Skin":SKIN_M,"M_LP_Hair":BLACK,"M_LP_Neon":(1.0,0.18,0.28)}}),

        ("Sari",       (-1.5, -4.55, 0), sari_spec),
        ("Salwar",     (-1.5, -3.25, 0), {"head":1,"hair":"Braid","top":"SalwarKameez","bot":"Salwar","shoe":"Sandal","height":0.96,"acc":["Bindi"],"colors":{"M_LP_Primary":(0.10,0.58,0.62),"M_LP_Secondary":(0.95,0.66,0.20),"M_LP_Accent":(0.96,0.70,0.22),"M_LP_Pants":(0.92,0.90,0.84),"M_LP_Skin":SKIN_L,"M_LP_Hair":BLACK}}),
        ("Dupatta",    (-1.5, -1.95, 0), {"head":1,"hair":"DupattaWrap","top":"SalwarKameez","bot":"Salwar","shoe":"Sandal","height":0.95,"colors":{"M_LP_Primary":(0.46,0.24,0.68),"M_LP_Secondary":(0.94,0.78,0.32),"M_LP_Accent":(0.96,0.82,0.36),"M_LP_Pants":(0.88,0.86,0.82),"M_LP_Skin":SKIN_D,"M_LP_Hair":BLACK}}),
        ("Kurta",      (-1.5, -0.65, 0), {"head":3,"hair":"SidePart","top":"Kurta","bot":"Dhoti","shoe":"Sandal","height":0.99,"acc":["Mustache","Glasses"],"colors":{"M_LP_Primary":(0.92,0.88,0.74),"M_LP_Accent":(0.76,0.54,0.22),"M_LP_Pants":(0.90,0.88,0.82),"M_LP_Skin":SKIN_M,"M_LP_Hair":SILVER}}),
        ("Pagri",      (-1.5,  0.65, 0), {"head":3,"hair":"Pagri","top":"Kurta","bot":"Dhoti","shoe":"Sandal","height":1.01,"acc":["Beard"],"colors":{"M_LP_Primary":(0.90,0.48,0.14),"M_LP_Accent":(0.86,0.24,0.16),"M_LP_Pants":(0.90,0.88,0.84),"M_LP_Skin":SKIN_M,"M_LP_Hair":SILVER}}),
        ("Shopkeeper", (-1.5,  1.95, 0), {"head":2,"hair":"SidePart","top":"Shopkeeper","bot":"Jeans","shoe":"Sandal","height":0.99,"acc":["Mustache"],"colors":{"M_LP_Primary":(0.86,0.56,0.14),"M_LP_Secondary":(0.94,0.92,0.84),"M_LP_Accent":(0.28,0.48,0.32),"M_LP_Pants":(0.20,0.24,0.32),"M_LP_Skin":SKIN_D,"M_LP_Hair":BLACK}}),
        ("Worker",     (-1.5,  3.25, 0), {"head":4,"hair":"HardHat","top":"Worker","bot":"Cargo","shoe":"Boot","height":1.02,"sleeved":False,"colors":{"M_LP_Primary":(0.28,0.38,0.56),"M_LP_Secondary":(0.92,0.94,0.96),"M_LP_Accent":(0.96,0.78,0.10),"M_LP_Pants":(0.18,0.20,0.24),"M_LP_Skin":SKIN_D,"M_LP_Hair":BLACK}}),
        ("Student",    (-1.5,  4.55, 0), {"head":5,"hair":"SidePart","top":"SchoolUniform","bot":"Shorts","shoe":"Sneaker","height":0.86,"sleeved":False,"colors":{"M_LP_Primary":(0.94,0.96,0.98),"M_LP_Secondary":(0.96,0.96,0.98),"M_LP_Accent":(0.14,0.24,0.62),"M_LP_Pants":(0.12,0.20,0.40),"M_LP_Skin":SKIN_L,"M_LP_Hair":BLACK}}),
    ]

    tri_counts = []
    for label, pos, spec in roster:
        assemble_character(parts, label, pos, 0.0, spec, tri_counts, pose="idle")

    # Separate action pose row placed off at X = 8.0 (hidden during main lineup renders!)
    pose_roots = []
    pose_specs = [
        ("Pose_RishiWalk", (8.0, -2.1, 0), 32.0,  rishi_spec, "walk"),
        ("Pose_RishiAim",  (8.0, -0.7, 0), 38.0,  rishi_spec, "aim"),
        ("Pose_RishiSit",  (8.0,  0.7, 0), 75.0,  rishi_spec, "sit"),
        ("Pose_KishuWalk", (8.0,  2.1, 0), -22.0, kishu_spec, "walk"),
    ]
    for label, pos, yaw, spec, ptype in pose_specs:
        assemble_character(parts, label, pos, yaw, spec, tri_counts, pose=ptype)
        pose_roots.extend(gather_tree(f"Char_{label}"))

    with open(os.path.join(OUT_IMG, "tri_counts.txt"), "w", encoding="utf-8") as tf:
        tf.write("=== LOW-POLY COMIC CHARACTER TRIANGLE COUNTS (Pass 3) ===\n")
        for label, tc in tri_counts:
            if not label.startswith("Pose_"):
                tf.write(f"  {label:14s}: {tc:4d} tris\n")
                print(f"[TRICOUNT] {label:14s}: {tc:4d} tris")

    back_objs = []
    for label, pos, spec in roster[6:]:
        back_objs.extend(gather_tree(f"Char_{label}"))

    front_objs = []
    for label, pos, spec in roster[:6]:
        front_objs.extend(gather_tree(f"Char_{label}"))

    # 1. Full lineup (all 14 uncropped)
    render_sheet(proto_objs + pose_roots, (10.6, 0.0, 2.75), (-0.6, 0.0, 0.90), os.path.join(OUT_IMG, "people_sheet.png"), 1920, 1080, 35)

    # 2. Heroes & factions FRONT close-up (ALL 6 uncropped, tighter framing)
    render_sheet(proto_objs + back_objs + pose_roots, (7.6, 0.0, 1.25), (0.4, 0.0, 0.93), os.path.join(OUT_IMG, "heroes_closeup.png"), 1920, 1080, 32)

    # 3. Heroes SIDE profile (90 deg yaw to inspect shoulder/elbow/hand seams, chest thickness & hoods!)
    for label, pos, spec in roster[:6]:
        o = bpy.data.objects.get(f"Char_{label}")
        if o:
            o.rotation_euler = Euler((0, 0, math.pi * 0.5), 'XYZ')
    render_sheet(proto_objs + back_objs + pose_roots, (7.6, 0.0, 1.25), (0.4, 0.0, 0.93), os.path.join(OUT_IMG, "heroes_side.png"), 1920, 1080, 32)

    # 4. Heroes BACK view
    for label, pos, spec in roster[:6]:
        o = bpy.data.objects.get(f"Char_{label}")
        if o:
            o.rotation_euler = Euler((0, 0, math.pi), 'XYZ')
    render_sheet(proto_objs + back_objs + pose_roots, (7.6, 0.0, 1.25), (0.4, 0.0, 0.93), os.path.join(OUT_IMG, "heroes_back.png"), 1920, 1080, 32)

    # Restore Row 1 yaw
    for label, pos, spec in roster[:6]:
        o = bpy.data.objects.get(f"Char_{label}")
        if o:
            o.rotation_euler = Euler((0, 0, 0.0), 'XYZ')

    # 5. Women close-up (Kishu + Sari + Salwar + Dupatta clearly visible side by side!)
    hide_non_women = proto_objs + pose_roots
    for label, _, _ in roster:
        if label not in ("Kishu", "Sari", "Salwar", "Dupatta"):
            hide_non_women.extend(gather_tree(f"Char_{label}"))
    # Move Kishu temporarily beside the other three for clean close-up comparison
    ko = bpy.data.objects.get("Char_Kishu")
    if ko:
        k_orig = ko.location.copy()
        ko.location = Vector((-1.5, -5.85, 0))
    render_sheet(hide_non_women, (4.4, -3.9, 1.20), (-1.5, -3.9, 0.95), os.path.join(OUT_IMG, "women_closeup.png"), 1920, 1080, 36)
    if ko:
        ko.location = k_orig

    # 6. Action poses sheet (Walk, Aim with Bijli pistol, Sit in auto posture, Kishu Walk)
    render_sheet(proto_objs + front_objs + back_objs, (13.8, 0.0, 1.20), (8.0, 0.0, 0.90), os.path.join(OUT_IMG, "poses_action.png"), 1920, 1080, 34)

    print("[DONE] Pass 3 low-poly comic people kit & ALL 6 inspection sheets generated.")

if __name__ == "__main__":
    main()
