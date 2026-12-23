"""
Hero Auto-Rickshaw v2.0 Upgrade & PBR Texture Baker (Bhaukal e-Auto JH 02 BZ 2172).
Why: Upgrades the approved base shape and exact 6-bone rig with weathered PBR paint/canvas/vinyl
     textures, smooth reflector headlights, single rubber windscreen seal, sagging rexine canopy
     with rolled side curtains, continuous yellow stripe, exhaust, mud flaps, horn, marigold
     garland, hanging tassels, Devanagari "Horn Please" rear panel, holographic fare display,
     and roof LiDAR sensor. Exports glTF 2.0 + 5 quality-gate renders.
Run: blender --background --python Tools/blender/upgrade_auto_rickshaw_v2.py
"""

import bpy
import bmesh
import math
import os
import numpy as np
from mathutils import Vector, Matrix

TEX_DIR = r"F:\Projects\HazaribaghGaliz\Art\Export\Textures\Auto"
OUT_SRC_BLEND = r"F:\Projects\HazaribaghGaliz\Art\Blender\SK_AutoRickshaw_v2_Source.blend"
OUT_BLEND = r"F:\Projects\HazaribaghGaliz\Art\Blender\SK_AutoRickshaw.blend"
OUT_GLTF = r"F:\Projects\HazaribaghGaliz\Art\Export\Vehicles\SK_AutoRickshaw.gltf"
RENDER_DIR = r"F:\Projects\HazaribaghGaliz\Docs\v2_assets"
for d in (TEX_DIR, RENDER_DIR, os.path.dirname(OUT_BLEND), os.path.dirname(OUT_GLTF)):
    os.makedirs(d, exist_ok=True)


# ============================================================
# A. PROCEDURAL REAL PBR TEXTURE GENERATION (numpy -> PNG)
# ============================================================
def fbm_noise(h, w, seed=42, octaves=5, base_freq=4):
    rng = np.random.default_rng(seed)
    acc = np.zeros((h, w), dtype=np.float32)
    amp = 0.5
    norm = 0.0
    for o in range(octaves):
        fh = max(2, base_freq * (2 ** o))
        fw = max(2, base_freq * (2 ** o))
        grid = rng.random((fh, fw), dtype=np.float32)
        # Bilinear upscale tileably
        y = (np.arange(h, dtype=np.float32) / h) * fh
        x = (np.arange(w, dtype=np.float32) / w) * fw
        y0 = np.floor(y).astype(np.int32) % fh
        x0 = np.floor(x).astype(np.int32) % fw
        y1 = (y0 + 1) % fh
        x1 = (x0 + 1) % fw
        wy = (y - np.floor(y))[:, None]
        wx = (x - np.floor(x))[None, :]
        top = grid[y0[:, None], x0[None, :]] * (1 - wx) + grid[y0[:, None], x1[None, :]] * wx
        bot = grid[y1[:, None], x0[None, :]] * (1 - wx) + grid[y1[:, None], x1[None, :]] * wx
        acc += (top * (1 - wy) + bot * wy) * amp
        norm += amp
        amp *= 0.5
    return acc / max(norm, 1e-6)


def save_np_png(arr_rgb_or_gray, path, is_srgb=True):
    """arr shape (H, W) or (H, W, 3), float [0..1] -> PNG via Blender image API."""
    if arr_rgb_or_gray.ndim == 2:
        h, w = arr_rgb_or_gray.shape
        rgba = np.ones((h, w, 4), dtype=np.float32)
        rgba[:, :, 0] = arr_rgb_or_gray
        rgba[:, :, 1] = arr_rgb_or_gray
        rgba[:, :, 2] = arr_rgb_or_gray
    else:
        h, w, _ = arr_rgb_or_gray.shape
        rgba = np.ones((h, w, 4), dtype=np.float32)
        rgba[:, :, :3] = arr_rgb_or_gray
    rgba = np.clip(rgba, 0.0, 1.0)
    img = bpy.data.images.new(os.path.basename(path), width=w, height=h, alpha=False)
    img.colorspace_settings.name = 'sRGB' if is_srgb else 'Non-Color'
    img.pixels.foreach_set(rgba.ravel())
    img.filepath_raw = path
    img.file_format = 'PNG'
    img.save()
    bpy.data.images.remove(img)


def height_to_normal(ht, strength=2.5):
    """Convert [0..1] heightfield (H, W) into tangent-space DirectX/OpenGL normal RGB [0..1]."""
    dx = (np.roll(ht, -1, axis=1) - np.roll(ht, 1, axis=1)) * strength
    dy = (np.roll(ht, -1, axis=0) - np.roll(ht, 1, axis=0)) * strength
    nx = -dx
    ny = dy
    nz = np.ones_like(ht)
    inv = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz + 1e-8)
    n = np.stack([nx * inv * 0.5 + 0.5, ny * inv * 0.5 + 0.5, nz * inv * 0.5 + 0.5], axis=-1)
    return n


def generate_auto_pbr_maps():
    S = 1024
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32) / S  # yy=0 bottom .. 1 top

    # 1. Weathered Auto Green Paint (faded, lower dust splash, scratches, tiny rust chips, grime)
    n_macro = fbm_noise(S, S, seed=101, octaves=5, base_freq=4)
    n_micro = fbm_noise(S, S, seed=202, octaves=4, base_freq=18)
    # Horizontal fine brush/road scratches
    rng = np.random.default_rng(303)
    scratch = np.zeros((S, S), dtype=np.float32)
    for _ in range(95):
        sy = int(rng.integers(0, S))
        sx = int(rng.integers(0, S))
        ln = int(rng.integers(30, 190))
        val = float(rng.uniform(0.35, 0.9))
        for k in range(ln):
            scratch[sy % S, (sx + k) % S] = max(scratch[sy % S, (sx + k) % S], val * (1 - k / ln))
    # Lower half dusty Jharkhand ochre gradient
    dust_mask = np.clip((0.52 - yy) * 2.2 + (n_macro - 0.45) * 0.65, 0.0, 1.0) ** 1.4
    # Edge chips & rust spots near bottom & top edges
    edge_zone = np.clip(np.maximum(0.08 - yy, yy - 0.92) * 12.0, 0.0, 1.0)
    rust_mask = np.clip(((n_micro > 0.66).astype(np.float32) * (n_macro * 0.9 + 0.3) * edge_zone * 1.6) + (n_micro > 0.77) * (n_macro > 0.58) * 0.45, 0.0, 1.0)
    # Base faded auto green with sun-bleach variation
    base_g = np.zeros((S, S, 3), dtype=np.float32)
    base_g[:, :, 0] = 0.055 + 0.045 * n_macro
    base_g[:, :, 1] = 0.300 + 0.085 * n_macro
    base_g[:, :, 2] = 0.135 + 0.035 * n_macro
    # Mix grime darkening
    grime = np.clip((0.36 - n_macro) * 1.8, 0.0, 0.35)
    base_g *= (1.0 - grime[:, :, None])
    # Mix warm road dust on lower half
    dust_col = np.array([0.46, 0.36, 0.24], dtype=np.float32)
    base_g = base_g * (1 - 0.68 * dust_mask[:, :, None]) + dust_col * (0.68 * dust_mask[:, :, None])
    # Mix scratches (grey metal primer)
    prim_col = np.array([0.48, 0.50, 0.50], dtype=np.float32)
    base_g = base_g * (1 - 0.65 * scratch[:, :, None]) + prim_col * (0.65 * scratch[:, :, None])
    # Mix rust chips
    rust_col = np.array([0.36, 0.14, 0.06], dtype=np.float32)
    base_g = base_g * (1 - rust_mask[:, :, None]) + rust_col * rust_mask[:, :, None]
    rough_g = np.clip(0.30 + 0.20 * n_macro + 0.42 * dust_mask + 0.35 * rust_mask - 0.12 * scratch, 0.18, 0.94)
    metal_g = np.clip(0.32 - 0.28 * dust_mask - 0.26 * rust_mask + 0.45 * scratch, 0.0, 0.85)
    norm_g = height_to_normal(0.5 + 0.08 * n_micro - 0.25 * scratch - 0.35 * rust_mask, strength=3.0)
    save_np_png(base_g, os.path.join(TEX_DIR, "T_Auto_Green_BC.png"), True)
    save_np_png(rough_g, os.path.join(TEX_DIR, "T_Auto_Green_R.png"), False)
    save_np_png(metal_g, os.path.join(TEX_DIR, "T_Auto_Green_M.png"), False)
    save_np_png(norm_g, os.path.join(TEX_DIR, "T_Auto_Green_N.png"), False)

    # 2. Weathered Auto Yellow Paint
    base_y = np.zeros((S, S, 3), dtype=np.float32)
    base_y[:, :, 0] = 0.86 + 0.09 * n_macro
    base_y[:, :, 1] = 0.61 + 0.09 * n_macro
    base_y[:, :, 2] = 0.05 + 0.04 * n_macro
    base_y *= (1.0 - 0.75 * grime[:, :, None])
    base_y = base_y * (1 - 0.48 * dust_mask[:, :, None]) + dust_col * (0.48 * dust_mask[:, :, None])
    base_y = base_y * (1 - 0.50 * scratch[:, :, None]) + prim_col * (0.50 * scratch[:, :, None])
    base_y = base_y * (1 - 0.85 * rust_mask[:, :, None]) + rust_col * (0.85 * rust_mask[:, :, None])
    rough_y = np.clip(0.34 + 0.20 * n_macro + 0.36 * dust_mask + 0.35 * rust_mask, 0.22, 0.94)
    save_np_png(base_y, os.path.join(TEX_DIR, "T_Auto_Yellow_BC.png"), True)
    save_np_png(rough_y, os.path.join(TEX_DIR, "T_Auto_Yellow_R.png"), False)
    save_np_png(norm_g, os.path.join(TEX_DIR, "T_Auto_Yellow_N.png"), False)

    # 3. Stretched Yellow Rexine / Canvas Canopy (woven grain + double stitch seams + weathering)
    n_c = fbm_noise(S, S, seed=404, octaves=5, base_freq=6)
    weave = 0.5 + 0.25 * np.sin(xx * S * 1.45) + 0.25 * np.sin(yy * S * 1.45)
    # Transverse panel seams + dashed stitching
    seam = ((np.abs((xx * 3.0) % 1.0 - 0.5) < 0.012) | (np.abs((yy * 2.0) % 1.0 - 0.5) < 0.010)).astype(np.float32)
    stitch = (((np.abs((xx * 3.0) % 1.0 - 0.48) < 0.004) | (np.abs((xx * 3.0) % 1.0 - 0.52) < 0.004)) & (np.sin(yy * S * 0.65) > 0.2)).astype(np.float32)
    base_c = np.zeros((S, S, 3), dtype=np.float32)
    base_c[:, :, 0] = 0.80 + 0.12 * n_c - 0.10 * weave * 0.4
    base_c[:, :, 1] = 0.56 + 0.10 * n_c - 0.08 * weave * 0.4
    base_c[:, :, 2] = 0.08 + 0.04 * n_c
    # Darker dirt along seams & canopy sag folds
    base_c *= (1.0 - 0.28 * seam[:, :, None])
    base_c = base_c * (1 - 0.70 * stitch[:, :, None]) + np.array([0.24, 0.16, 0.05]) * (0.70 * stitch[:, :, None])
    rough_c = np.clip(0.70 + 0.18 * n_c + 0.10 * weave, 0.58, 0.96)
    norm_c = height_to_normal(0.5 + 0.14 * weave + 0.08 * n_c - 0.22 * seam + 0.15 * stitch, strength=3.6)
    save_np_png(base_c, os.path.join(TEX_DIR, "T_Auto_Canvas_BC.png"), True)
    save_np_png(rough_c, os.path.join(TEX_DIR, "T_Auto_Canvas_R.png"), False)
    save_np_png(norm_c, os.path.join(TEX_DIR, "T_Auto_Canvas_N.png"), False)

    # 4. Tufted Brown Vinyl Seat (tuck-and-roll pleat ribs + stitching + subtle creases)
    S2 = 512
    y2, x2 = np.mgrid[0:S2, 0:S2].astype(np.float32) / S2
    ns = fbm_noise(S2, S2, seed=505, octaves=4, base_freq=8)
    pleat = np.abs(np.sin(x2 * math.pi * 10.0)) ** 0.55
    groove = (1.0 - pleat) ** 2.4
    s_col = np.zeros((S2, S2, 3), dtype=np.float32)
    s_col[:, :, 0] = (0.20 + 0.06 * ns) * (0.62 + 0.42 * pleat)
    s_col[:, :, 1] = (0.10 + 0.03 * ns) * (0.62 + 0.42 * pleat)
    s_col[:, :, 2] = (0.06 + 0.02 * ns) * (0.62 + 0.42 * pleat)
    s_norm = height_to_normal(0.35 + 0.55 * pleat + 0.08 * ns - 0.15 * groove, strength=4.5)
    save_np_png(s_col, os.path.join(TEX_DIR, "T_Auto_Seat_BC.png"), True)
    save_np_png(s_norm, os.path.join(TEX_DIR, "T_Auto_Seat_N.png"), False)
    print("Generated all real Auto-Rickshaw PBR textures in", TEX_DIR)


# ============================================================
# B. MATERIAL SETUP (Image Texture PBR nodes — clean glTF export!)
# ============================================================
def load_img(path, colorspace='sRGB'):
    img = bpy.data.images.load(path, check_existing=True)
    img.colorspace_settings.name = colorspace
    return img


def make_pbr_tex_mat(name, bc_path=None, rough_path=None, metal_path=None, norm_path=None,
                     base_col=(0.5, 0.5, 0.5), metallic=0.0, roughness=0.5,
                     em_path=None, em_col=None, em_str=0.0, alpha=1.0, uv_scale=1.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = (*base_col, 1.0)
    bsdf.inputs["Metallic"].default_value = metallic
    bsdf.inputs["Roughness"].default_value = roughness
    if alpha < 1.0:
        bsdf.inputs["Alpha"].default_value = alpha
        m.blend_method = 'BLEND' if hasattr(m, 'blend_method') else 'HASHED'

    mapping = None
    if uv_scale != 1.0:
        tc = nt.nodes.new("ShaderNodeTexCoord")
        mp = nt.nodes.new("ShaderNodeMapping")
        mp.inputs["Scale"].default_value = (uv_scale, uv_scale, 1.0)
        nt.links.new(tc.outputs["UV"], mp.inputs["Vector"])
        mapping = mp.outputs["Vector"]

    def hook(tex_path, inp_name, is_srgb):
        tex = nt.nodes.new("ShaderNodeTexImage")
        tex.image = load_img(tex_path, 'sRGB' if is_srgb else 'Non-Color')
        if mapping:
            nt.links.new(mapping, tex.inputs["Vector"])
        nt.links.new(tex.outputs["Color"], bsdf.inputs[inp_name])

    if bc_path:
        hook(bc_path, "Base Color", True)
    if rough_path:
        hook(rough_path, "Roughness", False)
    if metal_path:
        hook(metal_path, "Metallic", False)
    if norm_path:
        tex = nt.nodes.new("ShaderNodeTexImage")
        tex.image = load_img(norm_path, 'Non-Color')
        if mapping:
            nt.links.new(mapping, tex.inputs["Vector"])
        nm = nt.nodes.new("ShaderNodeNormalMap")
        nm.inputs["Strength"].default_value = 0.85
        nt.links.new(tex.outputs["Color"], nm.inputs["Color"])
        nt.links.new(nm.outputs["Normal"], bsdf.inputs["Normal"])
    if em_path:
        tex = nt.nodes.new("ShaderNodeTexImage")
        tex.image = load_img(em_path, 'sRGB')
        nt.links.new(tex.outputs["Color"], bsdf.inputs["Emission Color"])
        bsdf.inputs["Emission Strength"].default_value = em_str
    elif em_col is not None and em_str > 0:
        bsdf.inputs["Emission Color"].default_value = (*em_col, 1.0)
        bsdf.inputs["Emission Strength"].default_value = em_str
    return m


# ============================================================
# C. GEOMETRY HELPERS
# ============================================================
def apply_box_uv(obj, scale=0.65):
    mesh = obj.data
    if not mesh.uv_layers:
        mesh.uv_layers.new(name="UVMap")
    uv = mesh.uv_layers.active
    for poly in mesh.polygons:
        n = poly.normal
        ax, ay, az = abs(n.x), abs(n.y), abs(n.z)
        for li in poly.loop_indices:
            v = mesh.vertices[mesh.loops[li].vertex_index].co
            if az >= ax and az >= ay:
                uv.data[li].uv = (v.x * scale, v.y * scale)
            elif ax >= ay:
                uv.data[li].uv = (v.y * scale, v.z * scale)
            else:
                uv.data[li].uv = (v.x * scale, v.z * scale)


def make_obj(name, bm, mat, smooth=True, bevel_w=0.0, bevel_seg=2, uv_scale=0.65, auto_uv=True, col=None):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    obj.data.materials.append(mat)
    (col or bpy.context.scene.collection).objects.link(obj)
    if smooth:
        for p in mesh.polygons:
            p.use_smooth = True
    if bevel_w > 0:
        mod = obj.modifiers.new("Bevel", 'BEVEL')
        mod.width = bevel_w
        mod.segments = bevel_seg
        mod.limit_method = 'ANGLE'
        mod.angle_limit = math.radians(32)
    if auto_uv:
        apply_box_uv(obj, scale=uv_scale)
    return obj


def add_box(bm, cx, cy, cz, sx, sy, sz, rx=0, ry=0, rz=0):
    m = (Matrix.Translation((cx, cy, cz))
         @ Matrix.Rotation(math.radians(rz), 4, 'Z')
         @ Matrix.Rotation(math.radians(ry), 4, 'Y')
         @ Matrix.Rotation(math.radians(rx), 4, 'X')
         @ Matrix.Diagonal((sx, sy, sz, 1.0)))
    bmesh.ops.create_cube(bm, size=1.0, matrix=m)


def add_tube(bm, p0, p1, r1, r2=None, segs=14):
    if r2 is None:
        r2 = r1
    a, b = Vector(p0), Vector(p1)
    d = b - a
    if d.length < 1e-5:
        return
    mid = (a + b) * 0.5
    q = d.to_track_quat('Z', 'Y').to_matrix().to_4x4()
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=segs, radius1=r1, radius2=r2, depth=d.length, matrix=Matrix.Translation(mid) @ q)


add_cyl = add_tube


def add_swept_tube(bm, points, radius, segs=12, closed=False):
    """Smooth continuous swept tube along polyline — ZERO segmented seams!"""
    rings = []
    n = len(points)
    for i, p in enumerate(points):
        p = Vector(p)
        if i == 0:
            t = (Vector(points[1]) - p).normalized()
        elif i == n - 1:
            t = (p - Vector(points[-2])).normalized()
        else:
            t = (Vector(points[i + 1]) - Vector(points[i - 1])).normalized()
        up = Vector((0, 0, 1)) if abs(t.z) < 0.9 else Vector((1, 0, 0))
        u = t.cross(up).normalized()
        v = t.cross(u).normalized()
        ring = []
        for k in range(segs):
            ang = 2 * math.pi * k / segs
            ring.append(bm.verts.new(p + (u * math.cos(ang) + v * math.sin(ang)) * radius))
        rings.append(ring)
    count = n if closed else n - 1
    for i in range(count):
        r0 = rings[i]
        r1 = rings[(i + 1) % n]
        for k in range(segs):
            k2 = (k + 1) % segs
            bm.faces.new((r0[k], r0[k2], r1[k2], r1[k]))
    if not closed:
        bm.faces.new(list(reversed(rings[0])))
        bm.faces.new(rings[-1])


def make_uv_plane_obj(name, corners, mat, col):
    """corners = [BL, BR, TR, TL] mapped cleanly to UVs (0,0),(1,0),(1,1),(0,1) without UV rotation!"""
    bm = bmesh.new()
    vs = [bm.verts.new(c) for c in corners]
    bm.faces.new(vs)
    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm.to_mesh(mesh)
    bm.free()
    uv = mesh.uv_layers.new(name="UVMap")
    uv_map = [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)]
    for poly in mesh.polygons:
        for li in poly.loop_indices:
            vi = mesh.loops[li].vertex_index
            uv.data[li].uv = uv_map[vi]
    obj = bpy.data.objects.new(name, mesh)
    obj.data.materials.append(mat)
    col.objects.link(obj)
    return obj


# ============================================================
# D. BUILD HERO AUTO-RICKSHAW v2.0
# ============================================================
def build_auto_v2():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = 'METRIC'
    scene.unit_settings.scale_length = 1.0
    col = bpy.data.collections.new("AutoRickshaw")
    scene.collection.children.link(col)

    generate_auto_pbr_maps()

    # Materials
    m_green = make_pbr_tex_mat(
        "M_Auto_Green",
        bc_path=os.path.join(TEX_DIR, "T_Auto_Green_BC.png"),
        rough_path=os.path.join(TEX_DIR, "T_Auto_Green_R.png"),
        metal_path=os.path.join(TEX_DIR, "T_Auto_Green_M.png"),
        norm_path=os.path.join(TEX_DIR, "T_Auto_Green_N.png"),
    )
    m_yellow = make_pbr_tex_mat(
        "M_Auto_Yellow",
        bc_path=os.path.join(TEX_DIR, "T_Auto_Yellow_BC.png"),
        rough_path=os.path.join(TEX_DIR, "T_Auto_Yellow_R.png"),
        norm_path=os.path.join(TEX_DIR, "T_Auto_Yellow_N.png"),
        metallic=0.14,
    )
    m_canvas = make_pbr_tex_mat(
        "M_Auto_Canopy",
        bc_path=os.path.join(TEX_DIR, "T_Auto_Canvas_BC.png"),
        rough_path=os.path.join(TEX_DIR, "T_Auto_Canvas_R.png"),
        norm_path=os.path.join(TEX_DIR, "T_Auto_Canvas_N.png"),
        uv_scale=1.2,
    )
    m_curtain = make_pbr_tex_mat("M_Auto_Curtain", base_col=(0.14, 0.14, 0.16), roughness=0.78)
    m_seat = make_pbr_tex_mat(
        "M_Auto_SeatVinyl",
        bc_path=os.path.join(TEX_DIR, "T_Auto_Seat_BC.png"),
        norm_path=os.path.join(TEX_DIR, "T_Auto_Seat_N.png"),
        roughness=0.52, uv_scale=1.4,
    )
    m_black = make_pbr_tex_mat("M_Auto_ChassisDark", base_col=(0.045, 0.045, 0.05), metallic=0.45, roughness=0.48)
    m_rubber = make_pbr_tex_mat("M_Auto_Rubber", base_col=(0.032, 0.032, 0.036), roughness=0.84)
    m_chrome = make_pbr_tex_mat("M_Auto_Chrome", base_col=(0.82, 0.84, 0.86), metallic=0.96, roughness=0.13)
    m_brass = make_pbr_tex_mat("M_Auto_Brass", base_col=(0.86, 0.64, 0.18), metallic=0.92, roughness=0.22)
    m_glass = make_pbr_tex_mat("M_Auto_Glass", base_col=(0.56, 0.78, 0.86), metallic=0.05, roughness=0.05, alpha=0.30)
    m_lens = make_pbr_tex_mat("M_Auto_HeadlampLens", base_col=(0.95, 0.96, 0.92), metallic=0.1, roughness=0.08,
                              em_col=(1.0, 0.93, 0.74), em_str=3.5, alpha=0.82)
    m_ind = make_pbr_tex_mat("M_Auto_Indicator", base_col=(0.92, 0.42, 0.02), roughness=0.18, em_col=(1.0, 0.50, 0.05), em_str=2.6)
    m_tail = make_pbr_tex_mat("M_Auto_Taillamp", base_col=(0.76, 0.04, 0.03), roughness=0.20, em_col=(1.0, 0.06, 0.04), em_str=3.8)
    m_neon = make_pbr_tex_mat("M_Auto_NeonCyan", base_col=(0.10, 0.92, 1.0), roughness=0.18, em_col=(0.10, 0.92, 1.0), em_str=5.2)
    m_floor = make_pbr_tex_mat("M_Auto_FloorMat", base_col=(0.08, 0.08, 0.09), roughness=0.86)
    m_marigold = make_pbr_tex_mat("M_Auto_Marigold", base_col=(0.98, 0.48, 0.04), roughness=0.72)
    m_tassel = make_pbr_tex_mat("M_Auto_Tassel", base_col=(0.82, 0.10, 0.16), roughness=0.75)
    m_plate = make_pbr_tex_mat("M_Auto_Plate_JH", bc_path=os.path.join(TEX_DIR, "T_Auto_Plate_JH.png"), roughness=0.42)
    m_rear_art = make_pbr_tex_mat("M_Auto_RearArt", bc_path=os.path.join(TEX_DIR, "T_Auto_RearArt.png"), roughness=0.48)
    m_fare = make_pbr_tex_mat("M_Auto_FareDisplay", bc_path=os.path.join(TEX_DIR, "T_Auto_FareDisplay.png"),
                              em_path=os.path.join(TEX_DIR, "T_Auto_FareDisplay.png"), em_str=2.4, roughness=0.15)
    m_refl_r = make_pbr_tex_mat("M_Auto_ReflRed", base_col=(0.88, 0.06, 0.06), metallic=0.25, roughness=0.22)

    # 1. Underbody + floor mat
    bm = bmesh.new()
    add_box(bm, -0.08, 0.0, 0.27, 2.25, 1.24, 0.07)
    add_box(bm, 0.85, 0.0, 0.27, 0.48, 0.72, 0.07)
    add_box(bm, -0.10, 0.36, 0.21, 2.10, 0.06, 0.06)
    add_box(bm, -0.10, -0.36, 0.21, 2.10, 0.06, 0.06)
    for xx in (-1.02, -0.40, 0.30, 0.88):
        add_box(bm, xx, 0.0, 0.21, 0.06, 1.15 if xx < 0.7 else 0.64, 0.05)
    make_obj("AR_Underbody", bm, m_black, smooth=False, bevel_w=0.008, bevel_seg=1, col=col)

    bm = bmesh.new()
    add_box(bm, -0.08, 0.0, 0.315, 1.88, 1.18, 0.02)
    for i in range(-6, 7):
        add_box(bm, i * 0.13, 0.0, 0.328, 0.025, 1.12, 0.008)
    make_obj("AR_FloorMat", bm, m_floor, smooth=False, bevel_w=0.003, bevel_seg=1, col=col)

    # 2. Sculpted rear tub (green weathered PBR, UV height normalized so dust sits on lower half!)
    base_u = [
        ( 0.26,  0.65), (-0.20,  0.68), (-0.68,  0.70), (-1.02,  0.66),
        (-1.20,  0.54), (-1.28,  0.30), (-1.30,  0.00), (-1.28, -0.30),
        (-1.20, -0.54), (-1.02, -0.66), (-0.68, -0.70), (-0.20, -0.68),
        ( 0.26, -0.65),
    ]
    z_levels = [(0.30, 0.96), (0.45, 1.00), (0.68, 1.02), (0.86, 0.98), (0.95, 0.93)]
    thick = 0.045
    bm = bmesh.new()
    outer_r, inner_r = [], []
    for z, sc in z_levels:
        ro, ri = [], []
        for (bx, by) in base_u:
            dx, dy = bx + 0.30, by
            ox, oy = -0.30 + dx * sc, dy * sc
            l = math.hypot(dx, dy) + 1e-6
            if bx > -0.8:
                ix, iy = ox, oy - (thick if oy > 0 else -thick)
            else:
                ix, iy = ox - (dx / l) * thick, oy - (dy / l) * thick
            ro.append(bm.verts.new((ox, oy, z)))
            ri.append(bm.verts.new((ix, iy, z)))
        outer_r.append(ro); inner_r.append(ri)
    np_u = len(base_u)
    for k in range(len(z_levels) - 1):
        for i in range(np_u - 1):
            bm.faces.new((outer_r[k][i], outer_r[k][i+1], outer_r[k+1][i+1], outer_r[k+1][i]))
            bm.faces.new((inner_r[k][i+1], inner_r[k][i], inner_r[k+1][i], inner_r[k+1][i+1]))
    for i in range(np_u - 1):
        bm.faces.new((outer_r[-1][i], outer_r[-1][i+1], inner_r[-1][i+1], inner_r[-1][i]))
        bm.faces.new((inner_r[0][i], inner_r[0][i+1], outer_r[0][i+1], outer_r[0][i]))
    for k in range(len(z_levels) - 1):
        bm.faces.new((inner_r[k][0], outer_r[k][0], outer_r[k+1][0], inner_r[k+1][0]))
        bm.faces.new((outer_r[k][-1], inner_r[k][-1], inner_r[k+1][-1], outer_r[k+1][-1]))
    tub_obj = make_obj("AR_RearTub", bm, m_green, smooth=True, bevel_w=0.012, bevel_seg=2, auto_uv=False, col=col)
    # Cylindrical UV mapping so V=0 sits at Z=0.30 (dust!) and V=1 sits at Z=1.05
    me = tub_obj.data
    uv = me.uv_layers.new(name="UVMap")
    for poly in me.polygons:
        for li in poly.loop_indices:
            v = me.vertices[me.loops[li].vertex_index].co
            ang = math.atan2(v.y, v.x + 0.30)
            uv.data[li].uv = (ang / math.pi * 1.4 + 0.5, max(0.0, min(1.0, (v.z - 0.28) / 0.80)))

    # 3. CONTINUOUS unbroken yellow belt stripe wrapping side -> rear -> side! (Fix #5!)
    bm = bmesh.new()
    z_strip = [(0.56, 1.028), (0.64, 1.028)]
    so, si = [], []
    for z, sc in z_strip:
        ro, ri = [], []
        for (bx, by) in base_u:
            dx, dy = bx + 0.30, by
            ox, oy = -0.30 + dx * sc, dy * sc
            l = math.hypot(dx, dy) + 1e-6
            if bx > -0.8:
                ix, iy = ox, oy - (0.015 if oy > 0 else -0.015)
            else:
                ix, iy = ox - (dx / l) * 0.015, oy - (dy / l) * 0.015
            ro.append(bm.verts.new((ox, oy, z)))
            ri.append(bm.verts.new((ix, iy, z)))
        so.append(ro); si.append(ri)
    for i in range(np_u - 1):
        bm.faces.new((so[0][i], so[0][i+1], so[1][i+1], so[1][i]))
        bm.faces.new((si[0][i+1], si[0][i], si[1][i], si[1][i+1]))
        bm.faces.new((so[1][i], so[1][i+1], si[1][i+1], si[1][i]))
        bm.faces.new((si[0][i], si[0][i+1], so[0][i+1], so[0][i]))
    bm.faces.new((si[0][0], so[0][0], so[1][0], si[1][0]))
    bm.faces.new((so[0][-1], si[0][-1], si[1][-1], so[1][-1]))
    make_obj("AR_ContinuousStripe", bm, m_yellow, smooth=True, bevel_w=0.004, bevel_seg=1, col=col)

    # Upper rear yellow beltline collar
    bm = bmesh.new()
    z_band = [(0.94, 0.935), (1.03, 0.925), (1.12, 0.905)]
    bo_r, bi_r = [], []
    for z, sc in z_band:
        ro, ri = [], []
        for (bx, by) in base_u:
            if bx > -0.35:
                continue
            dx, dy = bx + 0.30, by
            ox, oy = -0.30 + dx * sc, dy * sc
            l = math.hypot(dx, dy) + 1e-6
            ix, iy = ox - (dx / l) * 0.045, oy - (dy / l) * 0.045
            ro.append(bm.verts.new((ox, oy, z)))
            ri.append(bm.verts.new((ix, iy, z)))
        bo_r.append(ro); bi_r.append(ri)
    nb = len(bo_r[0])
    for k in range(len(z_band) - 1):
        for i in range(nb - 1):
            bm.faces.new((bo_r[k][i], bo_r[k][i+1], bo_r[k+1][i+1], bo_r[k+1][i]))
            bm.faces.new((bi_r[k][i+1], bi_r[k][i], bi_r[k+1][i], bi_r[k+1][i+1]))
    for i in range(nb - 1):
        bm.faces.new((bo_r[-1][i], bo_r[-1][i+1], bi_r[-1][i+1], bi_r[-1][i]))
        bm.faces.new((bi_r[0][i], bi_r[0][i+1], bo_r[0][i+1], bo_r[0][i]))
    for k in range(len(z_band) - 1):
        bm.faces.new((bi_r[k][0], bo_r[k][0], bo_r[k+1][0], bi_r[k+1][0]))
        bm.faces.new((bo_r[k][-1], bi_r[k][-1], bi_r[k+1][-1], bo_r[k+1][-1]))
    make_obj("AR_RearBeltYellow", bm, m_yellow, smooth=True, bevel_w=0.01, bevel_seg=2, col=col)

    # 4. Sculpted curved front cowl + continuous yellow front skirt (UV height mapped for dust!)
    cowl_z = [
        (0.36, 0.90, 0.56, 0.24),
        (0.55, 0.94, 0.60, 0.30),
        (0.76, 0.92, 0.61, 0.29),
        (0.95, 0.87, 0.59, 0.25),
        (1.08, 0.82, 0.55, 0.20),
    ]
    n_arc = 19
    bm = bmesh.new()
    co_r, ci_r = [], []
    for z, x_side, y_half, bulge in cowl_z:
        ro, ri = [], []
        for i in range(n_arc):
            t = (i / (n_arc - 1)) * 2.0 - 1.0
            y = t * y_half
            ang = t * (math.pi * 0.5)
            x = x_side + math.cos(ang) * bulge
            ro.append(bm.verts.new((x, y, z)))
            ri.append(bm.verts.new((x - math.cos(ang) * 0.04, y * 0.92, z)))
        co_r.append(ro); ci_r.append(ri)
    for k in range(len(cowl_z) - 1):
        for i in range(n_arc - 1):
            bm.faces.new((co_r[k][i], co_r[k][i+1], co_r[k+1][i+1], co_r[k+1][i]))
            bm.faces.new((ci_r[k][i+1], ci_r[k][i], ci_r[k+1][i], ci_r[k+1][i+1]))
    for i in range(n_arc - 1):
        bm.faces.new((co_r[-1][i], co_r[-1][i+1], ci_r[-1][i+1], ci_r[-1][i]))
        bm.faces.new((ci_r[0][i], ci_r[0][i+1], co_r[0][i+1], co_r[0][i]))
    for k in range(len(cowl_z) - 1):
        bm.faces.new((ci_r[k][0], co_r[k][0], co_r[k+1][0], ci_r[k+1][0]))
        bm.faces.new((co_r[k][-1], ci_r[k][-1], ci_r[k+1][-1], co_r[k+1][-1]))
    cowl_obj = make_obj("AR_FrontCowl", bm, m_green, smooth=True, bevel_w=0.012, bevel_seg=2, auto_uv=False, col=col)
    me = cowl_obj.data
    uv = me.uv_layers.new(name="UVMap")
    for poly in me.polygons:
        for li in poly.loop_indices:
            v = me.vertices[me.loops[li].vertex_index].co
            uv.data[li].uv = (v.y * 0.8 + 0.5, max(0.0, min(1.0, (v.z - 0.34) / 0.78)))

    bm = bmesh.new()
    z_skirt = [(0.52, 0.945, 0.606, 0.308), (0.62, 0.945, 0.612, 0.314)]
    so, si = [], []
    for z, x_side, y_half, bulge in z_skirt:
        ro, ri = [], []
        for i in range(n_arc):
            t = (i / (n_arc - 1)) * 2.0 - 1.0
            y = t * y_half
            ang = t * (math.pi * 0.5)
            x = x_side + math.cos(ang) * bulge
            ro.append(bm.verts.new((x, y, z)))
            ri.append(bm.verts.new((x - math.cos(ang) * 0.025, y * 0.97, z)))
        so.append(ro); si.append(ri)
    for i in range(n_arc - 1):
        bm.faces.new((so[0][i], so[0][i+1], so[1][i+1], so[1][i]))
        bm.faces.new((si[0][i+1], si[0][i], si[1][i], si[1][i+1]))
        bm.faces.new((so[1][i], so[1][i+1], si[1][i+1], si[1][i]))
        bm.faces.new((si[0][i], si[0][i+1], so[0][i+1], so[0][i]))
    make_obj("AR_FrontYellowBand", bm, m_yellow, smooth=True, bevel_w=0.005, bevel_seg=1, col=col)

    # Door-edge black rubber trim strips + panel gap seams + bolts! (Fix #5!)
    bm_trim = bmesh.new()
    for s in (-1, 1):
        # Rubber bead along rear tub doorway front edge
        pts = [(0.26, s * 0.625, z) for z in (0.31, 0.50, 0.72, 0.94)]
        add_swept_tube(bm_trim, pts, 0.018, segs=10)
        # Rubber bead along cowl back edge
        pts2 = [(0.90, s * 0.56, 0.36), (0.94, s * 0.60, 0.65), (0.87, s * 0.585, 0.96), (0.83, s * 0.55, 1.08)]
        add_swept_tube(bm_trim, pts2, 0.016, segs=10)
    # Mud flaps hanging cleanly behind both rear wheels!
    for s in (-1, 1):
        add_box(bm_trim, -1.24, s * 0.72, 0.20, 0.018, 0.20, 0.26, ry=8)
    make_obj("AR_RubberTrimAndMudflaps", bm_trim, m_rubber, smooth=True, col=col)

    # 5. Stretched CANVAS/REXINE CANOPY with sag between 3 internal bow ribs + rolled side curtains! (Fix #4!)
    bm = bmesh.new()
    nx, ny = 22, 17
    x_vals = [-1.24 + (i / (nx - 1)) * 2.12 for i in range(nx)]  # -1.24 .. +0.88
    rib_xs = (-1.04, -0.42, 0.16, 0.83)
    grid_o, grid_i = [], []
    for ix, x in enumerate(x_vals):
        tx = ix / (nx - 1)
        # Slight catenary sag between the 4 bow ribs (reads as real stretched fabric, NOT plastic!)
        d_rib = min(abs(x - rx) for rx in rib_xs)
        sag = -0.022 * min(1.0, (d_rib / 0.32) ** 1.4)
        z_base = 1.80 - 0.035 * ((tx - 0.45) * 2.0) ** 2 + sag
        y_half = 0.635 - 0.055 * (tx ** 2)
        ro, ri = [], []
        for iy in range(ny):
            ty = (iy / (ny - 1)) * 2.0 - 1.0
            y = ty * y_half
            drop = 0.115 * (abs(ty) ** 2.6)
            z = z_base - drop
            ro.append(bm.verts.new((x, y, z)))
            ri.append(bm.verts.new((x, y * 0.96, z - 0.022)))
        grid_o.append(ro); grid_i.append(ri)
    for ix in range(nx - 1):
        for iy in range(ny - 1):
            bm.faces.new((grid_o[ix][iy], grid_o[ix+1][iy], grid_o[ix+1][iy+1], grid_o[ix][iy+1]))
            bm.faces.new((grid_i[ix][iy+1], grid_i[ix+1][iy+1], grid_i[ix+1][iy], grid_i[ix][iy]))
    for ix in range(nx - 1):
        bm.faces.new((grid_o[ix][0], grid_i[ix][0], grid_i[ix+1][0], grid_o[ix+1][0]))
        bm.faces.new((grid_i[ix][-1], grid_o[ix][-1], grid_o[ix+1][-1], grid_i[ix+1][-1]))
    for iy in range(ny - 1):
        bm.faces.new((grid_i[0][iy], grid_o[0][iy], grid_o[0][iy+1], grid_i[0][iy+1]))
        bm.faces.new((grid_o[-1][iy], grid_i[-1][iy], grid_i[-1][iy+1], grid_o[-1][iy+1]))
    can_obj = make_obj("AR_CanopyCanvas", bm, m_canvas, smooth=True, auto_uv=False, col=col)
    me = can_obj.data
    uv = me.uv_layers.new(name="UVMap")
    for poly in me.polygons:
        for li in poly.loop_indices:
            v = me.vertices[me.loops[li].vertex_index].co
            uv.data[li].uv = ((v.x + 1.24) / 2.12, (v.y + 0.65) / 1.30)

    # Rolled side curtains + edge piping + straps! (Fix #4!)
    bm_cur = bmesh.new()
    for s in (-1, 1):
        add_tube(bm_cur, (-1.06, s * 0.59, 1.63), (0.14, s * 0.58, 1.64), 0.052, segs=16)
        # Black strap ties around rolled curtain
        for sx in (-0.82, -0.42, -0.05):
            add_tube(bm_cur, (sx - 0.015, s * 0.59, 1.63), (sx + 0.015, s * 0.58, 1.64), 0.059, segs=16)
    make_obj("AR_RolledCurtains", bm_cur, m_curtain, smooth=True, col=col)

    # Piping trim around canopy perimeter
    bm_pipe = bmesh.new()
    for s in (-1, 1):
        pts = [(x, s * (0.635 - 0.055 * ((i / (nx - 1)) ** 2)), 1.685 - 0.035 * (((i / (nx - 1)) - 0.45) * 2.0) ** 2) for i, x in enumerate(x_vals)]
        add_swept_tube(bm_pipe, pts, 0.015, segs=8)
    make_obj("AR_CanopyPiping", bm_pipe, m_black, smooth=True, col=col)

    # 6. Fully connected tubular frame, side safety rails (NO floating ends!), wiper, mirrors, horn & bolts!
    bm_fr = bmesh.new()
    for s in (-1, 1):
        # Rear C-pillars anchored into yellow collar
        add_tube(bm_fr, (-0.98, s * 0.55, 0.90), (-1.04, s * 0.55, 1.67), 0.022)
        # Mid B-pillars anchored into tub rim
        add_tube(bm_fr, (0.20, s * 0.62, 0.80), (0.16, s * 0.56, 1.67), 0.020)
        # Front A-pillars anchored DEEPLY inside cowl shoulder (zero exposed bottom cap!)
        add_tube(bm_fr, (0.91, s * 0.51, 0.88), (0.83, s * 0.52, 1.66), 0.024)
        # Horizontal roof rails + internal bow ribs
        add_tube(bm_fr, (-1.04, s * 0.55, 1.67), (0.83, s * 0.52, 1.66), 0.019)
        # Connected passenger side safety rails (front anchored to B-pillar, rear anchored straight down into tub rim!)
        add_tube(bm_fr, (0.20, s * 0.62, 1.04), (-0.72, s * 0.62, 1.04), 0.013)
        add_tube(bm_fr, (-0.72, s * 0.62, 1.04), (-0.72, s * 0.62, 0.88), 0.013)  # vertical drop leg into tub!
        add_tube(bm_fr, (0.20, s * 0.62, 0.94), (-0.72, s * 0.62, 0.94), 0.012)
        add_tube(bm_fr, (-0.28, s * 0.62, 1.04), (-0.28, s * 0.62, 0.88), 0.011)  # mid support leg into tub!
        # Mirrors
        add_tube(bm_fr, (0.91, s * 0.53, 1.26), (0.94, s * 0.70, 1.29), 0.009)
        add_box(bm_fr, 0.94, s * 0.74, 1.30, 0.028, 0.11, 0.075, rz=s * -12)
        # Lower step-in rail
        add_box(bm_fr, 0.58, s * 0.56, 0.29, 0.64, 0.06, 0.04)

    # Internal transverse canopy bow ribs
    for rx in (-1.04, -0.42, 0.16, 0.83):
        add_tube(bm_fr, (rx, -0.54, 1.67), (rx, 0.54, 1.67), 0.016)
        add_tube(bm_fr, (rx, -0.54, 1.67), (rx, 0.0, 1.75), 0.014)
        add_tube(bm_fr, (rx,  0.54, 1.67), (rx, 0.0, 1.75), 0.014)

    # SINGLE continuous smooth swept rubber windscreen seal! (Fix #3!)
    nw = 25
    bot_pts, top_pts = [], []
    for i in range(nw):
        t = (i / (nw - 1)) * 2.0 - 1.0
        y = t * 0.525
        bulge = math.cos(t * math.pi * 0.45) * 0.085
        bot_pts.append((0.98 + bulge, y, 1.06))
        top_pts.append((0.83 + bulge * 0.85, y, 1.66))
    add_swept_tube(bm_fr, bot_pts, 0.022, segs=12)
    add_swept_tube(bm_fr, top_pts, 0.020, segs=12)

    # Proper hinged wiper motor cover + arm + blade
    add_box(bm_fr, 1.055, 0.0, 1.08, 0.06, 0.08, 0.05)
    add_tube(bm_fr, (1.075, 0.0, 1.09), (1.01, 0.18, 1.38), 0.008)
    add_box(bm_fr, 0.995, 0.18, 1.38, 0.012, 0.018, 0.34, rx=-26, ry=-12)

    # Rear engine louver cover + mounting bolts (cleanly BELOW rear yellow stripe/art!)
    add_box(bm_fr, -1.295, 0.0, 0.48, 0.06, 0.68, 0.24)
    for lz in (0.40, 0.44, 0.48, 0.52, 0.56):
        add_box(bm_fr, -1.33, 0.0, lz, 0.024, 0.56, 0.015, ry=20)
    # Backing housing for roof holographic fare display (no backwards see-through from rear!)
    add_box(bm_fr, 0.902, 0.0, 1.76, 0.032, 0.51, 0.165)
    # Canopy visor + corner mounting bolts
    add_box(bm_fr, 0.91, 0.0, 1.678, 0.12, 1.06, 0.024)
    for s in (-1, 1):
        for bx in (-1.00, 0.18, 0.84):
            add_cyl(bm_fr, (bx, s * 0.57, 1.67), (bx, s * 0.60, 1.67), 0.012, segs=8)

    # Smooth headlamp black housings (32 segs!) + indicator black housings
    for s in (-0.36, 0.36):
        yaw = math.radians(-16 if s > 0 else 16)
        m = Matrix.Translation((1.12, s, 0.78)) @ Matrix.Rotation(yaw, 4, 'Z') @ Matrix.Rotation(math.radians(90), 4, 'Y')
        bmesh.ops.create_cone(bm_fr, cap_ends=True, cap_tris=False, segments=32, radius1=0.098, radius2=0.088, depth=0.10, matrix=m)
    for s in (-0.50, 0.50):
        yaw = math.radians(-24 if s > 0 else 24)
        m = Matrix.Translation((1.055, s, 0.78)) @ Matrix.Rotation(yaw, 4, 'Z') @ Matrix.Diagonal((0.055, 0.096, 0.050, 1.0))
        bmesh.ops.create_cube(bm_fr, size=1.0, matrix=m)
    # 2172 compact roof LiDAR/sensor puck! (Fix #9!)
    add_cyl(bm_fr, (-0.10, 0.0, 1.79), (-0.10, 0.0, 1.86), 0.095, 0.088, segs=24)
    make_obj("AR_FrameAndHousings", bm_fr, m_black, smooth=True, col=col)

    # Smooth chrome bezels, bumpers, exhaust muffler, front round horn & reflector bowls! (Fix #2, #5, #6!)
    bm_ch = bmesh.new()
    for s in (-0.36, 0.36):
        yaw = math.radians(-16 if s > 0 else 16)
        # Smooth chrome outer ring
        for rad, dp, off in ((0.096, 0.022, 0.048), (0.082, 0.030, 0.028)):
            m = Matrix.Translation((1.12 + math.cos(yaw)*off, s + math.sin(yaw)*off, 0.78)) @ Matrix.Rotation(yaw, 4, 'Z') @ Matrix.Rotation(math.radians(90), 4, 'Y')
            bmesh.ops.create_cone(bm_ch, cap_ends=True, cap_tris=False, segments=32, radius1=rad, radius2=rad*0.95, depth=dp, matrix=m)
    # Curved front double chrome bumper guard
    for rz in (0.38, 0.48):
        pts = [(1.00 + math.cos(((i / 17.0) * 2 - 1) * 1.4) * 0.34, ((i / 17.0) * 2 - 1) * 0.58, rz) for i in range(18)]
        add_swept_tube(bm_ch, pts, 0.015, segs=12)
    for ys in (-0.34, 0.0, 0.34):
        add_box(bm_ch, 1.24 if ys == 0 else 1.18, ys, 0.43, 0.028, 0.028, 0.14)
    # Rear bumper tube
    add_box(bm_ch, -1.33, 0.0, 0.34, 0.048, 1.22, 0.048)
    add_box(bm_ch, -1.28, 0.55, 0.34, 0.12, 0.04, 0.04)
    add_box(bm_ch, -1.28, -0.55, 0.34, 0.12, 0.04, 0.04)
    # Exhaust pipe & cylindrical muffler under rear right! (Fix #5!)
    add_tube(bm_ch, (-0.82, -0.34, 0.24), (-1.18, -0.38, 0.23), 0.048, segs=16)
    add_tube(bm_ch, (-1.18, -0.38, 0.23), (-1.38, -0.40, 0.21), 0.020, segs=12)
    # Round chrome horn mounted under front cowl! (Fix #6!)
    add_cyl(bm_ch, (1.11, 0.18, 0.46), (1.16, 0.18, 0.46), 0.045, 0.048, segs=20)
    make_obj("AR_ChromeParts", bm_ch, m_chrome, smooth=True, col=col)

    # Smooth headlamp glass lenses (32 segs!) + rounded amber indicators + taillights
    bm_hl = bmesh.new()
    for s in (-0.36, 0.36):
        yaw = math.radians(-16 if s > 0 else 16)
        m = Matrix.Translation((1.175, s, 0.78)) @ Matrix.Rotation(yaw, 4, 'Z') @ Matrix.Diagonal((0.026, 0.078, 0.078, 1.0))
        bmesh.ops.create_icosphere(bm_hl, subdivisions=3, radius=1.0, matrix=m)
    make_obj("AR_HeadlampLenses", bm_hl, m_lens, smooth=True, col=col)

    bm_ind = bmesh.new()
    for s in (-0.50, 0.50):
        yaw = math.radians(-24 if s > 0 else 24)
        # Push slightly outward past housing front face so amber lens reads crisp & flush!
        ox, oy = 1.078 + math.cos(yaw) * 0.018, s + math.sin(yaw) * 0.018
        m = Matrix.Translation((ox, oy, 0.78)) @ Matrix.Rotation(yaw, 4, 'Z') @ Matrix.Diagonal((0.028, 0.044, 0.021, 1.0))
        bmesh.ops.create_icosphere(bm_ind, subdivisions=2, radius=1.0, matrix=m)
    make_obj("AR_Indicators", bm_ind, m_ind, smooth=True, col=col)

    bm_tl = bmesh.new()
    for s in (-0.48, 0.48):
        add_box(bm_tl, -1.255, s, 0.68, 0.045, 0.14, 0.062)
    make_obj("AR_Taillamps", bm_tl, m_tail, smooth=True, bevel_w=0.010, bevel_seg=2, col=col)

    # 7. Clean non-grainy curved windscreen glass!
    bm_gl = bmesh.new()
    ng = 19
    gb, gt = [], []
    for i in range(ng):
        t = (i / (ng - 1)) * 2.0 - 1.0
        y = t * 0.515
        bulge = math.cos(t * math.pi * 0.45) * 0.085
        gb.append(bm_gl.verts.new((0.98 + bulge, y, 1.07)))
        gt.append(bm_gl.verts.new((0.83 + bulge * 0.85, y, 1.65)))
    for i in range(ng - 1):
        bm_gl.faces.new((gb[i], gb[i+1], gt[i+1], gt[i]))
    make_obj("AR_Windshield", bm_gl, m_glass, smooth=True, col=col)

    # 8. Interior: pleated vinyl seats, handlebar w/ grips & levers, fare meter, marigold garland & hanging charm!
    bm_st = bmesh.new()
    add_box(bm_st, -0.62, 0.0, 0.62, 0.46, 1.16, 0.14)
    add_box(bm_st, -0.88, 0.0, 0.90, 0.14, 1.16, 0.46, ry=-10)
    add_box(bm_st, 0.18, 0.0, 0.66, 0.40, 0.44, 0.12)
    add_box(bm_st, -0.02, 0.0, 0.88, 0.10, 0.42, 0.34, ry=-8)
    make_obj("AR_Seats", bm_st, m_seat, smooth=True, bevel_w=0.028, bevel_seg=3, uv_scale=1.2, col=col)

    bm_dash = bmesh.new()
    add_box(bm_dash, 0.82, 0.0, 0.95, 0.22, 0.94, 0.16)
    add_box(bm_dash, 0.20, 0.0, 0.48, 0.26, 0.30, 0.26)
    add_tube(bm_dash, (0.86, 0.0, 0.40), (0.68, 0.0, 1.00), 0.026)
    # Handlebar + grips + brake/clutch levers
    add_tube(bm_dash, (0.68, -0.32, 1.02), (0.68, 0.32, 1.02), 0.016)
    for s in (-1, 1):
        add_tube(bm_dash, (0.68, s * 0.28, 1.02), (0.62, s * 0.39, 1.01), 0.024, segs=12)
        add_tube(bm_dash, (0.71, s * 0.26, 1.01), (0.69, s * 0.36, 0.99), 0.008, segs=8)
    # Digital fare meter box on dash right
    add_box(bm_dash, 0.76, -0.32, 1.07, 0.09, 0.15, 0.09)
    # Telescopic front suspension fork + coil spring collars! (Fix #6!)
    for s in (-1, 1):
        add_tube(bm_dash, (0.94, s * 0.11, 0.72), (0.92, s * 0.11, 0.28), 0.022, segs=14)
        for sz in (0.42, 0.46, 0.50, 0.54, 0.58):
            add_cyl(bm_dash, (0.93, s * 0.11, sz), (0.93, s * 0.11, sz + 0.022), 0.032, segs=12)
    # Rear wheel arches
    for s in (-1, 1):
        for k in range(16):
            a0 = math.radians(-85 + (k / 16) * 170)
            a1 = math.radians(-85 + ((k + 1) / 16) * 170)
            r = 0.315
            v0 = bm_dash.verts.new((-0.92 + math.sin(a0)*r, s*0.56, 0.28 + math.cos(a0)*r))
            v1 = bm_dash.verts.new((-0.92 + math.sin(a0)*r, s*0.79, 0.28 + math.cos(a0)*r))
            v2 = bm_dash.verts.new((-0.92 + math.sin(a1)*r, s*0.79, 0.28 + math.cos(a1)*r))
            v3 = bm_dash.verts.new((-0.92 + math.sin(a1)*r, s*0.56, 0.28 + math.cos(a1)*r))
            bm_dash.faces.new((v0, v1, v2, v3))
    bmesh.ops.solidify(bm_dash, geom=[f for f in bm_dash.faces if len(f.verts) == 4 and abs(f.calc_center_median().x + 0.92) < 0.4], thickness=0.015)
    make_obj("AR_DashboardAndFork", bm_dash, m_black, smooth=True, col=col)

    # Marigold garland (genda phool) draped cleanly in FRONT of dashboard lip! (Fix #7!)
    bm_mg = bmesh.new()
    for i in range(17):
        t = (i / 16.0) * 2.0 - 1.0
        gx = 0.695 + (1 - t*t) * 0.015
        gy = t * 0.34
        gz = 1.055 - 0.055 * math.cos(t * math.pi * 0.5)
        bmesh.ops.create_icosphere(bm_mg, subdivisions=2, radius=0.026, matrix=Matrix.Translation((gx, gy, gz)))
    make_obj("AR_MarigoldGarland", bm_mg, m_marigold, smooth=True, col=col)
    # Readable miniature cyan fare meter display screen facing driver (-X view -> BL is right=-0.265, BR is left=-0.375)
    make_uv_plane_obj("AR_MeterScreen", [(0.712, -0.265, 1.045), (0.712, -0.375, 1.045), (0.712, -0.375, 1.095), (0.712, -0.265, 1.095)], m_fare, col)

    # Brass dashboard lotus/diya charm + rear hanging tassels! (Fix #7, #8!)
    bm_br = bmesh.new()
    add_cyl(bm_br, (0.79, 0.0, 1.03), (0.79, 0.0, 1.055), 0.040, 0.032, segs=12)
    add_cyl(bm_br, (0.79, 0.0, 1.055), (0.79, 0.0, 1.115), 0.022, 0.008, segs=12)
    make_obj("AR_DashCharm", bm_br, m_brass, smooth=True, col=col)

    bm_tas = bmesh.new()
    # Hanging windshield tassel charm
    add_tube(bm_tas, (0.84, 0.0, 1.63), (0.84, 0.0, 1.48), 0.006, segs=8)
    add_cyl(bm_tas, (0.84, 0.0, 1.48), (0.84, 0.0, 1.41), 0.012, 0.028, segs=10)
    # Two rear corner festive tassels!
    for s in (-1, 1):
        add_tube(bm_tas, (-1.18, s * 0.56, 1.64), (-1.18, s * 0.56, 1.48), 0.008, segs=8)
        add_cyl(bm_tas, (-1.18, s * 0.56, 1.48), (-1.18, s * 0.56, 1.38), 0.016, 0.034, segs=10)
    make_obj("AR_HangingTassels", bm_tas, m_tassel, smooth=True, col=col)

    # Deep enveloping curved front mudguard! (Fix #6!)
    bm_f = bmesh.new()
    for k in range(21):
        ang = math.radians(-68 + (k / 20) * 158)
        r = 0.338
        x = 0.92 + math.sin(ang) * r
        z = 0.28 + math.cos(ang) * r
        l_v = bm_f.verts.new((x, 0.105, z - 0.018))
        c_v = bm_f.verts.new((x, 0.0, z))
        r_v = bm_f.verts.new((x, -0.105, z - 0.018))
        if k > 0:
            bm_f.faces.new((pl, pc, c_v, l_v))
            bm_f.faces.new((pc, pr, r_v, c_v))
        pl, pc, pr = l_v, c_v, r_v
    bmesh.ops.solidify(bm_f, geom=bm_f.faces[:], thickness=0.016)
    make_obj("AR_FrontMudguard", bm_f, m_green, smooth=True, col=col)

    # 9. Front & rear JH 02 BZ 2172 plates, Devanagari "हॉर्न प्लीज़" rear art (exact upright UVs!), Holo fare display!
    make_uv_plane_obj("AR_Plate_Front", [(1.255, -0.15, 0.39), (1.255, 0.15, 0.39), (1.255, 0.15, 0.48), (1.255, -0.15, 0.48)], m_plate, col)
    # Rear plate mounted clearly ON TOP/FRONT of rear bumper so bumper NEVER hides digits!
    make_uv_plane_obj("AR_Plate_Rear",  [(-1.358, 0.15, 0.295), (-1.358, -0.15, 0.295), (-1.358, -0.15, 0.385), (-1.358, 0.15, 0.385)], m_plate, col)
    bm_rframe = bmesh.new()
    add_box(bm_rframe, -1.29, 0.0, 0.90, 0.04, 0.76, 0.295)
    make_obj("AR_RearArtFrame", bm_rframe, m_black, smooth=False, bevel_w=0.006, bevel_seg=1, col=col)
    make_uv_plane_obj("AR_RearHindiArt", [(-1.314, 0.36, 0.765), (-1.314, -0.36, 0.765), (-1.314, -0.36, 1.035), (-1.314, 0.36, 1.035)], m_rear_art, col)
    make_uv_plane_obj("AR_HoloFareDisplay", [(0.922, -0.24, 1.69), (0.922, 0.24, 1.69), (0.922, 0.24, 1.83), (0.922, -0.24, 1.83)], m_fare, col)

    # 2172 subtle-by-day / bright-by-night cyan underglow strips + roof sensor neon ring
    bm_n = bmesh.new()
    for s in (-0.63, 0.63):
        add_box(bm_n, -0.30, s, 0.305, 1.24, 0.022, 0.022)
    add_cyl(bm_n, (-0.10, 0.0, 1.83), (-0.10, 0.0, 1.845), 0.100, segs=24)
    make_obj("AR_NeonTrim", bm_n, m_neon, smooth=True, col=col)

    # 10. Smooth round 3-wheeled tires + recessed metallic rims + lug hubs
    def build_wheel(name_prefix, cx, cy, cz, radius=0.28, width=0.15):
        bm_t = bmesh.new()
        m = Matrix.Translation((cx, cy, cz)) @ Matrix.Rotation(math.radians(90), 4, 'X')
        bmesh.ops.create_cone(bm_t, cap_ends=True, cap_tris=False, segments=32, radius1=radius, radius2=radius, depth=width, matrix=m)
        make_obj(name_prefix + "_Tire", bm_t, m_rubber, smooth=True, bevel_w=0.032, bevel_seg=3, col=col)
        bm_r = bmesh.new()
        bmesh.ops.create_cone(bm_r, cap_ends=True, cap_tris=False, segments=24, radius1=radius * 0.56, radius2=radius * 0.56, depth=width * 1.04, matrix=m)
        bmesh.ops.create_cone(bm_r, cap_ends=True, cap_tris=False, segments=16, radius1=radius * 0.22, radius2=radius * 0.22, depth=width * 1.18, matrix=m)
        make_obj(name_prefix + "_Rim", bm_r, m_chrome, smooth=True, bevel_w=0.008, bevel_seg=1, col=col)

    build_wheel("AR_Wheel_F",   0.92,  0.00, 0.28, radius=0.28, width=0.13)
    build_wheel("AR_Wheel_RL", -0.92,  0.72, 0.28, radius=0.28, width=0.15)
    build_wheel("AR_Wheel_RR", -0.92, -0.72, 0.28, radius=0.28, width=0.15)

    # Lighting for quality-gate renders (warm sunny daylight + cool sky bounce)
    world = bpy.data.worlds.new("World")
    scene.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.48, 0.62, 0.78, 1.0)
    world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.9

    sun_d = bpy.data.lights.new("SunKey", type='SUN')
    sun_d.energy = 3.6
    sun_d.color = (1.0, 0.94, 0.84)
    sun_o = bpy.data.objects.new("SunKey", sun_d)
    sun_o.rotation_euler = (0.82, 0.20, 0.68)
    scene.collection.objects.link(sun_o)

    fill_d = bpy.data.lights.new("Fill", type='AREA')
    fill_d.energy = 80.0
    fill_d.size = 4.0
    fill_d.color = (0.75, 0.85, 1.0)
    fill_o = bpy.data.objects.new("Fill", fill_d)
    fill_o.location = (-3.0, 3.0, 2.8)
    fill_o.rotation_euler = (1.0, 0.0, -2.2)
    scene.collection.objects.link(fill_o)

    # Preview ground
    gm = bpy.data.meshes.new("_PG")
    gm.from_pydata([(-5,-5,0),(5,-5,0),(5,5,0),(-5,5,0)], [], [(0,1,2,3)])
    go = bpy.data.objects.new("_PreviewGround", gm)
    go.data.materials.append(make_pbr_tex_mat("_PGMat", base_col=(0.24, 0.25, 0.27), roughness=0.82))
    scene.collection.objects.link(go)

    bpy.ops.wm.save_as_mainfile(filepath=OUT_SRC_BLEND)

    # Render ALL 5 requested quality-gate shots!
    scene.render.engine = 'BLENDER_EEVEE'
    scene.render.resolution_x = 1280
    scene.render.resolution_y = 720
    scene.render.image_settings.file_format = 'PNG'
    cam_d = bpy.data.cameras.new("QCam")
    cam_d.lens = 42
    cam_o = bpy.data.objects.new("QCam", cam_d)
    scene.collection.objects.link(cam_o)
    scene.camera = cam_o

    def render_shot(loc, tgt, fname, lens=42):
        cam_d.lens = lens
        cam_o.location = Vector(loc)
        cam_o.rotation_euler = (Vector(tgt) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
        scene.render.filepath = os.path.join(RENDER_DIR, fname)
        bpy.ops.render.render(write_still=True)

    render_shot((4.2, 0.0, 1.05),   (0.0, 0.0, 0.90),  "auto_v2_front.png", 48)
    render_shot((3.1, -2.7, 1.75),  (-0.05, 0.0, 0.88),"auto_v2_34.png", 42)
    render_shot((-3.7, 1.6, 1.25),  (-0.4, 0.0, 0.82), "auto_v2_rear.png", 44)
    render_shot((-0.1, -0.35, 1.22),(0.82, 0.0, 0.98), "auto_v2_interior.png", 26)
    render_shot((2.05, -1.10, 1.05),(0.85, -0.10, 0.84),"auto_v2_closeup.png", 50)

    # Clean up preview ground, camera, lights before rigging & export
    for rm in (go, cam_o, sun_o, fill_o):
        bpy.data.objects.remove(rm, do_unlink=True)

    # Exact 6-bone armature (Section 5 spec!)
    arm_data = bpy.data.armatures.new("SK_AutoRickshaw_Armature")
    arm_obj = bpy.data.objects.new("SK_AutoRickshaw", arm_data)
    col.objects.link(arm_obj)
    bpy.ops.object.select_all(action='DESELECT')
    arm_obj.select_set(True)
    bpy.context.view_layer.objects.active = arm_obj
    bpy.ops.object.mode_set(mode='EDIT')
    bones_spec = [
        ("Root",     (0.0,   0.0,  0.0),  (0.0,   0.0,  0.20), None),
        # Vertical tail matches Root exactly -> identity rotation, ZERO 90-deg PhysicsAsset tilt!
        ("Chassis",  (0.0,   0.0,  0.0),  (0.0,   0.0,  0.20), "Root"),
        ("Wheel_FL", (0.92,  0.48, 0.28), (0.92,  0.48, 0.45), "Root"),
        ("Wheel_FR", (0.92, -0.48, 0.28), (0.92, -0.48, 0.45), "Root"),
        ("Wheel_RL", (-0.92,  0.72, 0.28), (-0.92,  0.72, 0.45), "Root"),
        ("Wheel_RR", (-0.92, -0.72, 0.28), (-0.92, -0.72, 0.45), "Root"),
    ]
    created = {}
    for bnm, head, tail, par in bones_spec:
        b = arm_data.edit_bones.new(bnm)
        b.head = Vector(head); b.tail = Vector(tail); b.roll = 0.0
        if par:
            b.parent = created[par]
        created[bnm] = b
    bpy.ops.object.mode_set(mode='OBJECT')

    # Bake modifiers, skin, join
    ar_objs = [o for o in col.objects if o.type == 'MESH' and o.name.startswith("AR_")]
    deps = bpy.context.evaluated_depsgraph_get()
    baked = []
    for o in ar_objs:
        eo = o.evaluated_get(deps)
        me = bpy.data.meshes.new_from_object(eo, depsgraph=deps)
        me.name = o.name + "_B"
        no = bpy.data.objects.new(o.name + "_B", me)
        no.matrix_world = o.matrix_world.copy()
        col.objects.link(no)
        bone_nm = "Wheel_RL" if o.name.startswith("AR_Wheel_RL") else ("Wheel_RR" if o.name.startswith("AR_Wheel_RR") else "Chassis")
        vg = no.vertex_groups.new(name=bone_nm)
        vg.add(list(range(len(me.vertices))), 1.0, 'REPLACE')
        baked.append(no)
        bpy.data.objects.remove(o, do_unlink=True)

    bpy.ops.object.select_all(action='DESELECT')
    for bo in baked:
        bo.select_set(True)
    bpy.context.view_layer.objects.active = baked[0]
    bpy.ops.object.join()
    main_mesh = baked[0]
    main_mesh.name = "SK_AutoRickshaw_Mesh"
    main_mesh.data.name = "SK_AutoRickshaw_Mesh"
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    main_mesh.parent = arm_obj
    mod = main_mesh.modifiers.new("Armature", 'ARMATURE')
    mod.object = arm_obj

    bpy.ops.wm.save_as_mainfile(filepath=OUT_BLEND)

    bpy.ops.object.select_all(action='DESELECT')
    arm_obj.select_set(True); main_mesh.select_set(True)
    bpy.context.view_layer.objects.active = arm_obj
    bpy.ops.export_scene.gltf(
        filepath=OUT_GLTF,
        export_format='GLTF_SEPARATE',
        use_selection=True,
        export_yup=True,
        export_apply=True,
        export_skins=True,
        export_all_influences=False,
        export_texcoords=True,
        export_normals=True,
        export_materials='EXPORT',
    )
    tris = sum(max(0, len(p.vertices) - 2) for p in main_mesh.data.polygons)
    print(f"SUCCESS AUTO V2: verts={len(main_mesh.data.vertices)} tris={tris} -> {OUT_GLTF}")
    for b in arm_data.bones:
        print(f"  Bone {b.name}: glTF=({b.head_local.x:.3f}, {b.head_local.z:.3f}, {-b.head_local.y:.3f})")


if __name__ == "__main__":
    build_auto_v2()
