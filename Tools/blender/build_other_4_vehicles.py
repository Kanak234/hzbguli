"""
Reusable Blender 5.3 builder for the 4 remaining real-3D original vehicles in Hazaribagh Galiz v2.0!
Exact same bone hierarchy (Root -> Chassis, Wheel_FL, Wheel_FR, Wheel_RL, Wheel_RR), +X forward,
and EXACT wheel bone coordinates & radii as generate_vehicles.py so Chaos Vehicle physics work unchanged!

Builds & exports (glTF 2.0) + renders Docs/v2_assets/veh_{bike,suv,police,bus}.png:
  - SK_Bike.gltf          (Gali 150 Street Bike)
  - SK_DamodarSUV.gltf    (Damodar Cruiser Off-Road SUV)
  - SK_PoliceCruiser.gltf (Hazaribagh Police Patrol SUV)
  - SK_JheelBus.gltf      (Jheel Express 2172 City Bus)
"""
import math
import os
import bpy
import bmesh
from mathutils import Vector, Matrix

EXP_DIR = r"F:\Projects\HazaribaghGaliz\Art\Export\Vehicles"
REN_DIR = r"F:\Projects\HazaribaghGaliz\Docs\v2_assets"
os.makedirs(EXP_DIR, exist_ok=True)
os.makedirs(REN_DIR, exist_ok=True)


def clear_scene():
    bpy.ops.wm.read_homefile(use_empty=True)


def make_mat(name, color, roughness=0.42, metallic=0.15, emission=None, emission_strength=0.0):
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


def add_box(name, mat, center, size, bevel=0.025, rot=(0, 0, 0)):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co.x *= size[0]
        v.co.y *= size[1]
        v.co.z *= size[2]
    if bevel > 0.0:
        bmesh.ops.bevel(bm, geom=list(bm.edges), offset=min(bevel, min(size) * 0.35), segments=2, affect='EDGES', clamp_overlap=True)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    for p in mesh.polygons:
        p.use_smooth = False
    mesh.materials.append(mat)
    obj = bpy.data.objects.new(name, mesh)
    obj.location = center
    obj.rotation_euler = rot
    bpy.context.scene.collection.objects.link(obj)
    return obj


def add_cyl(name, mat, center, radius, depth, segs=24, rot=(math.pi * 0.5, 0, 0), bevel=0.0):
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=segs, radius1=radius, radius2=radius, depth=depth)
    if bevel > 0.0:
        bmesh.ops.bevel(bm, geom=list(bm.edges), offset=min(bevel, radius * 0.25, depth * 0.25), segments=2, affect='EDGES', clamp_overlap=True)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    for p in mesh.polygons:
        p.use_smooth = True
    mesh.materials.append(mat)
    obj = bpy.data.objects.new(name, mesh)
    obj.location = center
    obj.rotation_euler = rot
    bpy.context.scene.collection.objects.link(obj)
    return obj


def make_wheel_parts(prefix, pos, radius, width, m_tire, m_rim, m_chrome, num_spokes=5):
    """Builds a real bevelled rubber tire + protruding alloy rim + crisp spokes + center hub."""
    parts = []
    tire = add_cyl(f"{prefix}_Tire", m_tire, pos, radius, width, segs=32, rot=(math.pi * 0.5, 0, 0), bevel=min(0.032, width * 0.20))
    rim = add_cyl(f"{prefix}_Rim", m_rim, pos, radius * 0.62, width * 1.03, segs=24, rot=(math.pi * 0.5, 0, 0))
    hub = add_cyl(f"{prefix}_Hub", m_chrome, pos, radius * 0.20, width * 1.12, segs=16, rot=(math.pi * 0.5, 0, 0))
    parts.extend([tire, rim, hub])
    for s in range(num_spokes):
        a = 2.0 * math.pi * s / num_spokes
        ox = math.cos(a) * radius * 0.36
        oz = math.sin(a) * radius * 0.36
        sp = add_box(f"{prefix}_Spoke_{s}", m_chrome, (pos[0] + ox, pos[1], pos[2] + oz),
                     (radius * 0.50, width * 1.08, radius * 0.11), bevel=0.008, rot=(0, -a, 0))
        parts.append(sp)
    return parts


def rig_and_export(name, chassis_objs, wheel_specs):
    """
    Creates exact UE Chaos bone rig:
      Root (0,0,0) -> Chassis (0,0,0), Wheel_FL, Wheel_FR, Wheel_RL, Wheel_RR
    Skins chassis to Chassis bone, each wheel group to its matching Wheel_* bone,
    joins meshes cleanly, renders studio preview, and exports glTF 2.0!
    """
    arm_data = bpy.data.armatures.new(f"{name}_Arm")
    arm = bpy.data.objects.new(f"{name}_Arm", arm_data)
    bpy.context.scene.collection.objects.link(arm)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode='EDIT')

    root = arm_data.edit_bones.new("Root")
    root.head = (0, 0, 0); root.tail = (0, 0, 0.3)
    chassis_b = arm_data.edit_bones.new("Chassis")
    chassis_b.head = (0, 0, 0.2); chassis_b.tail = (0, 0, 0.6)
    chassis_b.parent = root

    for bname, pos, _ in wheel_specs:
        wb = arm_data.edit_bones.new(bname)
        wb.head = pos
        wb.tail = (pos[0], pos[1], pos[2] + 0.18)
        wb.parent = root
    bpy.ops.object.mode_set(mode='OBJECT')

    def skin_rigid(objs, bone_name):
        for o in objs:
            bpy.context.view_layer.objects.active = o
            bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
            vg = o.vertex_groups.new(name=bone_name)
            vg.add([v.index for v in o.data.vertices], 1.0, 'REPLACE')
            o.parent = arm
            mod = o.modifiers.new("Armature", 'ARMATURE')
            mod.object = arm

    skin_rigid(chassis_objs, "Chassis")
    all_objs = list(chassis_objs)
    for bname, _, wobjs in wheel_specs:
        skin_rigid(wobjs, bname)
        all_objs.extend(wobjs)

    # Render crisp 3/4 studio preview BEFORE export
    render_preview(name, all_objs)

    # Join all vehicle parts into a single multi-material skinned mesh
    bpy.ops.object.select_all(action='DESELECT')
    for o in all_objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = all_objs[0]
    bpy.ops.object.join()
    joined = bpy.context.view_layer.objects.active
    joined.name = name

    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    joined.select_set(True)
    bpy.context.view_layer.objects.active = arm

    out_path = os.path.join(EXP_DIR, f"{name}.gltf")
    bpy.ops.export_scene.gltf(
        filepath=out_path,
        export_format='GLTF_SEPARATE',
        use_selection=True,
        export_yup=True,
        export_apply=True,
        export_skins=True,
        export_all_influences=False,
        export_normals=True,
        export_materials='EXPORT',
    )
    print(f"[VEH EXPORT OK] {out_path} ({os.path.getsize(out_path)} bytes)")


def render_preview(name, objs):
    scene = bpy.context.scene
    scene.render.engine = 'BLENDER_EEVEE'
    scene.render.resolution_x = 800
    scene.render.resolution_y = 520
    scene.view_settings.view_transform = 'Standard'
    if not scene.world:
        scene.world = bpy.data.worlds.new("W")
    scene.world.use_nodes = True
    bg = scene.world.node_tree.nodes.get("Background")
    if bg:
        bg.inputs["Color"].default_value = (0.14, 0.16, 0.20, 1.0)
        bg.inputs["Strength"].default_value = 0.85

    pts = [o.matrix_world @ Vector(c) for o in objs for c in o.bound_box]
    bmin = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    bmax = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    center = (bmin + bmax) * 0.5
    diag = (bmax - bmin).length

    cd = bpy.data.cameras.new("Cam")
    cd.lens = 45
    cam = bpy.data.objects.new("Cam", cd)
    cam.location = center + Vector((diag * 0.88, -diag * 0.78, diag * 0.36))
    cam.rotation_euler = (center - cam.location).to_track_quat('-Z', 'Y').to_euler()
    scene.collection.objects.link(cam)
    scene.camera = cam

    for nm, off, e, col in [
        ("Key",  Vector((diag, -diag, diag * 1.1)), 420 * max(1.0, diag * 0.28), (1.0, 0.95, 0.86)),
        ("Fill", Vector((-diag, -diag * 0.5, diag * 0.6)), 180 * max(1.0, diag * 0.25), (0.76, 0.86, 1.0)),
        ("Rim",  Vector((-diag * 0.6, diag, diag * 0.9)), 240 * max(1.0, diag * 0.25), (0.95, 0.90, 1.0)),
    ]:
        ld = bpy.data.lights.new(nm, 'AREA')
        ld.energy = e; ld.size = diag * 0.6; ld.color = col
        lo = bpy.data.objects.new(nm, ld)
        lo.location = center + off
        lo.rotation_euler = (center - lo.location).to_track_quat('-Z', 'Y').to_euler()
        scene.collection.objects.link(lo)

    out_png = os.path.join(REN_DIR, f"veh_{name.lower()}.png")
    scene.render.filepath = out_png
    bpy.ops.render.render(write_still=True)


# ==============================================================================
# Shared Palette
# ==============================================================================
def common_mats():
    return dict(
        tire   = make_mat("M_Veh_Tire",   (0.05, 0.05, 0.055), roughness=0.88, metallic=0.02),
        rim    = make_mat("M_Veh_Rim",    (0.24, 0.26, 0.28), roughness=0.38, metallic=0.75),
        chrome = make_mat("M_Veh_Chrome", (0.82, 0.84, 0.86), roughness=0.14, metallic=0.95),
        dark   = make_mat("M_Veh_Dark",   (0.08, 0.09, 0.10), roughness=0.58, metallic=0.25),
        glass  = make_mat("M_Veh_Glass",  (0.09, 0.15, 0.20), roughness=0.06, metallic=0.20),
        head   = make_mat("M_Veh_Head",   (1.00, 0.94, 0.78), roughness=0.10, emission=(1.0, 0.94, 0.75), emission_strength=4.5),
        tail   = make_mat("M_Veh_Tail",   (0.85, 0.06, 0.05), roughness=0.18, emission=(0.95, 0.08, 0.05), emission_strength=3.5),
        amber  = make_mat("M_Veh_Amber",  (0.95, 0.52, 0.05), roughness=0.20, emission=(0.95, 0.52, 0.05), emission_strength=2.2),
        plate  = make_mat("M_Veh_Plate",  (0.92, 0.88, 0.72), roughness=0.45),
        seat   = make_mat("M_Veh_Seat",   (0.11, 0.09, 0.08), roughness=0.76),
    )


# ==============================================================================
# 1. GALI 150 BIKE (Wheel coords match generate_vehicles.py rotated: FL=(+0.76,-0.36,0.30))
# ==============================================================================
def make_loft_x(name, mat, slices, segs=20, closed_ends=True):
    """Smooth loft along X axis: slices = list of (x, cy, cz, ry, rz, flat_bottom)."""
    bm = bmesh.new()
    rings = []
    for (x, cy, cz, ry, rz, fb) in slices:
        ring = []
        for s in range(segs):
            a = 2.0 * math.pi * s / segs
            py = cy + math.cos(a) * ry
            pz = math.sin(a) * rz
            if fb and pz < -rz * 0.45:
                pz = -rz * 0.45
            ring.append(bm.verts.new((x, py, cz + pz)))
        rings.append(ring)
    for r0, r1 in zip(rings[:-1], rings[1:]):
        for s in range(segs):
            sn = (s + 1) % segs
            bm.faces.new((r0[s], r0[sn], r1[sn], r1[s]))
    if closed_ends:
        bm.faces.new(list(reversed(rings[0])))
        bm.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    for p in me.polygons:
        p.use_smooth = True
    me.materials.append(mat)
    o = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(o)
    return o


def make_fender_arc(name, mat, cx, cz, radius, width, ang_start, ang_end, segs=16, thick=0.018):
    """Smooth curved semicircular mudguard hugging tire contour cleanly."""
    bm = bmesh.new()
    prev = None
    for i in range(segs + 1):
        t = i / segs
        a = ang_start + (ang_end - ang_start) * t
        px = cx + math.cos(a) * radius
        pz = cz + math.sin(a) * radius
        nx = math.cos(a); nz = math.sin(a)
        r_ring = [
            bm.verts.new((px, -width * 0.5, pz)),
            bm.verts.new((px,  width * 0.5, pz)),
            bm.verts.new((px + nx * thick,  width * 0.44, pz + nz * thick)),
            bm.verts.new((px + nx * thick, -width * 0.44, pz + nz * thick)),
        ]
        if prev:
            for k in range(4):
                kn = (k + 1) % 4
                bm.faces.new((prev[k], prev[kn], r_ring[kn], r_ring[k]))
        prev = r_ring
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    for p in me.polygons:
        p.use_smooth = True
    me.materials.append(mat)
    o = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(o)
    return o


def build_bike():
    clear_scene()
    M = common_mats()
    m_red  = make_mat("M_Bike_Red", (0.76, 0.10, 0.09), roughness=0.26, metallic=0.35)
    m_sil  = make_mat("M_Bike_Silver", (0.68, 0.70, 0.74), roughness=0.26, metallic=0.82)
    m_cyan = make_mat("M_Bike_Cyan2172", (0.06, 0.90, 1.0), roughness=0.18, emission=(0.06, 0.90, 1.0), emission_strength=3.0)

    # Smooth sculpted teardrop fuel tank (ZERO stacked boxes!)
    tank = make_loft_x("Fuel_Tank", m_red, [
        (-0.12, 0.0, 0.76, 0.11, 0.08, True),
        ( 0.02, 0.0, 0.80, 0.17, 0.13, True),
        ( 0.22, 0.0, 0.84, 0.21, 0.16, True),
        ( 0.40, 0.0, 0.85, 0.18, 0.14, True),
        ( 0.50, 0.0, 0.83, 0.09, 0.08, True),
    ], segs=24)
    # Contoured smooth dual saddle (dips behind tank, gently rises for pillion!)
    seat = make_loft_x("Seat_Rider", M["seat"], [
        (-0.68, 0.0, 0.79, 0.11, 0.055, True),
        (-0.46, 0.0, 0.76, 0.14, 0.068, True),
        (-0.22, 0.0, 0.73, 0.135, 0.065, True),
        (-0.04, 0.0, 0.74, 0.105, 0.058, True),
    ], segs=20)
    # Sleek rounded tail cowl behind pillion seat
    tail_cowl = make_loft_x("Tail_Cowl", m_red, [
        (-0.92, 0.0, 0.80, 0.075, 0.045, True),
        (-0.76, 0.0, 0.81, 0.125, 0.065, True),
        (-0.56, 0.0, 0.78, 0.135, 0.068, True),
    ], segs=20)
    # Smooth side engine cowling fairing
    engine_cowl = make_loft_x("Engine_Cowl", M["dark"], [
        (-0.30, 0.0, 0.46, 0.13, 0.13, True),
        ( 0.05, 0.0, 0.44, 0.16, 0.16, True),
        ( 0.28, 0.0, 0.46, 0.14, 0.14, True),
    ], segs=20)
    # Smooth curved arched mudguards hugging exact tire radii (0.30 + 0.038 = 0.338)
    fender_f = make_fender_arc("Mudguard_F", m_red, 0.76, 0.30, 0.338, 0.145, math.radians(52), math.radians(150), segs=18, thick=0.018)
    fender_r = make_fender_arc("Mudguard_R", M["dark"], -0.76, 0.30, 0.342, 0.165, math.radians(48), math.radians(136), segs=18, thick=0.018)
    # Smooth tapered exhaust muffler + chrome heat shield
    muffler = make_loft_x("Exhaust_Muffler", M["chrome"], [
        (-0.84, 0.16, 0.42, 0.058, 0.058, False),
        (-0.46, 0.16, 0.38, 0.054, 0.054, False),
        (-0.18, 0.15, 0.35, 0.032, 0.032, False),
        ( 0.10, 0.13, 0.36, 0.026, 0.026, False),
    ], segs=18)
    # Subtle 2172 cyan accent curves along tank flanks
    stripe_l = add_cyl("Tank_StripL", m_cyan, (0.20, -0.19, 0.80), 0.012, 0.44, segs=10, rot=(0, math.pi * 0.5 - 0.10, 0))
    stripe_r = add_cyl("Tank_StripR", m_cyan, (0.20,  0.19, 0.80), 0.012, 0.44, segs=10, rot=(0, math.pi * 0.5 - 0.10, 0))

    c = [
        tank, seat, tail_cowl, engine_cowl, fender_f, fender_r, muffler, stripe_l, stripe_r,
        add_cyl("Frame_Top", m_sil, (0.04, 0.0, 0.66), 0.036, 1.06, segs=14, rot=(0, math.pi * 0.5, 0)),
        add_cyl("Frame_Down", m_sil, (0.34, 0.0, 0.56), 0.030, 0.58, segs=12, rot=(0, 0.62, 0)),
        add_cyl("Swingarm_L", m_sil, (-0.42, -0.10, 0.34), 0.024, 0.66, segs=12, rot=(0, math.pi * 0.5, 0)),
        add_cyl("Swingarm_R", m_sil, (-0.42,  0.10, 0.34), 0.024, 0.66, segs=12, rot=(0, math.pi * 0.5, 0)),
        add_cyl("Fork_L", M["chrome"], (0.64, -0.11, 0.64), 0.026, 0.78, segs=16, rot=(0, -0.34, 0)),
        add_cyl("Fork_R", M["chrome"], (0.64,  0.11, 0.64), 0.026, 0.78, segs=16, rot=(0, -0.34, 0)),
        add_cyl("Handlebar", M["chrome"], (0.46, 0.0, 1.01), 0.016, 0.74, segs=14, rot=(math.pi * 0.5, 0, 0)),
        add_cyl("Grip_L", M["dark"], (0.46, -0.34, 1.01), 0.025, 0.13, segs=14, rot=(math.pi * 0.5, 0, 0)),
        add_cyl("Grip_R", M["dark"], (0.46,  0.34, 1.01), 0.025, 0.13, segs=14, rot=(math.pi * 0.5, 0, 0)),
        add_cyl("MirrorStalk_L", M["chrome"], (0.46, -0.26, 1.11), 0.008, 0.18, segs=10, rot=(0.25, 0, 0)),
        add_cyl("MirrorStalk_R", M["chrome"], (0.46,  0.26, 1.11), 0.008, 0.18, segs=10, rot=(-0.25, 0, 0)),
        add_cyl("Mirror_L", M["dark"], (0.46, -0.31, 1.19), 0.052, 0.022, segs=16, rot=(0, math.pi * 0.5, 0)),
        add_cyl("Mirror_R", M["dark"], (0.46,  0.31, 1.19), 0.052, 0.022, segs=16, rot=(0, math.pi * 0.5, 0)),
        add_cyl("Head_Shell", M["dark"], (0.66, 0.0, 0.89), 0.112, 0.14, segs=22, rot=(0, math.pi * 0.5, 0)),
        add_cyl("Head_Ring", M["chrome"], (0.72, 0.0, 0.89), 0.114, 0.025, segs=22, rot=(0, math.pi * 0.5, 0)),
        add_cyl("Head_Lens", M["head"], (0.73, 0.0, 0.89), 0.096, 0.032, segs=22, rot=(0, math.pi * 0.5, 0)),
        add_cyl("Ind_FL", M["amber"], (0.65, -0.17, 0.84), 0.026, 0.048, segs=12, rot=(0, math.pi * 0.5, 0)),
        add_cyl("Ind_FR", M["amber"], (0.65,  0.17, 0.84), 0.026, 0.048, segs=12, rot=(0, math.pi * 0.5, 0)),
        add_cyl("Tail_Lamp", M["tail"], (-0.93, 0.0, 0.79), 0.042, 0.04, segs=16, rot=(0, math.pi * 0.5, 0)),
        add_box("Plate_R", M["plate"], (-0.95, 0.0, 0.64), (0.02, 0.22, 0.10), bevel=0.004),
    ]
    ws = [
        ("Wheel_FL", ( 0.76, -0.36, 0.30), make_wheel_parts("BikeFL", ( 0.76, 0.0, 0.30), 0.30, 0.11, M["tire"], M["rim"], M["chrome"], 6)),
        ("Wheel_FR", ( 0.76,  0.36, 0.30), []),
        ("Wheel_RL", (-0.76, -0.36, 0.30), make_wheel_parts("BikeRL", (-0.76, 0.0, 0.30), 0.30, 0.13, M["tire"], M["rim"], M["chrome"], 6)),
        ("Wheel_RR", (-0.76,  0.36, 0.30), []),
    ]
    rig_and_export("SK_Bike", c, ws)


# ==============================================================================
# 2. DAMODAR CRUISER SUV (Wheel bones: ±1.38, ±0.88, 0.38)
# ==============================================================================
def build_suv():
    clear_scene()
    M = common_mats()
    m_body = make_mat("M_SUV_Rust", (0.76, 0.29, 0.07), roughness=0.32, metallic=0.28)
    m_cyan = make_mat("M_SUV_2172", (0.08, 0.92, 1.0), roughness=0.2, emission=(0.08, 0.92, 1.0), emission_strength=2.8)

    c = [
        add_box("Body_Lower", m_body, (0.0, 0.0, 0.68), (4.06, 1.84, 0.68), bevel=0.09),
        add_box("Hood", m_body, (1.28, 0.0, 1.00), (1.36, 1.72, 0.22), bevel=0.07, rot=(0, 0.04, 0)),
        add_box("Cabin_Upper", m_body, (-0.48, 0.0, 1.38), (2.28, 1.66, 0.72), bevel=0.08),
        add_box("Glass_Wrap", M["glass"], (-0.44, 0.0, 1.36), (2.14, 1.71, 0.44), bevel=0.03),
        add_box("Windshield_F", M["glass"], (0.72, 0.0, 1.34), (0.14, 1.54, 0.56), bevel=0.02, rot=(0, -0.36, 0)),
        add_box("Bumper_F", M["dark"], (2.06, 0.0, 0.44), (0.20, 1.90, 0.24), bevel=0.05),
        add_box("Bumper_R", M["dark"], (-2.06, 0.0, 0.44), (0.20, 1.90, 0.24), bevel=0.05),
        add_box("Grille", M["chrome"], (2.04, 0.0, 0.76), (0.06, 0.96, 0.30), bevel=0.02),
        add_box("Roof_Rack", M["dark"], (-0.45, 0.0, 1.78), (1.92, 1.36, 0.08), bevel=0.02),
        add_box("Roof_LED", m_cyan, (0.50, 0.0, 1.80), (0.06, 0.92, 0.05), bevel=0.01),
        add_cyl("Spare_Tire", M["tire"], (-2.12, 0.0, 0.96), 0.36, 0.24, rot=(0, math.pi * 0.5, 0), bevel=0.04),
        add_box("Spare_Hub", m_body, (-2.24, 0.0, 0.96), (0.04, 0.46, 0.46), bevel=0.08),
        add_box("Head_L", M["head"], (2.05, -0.66, 0.78), (0.08, 0.28, 0.16), bevel=0.02),
        add_box("Head_R", M["head"], (2.05,  0.66, 0.78), (0.08, 0.28, 0.16), bevel=0.02),
        add_box("Ind_L", M["amber"], (2.05, -0.84, 0.74), (0.06, 0.10, 0.10), bevel=0.015),
        add_box("Ind_R", M["amber"], (2.05,  0.84, 0.74), (0.06, 0.10, 0.10), bevel=0.015),
        add_box("Tail_L", M["tail"], (-2.05, -0.78, 0.84), (0.06, 0.18, 0.30), bevel=0.02),
        add_box("Tail_R", M["tail"], (-2.05,  0.78, 0.84), (0.06, 0.18, 0.30), bevel=0.02),
        add_box("Plate_F", M["plate"], (2.15, 0.0, 0.44), (0.03, 0.44, 0.11), bevel=0.004),
        add_box("Plate_R", M["plate"], (-2.15, 0.0, 0.44), (0.03, 0.44, 0.11), bevel=0.004),
    ]
    ws = [
        ("Wheel_FL", ( 1.38, -0.88, 0.38), make_wheel_parts("SUVFL", ( 1.38, -0.88, 0.38), 0.38, 0.26, M["tire"], M["rim"], M["chrome"], 5)),
        ("Wheel_FR", ( 1.38,  0.88, 0.38), make_wheel_parts("SUVFR", ( 1.38,  0.88, 0.38), 0.38, 0.26, M["tire"], M["rim"], M["chrome"], 5)),
        ("Wheel_RL", (-1.38, -0.88, 0.38), make_wheel_parts("SUVRL", (-1.38, -0.88, 0.38), 0.38, 0.26, M["tire"], M["rim"], M["chrome"], 5)),
        ("Wheel_RR", (-1.38,  0.88, 0.38), make_wheel_parts("SUVRR", (-1.38,  0.88, 0.38), 0.38, 0.26, M["tire"], M["rim"], M["chrome"], 5)),
    ]
    rig_and_export("SK_DamodarSUV", c, ws)


# ==============================================================================
# 3. HAZARIBAGH POLICE CRUISER (Wheel bones: ±1.38, ±0.86, 0.38)
# ==============================================================================
def build_police():
    clear_scene()
    M = common_mats()
    m_white = make_mat("M_Pol_White", (0.90, 0.92, 0.95), roughness=0.28, metallic=0.12)
    m_navy  = make_mat("M_Pol_Navy",  (0.06, 0.16, 0.48), roughness=0.35, metallic=0.18)
    m_redL  = make_mat("M_Pol_StrobeR", (0.95, 0.08, 0.08), roughness=0.10, emission=(1.0, 0.08, 0.08), emission_strength=6.0)
    m_bluL  = make_mat("M_Pol_StrobeB", (0.08, 0.32, 1.00), roughness=0.10, emission=(0.08, 0.35, 1.0), emission_strength=6.0)

    c = [
        add_box("Body_Lower", m_white, (0.0, 0.0, 0.66), (4.06, 1.82, 0.64), bevel=0.09),
        add_box("Stripe_Navy", m_navy, (0.0, 0.0, 0.68), (3.92, 1.86, 0.20), bevel=0.03),
        add_box("Cabin_Upper", m_white, (-0.42, 0.0, 1.32), (2.18, 1.64, 0.68), bevel=0.08),
        add_box("Glass_Wrap", M["glass"], (-0.40, 0.0, 1.30), (2.06, 1.69, 0.42), bevel=0.03),
        add_box("Windshield_F", M["glass"], (0.73, 0.0, 1.30), (0.14, 1.52, 0.54), bevel=0.02, rot=(0, -0.36, 0)),
        add_box("BullBar_F", M["dark"], (2.10, 0.0, 0.56), (0.16, 1.48, 0.44), bevel=0.04),
        add_box("Bumper_R", M["dark"], (-2.06, 0.0, 0.42), (0.18, 1.86, 0.22), bevel=0.05),
        add_box("Lightbar_Base", M["dark"], (-0.18, 0.0, 1.70), (0.28, 1.12, 0.08), bevel=0.02),
        add_box("Lightbar_Red", m_redL, (-0.18, -0.34, 1.75), (0.24, 0.44, 0.12), bevel=0.03),
        add_box("Lightbar_Blue", m_bluL, (-0.18,  0.34, 1.75), (0.24, 0.44, 0.12), bevel=0.03),
        add_box("Head_L", M["head"], (2.05, -0.66, 0.76), (0.08, 0.26, 0.15), bevel=0.02),
        add_box("Head_R", M["head"], (2.05,  0.66, 0.76), (0.08, 0.26, 0.15), bevel=0.02),
        add_box("Tail_L", M["tail"], (-2.05, -0.76, 0.80), (0.06, 0.18, 0.28), bevel=0.02),
        add_box("Tail_R", M["tail"], (-2.05,  0.76, 0.80), (0.06, 0.18, 0.28), bevel=0.02),
        add_box("Plate_F", M["plate"], (2.18, 0.0, 0.44), (0.03, 0.44, 0.11), bevel=0.004),
        add_box("Plate_R", M["plate"], (-2.15, 0.0, 0.44), (0.03, 0.44, 0.11), bevel=0.004),
    ]
    ws = [
        ("Wheel_FL", ( 1.38, -0.86, 0.38), make_wheel_parts("PolFL", ( 1.38, -0.86, 0.38), 0.38, 0.26, M["tire"], M["rim"], M["chrome"], 5)),
        ("Wheel_FR", ( 1.38,  0.86, 0.38), make_wheel_parts("PolFR", ( 1.38,  0.86, 0.38), 0.38, 0.26, M["tire"], M["rim"], M["chrome"], 5)),
        ("Wheel_RL", (-1.38, -0.86, 0.38), make_wheel_parts("PolRL", (-1.38, -0.86, 0.38), 0.38, 0.26, M["tire"], M["rim"], M["chrome"], 5)),
        ("Wheel_RR", (-1.38,  0.86, 0.38), make_wheel_parts("PolRR", (-1.38,  0.86, 0.38), 0.38, 0.26, M["tire"], M["rim"], M["chrome"], 5)),
    ]
    rig_and_export("SK_PoliceCruiser", c, ws)


# ==============================================================================
# 4. JHEEL EXPRESS 2172 BUS (Wheel bones: ±2.80, ±1.10, 0.52)
# ==============================================================================
def build_bus():
    clear_scene()
    M = common_mats()
    m_saf   = make_mat("M_Bus_Saffron", (0.86, 0.40, 0.08), roughness=0.38, metallic=0.14)
    m_cream = make_mat("M_Bus_Cream",   (0.88, 0.85, 0.78), roughness=0.42, metallic=0.06)
    m_dest  = make_mat("M_Bus_DestLED", (0.08, 0.90, 1.00), roughness=0.18, emission=(0.08, 0.90, 1.0), emission_strength=4.0)

    c = [
        add_box("Hull_Lower", m_saf, (0.0, 0.0, 1.08), (8.24, 2.38, 1.18), bevel=0.12),
        add_box("Hull_Upper", m_cream, (0.0, 0.0, 2.22), (8.16, 2.34, 1.24), bevel=0.14),
        add_box("RubRail", M["dark"], (0.0, 0.0, 1.62), (8.28, 2.42, 0.14), bevel=0.03),
        add_box("Glass_Sides", M["glass"], (-0.05, 0.0, 2.16), (7.64, 2.38, 0.74), bevel=0.03),
        add_box("Windshield_F", M["glass"], (4.06, 0.0, 2.08), (0.14, 2.16, 0.98), bevel=0.03),
        add_box("Dest_LED", m_dest, (4.09, 0.0, 2.66), (0.06, 1.48, 0.22), bevel=0.02),
        add_box("Roof_AC", m_cream, (0.35, 0.0, 2.94), (2.20, 1.56, 0.28), bevel=0.06),
        add_box("Bumper_F", M["dark"], (4.14, 0.0, 0.52), (0.18, 2.42, 0.28), bevel=0.05),
        add_box("Bumper_R", M["dark"], (-4.14, 0.0, 0.52), (0.18, 2.42, 0.28), bevel=0.05),
        add_box("Head_L", M["head"], (4.13, -0.86, 0.82), (0.08, 0.34, 0.18), bevel=0.02),
        add_box("Head_R", M["head"], (4.13,  0.86, 0.82), (0.08, 0.34, 0.18), bevel=0.02),
        add_box("Ind_L", M["amber"], (4.13, -1.06, 0.82), (0.06, 0.14, 0.16), bevel=0.015),
        add_box("Ind_R", M["amber"], (4.13,  1.06, 0.82), (0.06, 0.14, 0.16), bevel=0.015),
        add_box("Tail_L", M["tail"], (-4.13, -0.96, 0.94), (0.06, 0.22, 0.36), bevel=0.02),
        add_box("Tail_R", M["tail"], (-4.13,  0.96, 0.94), (0.06, 0.22, 0.36), bevel=0.02),
        add_box("Plate_F", M["plate"], (4.22, 0.0, 0.52), (0.03, 0.48, 0.12), bevel=0.004),
        add_box("Plate_R", M["plate"], (-4.22, 0.0, 0.52), (0.03, 0.48, 0.12), bevel=0.004),
    ]
    # Window pillar mullions along bus sides for crisp realistic coach look!
    for mx in (-3.0, -2.0, -1.0, 0.0, 1.0, 2.0, 3.0):
        c.append(add_box(f"Mullion_{mx:+.0f}", m_cream, (mx, 0.0, 2.16), (0.12, 2.40, 0.78), bevel=0.02))

    ws = [
        ("Wheel_FL", ( 2.80, -1.10, 0.52), make_wheel_parts("BusFL", ( 2.80, -1.10, 0.52), 0.52, 0.34, M["tire"], M["rim"], M["chrome"], 6)),
        ("Wheel_FR", ( 2.80,  1.10, 0.52), make_wheel_parts("BusFR", ( 2.80,  1.10, 0.52), 0.52, 0.34, M["tire"], M["rim"], M["chrome"], 6)),
        ("Wheel_RL", (-2.80, -1.10, 0.52), make_wheel_parts("BusRL", (-2.80, -1.10, 0.52), 0.52, 0.34, M["tire"], M["rim"], M["chrome"], 6)),
        ("Wheel_RR", (-2.80,  1.10, 0.52), make_wheel_parts("BusRR", (-2.80,  1.10, 0.52), 0.52, 0.34, M["tire"], M["rim"], M["chrome"], 6)),
    ]
    rig_and_export("SK_JheelBus", c, ws)


if __name__ == "__main__":
    build_bike()
    build_suv()
    build_police()
    build_bus()
    print("=== ALL 4 REAL-3D VEHICLES BUILT & EXPORTED ===")
