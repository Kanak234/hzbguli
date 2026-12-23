"""
Headless Blender 5.3 modular kit generator for Hazaribagh Galiz v2.0 Phase 1.
Why: Builds crisp, bevelled, UV-mapped, multi-material Indian + 2172 architecture,
     Jhanda Chowk hero landmark, roads, props, and organic neem/palm trees — ZERO voxels.
     All exports go to Art/Export/{Buildings,Roads,Landmarks,Props}/*.fbx for UE 5.8 import.
Run: blender --background --python Tools/blender/build_phase1_kit.py
"""

import bpy
import bmesh
import math
import os
import random
from mathutils import Vector, Matrix

ROOT_EXPORT = r"F:\Projects\HazaribaghGaliz\Art\Export"
OUT_BLDG = os.path.join(ROOT_EXPORT, "Buildings")
OUT_ROAD = os.path.join(ROOT_EXPORT, "Roads")
OUT_LM   = os.path.join(ROOT_EXPORT, "Landmarks")
OUT_PROP = os.path.join(ROOT_EXPORT, "Props")
for d in (OUT_BLDG, OUT_ROAD, OUT_LM, OUT_PROP):
    os.makedirs(d, exist_ok=True)


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.system = 'METRIC'
    bpy.context.scene.unit_settings.scale_length = 1.0


def get_mat(name, color, metallic=0.0, roughness=0.65, emission=None, em_str=0.0):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes.get("Principled BSDF")
    if bsdf:
        bsdf.inputs["Base Color"].default_value = (*color, 1.0)
        bsdf.inputs["Metallic"].default_value = metallic
        bsdf.inputs["Roughness"].default_value = roughness
        if emission and em_str > 0:
            bsdf.inputs["Emission Color"].default_value = (*emission, 1.0)
            bsdf.inputs["Emission Strength"].default_value = em_str
    return m


# Shared materials (UE swaps key plaster/asphalt/shutter mats to Poly Haven 2K CC0 PBR instances!)
def make_palette():
    return {
        "wall":      get_mat("M_Kit_Wall",        (0.86, 0.80, 0.72), roughness=0.80),
        "trim":      get_mat("M_Kit_Trim",        (0.76, 0.71, 0.65), roughness=0.78),
        "concrete":  get_mat("M_Kit_Concrete",    (0.54, 0.52, 0.50), roughness=0.86),
        "shutter":   get_mat("M_Kit_Shutter",     (0.24, 0.28, 0.34), metallic=0.65, roughness=0.52),
        "awning":    get_mat("M_Kit_Awning",      (0.16, 0.42, 0.48), metallic=0.35, roughness=0.55),
        "glass":     get_mat("M_Kit_Glass",       (0.14, 0.22, 0.30), metallic=0.20, roughness=0.10),
        "steel":     get_mat("M_Kit_Steel",       (0.18, 0.19, 0.21), metallic=0.85, roughness=0.38),
        "wood":      get_mat("M_Kit_Wood",        (0.32, 0.20, 0.11), roughness=0.76),
        "brass":     get_mat("M_Kit_Brass",       (0.84, 0.64, 0.22), metallic=0.90, roughness=0.28),
        "tank":      get_mat("M_Kit_TankBlack",   (0.05, 0.05, 0.06), metallic=0.10, roughness=0.45),
        "solar":     get_mat("M_Kit_Solar",       (0.05, 0.09, 0.22), metallic=0.65, roughness=0.18),
        "interior":  get_mat("M_Kit_Interior",    (0.06, 0.05, 0.05), roughness=0.92),
        "neon_em":   get_mat("M_Kit_Neon",        (0.15, 0.90, 1.00), roughness=0.20, emission=(0.15, 0.90, 1.00), em_str=5.0),
        "lamp_em":   get_mat("M_Kit_LampGlow",    (1.00, 0.88, 0.62), roughness=0.20, emission=(1.00, 0.85, 0.55), em_str=5.0),
        "asphalt":   get_mat("M_Kit_Asphalt",     (0.13, 0.13, 0.14), roughness=0.85),
        "paver":     get_mat("M_Kit_Paver",       (0.56, 0.53, 0.49), roughness=0.82),
        "sandstone": get_mat("M_Kit_Sandstone",   (0.76, 0.56, 0.42), roughness=0.82),
        "bark":      get_mat("M_Kit_Bark",        (0.24, 0.17, 0.12), roughness=0.90),
        "leaf_neem": get_mat("M_Kit_LeafNeem",    (0.14, 0.34, 0.10), roughness=0.68),
        "leaf_palm": get_mat("M_Kit_LeafPalm",    (0.16, 0.38, 0.12), roughness=0.60),
        "sign_face": get_mat("M_Kit_SignFace",    (0.20, 0.10, 0.22), roughness=0.45),
        "flag_saf":  get_mat("M_Kit_FlagSaffron", (0.98, 0.46, 0.08), roughness=0.72),
        "flag_wht":  get_mat("M_Kit_FlagWhite",   (0.95, 0.95, 0.94), roughness=0.72),
        "flag_grn":  get_mat("M_Kit_FlagGreen",   (0.08, 0.48, 0.20), roughness=0.72),
        "clock_em":  get_mat("M_Kit_ClockFace",   (0.98, 0.95, 0.85), roughness=0.25, emission=(0.98, 0.90, 0.72), em_str=2.2),
        "chai_tin":  get_mat("M_Kit_ChaiTin",     (0.68, 0.30, 0.14), metallic=0.35, roughness=0.58),
    }


def add_box(bm, cx, cy, cz, sx, sy, sz, rot_x=0, rot_y=0, rot_z=0, mat_idx=0):
    m = (Matrix.Translation((cx, cy, cz))
         @ Matrix.Rotation(math.radians(rot_z), 4, 'Z')
         @ Matrix.Rotation(math.radians(rot_y), 4, 'Y')
         @ Matrix.Rotation(math.radians(rot_x), 4, 'X')
         @ Matrix.Diagonal((sx, sy, sz, 1.0)))
    res = bmesh.ops.create_cube(bm, size=1.0, matrix=m)
    verts = set(res["verts"])
    for f in bm.faces:
        if all(v in verts for v in f.verts):
            f.material_index = mat_idx


def add_cyl(bm, p0, p1, r1, r2=None, segs=12, mat_idx=0):
    if r2 is None:
        r2 = r1
    a, b = Vector(p0), Vector(p1)
    d = b - a
    if d.length < 1e-5:
        return
    mid = (a + b) * 0.5
    q = d.to_track_quat('Z', 'Y').to_matrix().to_4x4()
    res = bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=segs, radius1=r1, radius2=r2, depth=d.length, matrix=Matrix.Translation(mid) @ q)
    verts = set(res["verts"])
    for f in bm.faces:
        if all(v in verts for v in f.verts):
            f.material_index = mat_idx


def finalize_and_export(name, bm, mats, out_path, bevel_w=0.015, smooth=False, box_uv_scale=0.35):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()

    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    for m in mats:
        obj.data.materials.append(m)

    if bevel_w > 0:
        mod = obj.modifiers.new("Bevel", 'BEVEL')
        mod.width = bevel_w
        mod.segments = 1
        mod.limit_method = 'ANGLE'
        mod.angle_limit = math.radians(38)
        bpy.context.view_layer.objects.active = obj
        bpy.ops.object.modifier_apply(modifier="Bevel")

    for p in obj.data.polygons:
        p.use_smooth = smooth

    # Clean box-projected world-scale UVs (even ~256 px/m texel density!)
    uv_layer = obj.data.uv_layers.new(name="UVMap")
    for poly in obj.data.polygons:
        n = poly.normal
        ax, ay, az = abs(n.x), abs(n.y), abs(n.z)
        for li in poly.loop_indices:
            v = obj.data.vertices[obj.data.loops[li].vertex_index].co
            if az >= ax and az >= ay:
                uv_layer.data[li].uv = (v.x * box_uv_scale, v.y * box_uv_scale)
            elif ax >= ay:
                uv_layer.data[li].uv = (v.y * box_uv_scale, v.z * box_uv_scale)
            else:
                uv_layer.data[li].uv = (v.x * box_uv_scale, v.z * box_uv_scale)

    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)

    bpy.ops.export_scene.fbx(
        filepath=out_path,
        use_selection=True,
        axis_forward='-Z',
        axis_up='Y',
        apply_unit_scale=True,
        apply_scale_options='FBX_SCALE_ALL',
        use_mesh_modifiers=True,
        mesh_smooth_type='FACE',
    )
    tris = sum(max(0, len(p.vertices) - 2) for p in obj.data.polygons)
    print(f"Exported {os.path.basename(out_path)} | tris={tris}")
    bpy.data.objects.remove(obj, do_unlink=True)
    bpy.data.meshes.remove(mesh, do_unlink=True)


# ============================================================
# 1. MODULAR BUILDING KIT (4m wide x 3m floor height, front faces +X!)
# ============================================================
def build_kit_pieces():
    reset_scene()
    P = make_palette()

    # A. SM_Bldg_Shopfront_Open (4m Y, 3m Z, depth 0.55m X, front +X)
    bm = bmesh.new()
    # Backing dark interior recess
    add_box(bm, -0.35, 0.0, 1.35, 0.12, 3.60, 2.70, mat_idx=3)
    # Left/right bevelled pilasters + header lintel + floor threshold
    add_box(bm, 0.0,  1.82, 1.50, 0.44, 0.36, 3.00, mat_idx=0)
    add_box(bm, 0.0, -1.82, 1.50, 0.44, 0.36, 3.00, mat_idx=0)
    add_box(bm, 0.0,  0.00, 2.72, 0.44, 4.00, 0.56, mat_idx=0)
    add_box(bm, 0.05, 0.00, 0.14, 0.52, 4.00, 0.28, mat_idx=1)  # raised plinth step
    # Raised rolled shutter drum at top of opening
    add_box(bm, 0.02, 0.00, 2.34, 0.24, 3.30, 0.22, mat_idx=2)
    # Shop wooden display counter inside opening
    add_box(bm, -0.05, 0.00, 0.65, 0.42, 3.15, 0.08, mat_idx=5)
    add_box(bm, -0.10, 0.00, 0.38, 0.34, 3.10, 0.48, mat_idx=1)
    # Sloped corrugated tin awning projecting outward toward +X
    add_box(bm, 0.62, 0.00, 2.52, 1.10, 3.85, 0.05, rot_y=16, mat_idx=4)
    for ry in (-1.65, -0.55, 0.55, 1.65):
        add_box(bm, 0.62, ry, 2.55, 1.08, 0.05, 0.05, rot_y=16, mat_idx=6)
    # Cornice molding lip
    add_box(bm, 0.26, 0.00, 2.94, 0.16, 4.04, 0.14, mat_idx=1)
    finalize_and_export("SM_Bldg_Shopfront_Open", bm,
                        [P["wall"], P["trim"], P["shutter"], P["interior"], P["awning"], P["wood"], P["steel"]],
                        os.path.join(OUT_BLDG, "SM_Bldg_Shopfront_Open.fbx"), bevel_w=0.015)

    # B. SM_Bldg_Shopfront_Closed (corrugated shutter slats lowered!)
    bm = bmesh.new()
    add_box(bm, 0.0,  1.82, 1.50, 0.44, 0.36, 3.00, mat_idx=0)
    add_box(bm, 0.0, -1.82, 1.50, 0.44, 0.36, 3.00, mat_idx=0)
    add_box(bm, 0.0,  0.00, 2.72, 0.44, 4.00, 0.56, mat_idx=0)
    add_box(bm, 0.05, 0.00, 0.14, 0.52, 4.00, 0.28, mat_idx=1)
    # Ribbed corrugated shutter slats
    add_box(bm, -0.02, 0.00, 1.32, 0.08, 3.30, 2.26, mat_idx=2)
    for i in range(18):
        add_box(bm, 0.03, 0.00, 0.30 + i * 0.12, 0.03, 3.28, 0.05, mat_idx=2)
    add_box(bm, 0.62, 0.00, 2.52, 1.10, 3.85, 0.05, rot_y=16, mat_idx=4)
    add_box(bm, 0.26, 0.00, 2.94, 0.16, 4.04, 0.14, mat_idx=1)
    finalize_and_export("SM_Bldg_Shopfront_Closed", bm,
                        [P["wall"], P["trim"], P["shutter"], P["awning"]],
                        os.path.join(OUT_BLDG, "SM_Bldg_Shopfront_Closed.fbx"), bevel_w=0.012)

    # C. SM_Bldg_Wall_Window (deeply recessed window, grille bars, Indian chhajja shade!)
    bm = bmesh.new()
    # Wall piers around central 1.6m x 1.35m window reveal
    add_box(bm, 0.0,  1.40, 1.50, 0.38, 1.20, 3.00, mat_idx=0)
    add_box(bm, 0.0, -1.40, 1.50, 0.38, 1.20, 3.00, mat_idx=0)
    add_box(bm, 0.0,  0.00, 0.45, 0.38, 1.64, 0.90, mat_idx=0)
    add_box(bm, 0.0,  0.00, 2.62, 0.38, 1.64, 0.76, mat_idx=0)
    # Recessed glass pane + steel frame + security grille bars
    add_box(bm, -0.10, 0.0, 1.57, 0.05, 1.58, 1.32, mat_idx=2)
    add_box(bm,  0.02, 0.0, 1.57, 0.06, 0.06, 1.32, mat_idx=3)
    for gy in (-0.52, -0.26, 0.26, 0.52):
        add_box(bm, 0.07, gy, 1.57, 0.025, 0.025, 1.32, mat_idx=3)
    for gz in (1.18, 1.57, 1.96):
        add_box(bm, 0.07, 0.0, gz, 0.025, 1.58, 0.025, mat_idx=3)
    # Classic Indian concrete chhajja rain overhang + window sill + cornice!
    add_box(bm, 0.42, 0.0, 2.30, 0.62, 1.96, 0.11, rot_y=8, mat_idx=1)
    add_box(bm, 0.26, 0.0, 0.88, 0.22, 1.82, 0.09, mat_idx=1)
    add_box(bm, 0.23, 0.0, 2.93, 0.14, 4.02, 0.14, mat_idx=1)
    finalize_and_export("SM_Bldg_Wall_Window", bm,
                        [P["wall"], P["trim"], P["glass"], P["steel"]],
                        os.path.join(OUT_BLDG, "SM_Bldg_Wall_Window.fbx"), bevel_w=0.014)

    # D. SM_Bldg_Wall_Balcony (cantilevered slab + railing + door + window!)
    bm = bmesh.new()
    add_box(bm, 0.0,  1.45, 1.50, 0.38, 1.10, 3.00, mat_idx=0)
    add_box(bm, 0.0, -1.45, 1.50, 0.38, 1.10, 3.00, mat_idx=0)
    add_box(bm, 0.0,  0.00, 2.62, 0.38, 1.84, 0.76, mat_idx=0)
    add_box(bm, 0.0, -0.45, 0.45, 0.38, 0.94, 0.90, mat_idx=0)
    # Balcony door (left) & window (right)
    add_box(bm, -0.10,  0.48, 1.12, 0.06, 0.86, 2.20, mat_idx=4)
    add_box(bm, -0.10, -0.45, 1.57, 0.05, 0.86, 1.32, mat_idx=2)
    # Cantilevered balcony slab + side brackets
    add_box(bm, 0.62, 0.0, 0.08, 1.10, 3.40, 0.16, mat_idx=1)
    # Tubular steel railing
    add_box(bm, 1.12, 0.0, 1.05, 0.06, 3.36, 0.06, mat_idx=3)
    add_box(bm, 1.12, 0.0, 0.56, 0.03, 3.36, 0.03, mat_idx=3)
    for ry in (-1.65, 1.65):
        add_box(bm, 0.62, ry, 1.05, 1.04, 0.06, 0.06, mat_idx=3)
    for ry in [round(-1.60 + i * 0.32, 2) for i in range(11)]:
        add_box(bm, 1.12, ry, 0.58, 0.03, 0.03, 0.92, mat_idx=3)
    add_box(bm, 0.23, 0.0, 2.93, 0.14, 4.02, 0.14, mat_idx=1)
    finalize_and_export("SM_Bldg_Wall_Balcony", bm,
                        [P["wall"], P["trim"], P["glass"], P["steel"], P["wood"]],
                        os.path.join(OUT_BLDG, "SM_Bldg_Wall_Balcony.fbx"), bevel_w=0.014)

    # E. SM_Bldg_Wall_Plain (with subtle pilaster & horizontal cornice band)
    bm = bmesh.new()
    add_box(bm, 0.0,  0.0, 1.50, 0.38, 4.00, 3.00, mat_idx=0)
    add_box(bm, 0.22, 0.0, 2.93, 0.12, 4.02, 0.14, mat_idx=1)
    add_box(bm, 0.21, 0.0, 0.08, 0.08, 4.00, 0.16, mat_idx=1)
    finalize_and_export("SM_Bldg_Wall_Plain", bm, [P["wall"], P["trim"]],
                        os.path.join(OUT_BLDG, "SM_Bldg_Wall_Plain.fbx"), bevel_w=0.014)

    # F. SM_Bldg_Parapet (roof edge wall with coping cap)
    bm = bmesh.new()
    add_box(bm, 0.0, 0.0, 0.48, 0.26, 4.00, 0.96, mat_idx=0)
    add_box(bm, 0.0, 0.0, 1.00, 0.34, 4.04, 0.10, mat_idx=1)
    finalize_and_export("SM_Bldg_Parapet", bm, [P["wall"], P["trim"]],
                        os.path.join(OUT_BLDG, "SM_Bldg_Parapet.fbx"), bevel_w=0.014)

    # G. SM_Bldg_RoofSlab (4m x 4m flat concrete terrace)
    bm = bmesh.new()
    add_box(bm, 0.0, 0.0, -0.10, 4.00, 4.00, 0.20, mat_idx=0)
    finalize_and_export("SM_Bldg_RoofSlab", bm, [P["concrete"]],
                        os.path.join(OUT_BLDG, "SM_Bldg_RoofSlab.fbx"), bevel_w=0.015)

    # H. SM_Bldg_WaterTank (iconic ribbed black Sintex-style rooftop tank on stand)
    bm = bmesh.new()
    # Steel legs
    for sx in (-0.42, 0.42):
        for sy in (-0.42, 0.42):
            add_box(bm, sx, sy, 0.22, 0.07, 0.07, 0.44, mat_idx=1)
    add_box(bm, 0.0, 0.0, 0.46, 1.08, 1.08, 0.06, mat_idx=1)
    # Ribbed cylindrical tank + domed lid
    add_cyl(bm, (0, 0, 0.49), (0, 0, 1.72), 0.56, 0.56, segs=20, mat_idx=0)
    for rz in (0.70, 0.95, 1.20, 1.45):
        add_cyl(bm, (0, 0, rz), (0, 0, rz + 0.06), 0.59, 0.59, segs=20, mat_idx=0)
    add_cyl(bm, (0, 0, 1.72), (0, 0, 1.84), 0.54, 0.22, segs=20, mat_idx=0)
    add_cyl(bm, (0, 0, 1.84), (0, 0, 1.92), 0.24, 0.24, segs=16, mat_idx=0)
    finalize_and_export("SM_Bldg_WaterTank", bm, [P["tank"], P["steel"]],
                        os.path.join(OUT_BLDG, "SM_Bldg_WaterTank.fbx"), bevel_w=0.008, smooth=True)

    # I. SM_Bldg_ACUnit (outdoor split AC condenser)
    bm = bmesh.new()
    add_box(bm, 0.0, 0.0, 0.30, 0.34, 0.82, 0.58, mat_idx=0)
    add_cyl(bm, (0.16, -0.14, 0.30), (0.20, -0.14, 0.30), 0.21, 0.21, segs=16, mat_idx=1)
    for gz in (0.12, 0.20, 0.28, 0.36, 0.44):
        add_box(bm, 0.175, 0.25, gz, 0.02, 0.22, 0.02, mat_idx=1)
    # Wall brackets
    add_box(bm, -0.04, -0.28, -0.02, 0.42, 0.05, 0.05, mat_idx=1)
    add_box(bm, -0.04,  0.28, -0.02, 0.42, 0.05, 0.05, mat_idx=1)
    finalize_and_export("SM_Bldg_ACUnit", bm, [P["trim"], P["steel"]],
                        os.path.join(OUT_BLDG, "SM_Bldg_ACUnit.fbx"), bevel_w=0.01)

    # J. SM_Bldg_SolarPanel (2172 calm-day rooftop solar panel)
    bm = bmesh.new()
    add_box(bm, 0.0, 0.0, 0.56, 1.35, 2.20, 0.05, rot_y=24, mat_idx=0)
    add_box(bm, 0.0, 0.0, 0.54, 1.42, 2.28, 0.04, rot_y=24, mat_idx=1)
    for sy in (-0.85, 0.85):
        add_box(bm, -0.35, sy, 0.34, 0.06, 0.06, 0.68, mat_idx=1)
        add_box(bm,  0.35, sy, 0.19, 0.06, 0.06, 0.38, mat_idx=1)
    finalize_and_export("SM_Bldg_SolarPanel", bm, [P["solar"], P["steel"]],
                        os.path.join(OUT_BLDG, "SM_Bldg_SolarPanel.fbx"), bevel_w=0.008)

    # K. SM_Bldg_Signboard (bevelled metal frame + UV-mapped front face for Hindi/English PNG!)
    bm = bmesh.new()
    add_box(bm, 0.0, 0.0, 0.0, 0.12, 3.60, 0.90, mat_idx=0)
    # Dedicated front face plane with clean 0..1 UVs facing +X
    v0 = bm.verts.new((0.068, -1.72, -0.40))
    v1 = bm.verts.new((0.068,  1.72, -0.40))
    v2 = bm.verts.new((0.068,  1.72,  0.40))
    v3 = bm.verts.new((0.068, -1.72,  0.40))
    f_sign = bm.faces.new((v0, v1, v2, v3))
    f_sign.material_index = 1
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new("SM_Bldg_Signboard")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new("SM_Bldg_Signboard", mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.data.materials.append(P["steel"])
    obj.data.materials.append(P["sign_face"])
    uv = obj.data.uv_layers.new(name="UVMap")
    for poly in obj.data.polygons:
        if poly.material_index == 1:
            for li in poly.loop_indices:
                v = obj.data.vertices[obj.data.loops[li].vertex_index].co
                uv.data[li].uv = ((v.y + 1.72) / 3.44, (v.z + 0.40) / 0.80)
        else:
            for li in poly.loop_indices:
                v = obj.data.vertices[obj.data.loops[li].vertex_index].co
                uv.data[li].uv = (v.y * 0.4, v.z * 0.4)
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT_BLDG, "SM_Bldg_Signboard.fbx"), use_selection=True, axis_forward='-Z', axis_up='Y', apply_unit_scale=True, apply_scale_options='FBX_SCALE_ALL')
    print("Exported SM_Bldg_Signboard.fbx")
    bpy.data.objects.remove(obj, do_unlink=True)
    bpy.data.meshes.remove(mesh, do_unlink=True)

    # L. SM_Bldg_NeonStrip (4m bevelled emissive bar with mounting brackets)
    bm = bmesh.new()
    add_box(bm, 0.04, 0.0, 0.0, 0.07, 3.80, 0.08, mat_idx=0)
    add_box(bm, -0.02, -1.4, 0.0, 0.08, 0.08, 0.12, mat_idx=1)
    add_box(bm, -0.02,  1.4, 0.0, 0.08, 0.08, 0.12, mat_idx=1)
    finalize_and_export("SM_Bldg_NeonStrip", bm, [P["neon_em"], P["steel"]],
                        os.path.join(OUT_BLDG, "SM_Bldg_NeonStrip.fbx"), bevel_w=0.012)

    # M. SM_Bldg_BladeSign (vertical cyberpunk blade sign projecting along +X)
    bm = bmesh.new()
    add_box(bm, 0.55, 0.0, 0.0, 0.80, 0.10, 2.60, mat_idx=1)
    add_box(bm, 0.55, 0.0, 0.0, 0.68, 0.13, 2.40, mat_idx=0)
    add_box(bm, 0.10, 0.0,  0.90, 0.24, 0.08, 0.08, mat_idx=1)
    add_box(bm, 0.10, 0.0, -0.90, 0.24, 0.08, 0.08, mat_idx=1)
    finalize_and_export("SM_Bldg_BladeSign", bm, [P["neon_em"], P["steel"]],
                        os.path.join(OUT_BLDG, "SM_Bldg_BladeSign.fbx"), bevel_w=0.012)


# ============================================================
# 2. ROADS & FOOTPATH TILES (1m x 1m normalized flat Z=0!)
# ============================================================
def build_road_tiles():
    reset_scene()
    P = make_palette()
    # SM_Road_Segment: top surface at EXACT Z=0.0 so Chaos vehicle physics stays unchanged!
    bm = bmesh.new()
    add_box(bm, 0.0, 0.0, -0.06, 1.0, 1.0, 0.12, mat_idx=0)
    finalize_and_export("SM_Road_Segment", bm, [P["asphalt"]],
                        os.path.join(OUT_ROAD, "SM_Road_Segment.fbx"), bevel_w=0.0, box_uv_scale=0.35)

    # SM_Footpath_Tile: raised 14cm paver slab with bevelled kerb
    bm = bmesh.new()
    add_box(bm, 0.0, 0.0, 0.07, 1.0, 1.0, 0.14, mat_idx=0)
    finalize_and_export("SM_Footpath_Tile", bm, [P["paver"]],
                        os.path.join(OUT_ROAD, "SM_Footpath_Tile.fbx"), bevel_w=0.015, box_uv_scale=0.50)


# ============================================================
# 3. HERO LANDMARK: SM_JhandaChowkPillar (Octagonal Clock & Flag Tower)
# ============================================================
def build_jhanda_chowk():
    reset_scene()
    P = make_palette()
    bm = bmesh.new()
    # 3-tier octagonal sandstone plinth
    add_cyl(bm, (0, 0, 0.00), (0, 0, 0.28), 3.90, 3.80, segs=8, mat_idx=1)
    add_cyl(bm, (0, 0, 0.28), (0, 0, 0.62), 3.20, 3.10, segs=8, mat_idx=0)
    add_cyl(bm, (0, 0, 0.62), (0, 0, 1.05), 2.15, 2.05, segs=8, mat_idx=1)
    # 8 iron perimeter bollards + top rail ring
    for i in range(8):
        ang = i * (math.pi / 4.0)
        px, py = math.cos(ang) * 3.45, math.sin(ang) * 3.45
        add_cyl(bm, (px, py, 0.28), (px, py, 1.18), 0.07, 0.055, segs=8, mat_idx=2)
        ang2 = (i + 1) * (math.pi / 4.0)
        qx, qy = math.cos(ang2) * 3.45, math.sin(ang2) * 3.45
        add_cyl(bm, (px, py, 1.08), (qx, qy, 1.08), 0.035, 0.035, segs=8, mat_idx=2)
    # Tapered octagonal sandstone tower shaft
    add_cyl(bm, (0, 0, 1.05), (0, 0, 5.20), 1.25, 0.92, segs=8, mat_idx=0)
    # Decorative cornice collar rings
    add_cyl(bm, (0, 0, 5.15), (0, 0, 5.45), 1.32, 1.32, segs=8, mat_idx=1)
    # 4-sided illuminated Clock Housing + 2172 cyan neon rim!
    add_box(bm, 0, 0, 6.25, 1.72, 1.72, 1.60, mat_idx=0)
    add_box(bm, 0, 0, 5.48, 1.86, 1.86, 0.08, mat_idx=3)  # neon lower band
    add_box(bm, 0, 0, 7.06, 1.86, 1.86, 0.08, mat_idx=3)  # neon upper band
    for rot_z in (0, 90, 180, 270):
        rad = math.radians(rot_z)
        cx, cy = math.cos(rad) * 0.88, math.sin(rad) * 0.88
        add_cyl(bm, (cx, cy, 6.25), (cx + math.cos(rad)*0.06, cy + math.sin(rad)*0.06, 6.25), 0.56, 0.56, segs=20, mat_idx=4)
        add_cyl(bm, (cx - math.cos(rad)*0.01, cy - math.sin(rad)*0.01, 6.25), (cx + math.cos(rad)*0.04, cy + math.sin(rad)*0.04, 6.25), 0.62, 0.62, segs=20, mat_idx=5)
    # Stepped dome cupola + brass finial + flag mast
    add_cyl(bm, (0, 0, 7.08), (0, 0, 7.65), 1.15, 0.68, segs=8, mat_idx=1)
    add_cyl(bm, (0, 0, 7.65), (0, 0, 8.20), 0.68, 0.22, segs=12, mat_idx=5)
    add_cyl(bm, (0, 0, 8.20), (0, 0, 12.60), 0.08, 0.045, segs=10, mat_idx=5)
    # Tricolour flag fluttering gently in +X breeze
    for band_idx, z_mid in ((6, 12.22), (7, 11.88), (8, 11.54)):
        add_box(bm, 0.92, 0.04, z_mid, 1.80, 0.03, 0.34, rot_z=5, mat_idx=band_idx)
    finalize_and_export("SM_JhandaChowkPillar", bm,
                        [P["sandstone"], P["concrete"], P["steel"], P["neon_em"], P["clock_em"], P["brass"],
                         P["flag_saf"], P["flag_wht"], P["flag_grn"]],
                        os.path.join(OUT_LM, "SM_JhandaChowkPillar.fbx"), bevel_w=0.015, smooth=True)


# ============================================================
# 4. STREET PROPS & ORGANIC FOLIAGE (ZERO VOXELS!)
# ============================================================
def build_props_and_trees():
    reset_scene()
    P = make_palette()

    # A. SM_Prop_StreetLamp (slim curved gooseneck pole + LED head + subtle neon ring!)
    bm = bmesh.new()
    add_cyl(bm, (0, 0, 0.0), (0, 0, 0.65), 0.16, 0.11, segs=10, mat_idx=0)
    add_cyl(bm, (0, 0, 0.65), (0, 0, 5.80), 0.085, 0.055, segs=10, mat_idx=0)
    add_cyl(bm, (0, 0, 5.80), (0.55, 0, 6.25), 0.055, 0.045, segs=8, mat_idx=0)
    add_cyl(bm, (0.55, 0, 6.25), (1.45, 0, 6.32), 0.045, 0.040, segs=8, mat_idx=0)
    add_box(bm, 1.60, 0.0, 6.30, 0.56, 0.28, 0.10, mat_idx=0)
    add_box(bm, 1.60, 0.0, 6.23, 0.46, 0.20, 0.04, mat_idx=1)
    add_cyl(bm, (0, 0, 3.60), (0, 0, 3.72), 0.095, 0.095, segs=10, mat_idx=2)
    finalize_and_export("SM_Prop_StreetLamp", bm, [P["steel"], P["lamp_em"], P["neon_em"]],
                        os.path.join(OUT_PROP, "SM_Prop_StreetLamp.fbx"), bevel_w=0.008, smooth=True)

    # B. SM_Prop_ElectricPole (Indian concrete pole + crossarm + ceramic insulators)
    bm = bmesh.new()
    add_box(bm, 0, 0, 3.80, 0.24, 0.24, 7.60, mat_idx=0)
    add_box(bm, 0, 0, 6.90, 0.10, 1.85, 0.10, mat_idx=1)
    add_box(bm, 0, 0, 6.20, 0.10, 1.55, 0.10, mat_idx=1)
    for iy in (-0.75, -0.25, 0.25, 0.75):
        add_cyl(bm, (0, iy, 6.95), (0, iy, 7.18), 0.055, 0.035, segs=8, mat_idx=2)
    add_box(bm, 0.24, 0.0, 4.90, 0.34, 0.42, 0.56, mat_idx=1)  # junction box
    finalize_and_export("SM_Prop_ElectricPole", bm, [P["concrete"], P["steel"], P["trim"]],
                        os.path.join(OUT_PROP, "SM_Prop_ElectricPole.fbx"), bevel_w=0.01)

    # C. SM_Prop_ChaiStall (Bhola Chacha's iconic roadside chai tapri!)
    bm = bmesh.new()
    # 4 corner steel posts
    for sx in (-0.75, 0.75):
        for sy in (-1.30, 1.30):
            add_cyl(bm, (sx, sy, 0.0), (sx, sy, 2.30), 0.035, 0.035, segs=8, mat_idx=2)
    # Wooden counter box + top ledge + side shelf
    add_box(bm, 0.0, 0.0, 0.48, 1.15, 2.40, 0.92, mat_idx=0)
    add_box(bm, 0.08, 0.0, 0.96, 1.35, 2.55, 0.06, mat_idx=0)
    # Corrugated rust-orange tin roof angled slightly
    add_box(bm, 0.05, 0.0, 2.38, 2.15, 3.05, 0.07, rot_y=8, mat_idx=1)
    # Brass chai kettle + stove burner
    add_cyl(bm, (0.05, -0.35, 0.99), (0.05, -0.35, 1.07), 0.16, 0.16, segs=12, mat_idx=2)
    add_cyl(bm, (0.05, -0.35, 1.07), (0.05, -0.35, 1.34), 0.15, 0.11, segs=12, mat_idx=3)
    add_cyl(bm, (0.05,  0.45, 0.99), (0.05,  0.45, 1.24), 0.12, 0.12, segs=12, mat_idx=3)
    # Hanging glass jars / warm stall bulb + neon header bar
    add_box(bm, 0.86, 0.0, 2.14, 0.08, 2.25, 0.08, mat_idx=4)
    add_cyl(bm, (0.0, 0.0, 2.24), (0.0, 0.0, 2.04), 0.06, 0.06, segs=10, mat_idx=5)
    # Low wooden customer bench in front
    add_box(bm, 1.15, 0.0, 0.44, 0.38, 1.85, 0.06, mat_idx=0)
    for by in (-0.75, 0.75):
        add_box(bm, 1.15, by, 0.22, 0.32, 0.08, 0.44, mat_idx=2)
    finalize_and_export("SM_Prop_ChaiStall", bm,
                        [P["wood"], P["chai_tin"], P["steel"], P["brass"], P["neon_em"], P["lamp_em"]],
                        os.path.join(OUT_PROP, "SM_Prop_ChaiStall.fbx"), bevel_w=0.01)

    # D. SM_Prop_ThelaCart (classic 4-wheeled wooden Indian handcart)
    bm = bmesh.new()
    add_box(bm, 0.0, 0.0, 0.82, 1.25, 2.10, 0.10, mat_idx=0)
    # Side rails
    for sx in (-0.60, 0.60):
        add_box(bm, sx, 0.0, 0.94, 0.06, 2.12, 0.16, mat_idx=0)
    for sy in (-1.03, 1.03):
        add_box(bm, 0.0, sy, 0.94, 1.26, 0.06, 0.16, mat_idx=0)
    # Push handles
    for sx in (-0.42, 0.42):
        add_cyl(bm, (sx, -1.05, 0.82), (sx, -1.62, 0.88), 0.032, 0.030, segs=8, mat_idx=0)
    # 4 spoked iron wheels (radius 0.36m -> rests on Z=0!)
    for sx in (-0.68, 0.68):
        for sy in (-0.72, 0.72):
            add_cyl(bm, (sx - 0.04, sy, 0.36), (sx + 0.04, sy, 0.36), 0.36, 0.36, segs=16, mat_idx=1)
            add_cyl(bm, (sx - 0.06, sy, 0.36), (sx + 0.06, sy, 0.36), 0.10, 0.10, segs=10, mat_idx=1)
            add_box(bm, sx, sy, 0.58, 0.06, 0.08, 0.44, mat_idx=1)
    finalize_and_export("SM_Prop_ThelaCart", bm, [P["wood"], P["steel"]],
                        os.path.join(OUT_PROP, "SM_Prop_ThelaCart.fbx"), bevel_w=0.008)

    # E. SM_Prop_Bench
    bm = bmesh.new()
    for sx in (-0.82, 0.82):
        add_box(bm, sx, 0.0, 0.24, 0.10, 0.52, 0.48, mat_idx=1)
        add_box(bm, sx, -0.22, 0.66, 0.10, 0.08, 0.44, rot_x=-10, mat_idx=1)
    for i in range(4):
        add_box(bm, 0.0, -0.18 + i * 0.12, 0.48, 1.92, 0.09, 0.04, mat_idx=0)
    for i in range(3):
        add_box(bm, 0.0, -0.24 - i * 0.015, 0.62 + i * 0.11, 1.92, 0.04, 0.08, rot_x=-10, mat_idx=0)
    finalize_and_export("SM_Prop_Bench", bm, [P["wood"], P["concrete"]],
                        os.path.join(OUT_PROP, "SM_Prop_Bench.fbx"), bevel_w=0.008)

    # F. SM_Tree_Neem (sculpted organic multi-branch trunk + clustered leaf canopy — ZERO cubes!)
    bm = bmesh.new()
    rng = random.Random(2172)
    # Curved flared root trunk
    pts = [(0, 0, 0.0), (0.04, 0.02, 1.1), (-0.06, 0.05, 2.2), (0.02, -0.04, 3.3)]
    rads = [0.36, 0.25, 0.21, 0.17]
    for i in range(len(pts) - 1):
        add_cyl(bm, pts[i], pts[i+1], rads[i], rads[i+1], segs=10, mat_idx=0)
    # 5 main diverging limbs + sub-branches + organic leaf cluster blobs (icospheres slightly flattened)
    crown_base = Vector(pts[-1])
    for b_idx in range(5):
        ang = b_idx * (2 * math.pi / 5.0) + rng.uniform(-0.22, 0.22)
        elev = rng.uniform(0.55, 1.15)
        length = rng.uniform(2.2, 3.1)
        tip = crown_base + Vector((math.cos(ang) * length, math.sin(ang) * length, length * elev))
        add_cyl(bm, crown_base, tip, 0.13, 0.055, segs=8, mat_idx=0)
        # Cluster of organic rounded leaf tufts around tip & mid-branch
        for sub in range(3):
            offset = Vector((rng.uniform(-0.9, 0.9), rng.uniform(-0.9, 0.9), rng.uniform(-0.35, 0.65)))
            c_pos = tip + offset if sub < 2 else crown_base.lerp(tip, 0.68) + offset * 0.7
            rx, ry, rz = rng.uniform(1.15, 1.75), rng.uniform(1.10, 1.65), rng.uniform(0.65, 1.05)
            mat = Matrix.Translation(c_pos) @ Matrix.Diagonal((rx, ry, rz, 1.0))
            res = bmesh.ops.create_icosphere(bm, subdivisions=2, radius=1.0, matrix=mat)
            verts = set(res["verts"])
            for v in verts:
                # Subtle organic breakup noise so canopy is leafy, not smooth spheres
                v.co += Vector((rng.uniform(-0.14, 0.14), rng.uniform(-0.14, 0.14), rng.uniform(-0.10, 0.10)))
            for f in bm.faces:
                if all(v in verts for v in f.verts):
                    f.material_index = 1
    # Top crown dome
    res = bmesh.ops.create_icosphere(bm, subdivisions=2, radius=1.0, matrix=Matrix.Translation(crown_base + Vector((0, 0, 2.7))) @ Matrix.Diagonal((2.1, 2.0, 1.2, 1.0)))
    verts = set(res["verts"])
    for v in verts:
        v.co += Vector((rng.uniform(-0.16, 0.16), rng.uniform(-0.16, 0.16), rng.uniform(-0.12, 0.12)))
    for f in bm.faces:
        if all(v in verts for v in f.verts):
            f.material_index = 1
    finalize_and_export("SM_Tree_Neem", bm, [P["bark"], P["leaf_neem"]],
                        os.path.join(OUT_PROP, "SM_Tree_Neem.fbx"), bevel_w=0.0, smooth=True)

    # G. SM_Tree_Palm (Vice/sunny-city feel for Chowk & Jheel strip!)
    bm = bmesh.new()
    segs = 9
    prev = Vector((0, 0, 0))
    for k in range(1, segs + 1):
        t = k / segs
        cur = Vector((math.sin(t * 1.4) * 0.65, 0.0, t * 7.8))
        add_cyl(bm, prev, cur, 0.24 * (1 - t*0.42), 0.22 * (1 - t*0.42), segs=9, mat_idx=0)
        prev = cur
    top = prev
    for fi in range(10):
        ang = fi * (2 * math.pi / 10.0)
        dx, dy = math.cos(ang), math.sin(ang)
        perp = Vector((-dy, dx, 0.0))
        prev_l, prev_r = None, None
        for s in range(6):
            u = s / 5.0
            reach = u * 3.1
            arch_z = math.sin(u * math.pi * 0.85) * 0.9 - (u ** 2) * 1.35
            width = 0.34 * math.sin(max(0.08, u) * math.pi)
            mid = top + Vector((dx * reach, dy * reach, arch_z))
            vl = bm.verts.new(mid + perp * width)
            vr = bm.verts.new(mid - perp * width)
            if prev_l is not None:
                f = bm.faces.new((prev_l, prev_r, vr, vl))
                f.material_index = 1
            prev_l, prev_r = vl, vr
    finalize_and_export("SM_Tree_Palm", bm, [P["bark"], P["leaf_palm"]],
                        os.path.join(OUT_PROP, "SM_Tree_Palm.fbx"), bevel_w=0.0, smooth=True)


if __name__ == "__main__":
    build_kit_pieces()
    build_road_tiles()
    build_jhanda_chowk()
    build_props_and_trees()
    print("ALL PHASE 1 MODULAR KIT ASSETS EXPORTED SUCCESSFULLY!")
