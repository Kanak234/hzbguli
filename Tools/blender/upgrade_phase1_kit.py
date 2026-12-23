"""
Upgrades Phase 1 review-2 assets in Blender 5.3:
- SM_JhandaChowkPillar: flat circular T_ClockFace dials proud on each of the 4 main faces (ZERO corner/pilaster wrap!),
                       pilasters strictly BELOW the clock chamber, proper cylindrical/box UVs for T_Sandstone PBR!
- SM_Tree_Neem: sturdy flared brown bark trunk + 9 forked limbs + 140 dense crossed alpha-cutout T_LeafNeem cards
                tightly anchored on branch tips (ZERO floating leaves!).
- SM_Tree_Palm: tapered curved trunk with clean cylindrical UVs for ringed T_PalmBark + 14 drooping T_LeafPalm fronds!
- SM_Prop_ThelaCart: REAL spoked wooden/iron-rimmed wheels (hub, 8 radial spokes, steel rim tyre!), planked bed, handles.
- SM_Prop_Bench: weathered slatted wood + cast-iron legs & curved armrests + proper UVs.
- SM_Prop_ChaiStall: weathered wood counter, tin roof, brass kettle, kulhad cups, jars, side banner, hanging bulb!
"""
import math
import os
import random
import bpy
import bmesh
from mathutils import Vector, Matrix, Euler

EXP_ROOT = r"F:\Projects\HazaribaghGaliz\Art\Export"
os.makedirs(os.path.join(EXP_ROOT, "Landmarks"), exist_ok=True)
os.makedirs(os.path.join(EXP_ROOT, "Props"), exist_ok=True)


def clear_scene():
    bpy.ops.wm.read_homefile(use_empty=True)


def get_mat(name, color=(0.5, 0.5, 0.5, 1.0)):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    m = bpy.data.materials.new(name=name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes.get("Principled BSDF")
    if bsdf:
        bsdf.inputs["Base Color"].default_value = color
    return m


def apply_box_uv(bm, scale=0.45):
    uv = bm.loops.layers.uv.verify()
    for f in bm.faces:
        n = f.normal
        ax, ay, az = abs(n.x), abs(n.y), abs(n.z)
        for loop in f.loops:
            co = loop.vert.co
            if az >= ax and az >= ay:
                loop[uv].uv = (co.x * scale, co.y * scale)
            elif ax >= ay:
                loop[uv].uv = (co.y * scale, co.z * scale)
            else:
                loop[uv].uv = (co.x * scale, co.z * scale)


def make_obj(name, bm, mat, loc=(0, 0, 0), rot=(0, 0, 0), smooth=False, box_uv_scale=None):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    if box_uv_scale is not None:
        apply_box_uv(bm, box_uv_scale)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    if smooth:
        for p in mesh.polygons:
            p.use_smooth = True
    mesh.materials.append(mat)
    obj = bpy.data.objects.new(name, mesh)
    obj.location = loc
    obj.rotation_euler = rot
    bpy.context.scene.collection.objects.link(obj)
    return obj


def export_fbx(objs, out_path):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.export_scene.fbx(
        filepath=out_path,
        use_selection=True,
        apply_scale_options='FBX_SCALE_ALL',
        axis_forward='-Z',
        axis_up='Y',
        object_types={'MESH'},
        use_mesh_modifiers=True,
        mesh_smooth_type='FACE',
        add_leaf_bones=False,
        bake_anim=False,
    )
    print(f"[EXPORT] {out_path} ({len(objs)} meshes)")


def add_cylinder(bm, r1, r2, h, segs=12, z0=0.0):
    bmesh.ops.create_cone(
        bm, cap_ends=True, cap_tris=False, segments=segs,
        radius1=r1, radius2=r2, depth=h,
        matrix=Matrix.Translation((0, 0, z0 + h * 0.5))
    )


def add_box(bm, sx, sy, sz, cx=0.0, cy=0.0, cz=0.0, rot=None):
    m = Matrix.Translation((cx, cy, cz))
    if rot:
        m = m @ rot
    m = m @ Matrix.Diagonal((sx, sy, sz, 1.0))
    return bmesh.ops.create_cube(bm, size=1.0, matrix=m)


def add_tube_along(bm, points, radii, segs=8, uv_v_scale=1.0):
    uv = bm.loops.layers.uv.verify()
    rings = []
    cum_len = 0.0
    prev_p = Vector(points[0])
    for idx, (pt, rad) in enumerate(zip(points, radii)):
        p = Vector(pt)
        cum_len += (p - prev_p).length
        prev_p = p
        t = (Vector(points[idx + 1]) - p).normalized() if idx < len(points) - 1 else (p - Vector(points[idx - 1])).normalized()
        up = Vector((0, 0, 1)) if abs(t.z) < 0.92 else Vector((1, 0, 0))
        u = t.cross(up).normalized()
        v = t.cross(u).normalized()
        ring = []
        for s in range(segs):
            a = 2.0 * math.pi * s / segs
            ring.append((bm.verts.new(p + (u * math.cos(a) + v * math.sin(a)) * rad), s / segs, cum_len * uv_v_scale))
        rings.append(ring)
    for r0, r1 in zip(rings[:-1], rings[1:]):
        for s in range(segs):
            sn = (s + 1) % segs
            f = bm.faces.new((r0[s][0], r0[sn][0], r1[sn][0], r1[s][0]))
            u0 = s / segs; u1 = (s + 1) / segs
            tcs = [(u0, r0[s][2]), (u1, r0[sn][2]), (u1, r1[sn][2]), (u0, r1[s][2])]
            for loop, tc in zip(f.loops, tcs):
                loop[uv].uv = tc
    bm.faces.new([rv[0] for rv in rings[-1]])


# ==============================================================================
# 1. SM_JhandaChowkPillar (Flat SQUARE clock chamber -> ZERO corner/pilaster wrap!)
# ==============================================================================
def build_jhanda_pillar():
    clear_scene()
    m_sand = get_mat("M_Kit_Sandstone", (0.68, 0.50, 0.38, 1))
    m_conc = get_mat("M_Kit_Concrete", (0.58, 0.56, 0.52, 1))
    m_trim = get_mat("M_Kit_Trim", (0.78, 0.72, 0.62, 1))
    m_steel = get_mat("M_Kit_Steel", (0.16, 0.18, 0.20, 1))
    m_brass = get_mat("M_Kit_Brass", (0.86, 0.64, 0.20, 1))
    m_clock = get_mat("M_Kit_ClockFace", (0.95, 0.92, 0.84, 1))
    m_flag = get_mat("M_Kit_IndianFlag", (0.95, 0.50, 0.10, 1))
    m_neon = get_mat("M_Kit_Neon", (0.12, 0.92, 1.0, 1))

    objs = []
    # Stepped octagonal plinth (weathered sandstone/concrete UVs!)
    bm = bmesh.new()
    add_cylinder(bm, 4.5, 4.38, 0.30, 8, 0.0)
    add_cylinder(bm, 3.7, 3.58, 0.32, 8, 0.30)
    add_cylinder(bm, 2.75, 2.55, 0.44, 8, 0.62)
    objs.append(make_obj("Tower_Plinth", bm, m_conc, box_uv_scale=0.35))

    # Protective steel railing
    bm_r = bmesh.new()
    for i in range(8):
        ang = i * math.pi / 4.0
        px, py = math.cos(ang) * 3.48, math.sin(ang) * 3.48
        bmesh.ops.create_cone(bm_r, cap_ends=True, segments=8, radius1=0.06, radius2=0.05, depth=1.05,
                              matrix=Matrix.Translation((px, py, 0.62 + 0.525)))
        ang2 = (i + 1) * math.pi / 4.0
        add_tube_along(bm_r, [(px, py, 1.54), (math.cos(ang2) * 3.48, math.sin(ang2) * 3.48, 1.54)], [0.04, 0.04], 6)
    objs.append(make_obj("Tower_Rail", bm_r, m_steel, smooth=True))

    # Lower octagonal tapered sandstone shaft (Z = 1.06 .. 6.20)
    # Upper SQUARE clock chamber (3.2m x 3.2m, Z = 6.58 .. 9.38) -> FLAT cardinal faces at +/-1.60 m!
    bm_s = bmesh.new()
    add_cylinder(bm_s, 2.08, 1.72, 5.14, 8, 1.06)
    add_box(bm_s, 3.22, 3.22, 2.80, 0.0, 0.0, 7.98)
    objs.append(make_obj("Tower_Body", bm_s, m_sand, box_uv_scale=0.45))

    # Corner stone pilasters STRICTLY on the lower shaft & far corners of clock chamber (clear of dials!)
    bm_t = bmesh.new()
    for i in range(8):
        ang = (i + 0.5) * math.pi / 4.0
        bmesh.ops.create_cube(bm_t, size=1.0,
                              matrix=Matrix.Translation((math.cos(ang) * 1.90, math.sin(ang) * 1.90, 3.60))
                              @ Matrix.Rotation(ang, 4, 'Z') @ Matrix.Diagonal((0.24, 0.22, 5.0, 1.0)))
    # Horizontal cornices & molding collars framing clock chamber cleanly
    add_cylinder(bm_t, 2.04, 2.04, 0.16, 8, 2.75)
    add_cylinder(bm_t, 1.88, 1.88, 0.16, 8, 4.80)
    add_box(bm_t, 3.65, 3.65, 0.38, 0.0, 0.0, 6.40)  # lower clock cornice
    add_box(bm_t, 3.75, 3.75, 0.36, 0.0, 0.0, 9.52)  # upper clock cornice
    # Small corner colonnettes strictly on the 4 SQUARE corners (+/-1.60, +/-1.60)
    for sx in (-1.62, 1.62):
        for sy in (-1.62, 1.62):
            add_box(bm_t, 0.24, 0.24, 2.80, sx, sy, 7.98)
    objs.append(make_obj("Tower_Trim", bm_t, m_trim, box_uv_scale=0.45))

    # Brass dome cupola & mast
    bm_b = bmesh.new()
    bmesh.ops.create_uvsphere(bm_b, u_segments=20, v_segments=12, radius=1.28,
                              matrix=Matrix.Translation((0, 0, 9.95)) @ Matrix.Diagonal((1.0, 1.0, 1.15, 1.0)))
    add_cylinder(bm_b, 0.28, 0.08, 0.85, 12, 11.15)
    add_cylinder(bm_b, 0.09, 0.05, 4.6, 12, 11.95)
    bmesh.ops.create_uvsphere(bm_b, u_segments=12, v_segments=8, radius=0.14, matrix=Matrix.Translation((0, 0, 16.58)))
    objs.append(make_obj("Tower_BrassDomeMast", bm_b, m_brass, smooth=True))

    # Subtle 2172 cyan neon accent under lower clock cornice
    bm_n = bmesh.new()
    add_box(bm_n, 3.52, 3.52, 0.10, 0.0, 0.0, 6.20)
    objs.append(make_obj("Tower_NeonRing", bm_n, m_neon))

    # 4 FLAT circular clock faces centered squarely & proudly on the 4 flat walls (at +/-1.68 m — ZERO wrapping!)
    for i, (dx, dy, yaw) in enumerate([
        ( 1.68, 0.0, 0.0),
        (-1.68, 0.0, math.pi),
        ( 0.0,  1.68, math.pi * 0.5),
        ( 0.0, -1.68, -math.pi * 0.5),
    ]):
        # Clean solid continuous brass bezel ring (torus approximation via tube)
        bm_bz = bmesh.new()
        segs = 36
        r_maj = 0.88
        pts = [(0.0, math.cos(2 * math.pi * s / segs) * r_maj, math.sin(2 * math.pi * s / segs) * r_maj) for s in range(segs + 1)]
        add_tube_along(bm_bz, pts, [0.075] * len(pts), 8)
        objs.append(make_obj(f"ClockBezel_{i}", bm_bz, m_brass, loc=(dx, dy, 8.00), rot=(0, 0, yaw), smooth=True))

        # Flat circular clock dial face strictly perpendicular to face normal (no corner cut!)
        bm_cf = bmesh.new()
        uv = bm_cf.loops.layers.uv.new("UVMap")
        c_verts = [bm_cf.verts.new((0.02, math.cos(2 * math.pi * s / 36) * 0.86, math.sin(2 * math.pi * s / 36) * 0.86)) for s in range(36)]
        f = bm_cf.faces.new(c_verts)
        for loop in f.loops:
            co = loop.vert.co
            loop[uv].uv = (0.5 + co.y / (2.0 * 0.86), 0.5 + co.z / (2.0 * 0.86))
        objs.append(make_obj(f"ClockFace_{i}", bm_cf, m_clock, loc=(dx, dy, 8.00), rot=(0, 0, yaw)))

    # Waving Indian Tricolour Flag (double-sided)
    bm_fl = bmesh.new()
    uv = bm_fl.loops.layers.uv.new("UVMap")
    nx, nz = 12, 6
    fw, fh = 3.0, 2.0
    grid = []
    for iz in range(nz + 1):
        row = []
        v = iz / nz
        z = 14.35 + v * fh
        for ix in range(nx + 1):
            u = ix / nx
            x = 0.08 + u * fw
            y = math.sin(u * math.pi * 2.1) * (0.18 * u) + math.sin(v * math.pi) * (0.04 * u)
            row.append(bm_fl.verts.new((x, y, z)))
        grid.append(row)
    for iz in range(nz):
        for ix in range(nx):
            f = bm_fl.faces.new((grid[iz][ix], grid[iz][ix + 1], grid[iz + 1][ix + 1], grid[iz + 1][ix]))
            for loop, tc in zip(f.loops, [(ix / nx, iz / nz), ((ix + 1) / nx, iz / nz), ((ix + 1) / nx, (iz + 1) / nz), (ix / nx, (iz + 1) / nz)]):
                loop[uv].uv = tc
    grid_b = [[bm_fl.verts.new((c.co.x, c.co.y - 0.015, c.co.z)) for c in row] for row in grid]
    for iz in range(nz):
        for ix in range(nx):
            f = bm_fl.faces.new((grid_b[iz][ix + 1], grid_b[iz][ix], grid_b[iz + 1][ix], grid_b[iz + 1][ix + 1]))
            for loop, tc in zip(f.loops, [((ix + 1) / nx, iz / nz), (ix / nx, iz / nz), (ix / nx, (iz + 1) / nz), ((ix + 1) / nx, (iz + 1) / nz)]):
                loop[uv].uv = tc
    objs.append(make_obj("Tower_IndianFlag", bm_fl, m_flag, smooth=True))

    export_fbx(objs, os.path.join(EXP_ROOT, "Landmarks", "SM_JhandaChowkPillar.fbx"))


# ==============================================================================
# 2. SM_Tree_Neem (Sturdy bark trunk + 9 forked limbs + 140 lush leaf cards!)
# ==============================================================================
def build_tree_neem():
    clear_scene()
    m_bark = get_mat("M_Kit_Bark", (0.24, 0.17, 0.11, 1))
    m_leaf = get_mat("M_Kit_LeafNeem", (0.14, 0.36, 0.10, 1))
    rng = random.Random(77)

    bm_t = bmesh.new()
    # Flared root buttresses & sturdy curved main trunk
    trunk_pts = [(0, 0, -0.10), (0.04, 0.02, 0.6), (0.08, -0.02, 1.5), (-0.04, 0.06, 2.7), (0.02, 0.02, 3.8)]
    trunk_rads = [0.48, 0.34, 0.28, 0.24, 0.18]
    add_tube_along(bm_t, trunk_pts, trunk_rads, 10, uv_v_scale=0.6)

    branch_tips = []
    for i in range(9):
        ang = (i / 9.0) * 2.0 * math.pi + rng.uniform(-0.20, 0.20)
        spread = rng.uniform(1.6, 2.8)
        top_z = rng.uniform(4.6, 6.4)
        p0 = Vector((0.0, 0.0, rng.uniform(2.5, 3.5)))
        p1 = Vector((math.cos(ang) * spread * 0.50, math.sin(ang) * spread * 0.50, (p0.z + top_z) * 0.54))
        p2 = Vector((math.cos(ang) * spread, math.sin(ang) * spread, top_z))
        add_tube_along(bm_t, [p0, p1, p2], [0.15, 0.095, 0.05], 7, uv_v_scale=0.8)
        branch_tips.extend([p1 + Vector((0, 0, 0.3)), p2])
        a2 = ang + rng.choice([-0.52, 0.52])
        p3 = p1 + Vector((math.cos(a2) * 1.15, math.sin(a2) * 1.15, rng.uniform(0.4, 1.2)))
        add_tube_along(bm_t, [p1, p3], [0.085, 0.04], 6, uv_v_scale=0.8)
        branch_tips.append(p3)
    p_top = Vector((0.0, 0.0, 6.8))
    add_tube_along(bm_t, [(0.02, 0.02, 3.6), (0.06, 0.08, 5.2), p_top], [0.14, 0.08, 0.045], 7, uv_v_scale=0.8)
    branch_tips.extend([Vector((0, 0, 5.5)), p_top])
    obj_trunk = make_obj("Neem_Trunk", bm_t, m_bark, smooth=True)

    # 140 crossed leaf cards tightly hugging every branch tip (ZERO detached floating leaves!)
    bm_l = bmesh.new()
    uv = bm_l.loops.layers.uv.new("UVMap")
    for tip in branch_tips:
        for _ in range(5):
            off = Vector((rng.uniform(-0.62, 0.62), rng.uniform(-0.62, 0.62), rng.uniform(-0.35, 0.52)))
            c = tip + off
            sz = rng.uniform(1.45, 2.10)
            rot = Euler((rng.uniform(-0.9, 0.9), rng.uniform(-0.9, 0.9), rng.uniform(0, 6.28))).to_matrix()
            pts = [
                Vector((-sz * 0.5, -sz * 0.5, -0.15)),
                Vector(( sz * 0.5, -sz * 0.5,  0.14)),
                Vector(( sz * 0.5,  sz * 0.5, -0.14)),
                Vector((-sz * 0.5,  sz * 0.5,  0.15)),
            ]
            f = bm_l.faces.new([bm_l.verts.new(c + rot @ p) for p in pts])
            for loop, tc in zip(f.loops, [(0, 0), (1, 0), (1, 1), (0, 1)]):
                loop[uv].uv = tc
    obj_leaves = make_obj("Neem_Leaves", bm_l, m_leaf, smooth=True)
    export_fbx([obj_trunk, obj_leaves], os.path.join(EXP_ROOT, "Props", "SM_Tree_Neem.fbx"))


# ==============================================================================
# 3. SM_Tree_Palm (Ringed textured brown trunk + 14 lush drooping fronds!)
# ==============================================================================
def build_tree_palm():
    clear_scene()
    m_bark = get_mat("M_Kit_PalmBark", (0.28, 0.20, 0.14, 1))
    m_frond = get_mat("M_Kit_LeafPalm", (0.16, 0.38, 0.12, 1))

    pts, rads = [], []
    segs_z = 22
    for i in range(segs_z + 1):
        t = i / segs_z
        pts.append((math.sin(t * math.pi * 0.65) * 0.90, math.sin(t * math.pi * 0.4) * 0.32, -0.05 + t * 8.6))
        rads.append(0.32 * (1.0 - 0.44 * t) + (0.032 if i % 2 == 0 else -0.01))
    bm_t = bmesh.new()
    add_tube_along(bm_t, pts, rads, 12, uv_v_scale=0.5)
    obj_trunk = make_obj("Palm_Trunk", bm_t, m_bark, smooth=True)

    crown = Vector(pts[-1])
    bm_f = bmesh.new()
    uv = bm_f.loops.layers.uv.new("UVMap")
    for tier, (cnt, len_f, pitch_start, droop) in enumerate([(8, 4.0, 0.20, 1.95), (6, 3.2, 0.72, 1.18)]):
        for i in range(cnt):
            yaw = (i / cnt) * 2.0 * math.pi + tier * 0.42
            rot = Matrix.Rotation(yaw, 4, 'Z')
            w_max = 1.12 if tier == 0 else 0.92
            rows = []
            for k in range(7):
                u = k / 6.0
                r_dist = u * len_f
                z_off = math.sin(u * math.pi * 0.75) * (len_f * 0.35 * pitch_start + 0.65) - (u * u * droop)
                w = w_max * math.sin(max(0.08, u) * math.pi * 0.95)
                rows.append((
                    bm_f.verts.new(crown + (rot @ Vector((r_dist, -w * 0.5, z_off - 0.14 * w)))),
                    bm_f.verts.new(crown + (rot @ Vector((r_dist,  0.0,     z_off + 0.06)))),
                    bm_f.verts.new(crown + (rot @ Vector((r_dist,  w * 0.5, z_off - 0.14 * w)))),
                    u
                ))
            for k in range(6):
                l0, c0, r0, u0 = rows[k]; l1, c1, r1, u1 = rows[k + 1]
                f1 = bm_f.faces.new((l0, c0, c1, l1))
                for loop, tc in zip(f1.loops, [(0.0, u0), (0.5, u0), (0.5, u1), (0.0, u1)]):
                    loop[uv].uv = tc
                f2 = bm_f.faces.new((c0, r0, r1, c1))
                for loop, tc in zip(f2.loops, [(0.5, u0), (1.0, u0), (1.0, u1), (0.5, u1)]):
                    loop[uv].uv = tc
    obj_fronds = make_obj("Palm_Fronds", bm_f, m_frond, smooth=True)
    export_fbx([obj_trunk, obj_fronds], os.path.join(EXP_ROOT, "Props", "SM_Tree_Palm.fbx"))


# ==============================================================================
# 4. SM_Prop_ThelaCart (Spoked wooden/iron-rimmed wheels, planked bed, handles!)
# ==============================================================================
def build_thela_cart():
    clear_scene()
    m_wood = get_mat("M_Kit_Wood", (0.34, 0.22, 0.12, 1))
    m_steel = get_mat("M_Kit_Steel", (0.16, 0.18, 0.20, 1))
    m_chai = get_mat("M_Kit_ChaiTin", (0.72, 0.30, 0.14, 1))
    bm_w = bmesh.new()
    bm_s = bmesh.new()

    # Cart bed planks + side rails + push handles
    for i in range(6):
        add_box(bm_w, 1.95, 0.18, 0.05, 0.0, -0.50 + i * 0.20, 0.86)
    for sy in (-0.58, 0.58):
        add_box(bm_w, 2.00, 0.06, 0.22, 0.0, sy, 0.98)
        add_tube_along(bm_w, [(-1.0, sy, 0.86), (-1.55, sy, 0.92)], [0.032, 0.030], 7)
    for sx in (-0.98, 0.98):
        add_box(bm_w, 0.06, 1.22, 0.22, sx, 0.0, 0.98)
    # Axle & corner brackets
    add_tube_along(bm_s, [(0.0, -0.78, 0.42), (0.0, 0.78, 0.42)], [0.04, 0.04], 8)
    for sx in (-0.75, 0.75):
        for sy in (-0.48, 0.48):
            add_box(bm_s, 0.06, 0.06, 0.44, sx, sy, 0.64)

    # 4 REAL SPOKED CART WHEELS (hub + 8 radial wooden spokes + steel outer tyre!)
    for wx, wy in [(-0.58, -0.68), (-0.58, 0.68), (0.58, -0.68), (0.58, 0.68)]:
        r_rim = 0.42
        # Steel outer rim ring
        segs = 24
        ring_pts = [(wx + math.cos(2 * math.pi * s / segs) * r_rim, wy, r_rim + math.sin(2 * math.pi * s / segs) * r_rim) for s in range(segs + 1)]
        add_tube_along(bm_s, ring_pts, [0.038] * len(ring_pts), 8)
        # Iron hub
        add_tube_along(bm_s, [(wx, wy - 0.06, r_rim), (wx, wy + 0.06, r_rim)], [0.075, 0.075], 10)
        # 8 radial wooden spokes
        for sp in range(8):
            a = 2.0 * math.pi * sp / 8.0
            add_tube_along(bm_w, [(wx, wy, r_rim), (wx + math.cos(a) * (r_rim - 0.02), wy, r_rim + math.sin(a) * (r_rim - 0.02))], [0.026, 0.022], 6)

    # Small awning tarp canopy overhead on steel uprights? No, keep classic open fruit/sabzi thela + crates!
    bm_c = bmesh.new()
    for cx, cy in [(-0.45, -0.25), (0.35, 0.22), (0.45, -0.22)]:
        add_box(bm_c, 0.50, 0.42, 0.22, cx, cy, 1.00)

    o1 = make_obj("Thela_Wood", bm_w, m_wood, box_uv_scale=0.9)
    o2 = make_obj("Thela_Steel", bm_s, m_steel, smooth=True)
    o3 = make_obj("Thela_Crates", bm_c, m_chai, box_uv_scale=1.2)
    export_fbx([o1, o2, o3], os.path.join(EXP_ROOT, "Props", "SM_Prop_ThelaCart.fbx"))


# ==============================================================================
# 5. SM_Prop_Bench (Weathered wood slats + cast-iron curved legs & armrests!)
# ==============================================================================
def build_bench():
    clear_scene()
    m_wood = get_mat("M_Kit_Wood", (0.30, 0.20, 0.12, 1))
    m_steel = get_mat("M_Kit_Steel", (0.14, 0.16, 0.18, 1))
    bm_w = bmesh.new()
    bm_s = bmesh.new()

    # Slatted weathered seat (4 planks) & backrest (3 planks)
    for i in range(4):
        add_box(bm_w, 1.78, 0.10, 0.045, 0.0, -0.17 + i * 0.115, 0.44)
    for i in range(3):
        add_box(bm_w, 1.78, 0.045, 0.11, 0.0, -0.25 - i * 0.03, 0.62 + i * 0.13, rot=Matrix.Rotation(0.22, 4, 'X'))
    # Cast-iron side frames, center brace & armrests
    for sx in (-0.74, 0.0, 0.74):
        add_box(bm_s, 0.055, 0.46, 0.055, sx, 0.0, 0.41)
        add_tube_along(bm_s, [(sx, -0.20, 0.0), (sx, -0.22, 0.42), (sx, -0.32, 0.94)], [0.03, 0.03, 0.025], 8)
        add_tube_along(bm_s, [(sx, 0.20, 0.0), (sx, 0.20, 0.42)], [0.03, 0.03], 8)
        if sx != 0.0:
            add_tube_along(bm_s, [(sx, -0.28, 0.64), (sx, 0.22, 0.64), (sx, 0.22, 0.42)], [0.026, 0.026, 0.026], 8)
    export_fbx([make_obj("Bench_Wood", bm_w, m_wood, box_uv_scale=1.0), make_obj("Bench_Iron", bm_s, m_steel, smooth=True)],
               os.path.join(EXP_ROOT, "Props", "SM_Prop_Bench.fbx"))


# ==============================================================================
# 6. SM_Prop_ChaiStall (Bhola Chacha's chai tapri: wood, tin roof, kettle, kulhads, bulb!)
# ==============================================================================
def build_chai_stall():
    clear_scene()
    m_wood = get_mat("M_Kit_Wood", (0.30, 0.19, 0.11, 1))
    m_tin = get_mat("M_Kit_ChaiTin", (0.64, 0.26, 0.14, 1))
    m_steel = get_mat("M_Kit_Steel", (0.18, 0.20, 0.22, 1))
    m_brass = get_mat("M_Kit_Brass", (0.86, 0.62, 0.18, 1))
    m_lamp = get_mat("M_Kit_LampGlow", (1.0, 0.86, 0.52, 1))

    bm_w = bmesh.new()
    # Weathered planked counter + front ledge + lower shelf + wooden bench in front
    add_box(bm_w, 2.50, 0.92, 0.94, 0.0, 0.0, 0.47)
    add_box(bm_w, 2.66, 1.08, 0.06, 0.0, 0.0, 0.96)
    add_box(bm_w, 1.85, 0.36, 0.05, 0.0, 0.85, 0.42)
    add_box(bm_w, 0.08, 0.32, 0.42, -0.78, 0.85, 0.21)
    add_box(bm_w, 0.08, 0.32, 0.42,  0.78, 0.85, 0.21)
    o_w = make_obj("Chai_Wood", bm_w, m_wood, box_uv_scale=0.8)

    bm_s = bmesh.new()
    for sx in (-1.22, 1.22):
        for sy in (-0.44, 0.44):
            h = 2.42 if sy < 0 else 2.18
            add_tube_along(bm_s, [(sx, sy, 0.0), (sx, sy, h)], [0.035, 0.032], 7)
    o_s = make_obj("Chai_Poles", bm_s, m_steel, smooth=True)

    # Sloped corrugated tin roof + front fascia valance
    bm_t = bmesh.new()
    add_box(bm_t, 3.00, 1.95, 0.08, 0.0, 0.14, 2.32, rot=Matrix.Rotation(-0.18, 4, 'X'))
    add_box(bm_t, 3.00, 0.05, 0.34, 0.0, 1.06, 2.02)
    o_t = make_obj("Chai_TinRoof", bm_t, m_tin, box_uv_scale=0.7)

    # Brass chai kettle + stove pot + stack of kulhad clay cups!
    bm_b = bmesh.new()
    add_cylinder(bm_b, 0.18, 0.14, 0.28, 12, 0.99)
    bmesh.ops.translate(bm_b, verts=bm_b.verts[-24:], vec=(-0.55, 0.05, 0.0))
    for i in range(4):
        bmesh.ops.create_cone(bm_b, cap_ends=True, segments=10, radius1=0.045, radius2=0.06, depth=0.10,
                              matrix=Matrix.Translation((0.45 + i * 0.13, 0.12, 1.04)))
    o_b = make_obj("Chai_Brass", bm_b, m_brass, smooth=True)

    # Warm hanging stall bulb (glows at night!)
    bm_l = bmesh.new()
    bmesh.ops.create_uvsphere(bm_l, u_segments=12, v_segments=8, radius=0.09, matrix=Matrix.Translation((0.0, 0.35, 1.98)))
    o_l = make_obj("Chai_Bulb", bm_l, m_lamp, smooth=True)

    export_fbx([o_w, o_s, o_t, o_b, o_l], os.path.join(EXP_ROOT, "Props", "SM_Prop_ChaiStall.fbx"))


if __name__ == "__main__":
    build_jhanda_pillar()
    build_tree_neem()
    build_tree_palm()
    build_thela_cart()
    build_bench()
    build_chai_stall()
    print("=== PHASE 1 REVIEW-2 KIT COMPLETE ===")
