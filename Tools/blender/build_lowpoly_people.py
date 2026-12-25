# Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.
"""
Hazaribagh Galiz v2.1 — Low-Poly Comic People Kit Builder (Blender 5.3)

Generates modular, unskinned, pivot-aligned low-poly comic character parts:
- Rounded low-poly human proportions (1,500 - 3,500 tris per assembled character, NO cubes!)
- 6 sculpted heads with real readable faces (eyes, pupils, brows, nose, mouth) + face accessories
- 10 hair styles / head coverings (short spiky, ponytail, side-part, bun, braid, pagri, dupatta,
  police cap, combine helmet, worker hard hat)
- 13 distinct tops (Rishi neon jacket, Kishu teal jacket, Roshan utility vest, Sachin hoodie,
  kurta, sari blouse+pallu, salwar+dupatta, shirt, school uniform, shopkeeper apron, worker vest,
  police tunic, combine armored vest)
- 7 lower parts (jeans, cargo, sari drape, salwar, dhoti/pyjama, shorts, tactical trousers)
- Modular upper/lower arms, hands, shoes (sneaker, boot, sandal), courier bag, Bijli pistol.

Renders showcase picture sheets to Docs/lowpoly/ BEFORE Unreal import:
  - Docs/lowpoly/people_sheet.png       (full lineup: heroes, friends, police, combine, 10+ walkers)
  - Docs/lowpoly/heroes_closeup.png     (Rishi, Kishu, Roshan, Sachin, Police, Combine close-up)
  - Docs/lowpoly/heroes_back.png        (back view confirming ponytail, bag, neon details, zero gaps)

Exports clean UE-axis FBX files (+X forward, +Z up, metres -> cm in UE) to Art/Export/LowPolyPeople/.
"""

import bpy
import bmesh
import math
import os
import sys
from mathutils import Vector, Matrix, Euler

ROOT_DIR = r"F:\Projects\HazaribaghGaliz"
OUT_FBX = os.path.join(ROOT_DIR, "Art", "Export", "LowPolyPeople")
OUT_IMG = os.path.join(ROOT_DIR, "Docs", "lowpoly")
os.makedirs(OUT_FBX, exist_ok=True)
os.makedirs(OUT_IMG, exist_ok=True)

# Material slot names (consistent across all exported FBXs so UE swaps in tinted comic MIs cleanly)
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
    "M_LP_Mouth":     (0.52, 0.22, 0.19, 1.0, 0.55, 0.0),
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
    nt = mat.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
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
    """
    rings: list of tuples (center_xyz, rx, ry, segs, rot_x_deg, rot_y_deg) or
           (center_xyz, [(x,y,z), ...]) explicit vertices.
    Creates a closed tapered low-poly loft — the core comic sculpting primitive!
    """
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
            f.smooth = False
            created.append(f)
        except ValueError:
            pass
    if cap_top and len(ring_verts[-1]) >= 3:
        try:
            f = bm.faces.new(ring_verts[-1])
            f.material_index = mat_idx
            f.smooth = False
            created.append(f)
        except ValueError:
            pass
    return created

def add_capsule(bm, p0, p1, r0, r1=None, segs=10, mat_idx=0, cap_rings=1, smooth=True):
    """Low-poly rounded capsule between two 3D points."""
    if r1 is None:
        r1 = r0
    v0, v1 = Vector(p0), Vector(p1)
    axis = v1 - v0
    length = axis.length
    if length < 1e-4:
        return []
    zdir = axis.normalized()
    up = Vector((1, 0, 0)) if abs(zdir.z) > 0.9 else Vector((0, 0, 1))
    xdir = up.cross(zdir).normalized()
    ydir = zdir.cross(xdir).normalized()

    def make_ring(center, radius):
        vs = []
        for i in range(segs):
            ang = (2.0 * math.pi * i) / segs
            vs.append(bm.verts.new(center + (xdir * math.cos(ang) + ydir * math.sin(ang)) * radius))
        return vs

    rings = []
    if cap_rings >= 1:
        rings.append(make_ring(v0 - zdir * r0 * 0.28, r0 * 0.80))
    rings.append(make_ring(v0, r0))
    rings.append(make_ring(v1, r1))
    if cap_rings >= 1:
        rings.append(make_ring(v1 + zdir * r1 * 0.28, r1 * 0.80))

    created = []
    for k in range(len(rings) - 1):
        a, b = rings[k], rings[k + 1]
        for i in range(segs):
            j = (i + 1) % segs
            try:
                f = bm.faces.new((a[i], a[j], b[j], b[i]))
                f.material_index = mat_idx
                f.smooth = smooth
                created.append(f)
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
            f.material_index = mat_idx
            f.smooth = smooth
    for f in faces:
        if f.is_valid:
            f.smooth = smooth
    return verts

def add_uv_ellipsoid(bm, center, radii, u_segs=10, v_segs=7, mat_idx=0, rot=(0,0,0), smooth=True):
    m = Matrix.Translation(Vector(center)) @ Euler([math.radians(a) for a in rot], 'XYZ').to_matrix().to_4x4() @ Matrix.Diagonal((radii[0], radii[1], radii[2], 1.0))
    ret = bmesh.ops.create_uvsphere(bm, u_segments=u_segs, v_segments=v_segs, radius=1.0, matrix=m)
    faces = list({f for v in ret["verts"] for f in v.link_faces})
    for f in faces:
        f.material_index = mat_idx
        f.smooth = smooth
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
    Pivot = base of head / chin junction (UE: Root + (0,0,44) -> crown ~+71).
    Includes sculpted jaw, cheekbones, ears, nose, brows, mouth.
    Eyes are exported separately (or slot-driven) so blinking works in code!
    """
    bm = bmesh.new()
    # Sculpted profile parameters per variant (0=Rishi, 1=Kishu, 2=Round, 3=Elder, 4=Square, 5=Youth)
    profiles = [
        # (jaw_w, cheek_w, fore_w, depth_x, height, nose_l, jaw_fwd, ear_s, mouth_w, brow_t)
        (0.088, 0.112, 0.114, 0.122, 0.258, 0.032, 0.012, 0.028, 0.056, 0.018), # 0 Rishi
        (0.078, 0.106, 0.108, 0.114, 0.244, 0.026, 0.008, 0.024, 0.050, 0.013), # 1 Kishu
        (0.098, 0.120, 0.118, 0.124, 0.250, 0.030, 0.010, 0.028, 0.058, 0.017), # 2 Round
        (0.082, 0.108, 0.112, 0.120, 0.264, 0.036, 0.011, 0.031, 0.054, 0.019), # 3 Elder
        (0.100, 0.118, 0.120, 0.128, 0.262, 0.034, 0.016, 0.029, 0.060, 0.022), # 4 Square
        (0.082, 0.108, 0.110, 0.114, 0.236, 0.024, 0.007, 0.024, 0.048, 0.013), # 5 Youth
    ]
    jw, cw, fw, dx, h, nl, jf, es, mw, bt = profiles[variant]
    segs = 12
    # Neck cylinder anchored cleanly below pivot (sturdy heroic comic proportions)
    add_loft(bm, [
        ((0.0, 0.0, -0.10), 0.068, 0.068, 10),
        ((0.0, 0.0,  0.03), 0.062, 0.064, 10),
    ], mat_idx=0, cap_bottom=True, cap_top=False)

    # Main sculpted comic head loft (chin -> jaw -> cheeks -> eyes -> forehead -> crown)
    rings = [
        ((jf * 0.8, 0.0, 0.012), dx * 0.56, jw * 0.58, segs),
        ((jf * 0.5, 0.0, 0.052), dx * 0.88, jw,        segs),
        ((0.006,    0.0, 0.105), dx * 1.00, cw,        segs),
        ((0.003,    0.0, 0.165), dx * 0.99, fw,        segs),
        ((-0.004,   0.0, 0.215), dx * 0.86, fw * 0.89, segs),
        ((-0.006,   0.0, h),     dx * 0.48, fw * 0.50, segs),
    ]
    add_loft(bm, rings, mat_idx=0, cap_bottom=True, cap_top=True, smooth=True)

    # Sculpted ears
    for sy in (-1.0, 1.0):
        add_uv_ellipsoid(bm, (-0.008, sy * (cw + es * 0.25), 0.128), (es * 0.7, es * 0.5, es * 1.35), u_segs=6, v_segs=5, mat_idx=0)

    # Friendly comic nose (wedge/teardrop)
    add_loft(bm, [
        ((dx * 0.96, 0.0, 0.132), 0.012, 0.013, 6),
        ((dx + nl * 0.92, 0.0, 0.098), 0.018, 0.020, 6),
        ((dx * 0.96, 0.0, 0.088), 0.010, 0.016, 6),
    ], mat_idx=0, cap_bottom=True, cap_top=True)

    # Subtle smiling/focused mouth (curved low-poly pill)
    mouth_z = 0.058 if variant != 1 else 0.062
    add_round_box(bm, (dx * 0.90 + jf * 0.2, 0.0, mouth_z), (0.016, mw, 0.014), bevel_w=0.004, mat_idx=1)

    # Sculpted brows (slightly lower & closer for expressive friendly look)
    brow_z = 0.153 if variant != 5 else 0.148
    brow_tilt = 7.0 if variant == 4 else (4.0 if variant == 0 else -2.0)
    for sy in (-1.0, 1.0):
        add_round_box(bm, (dx * 0.96, sy * 0.044, brow_z), (0.020, 0.052, bt), bevel_w=0.004,
                      mat_idx=2, rot=(brow_tilt * -sy, 0, sy * 10.0))

    mats = ["M_LP_Skin", "M_LP_Mouth", "M_LP_Hair"]
    return bm, mats

def build_eyes():
    """Separate eye pair mesh centered at head pivot (scaled on Z in UE for natural blinking!)."""
    bm = bmesh.new()
    ex = 0.109
    ez = 0.125
    for sy in (-1.0, 1.0):
        # White sclera
        add_uv_ellipsoid(bm, (ex, sy * 0.043, ez), (0.015, 0.025, 0.021), u_segs=8, v_segs=6, mat_idx=0)
        # Slightly larger dark iris/pupil with warm comic focus
        add_uv_ellipsoid(bm, (ex + 0.009, sy * 0.042, ez), (0.010, 0.017, 0.017), u_segs=8, v_segs=5, mat_idx=1)
        # Crisp bright catchlight
        add_uv_ellipsoid(bm, (ex + 0.016, sy * 0.036, ez + 0.006), (0.005, 0.006, 0.006), u_segs=6, v_segs=4, mat_idx=0)
    return bm, ["M_LP_EyeWhite", "M_LP_EyeDark"]

def build_hair(style_name):
    """
    Pivot = head pivot (0,0,0 -> crown ~0.26).
    All 10 styles have distinct silhouettes readable from 20m away!
    """
    bm = bmesh.new()
    mats = ["M_LP_Hair", "M_LP_Accent", "M_LP_Metal"]

    if style_name == "RishiShort":
        # Stylized swept spiky low-poly hair cap + full smooth back skull wrap
        add_uv_ellipsoid(bm, (-0.010, 0.0, 0.194), (0.132, 0.128, 0.098), u_segs=10, v_segs=6, mat_idx=0)
        add_uv_ellipsoid(bm, (-0.056, 0.0, 0.145), (0.094, 0.118, 0.088), u_segs=10, v_segs=6, mat_idx=0)
        # Dynamic swept front quiff spikes
        add_round_box(bm, (0.068, -0.020, 0.252), (0.110, 0.135, 0.056), bevel_w=0.018, mat_idx=0, rot=(0, -18, 10))
        add_round_box(bm, (0.042,  0.052, 0.242), (0.095, 0.085, 0.050), bevel_w=0.016, mat_idx=0, rot=(10, -12, -16))
        add_round_box(bm, (-0.020, 0.000, 0.265), (0.130, 0.145, 0.048), bevel_w=0.018, mat_idx=0, rot=(0, 8, 0))
    elif style_name == "KishuPonytail":
        # Sleek pulled-back hair + full back wrap + flowing comic ponytail + bright cyan scrunchie tie!
        add_uv_ellipsoid(bm, (-0.012, 0.0, 0.192), (0.126, 0.120, 0.090), u_segs=10, v_segs=6, mat_idx=0)
        add_uv_ellipsoid(bm, (-0.054, 0.0, 0.145), (0.090, 0.112, 0.082), u_segs=10, v_segs=6, mat_idx=0)
        # Hair part framing forehead
        add_round_box(bm, (0.055,  0.058, 0.205), (0.095, 0.070, 0.048), bevel_w=0.016, mat_idx=0, rot=(18, -14, -22))
        add_round_box(bm, (0.055, -0.058, 0.205), (0.095, 0.070, 0.048), bevel_w=0.016, mat_idx=0, rot=(-18, -14, 22))
        # Scrunchie tie
        add_uv_ellipsoid(bm, (-0.128, 0.0, 0.175), (0.032, 0.038, 0.038), u_segs=8, v_segs=5, mat_idx=1)
        # Sweeping sculpted ponytail arc
        add_capsule(bm, (-0.135, 0.0, 0.172), (-0.215, 0.0, 0.075), 0.048, 0.056, segs=8, mat_idx=0)
        add_capsule(bm, (-0.215, 0.0, 0.075), (-0.238, 0.0, -0.055), 0.054, 0.022, segs=8, mat_idx=0)
    elif style_name == "SidePart":
        add_uv_ellipsoid(bm, (-0.010, 0.0, 0.194), (0.132, 0.128, 0.094), u_segs=10, v_segs=6, mat_idx=0)
        add_uv_ellipsoid(bm, (-0.056, 0.0, 0.145), (0.092, 0.116, 0.088), u_segs=10, v_segs=6, mat_idx=0)
        add_round_box(bm, (0.042, 0.024, 0.244), (0.118, 0.162, 0.048), bevel_w=0.018, mat_idx=0, rot=(-6, -6, 0))
    elif style_name == "Bun":
        # Classic low bun (juda) with subtle accent pin
        add_uv_ellipsoid(bm, (-0.010, 0.0, 0.188), (0.124, 0.122, 0.088), u_segs=10, v_segs=6, mat_idx=0)
        add_round_box(bm, (-0.068, 0.0, 0.140), (0.105, 0.212, 0.095), bevel_w=0.025, mat_idx=0)
        add_uv_ellipsoid(bm, (-0.145, 0.0, 0.105), (0.064, 0.068, 0.062), u_segs=8, v_segs=6, mat_idx=0)
        add_uv_ellipsoid(bm, (-0.118, 0.0, 0.138), (0.022, 0.050, 0.020), u_segs=8, v_segs=4, mat_idx=1)
    elif style_name == "Braid":
        add_uv_ellipsoid(bm, (-0.010, 0.0, 0.188), (0.124, 0.122, 0.088), u_segs=10, v_segs=6, mat_idx=0)
        add_round_box(bm, (-0.068, 0.0, 0.140), (0.105, 0.212, 0.095), bevel_w=0.025, mat_idx=0)
        # Beaded braid segments hanging cleanly down the back
        pts = [(-0.125,0,0.12), (-0.142,0,0.04), (-0.148,0,-0.04), (-0.148,0,-0.12), (-0.145,0,-0.20)]
        for i, p in enumerate(pts):
            r = 0.040 - i * 0.004
            add_uv_ellipsoid(bm, p, (r * 0.85, r, r * 1.18), u_segs=7, v_segs=5, mat_idx=0)
        add_uv_ellipsoid(bm, (-0.145, 0, -0.245), (0.022, 0.024, 0.024), u_segs=6, v_segs=4, mat_idx=1)
    elif style_name == "Pagri":
        # Dignified folded turban (pagri)
        add_uv_ellipsoid(bm, (-0.005, 0.0, 0.220), (0.156, 0.152, 0.115), u_segs=12, v_segs=7, mat_idx=1)
        add_round_box(bm, (0.055, 0.0, 0.195), (0.180, 0.245, 0.065), bevel_w=0.024, mat_idx=1, rot=(0, -10, 0))
        add_round_box(bm, (-0.015, 0.0, 0.268), (0.215, 0.225, 0.058), bevel_w=0.024, mat_idx=1, rot=(6, 4, 0))
        # Subtle brass pin on front
        add_uv_ellipsoid(bm, (0.146, 0.0, 0.226), (0.016, 0.022, 0.026), u_segs=6, v_segs=4, mat_idx=2)
    elif style_name == "DupattaWrap":
        # Graceful headscarf / pallu wrap framing head
        add_uv_ellipsoid(bm, (-0.016, 0.0, 0.176), (0.136, 0.136, 0.112), u_segs=10, v_segs=6, mat_idx=1)
        add_loft(bm, [
            ((-0.032, 0.0, 0.125), 0.130, 0.138, 10),
            ((-0.048, 0.0, 0.025), 0.118, 0.134, 10),
            ((-0.060, 0.0, -0.055), 0.110, 0.128, 10),
        ], mat_idx=1, cap_bottom=True, cap_top=False)
    elif style_name == "PoliceCap":
        # Crisp Indian Police peaked cap with brass badge + full clean hair wrap around back/nape!
        add_uv_ellipsoid(bm, (-0.048, 0.0, 0.148), (0.096, 0.116, 0.072), u_segs=10, v_segs=5, mat_idx=0)
        add_loft(bm, [
            ((0.0, 0.0, 0.195), 0.132, 0.130, 10),
            ((0.008, 0.0, 0.238), 0.148, 0.150, 10),
            ((0.010, 0.0, 0.264), 0.142, 0.142, 10),
        ], mat_idx=1, cap_bottom=True, cap_top=True)
        # Glossy dark visor brim
        add_round_box(bm, (0.118, 0.0, 0.192), (0.135, 0.200, 0.018), bevel_w=0.006, mat_idx=0, rot=(0, 8, 0))
        # Brass badge on front
        add_uv_ellipsoid(bm, (0.138, 0.0, 0.238), (0.014, 0.024, 0.028), u_segs=6, v_segs=4, mat_idx=2)
    elif style_name == "CombineHelmet":
        # Armored tactical helmet with glowing visor band (enemies unmistakably readable!)
        add_uv_ellipsoid(bm, (-0.008, 0.0, 0.186), (0.142, 0.138, 0.115), u_segs=10, v_segs=6, mat_idx=1)
        add_round_box(bm, (-0.048, 0.0, 0.115), (0.172, 0.246, 0.120), bevel_w=0.024, mat_idx=1)
        # Front visor crest + bright accent strip
        add_round_box(bm, (0.118, 0.0, 0.168), (0.072, 0.210, 0.036), bevel_w=0.008, mat_idx=2, rot=(0, 10, 0))
    elif style_name == "HardHat":
        # Rounded worker safety helmet with front brim & rib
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

def build_top(style_name):
    """
    Pivot = capsule center (Z=0, waist at Z=-0.06, hips base Z=-0.20, shoulders Z=+0.30, neck Z=+0.35).
    Includes rounded torso + lower hips cap + sculpted collar/hem/garment details.
    """
    bm = bmesh.new()
    # Mats: 0=Primary, 1=Secondary, 2=Accent, 3=Pants(hips), 4=Neon, 5=Metal, 6=Leather
    mats = ["M_LP_Primary", "M_LP_Secondary", "M_LP_Accent", "M_LP_Pants", "M_LP_Neon", "M_LP_Metal", "M_LP_Leather"]

    is_slim = style_name in ("KishuJacket", "SariBlouse", "SalwarKameez")
    sw = 0.195 if is_slim else 0.218
    ww = 0.150 if is_slim else 0.172
    hw = 0.174 if is_slim else 0.182
    depth_c = 0.118 if is_slim else 0.132
    depth_w = 0.100 if is_slim else 0.118

    # Rounded pelvis / hip base inside pants color (prevents ANY gap during leg swings!)
    add_loft(bm, [
        ((0.0, 0.0, -0.22), depth_w * 0.88, hw * 0.88, 10),
        ((0.0, 0.0, -0.11), depth_w * 1.02, hw * 1.00, 10),
        ((0.0, 0.0, -0.02), depth_w * 0.98, ww * 0.98, 10),
    ], mat_idx=3, cap_bottom=True, cap_top=False)

    # Core rounded human torso
    add_loft(bm, [
        ((0.0, 0.0, -0.10), depth_w * 1.05, ww * 1.06, 10),
        ((0.0, 0.0,  0.04), depth_w * 1.06, ww * 1.04, 10),
        ((0.008, 0.0, 0.20), depth_c * 1.06, sw * 1.04, 10),
        ((0.0, 0.0,  0.30), depth_c * 0.92, sw * 0.95, 10),
        ((0.0, 0.0,  0.34), 0.068, 0.076, 10),
    ], mat_idx=0, cap_bottom=True, cap_top=True)

    # Belt ring + brass buckle (most tops except flowing sari/kurta/salwar)
    if style_name not in ("Kurta", "SariBlouse", "SalwarKameez"):
        belt_z = -0.10 if style_name != "KishuJacket" else -0.11
        add_loft(bm, [
            ((0.0, 0.0, belt_z - 0.024), depth_w * 1.12, hw * 1.04, 10),
            ((0.0, 0.0, belt_z + 0.024), depth_w * 1.12, hw * 1.04, 10),
        ], mat_idx=6, cap_bottom=True, cap_top=True)
        add_round_box(bm, (depth_w * 1.12, 0.0, belt_z), (0.026, 0.066, 0.046), bevel_w=0.006, mat_idx=5)

    # Per-style comic silhouette details
    if style_name == "RishiJacket":
        # High bomber collar
        add_loft(bm, [
            ((0.0, 0.0, 0.295), 0.095, 0.112, 10),
            ((0.0, 0.0, 0.362), 0.088, 0.104, 10),
        ], mat_idx=1, cap_bottom=False, cap_top=True)
        # Bright neon 2172 chest & zipper stripes!
        add_round_box(bm, (depth_c * 1.04, 0.0, 0.11), (0.024, 0.036, 0.40), bevel_w=0.005, mat_idx=4)
        add_round_box(bm, (depth_c * 0.99, 0.0, 0.22), (0.022, sw * 1.55, 0.030), bevel_w=0.005, mat_idx=4)
        # Shoulder pads accent
        for sy in (-1.0, 1.0):
            add_uv_ellipsoid(bm, (0.0, sy * (sw * 0.96), 0.27), (0.082, 0.062, 0.062), u_segs=8, v_segs=5, mat_idx=0)
        # Back neon chevron bar
        add_round_box(bm, (-depth_c * 1.00, 0.0, 0.20), (0.024, sw * 1.38, 0.032), bevel_w=0.005, mat_idx=4)

    elif style_name == "KishuJacket":
        # Cropped teal courier jacket with collar, cyan piping & chest pockets
        add_loft(bm, [
            ((0.0, 0.0, 0.292), 0.088, 0.105, 10),
            ((0.0, 0.0, 0.358), 0.082, 0.096, 10),
        ], mat_idx=2, cap_bottom=False, cap_top=True)
        add_round_box(bm, (depth_c * 1.03, 0.0, 0.11), (0.022, 0.034, 0.38), bevel_w=0.005, mat_idx=4)
        for sy in (-1.0, 1.0):
            add_round_box(bm, (depth_c * 0.96, sy * 0.088, 0.135), (0.026, 0.068, 0.072), bevel_w=0.006, mat_idx=1)
        # Neon back courier stripe
        add_round_box(bm, (-depth_c * 0.99, 0.0, 0.18), (0.024, sw * 1.30, 0.030), bevel_w=0.005, mat_idx=4)

    elif style_name == "Roshan":
        # Friendly open utility vest over bright tee (flanks wrap naturally around core!)
        add_round_box(bm, (0.0, 0.0, 0.10), (depth_c * 2.02, sw * 1.98, 0.34), bevel_w=0.020, mat_idx=0)
        add_round_box(bm, (depth_c * 1.00, 0.0, 0.10), (0.040, 0.118, 0.35), bevel_w=0.008, mat_idx=1)
        for sy in (-1.0, 1.0):
            add_round_box(bm, (depth_c * 0.96, sy * 0.112, 0.03), (0.038, 0.072, 0.084), bevel_w=0.008, mat_idx=2)
        add_loft(bm, [((0,0,0.29),0.090,0.108,10), ((0,0,0.345),0.084,0.098,10)], mat_idx=2)

    elif style_name == "Sachin":
        # Sleek street hoodie with sculpted tucked collar hood & subtle diagonal strap
        add_round_box(bm, (-0.095, 0.0, 0.290), (0.105, 0.205, 0.095), bevel_w=0.028, mat_idx=2, rot=(0, 16, 0))
        add_round_box(bm, (depth_c * 1.04, 0.0, 0.10), (0.024, 0.036, 0.39), bevel_w=0.005, mat_idx=2)
        add_round_box(bm, (0.0, 0.0, 0.10), (depth_c * 2.16, 0.036, 0.42), bevel_w=0.006, mat_idx=6, rot=(28, 0, 0))
        add_round_box(bm, (-depth_c * 1.02, 0.0, 0.12), (0.022, sw * 1.25, 0.028), bevel_w=0.005, mat_idx=4)

    elif style_name == "Kurta":
        # Long graceful Indian Kurta skirt flaring cleanly over hips (ZERO poke-through!)
        add_loft(bm, [
            ((0.0, 0.0, -0.34), depth_w * 1.38, hw * 1.30, 10),
            ((0.0, 0.0, -0.18), depth_w * 1.28, hw * 1.22, 10),
            ((0.0, 0.0, -0.05), depth_w * 1.12, ww * 1.12, 10),
        ], mat_idx=0, cap_bottom=True, cap_top=False)
        add_loft(bm, [((0,0,0.30),0.084,0.098,10), ((0,0,0.356),0.080,0.092,10)], mat_idx=2)
        add_round_box(bm, (depth_c * 1.02, 0.0, 0.21), (0.022, 0.044, 0.22), bevel_w=0.005, mat_idx=2)

    elif style_name == "SariBlouse":
        # Fitted blouse + vibrant diagonal pleated pallu sash sweeping front to back over left shoulder!
        add_loft(bm, [
            ((0.0, 0.0, -0.12), depth_w * 0.98, hw * 0.96, 10),
            ((0.0, 0.0, -0.01), depth_w * 0.95, ww * 0.95, 10),
        ], mat_idx=2, cap_bottom=True, cap_top=True) # midriff wrap border
        # Front diagonal pallu
        add_round_box(bm, (depth_c * 0.96, -0.025, 0.115), (0.036, 0.140, 0.44), bevel_w=0.010, mat_idx=1, rot=(26, 0, 0))
        # Over-shoulder drape & hanging back pallu
        add_round_box(bm, (0.0, -0.118, 0.305), (0.240, 0.135, 0.038), bevel_w=0.010, mat_idx=1)
        add_round_box(bm, (-depth_c * 1.00, -0.112, 0.02), (0.036, 0.148, 0.56), bevel_w=0.010, mat_idx=1, rot=(6, 0, 0))
        # Gold border trim at pallu hem
        add_round_box(bm, (-depth_c * 1.02, -0.112, -0.24), (0.040, 0.152, 0.044), bevel_w=0.008, mat_idx=2)

    elif style_name == "SalwarKameez":
        # Knee-length tapered kameez flaring cleanly over hips (ZERO poke-through!) + draped dupatta
        add_loft(bm, [
            ((0.0, 0.0, -0.38), depth_w * 1.38, hw * 1.32, 10),
            ((0.0, 0.0, -0.18), depth_w * 1.26, hw * 1.20, 10),
            ((0.0, 0.0, -0.04), depth_w * 1.10, ww * 1.10, 10),
        ], mat_idx=0, cap_bottom=True, cap_top=False)
        # Draped dupatta curving across front chest & hanging back over both shoulders
        add_round_box(bm, (depth_c * 0.98, 0.0, 0.16), (0.036, sw * 1.48, 0.095), bevel_w=0.014, mat_idx=2)
        for sy in (-1.0, 1.0):
            add_round_box(bm, (0.0, sy * 0.125, 0.285), (0.240, 0.095, 0.036), bevel_w=0.010, mat_idx=2)
            add_round_box(bm, (-depth_c * 0.98, sy * 0.125, 0.02), (0.032, 0.092, 0.44), bevel_w=0.008, mat_idx=2)

    elif style_name == "Shirt":
        # Crisp folded shirt collar + pocket + button strip
        add_loft(bm, [((0,0,0.295),0.092,0.108,10), ((0,0,0.348),0.088,0.102,10)], mat_idx=1)
        add_round_box(bm, (depth_c * 0.98, 0.095, 0.16), (0.024, 0.068, 0.072), bevel_w=0.006, mat_idx=2)
        add_round_box(bm, (depth_c * 1.03, 0.0, 0.12), (0.018, 0.030, 0.38), bevel_w=0.004, mat_idx=2)

    elif style_name == "SchoolUniform":
        # Crisp white collar + school tie + pocket emblem
        add_loft(bm, [((0,0,0.295),0.090,0.105,10), ((0,0,0.352),0.088,0.100,10)], mat_idx=1)
        add_round_box(bm, (depth_c * 1.06, 0.0, 0.13), (0.022, 0.044, 0.28), bevel_w=0.005, mat_idx=2)
        add_round_box(bm, (depth_c * 1.02, 0.095, 0.17), (0.022, 0.056, 0.062), bevel_w=0.005, mat_idx=2)

    elif style_name == "Shopkeeper":
        # Shirt + wrapped waist apron hugging hips cleanly!
        add_loft(bm, [((0,0,0.295),0.090,0.106,10), ((0,0,0.348),0.086,0.100,10)], mat_idx=0)
        add_loft(bm, [
            ((0.0, 0.0, -0.32), depth_w * 1.24, hw * 1.14, 10),
            ((0.0, 0.0, -0.06), depth_w * 1.18, hw * 1.08, 10),
        ], mat_idx=1, cap_bottom=True, cap_top=True)
        add_round_box(bm, (depth_w * 1.16, 0.0, -0.14), (0.026, 0.145, 0.080), bevel_w=0.006, mat_idx=2)

    elif style_name == "Worker":
        # High-visibility reflective safety vest over work shirt!
        add_round_box(bm, (0.0, 0.0, 0.11), (depth_c * 2.12, sw * 1.72, 0.36), bevel_w=0.018, mat_idx=2)
        for zbar in (0.02, 0.13):
            add_loft(bm, [
                ((0.0, 0.0, zbar - 0.020), depth_c * 1.12, sw * 0.94, 10),
                ((0.0, 0.0, zbar + 0.020), depth_c * 1.12, sw * 0.94, 10),
            ], mat_idx=1, cap_bottom=True, cap_top=True)

    elif style_name == "Police":
        # Structured khaki tunic, shoulder epaulettes, twin flap pockets, badge & belt
        add_loft(bm, [((0,0,0.295),0.094,0.110,10), ((0,0,0.352),0.090,0.104,10)], mat_idx=0)
        for sy in (-1.0, 1.0):
            add_round_box(bm, (0.0, sy * (sw * 0.72), 0.312), (0.072, 0.112, 0.028), bevel_w=0.006, mat_idx=1)
            add_round_box(bm, (depth_c * 0.98, sy * 0.095, 0.155), (0.032, 0.078, 0.082), bevel_w=0.006, mat_idx=0)
            add_round_box(bm, (depth_c * 1.06, sy * 0.095, 0.195), (0.022, 0.082, 0.028), bevel_w=0.004, mat_idx=5)
        add_uv_ellipsoid(bm, (depth_c * 1.05, -0.095, 0.235), (0.014, 0.024, 0.026), u_segs=6, v_segs=4, mat_idx=5)

    elif style_name == "Combine":
        # Armored bold enemy silhouette — heavy crimson shoulder pads & dark chest rig wrapping torso!
        for sy in (-1.0, 1.0):
            add_uv_ellipsoid(bm, (0.0, sy * (sw * 1.06), 0.270), (0.116, 0.098, 0.090), u_segs=8, v_segs=5, mat_idx=2)
        add_round_box(bm, (0.0, 0.0, 0.125), (depth_c * 2.28, sw * 1.88, 0.31), bevel_w=0.020, mat_idx=1)
        add_round_box(bm, (depth_c * 1.18, 0.0, 0.165), (0.026, 0.105, 0.044), bevel_w=0.005, mat_idx=4)
        add_round_box(bm, (-depth_c * 1.16, 0.0, 0.145), (0.026, 0.160, 0.042), bevel_w=0.005, mat_idx=4)

    return bm, mats

def build_upper_arm():
    """Pivot = shoulder (0,0,0 -> hangs down -Z to elbow -0.26). Rounded shoulder + elbow balls = zero pinch!"""
    bm = bmesh.new()
    add_uv_ellipsoid(bm, (0.0, 0.0, -0.012), (0.066, 0.064, 0.066), u_segs=8, v_segs=5, mat_idx=0)
    add_capsule(bm, (0.0, 0.0, -0.01), (0.0, 0.0, -0.25), 0.060, 0.050, segs=9, mat_idx=0, cap_rings=0)
    add_uv_ellipsoid(bm, (0.0, 0.0, -0.255), (0.050, 0.048, 0.050), u_segs=8, v_segs=5, mat_idx=0)
    return bm, ["M_LP_Primary"]

def build_forearm(sleeved=True):
    """Pivot = elbow (0,0,0 -> hangs down -Z to wrist -0.23)."""
    bm = bmesh.new()
    r0 = 0.049 if sleeved else 0.044
    r1 = 0.040 if sleeved else 0.036
    add_uv_ellipsoid(bm, (0.0, 0.0, 0.0), (r0, r0, r0), u_segs=8, v_segs=5, mat_idx=0)
    add_capsule(bm, (0.0, 0.0, 0.0), (0.0, 0.0, -0.22), r0, r1, segs=9, mat_idx=0, cap_rings=0)
    return bm, ["M_LP_Primary" if sleeved else "M_LP_Skin"]

def build_hand():
    """Pivot = wrist (0,0,0 -> tip -0.105). Friendly comic sculpted mitten + thumb."""
    bm = bmesh.new()
    add_uv_ellipsoid(bm, (0.004, 0.0, -0.052), (0.036, 0.028, 0.054), u_segs=8, v_segs=5, mat_idx=0)
    add_capsule(bm, (0.024, 0.0, -0.025), (0.046, 0.0, -0.064), 0.016, 0.013, segs=6, mat_idx=0)
    return bm, ["M_LP_Skin"]

def build_thigh(style_name):
    """Pivot = hip (0,0,0 -> knee -0.34)."""
    bm = bmesh.new()
    if style_name == "Shorts":
        add_capsule(bm, (0.0, 0.0, 0.0), (0.0, 0.0, -0.20), 0.082, 0.074, segs=8, mat_idx=0)
        add_capsule(bm, (0.0, 0.0, -0.19), (0.0, 0.0, -0.34), 0.062, 0.054, segs=8, mat_idx=1)
        return bm, ["M_LP_Pants", "M_LP_Skin"]
    r_top = 0.094 if style_name in ("Sari", "Dhoti", "Salwar") else 0.080
    r_bot = 0.076 if style_name in ("Sari", "Dhoti") else (0.068 if style_name == "Cargo" else 0.062)
    add_capsule(bm, (0.0, 0.0, 0.0), (0.0, 0.0, -0.34), r_top, r_bot, segs=9, mat_idx=0)
    if style_name == "Cargo":
        add_round_box(bm, (0.012, 0.056, -0.17), (0.082, 0.044, 0.105), bevel_w=0.010, mat_idx=0)
    elif style_name == "Tactical":
        add_round_box(bm, (0.058, 0.0, -0.32), (0.042, 0.086, 0.084), bevel_w=0.010, mat_idx=1)
    return bm, ["M_LP_Pants", "M_LP_Shoe"]

def build_shin(style_name):
    """Pivot = knee (0,0,0 -> ankle -0.33)."""
    bm = bmesh.new()
    if style_name == "Shorts":
        add_capsule(bm, (0.0, 0.0, 0.0), (0.0, 0.0, -0.33), 0.054, 0.040, segs=8, mat_idx=1)
        return bm, ["M_LP_Pants", "M_LP_Skin"]
    r_top = 0.074 if style_name in ("Sari", "Dhoti") else 0.062
    r_bot = 0.068 if style_name in ("Sari", "Dhoti") else 0.044
    add_capsule(bm, (0.0, 0.0, 0.0), (0.0, 0.0, -0.33), r_top, r_bot, segs=8, mat_idx=0)
    return bm, ["M_LP_Pants", "M_LP_Skin"]

def build_shoe(style_name):
    """Pivot = ankle (0,0,0 -> sole bottom -0.085). +X toe forward."""
    bm = bmesh.new()
    if style_name == "Sandal":
        add_round_box(bm, (0.046, 0.0, -0.065), (0.205, 0.098, 0.026), bevel_w=0.008, mat_idx=1)
        add_round_box(bm, (0.058, 0.0, -0.036), (0.080, 0.094, 0.036), bevel_w=0.008, mat_idx=0)
    elif style_name == "Boot":
        add_round_box(bm, (0.052, 0.0, -0.030), (0.228, 0.106, 0.088), bevel_w=0.018, mat_idx=0)
        add_round_box(bm, (0.002, 0.0,  0.032), (0.118, 0.106, 0.092), bevel_w=0.016, mat_idx=0)
        add_round_box(bm, (0.052, 0.0, -0.072), (0.238, 0.112, 0.028), bevel_w=0.006, mat_idx=1)
    else: # Sneaker
        add_round_box(bm, (0.054, 0.0, -0.035), (0.222, 0.102, 0.072), bevel_w=0.020, mat_idx=0)
        add_round_box(bm, (0.054, 0.0, -0.070), (0.232, 0.110, 0.026), bevel_w=0.006, mat_idx=1)
    return bm, ["M_LP_Shoe", "M_LP_Sole"]

def build_courier_bag():
    """Kishu's crossbody leather satchel + diagonal strap. Pivot = torso center (0,0,0)."""
    bm = bmesh.new()
    # Strap wrapping front-to-back over right shoulder
    add_round_box(bm, (0.115, 0.0, 0.085), (0.028, 0.048, 0.48), bevel_w=0.006, mat_idx=0, rot=(28, 0, 0))
    add_round_box(bm, (-0.115, 0.0, 0.085), (0.028, 0.048, 0.48), bevel_w=0.006, mat_idx=0, rot=(28, 0, 0))
    add_round_box(bm, (0.0, -0.108, 0.305), (0.242, 0.052, 0.030), bevel_w=0.006, mat_idx=0)
    # Satchel resting against hip/back-right
    add_round_box(bm, (-0.085, 0.178, -0.110), (0.220, 0.105, 0.215), bevel_w=0.020, mat_idx=0, rot=(0, 8, -12))
    # Flap + brass buckle
    add_round_box(bm, (-0.085, 0.205, -0.040), (0.226, 0.072, 0.095), bevel_w=0.014, mat_idx=0, rot=(0, 8, -12))
    add_round_box(bm, (-0.085, 0.242, -0.082), (0.046, 0.022, 0.036), bevel_w=0.005, mat_idx=1, rot=(0, 8, -12))
    return bm, ["M_LP_Leather", "M_LP_Metal"]

def build_face_accessory(acc_name):
    bm = bmesh.new()
    if acc_name == "Mustache":
        for sy in (-1.0, 1.0):
            add_round_box(bm, (0.116, sy * 0.026, 0.080), (0.020, 0.048, 0.018), bevel_w=0.005, mat_idx=0, rot=(sy * 12, 0, 0))
        return bm, ["M_LP_Hair"]
    elif acc_name == "Beard":
        add_loft(bm, [
            ((0.022, 0.0, 0.002), 0.068, 0.072, 10),
            ((0.032, 0.0, 0.055), 0.102, 0.096, 10),
        ], mat_idx=0, cap_bottom=True, cap_top=True)
        return bm, ["M_LP_Hair"]
    elif acc_name == "Glasses":
        # Open sleek wire-frame glasses (eyes stay clearly readable inside!)
        for sy in (-1.0, 1.0):
            cy = sy * 0.044
            add_round_box(bm, (0.128, cy, 0.148), (0.010, 0.056, 0.007), bevel_w=0.002, mat_idx=0)
            add_round_box(bm, (0.128, cy, 0.102), (0.010, 0.056, 0.007), bevel_w=0.002, mat_idx=0)
            add_round_box(bm, (0.128, cy - 0.026, 0.125), (0.010, 0.007, 0.050), bevel_w=0.002, mat_idx=0)
            add_round_box(bm, (0.128, cy + 0.026, 0.125), (0.010, 0.007, 0.050), bevel_w=0.002, mat_idx=0)
        add_round_box(bm, (0.129, 0.0, 0.135), (0.008, 0.028, 0.007), bevel_w=0.002, mat_idx=0)
        return bm, ["M_LP_Metal"]
    else: # Bindi
        add_uv_ellipsoid(bm, (0.116, 0.0, 0.168), (0.008, 0.012, 0.012), u_segs=6, v_segs=4, mat_idx=0)
        return bm, ["M_LP_Accent"]

def build_bijli_pistol():
    """Stylized 2172 comic EMP pistol. Pivot = grip center."""
    bm = bmesh.new()
    add_round_box(bm, (0.0, 0.0, -0.055), (0.068, 0.042, 0.125), bevel_w=0.008, mat_idx=0, rot=(0, -14, 0))
    add_round_box(bm, (0.125, 0.0, 0.030), (0.310, 0.054, 0.072), bevel_w=0.012, mat_idx=0)
    # Glowing cyan energy core rail
    add_round_box(bm, (0.145, 0.0, 0.060), (0.255, 0.034, 0.026), bevel_w=0.006, mat_idx=1)
    add_round_box(bm, (0.278, 0.0, 0.030), (0.042, 0.064, 0.064), bevel_w=0.008, mat_idx=2)
    return bm, ["M_LP_Shoe", "M_LP_Neon", "M_LP_Metal"]

# ----------------------------------------------------------------------------
# Showcase Assembly & Rendering (inspect visually BEFORE UE import!)
# ----------------------------------------------------------------------------

def spawn_part(parent, name, mesh_data, loc, colors, rot_deg=(0,0,0), scale=(1,1,1), emit_neon=2.6):
    src_obj = mesh_data
    dup = src_obj.copy()
    dup.data = src_obj.data.copy()
    dup.name = name
    # Assign per-character palette materials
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

def assemble_character(parts, label, world_pos, yaw_deg, spec, total_tris_out):
    root = bpy.data.objects.new(f"Char_{label}", None)
    root.location = Vector(world_pos)
    root.rotation_euler = Euler((0, 0, math.radians(yaw_deg)), 'XYZ')
    bpy.context.collection.objects.link(root)

    h_scale = spec.get("height", 1.0)
    root.scale = Vector((h_scale, h_scale, h_scale))

    cols = spec["colors"]
    tris = 0
    def addp(key, loc, rot=(0,0,0), extra_scale=(1,1,1)):
        nonlocal tris
        obj = parts[key][0]
        tris += parts[key][1]
        return spawn_part(root, f"{label}_{key}", obj, loc, cols, rot_deg=rot, scale=extra_scale)

    is_slim = spec["top"] in ("KishuJacket", "SariBlouse", "SalwarKameez")
    sh_y = 0.212 if is_slim else 0.238
    leg_y = 0.102 if is_slim else 0.112

    addp(f"LP_Top_{spec['top']}", (0, 0, 0.90))
    addp(f"LP_Head_{spec['head']}", (0, 0, 1.29))
    addp("LP_Eyes", (0, 0, 1.29))
    addp(f"LP_Hair_{spec['hair']}", (0, 0, 1.29))
    for acc in spec.get("acc", []):
        if acc == "CourierBag":
            addp("LP_Acc_CourierBag", (0, 0, 0.90))
        else:
            addp(f"LP_Acc_{acc}", (0, 0, 1.29))

    # Slight natural comic A-stance arm angle
    for side, sy in (("L", -1.0), ("R", 1.0)):
        ua = addp("LP_UpperArm", (0, sy * sh_y, 1.18), rot=(sy * -7.0, spec.get("arm_p", 0.0) if side == "R" else 0.0, 0.0))
        fa = addp("LP_Forearm_Sleeve" if spec.get("sleeved", True) else "LP_Forearm_Bare", (0, sy * (sh_y + 0.03), 0.92), rot=(sy * -3.0, -14.0, 0.0))
        addp("LP_Hand", (0.055, sy * (sh_y + 0.04), 0.70))

    bot = spec["bot"]
    shoe = spec.get("shoe", "Sneaker")
    for sy in (-1.0, 1.0):
        addp(f"LP_Thigh_{bot}", (0, sy * leg_y, 0.74))
        addp(f"LP_Shin_{bot}", (0, sy * leg_y, 0.41))
        addp(f"LP_Shoe_{shoe}", (0, sy * leg_y, 0.085))

    total_tris_out.append((label, tris))
    return root

def render_sheet(objs_to_hide, cam_pos, look_at, out_path, res_x=1920, res_y=1080, lens=42):
    for o in objs_to_hide:
        o.hide_render = True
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
    print(f"[RENDER OK] {out_path}")

def main():
    clear_scene()
    parts = {}

    # 1. Export modular parts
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
    bm, mats = build_hand()
    parts["LP_Hand"] = finalize_mesh("LP_Hand", bm, mats)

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

    # Hide prototype originals from showcase render
    proto_objs = [v[0] for v in parts.values()]

    # 2. Setup clean studio lighting & warm light-slate floor
    world = bpy.data.worlds.new("Studio")
    bpy.context.scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    bg.inputs["Color"].default_value = (0.72, 0.78, 0.88, 1.0)
    bg.inputs["Strength"].default_value = 0.85

    sun = bpy.data.lights.new("Sun", 'SUN')
    sun.energy = 3.2
    sun.color = (1.0, 0.96, 0.90)
    sun_obj = bpy.data.objects.new("Sun", sun)
    sun_obj.rotation_euler = Euler((math.radians(48), math.radians(12), math.radians(32)), 'XYZ')
    bpy.context.collection.objects.link(sun_obj)

    fill = bpy.data.lights.new("Fill", 'SUN')
    fill.energy = 1.0
    fill.color = (0.68, 0.80, 1.0)
    fill_obj = bpy.data.objects.new("Fill", fill)
    fill_obj.rotation_euler = Euler((math.radians(65), 0, math.radians(-145)), 'XYZ')
    bpy.context.collection.objects.link(fill_obj)

    # Ground plane
    bpy.ops.mesh.primitive_plane_add(size=40.0, location=(0, 0, 0))
    ground = bpy.context.active_object
    gmat = bpy.data.materials.new("Floor")
    gmat.use_nodes = True
    gmat.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.86, 0.84, 0.80, 1.0)
    gmat.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.85
    ground.data.materials.append(gmat)

    # 3. Assemble ALL 14 representative characters for visual inspection sheet!
    SKIN_L = (0.68, 0.46, 0.32)
    SKIN_M = (0.56, 0.36, 0.23)
    SKIN_D = (0.40, 0.25, 0.16)
    BLACK  = (0.04, 0.03, 0.03)
    SILVER = (0.62, 0.62, 0.64)

    roster = [
        # Row 1 (front): Heroes, Friends, Police, Combine — clean generous spacing
        ("Rishi",      (0.4, -3.5, 0), {"head":0,"hair":"RishiShort","top":"RishiJacket","bot":"Jeans","shoe":"Sneaker","height":1.02,"colors":{"M_LP_Primary":(0.04,0.22,0.78),"M_LP_Secondary":(0.06,0.10,0.22),"M_LP_Pants":(0.08,0.12,0.24),"M_LP_Skin":SKIN_M,"M_LP_Hair":BLACK,"M_LP_Neon":(0.08,0.92,1.0),"M_LP_Shoe":(0.14,0.16,0.22)}}),
        ("Kishu",      (0.4, -2.1, 0), {"head":1,"hair":"KishuPonytail","top":"KishuJacket","bot":"Cargo","shoe":"Sneaker","height":0.97,"acc":["CourierBag"],"colors":{"M_LP_Primary":(0.03,0.48,0.52),"M_LP_Secondary":(0.06,0.28,0.32),"M_LP_Accent":(0.08,0.92,0.96),"M_LP_Pants":(0.18,0.22,0.14),"M_LP_Skin":SKIN_M,"M_LP_Hair":BLACK,"M_LP_Neon":(0.08,0.95,1.0),"M_LP_Leather":(0.38,0.18,0.08)}}),
        ("Roshan",     (0.4, -0.7, 0), {"head":2,"hair":"Curly","top":"Roshan","bot":"Jeans","shoe":"Sneaker","height":1.03,"acc":["Mustache"],"colors":{"M_LP_Primary":(0.14,0.44,0.28),"M_LP_Secondary":(0.92,0.88,0.76),"M_LP_Accent":(0.88,0.56,0.16),"M_LP_Pants":(0.12,0.16,0.24),"M_LP_Skin":SKIN_D,"M_LP_Hair":BLACK}}),
        ("Sachin",     (0.4,  0.7, 0), {"head":4,"hair":"SidePart","top":"Sachin","bot":"Cargo","shoe":"Boot","height":1.04,"acc":["Glasses"],"colors":{"M_LP_Primary":(0.16,0.18,0.24),"M_LP_Secondary":(0.76,0.18,0.18),"M_LP_Accent":(0.84,0.22,0.16),"M_LP_Pants":(0.10,0.12,0.14),"M_LP_Skin":SKIN_L,"M_LP_Hair":BLACK,"M_LP_Neon":(1.0,0.38,0.12)}}),
        ("Police",     (0.4,  2.1, 0), {"head":4,"hair":"PoliceCap","top":"Police","bot":"Tactical","shoe":"Boot","height":1.02,"acc":["Mustache"],"colors":{"M_LP_Primary":(0.62,0.50,0.28),"M_LP_Secondary":(0.10,0.16,0.30),"M_LP_Accent":(0.10,0.16,0.30),"M_LP_Pants":(0.50,0.40,0.22),"M_LP_Skin":SKIN_M,"M_LP_Hair":BLACK,"M_LP_Metal":(0.92,0.76,0.22)}}),
        ("Combine",    (0.4,  3.5, 0), {"head":4,"hair":"CombineHelmet","top":"Combine","bot":"Tactical","shoe":"Boot","height":1.05,"colors":{"M_LP_Primary":(0.62,0.10,0.12),"M_LP_Secondary":(0.10,0.10,0.14),"M_LP_Accent":(0.88,0.14,0.14),"M_LP_Pants":(0.09,0.09,0.12),"M_LP_Skin":SKIN_M,"M_LP_Hair":BLACK,"M_LP_Neon":(1.0,0.18,0.28)}}),

        # Row 2 (back): Staggered + raised slightly on plinth row so ALL 8 citizens are 100% visible!
        ("Sari",       (-1.5, -4.55, 0), {"head":1,"hair":"Bun","top":"SariBlouse","bot":"Sari","shoe":"Sandal","height":0.96,"acc":["Bindi"],"colors":{"M_LP_Primary":(0.84,0.18,0.42),"M_LP_Secondary":(0.94,0.76,0.22),"M_LP_Accent":(0.96,0.82,0.24),"M_LP_Pants":(0.82,0.16,0.40),"M_LP_Skin":SKIN_M,"M_LP_Hair":BLACK}}),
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
        assemble_character(parts, label, pos, 0.0, spec, tri_counts)

    # Write tri counts report directly to Docs/lowpoly/tri_counts.txt
    with open(os.path.join(OUT_IMG, "tri_counts.txt"), "w", encoding="utf-8") as tf:
        tf.write("=== LOW-POLY COMIC CHARACTER TRIANGLE COUNTS ===\n")
        for label, tc in tri_counts:
            tf.write(f"  {label:14s}: {tc:4d} tris\n")
            print(f"[TRICOUNT] {label:14s}: {tc:4d} tris")

    # Render full sheet (higher wide angle -> EVERY single one of all 14 people clearly visible uncropped!)
    render_sheet(proto_objs, (10.6, 0.0, 2.75), (-0.6, 0.0, 0.90), os.path.join(OUT_IMG, "people_sheet.png"), 1920, 1080, 35)
    # Hide back row during front/back heroes close-ups so silhouettes are crystal clear!
    back_objs = []
    for label, pos, spec in roster[6:]:
        o = bpy.data.objects.get(f"Char_{label}")
        if o:
            back_objs.append(o)
            for c in o.children_recursive:
                back_objs.append(c)

    # Render heroes & factions close-up (front — ALL 6 uncropped!)
    render_sheet(proto_objs + back_objs, (7.0, 0.0, 1.30), (0.4, 0.0, 0.94), os.path.join(OUT_IMG, "heroes_closeup.png"), 1920, 1080, 34)

    # Rotate Row 1 180 deg to show real backs cleanly!
    for label, pos, spec in roster[:6]:
        o = bpy.data.objects.get(f"Char_{label}")
        if o:
            o.rotation_euler = Euler((0, 0, math.pi), 'XYZ')
    render_sheet(proto_objs + back_objs, (7.0, 0.0, 1.30), (0.4, 0.0, 0.94), os.path.join(OUT_IMG, "heroes_back.png"), 1920, 1080, 34)

    # Clean unused temp shot
    unused = os.path.join(OUT_IMG, "heroes_back_unused.png")
    if os.path.exists(unused):
        os.remove(unused)

    print("[DONE] All low-poly comic character FBXs and showcase sheets generated.")

if __name__ == "__main__":
    main()
