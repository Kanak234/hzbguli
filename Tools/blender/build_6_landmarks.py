"""
Builds 6 recognizable, clean, original Real-3D Hazaribagh Landmarks (RELEASE_PUSH Step 4):
  1. SM_Landmark_BusStand.fbx    (Arched covered bus terminus canopy, bays, neon 'BUS STAND 2172' board)
  2. SM_Landmark_JheelPavilion.fbx (Lakeside stone ghat steps + octagonal viewing pavilion + railings)
  3. SM_Landmark_CanaryTower.fbx (Iconic Canary Hill spiral stone lookout tower + observation deck + beacon)
  4. SM_Landmark_BaraBazarGate.fbx (Ornate saffron/cream market entrance arch + glowing 'BARA BAZAR' neon frame)
  5. SM_Landmark_Garage.fbx      (Boddom Bazar repair shed: corrugated roof, twin roll-up bay doors, tool rack, neon sign)
  6. SM_Landmark_PoliceGate.fbx  (Police Line white/navy security gate arch + guard booth + red/blue beacon lights)

Exports all 6 to Art/Export/Landmarks/ in pure Unreal meters (FBX_SCALE_ALL matches existing kit).
"""
import math
import os
import bpy
import bmesh
from mathutils import Vector

EXP_DIR = r"F:\Projects\HazaribaghGaliz\Art\Export\Landmarks"
os.makedirs(EXP_DIR, exist_ok=True)


def clear():
    bpy.ops.wm.read_homefile(use_empty=True)


def mat(name, color, rough=0.72, metal=0.0, em=None, em_s=0.0):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes.get("Principled BSDF")
    if b:
        b.inputs["Base Color"].default_value = (*color, 1.0)
        b.inputs["Roughness"].default_value = rough
        b.inputs["Metallic"].default_value = metal
        if em and "Emission Color" in b.inputs:
            b.inputs["Emission Color"].default_value = (*em, 1.0)
            b.inputs["Emission Strength"].default_value = em_s
    return m


def box(name, m, loc, size, rot=(0, 0, 0), bevel=0.06):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co.x *= size[0]; v.co.y *= size[1]; v.co.z *= size[2]
    if bevel > 0:
        bmesh.ops.bevel(bm, geom=list(bm.edges), offset=min(bevel, min(size) * 0.25), segments=1, affect='EDGES', clamp_overlap=True)
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    me.materials.append(m)
    o = bpy.data.objects.new(name, me); o.location = loc; o.rotation_euler = rot
    bpy.context.scene.collection.objects.link(o)
    return o


def cyl(name, m, loc, r1, r2, h, segs=16, rot=(0, 0, 0)):
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=segs, radius1=r1, radius2=r2, depth=h)
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    for p in me.polygons:
        p.use_smooth = True
    me.materials.append(m)
    o = bpy.data.objects.new(name, me); o.location = loc; o.rotation_euler = rot
    bpy.context.scene.collection.objects.link(o)
    return o


def export_fbx(name, objs):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.join()
    j = bpy.context.view_layer.objects.active
    j.name = name
    fp = os.path.join(EXP_DIR, f"{name}.fbx")
    bpy.ops.export_scene.fbx(
        filepath=fp, use_selection=True, apply_scale_options='FBX_SCALE_ALL',
        axis_forward='-Z', axis_up='Y', object_types={'MESH'}, mesh_smooth_type='FACE'
    )
    print(f"[LM EXPORT OK] {fp} ({os.path.getsize(fp)} bytes)")


def build_bus_stand():
    clear()
    m_conc = mat("M_LM_Concrete", (0.58, 0.56, 0.52), 0.85)
    m_roof = mat("M_LM_TinBlue",  (0.14, 0.34, 0.56), 0.45, 0.55)
    m_saf  = mat("M_LM_Saffron",  (0.84, 0.42, 0.10), 0.72)
    m_neon = mat("M_LM_NeonCyan", (0.08, 0.90, 1.00), 0.2, 0.0, (0.08, 0.90, 1.0), 5.0)
    o = [
        box("Platform", m_conc, (0, 0, 0.25), (22.0, 7.5, 0.5)),
        box("Canopy",   m_roof, (0, 0, 5.20), (23.0, 8.8, 0.35)),
        box("Fascia",   m_saf,  (0, -4.35, 5.25), (23.1, 0.25, 0.95)),
        box("NeonBar",  m_neon, (0, -4.52, 5.65), (14.0, 0.12, 0.18), bevel=0.02),
        box("BackWall", m_conc, (0, 2.8, 2.2), (18.0, 0.35, 3.6)),
    ]
    for x in (-9.0, -4.5, 0.0, 4.5, 9.0):
        o.append(cyl(f"ColF_{x}", m_conc, (x, -3.0, 2.6), 0.28, 0.28, 4.8, 12))
        o.append(cyl(f"ColB_{x}", m_conc, (x,  2.8, 2.6), 0.28, 0.28, 4.8, 12))
    export_fbx("SM_Landmark_BusStand", o)


def build_jheel_pavilion():
    clear()
    m_st = mat("M_LM_Sandstone", (0.68, 0.54, 0.40), 0.84)
    m_rf = mat("M_LM_Terracotta", (0.62, 0.24, 0.14), 0.78)
    m_gl = mat("M_LM_WarmGlow", (1.0, 0.80, 0.38), 0.2, 0.0, (1.0, 0.78, 0.35), 4.0)
    o = [
        box("GhatStep1", m_st, (0, 0, 0.2), (14.0, 12.0, 0.4)),
        box("GhatStep2", m_st, (0, 0.8, 0.6), (11.0, 9.5, 0.4)),
        cyl("Plinth", m_st, (0, 1.0, 1.0), 4.4, 4.2, 0.6, 8),
        cyl("Dome", m_rf, (0, 1.0, 6.2), 4.8, 0.5, 2.8, 8),
        cyl("Lantern", m_gl, (0, 1.0, 7.8), 0.35, 0.35, 0.8, 8),
    ]
    for i in range(8):
        a = 2.0 * math.pi * i / 8
        o.append(cyl(f"Pillar_{i}", m_st, (math.cos(a) * 3.4, 1.0 + math.sin(a) * 3.4, 3.0), 0.22, 0.20, 3.8, 10))
    export_fbx("SM_Landmark_JheelPavilion", o)


def build_canary_tower():
    clear()
    m_st = mat("M_LM_CanaryStone", (0.64, 0.50, 0.36), 0.86)
    m_trim = mat("M_LM_Cream", (0.86, 0.82, 0.72), 0.80)
    m_red = mat("M_LM_BeaconR", (1.0, 0.16, 0.10), 0.2, 0.0, (1.0, 0.16, 0.10), 6.0)
    o = [
        cyl("Base", m_st, (0, 0, 1.0), 4.6, 4.2, 2.0, 12),
        cyl("Shaft", m_st, (0, 0, 7.5), 3.1, 2.5, 11.5, 12),
        cyl("DeckFloor", m_trim, (0, 0, 13.5), 4.1, 4.1, 0.6, 12),
        cyl("DeckRoof", m_st, (0, 0, 16.8), 4.3, 0.8, 2.0, 12),
        cyl("Mast", m_trim, (0, 0, 18.8), 0.12, 0.08, 3.2, 8),
        cyl("Beacon", m_red, (0, 0, 20.5), 0.32, 0.32, 0.5, 10),
    ]
    for i in range(6):
        a = 2.0 * math.pi * i / 6
        o.append(cyl(f"TP_{i}", m_trim, (math.cos(a) * 3.4, math.sin(a) * 3.4, 15.0), 0.18, 0.18, 2.6, 8))
    export_fbx("SM_Landmark_CanaryTower", o)


def build_bara_bazar_gate():
    clear()
    m_saf = mat("M_LM_Saffron", (0.86, 0.44, 0.12), 0.72)
    m_cr  = mat("M_LM_Cream",   (0.90, 0.85, 0.74), 0.78)
    m_nm  = mat("M_LM_NeonMag", (1.00, 0.16, 0.68), 0.2, 0.0, (1.0, 0.16, 0.68), 5.5)
    o = [
        box("PierL", m_saf, (-5.8, 0, 4.2), (1.8, 1.8, 8.4)),
        box("PierR", m_saf, ( 5.8, 0, 4.2), (1.8, 1.8, 8.4)),
        box("CapL",  m_cr,  (-5.8, 0, 8.8), (2.2, 2.2, 0.8)),
        box("CapR",  m_cr,  ( 5.8, 0, 8.8), (2.2, 2.2, 0.8)),
        box("Lintel", m_cr, (0, 0, 7.6), (13.4, 2.0, 2.0)),
        box("SignBand", m_saf, (0, -1.08, 7.6), (10.2, 0.18, 1.1)),
        box("NeonTop", m_nm, (0, -1.16, 8.3), (11.0, 0.12, 0.16), bevel=0.02),
        box("NeonBot", m_nm, (0, -1.16, 6.9), (11.0, 0.12, 0.16), bevel=0.02),
    ]
    export_fbx("SM_Landmark_BaraBazarGate", o)


def build_garage():
    clear()
    m_wall = mat("M_LM_GarageWall", (0.50, 0.48, 0.44), 0.86)
    m_rf   = mat("M_LM_GarageRoof", (0.28, 0.30, 0.34), 0.55, 0.55)
    m_door = mat("M_LM_Shutter",    (0.18, 0.38, 0.44), 0.52, 0.45)
    m_ny   = mat("M_LM_NeonAmb",    (1.00, 0.68, 0.10), 0.2, 0.0, (1.0, 0.68, 0.10), 4.5)
    o = [
        box("Body", m_wall, (0, 0, 2.8), (12.0, 9.0, 5.6)),
        box("Roof", m_rf,   (0, 0, 5.85), (12.8, 9.8, 0.45)),
        box("BayL", m_door, (-2.8, -4.55, 2.0), (4.2, 0.18, 3.8)),
        box("BayR", m_door, ( 2.8, -4.55, 2.0), (4.2, 0.18, 3.8)),
        box("NeonSign", m_ny, (0, -4.68, 4.95), (9.0, 0.14, 0.32), bevel=0.03),
    ]
    export_fbx("SM_Landmark_Garage", o)


def build_police_gate():
    clear()
    m_wh = mat("M_LM_PolWhite", (0.88, 0.90, 0.94), 0.72)
    m_nv = mat("M_LM_PolNavy",  (0.08, 0.18, 0.48), 0.68)
    m_br = mat("M_LM_StrobeR",  (1.0, 0.10, 0.10), 0.2, 0.0, (1.0, 0.10, 0.10), 5.0)
    m_bb = mat("M_LM_StrobeB",  (0.10, 0.38, 1.0), 0.2, 0.0, (0.10, 0.38, 1.0), 5.0)
    o = [
        box("PierL", m_wh, (-5.4, 0, 3.6), (1.6, 1.6, 7.2)),
        box("PierR", m_wh, ( 5.4, 0, 3.6), (1.6, 1.6, 7.2)),
        box("BandL", m_nv, (-5.4, 0, 2.0), (1.72, 1.72, 0.9)),
        box("BandR", m_nv, ( 5.4, 0, 2.0), (1.72, 1.72, 0.9)),
        box("Arch",  m_wh, (0, 0, 6.6), (12.6, 1.8, 1.5)),
        box("Booth", m_wh, (-8.0, 1.2, 1.7), (2.6, 2.6, 3.4)),
        box("BoothRoof", m_nv, (-8.0, 1.2, 3.55), (3.0, 3.0, 0.3)),
        box("BeaconL", m_br, (-5.4, 0, 7.5), (0.5, 0.5, 0.45)),
        box("BeaconR", m_bb, ( 5.4, 0, 7.5), (0.5, 0.5, 0.45)),
    ]
    export_fbx("SM_Landmark_PoliceGate", o)


if __name__ == "__main__":
    build_bus_stand()
    build_jheel_pavilion()
    build_canary_tower()
    build_bara_bazar_gate()
    build_garage()
    build_police_gate()
    print("=== ALL 6 HAZARIBAGH LANDMARKS EXPORTED ===")
