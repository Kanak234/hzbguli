"""
Headless Blender 5.3 export script for SK_AutoRickshaw (Bhaukal e-Auto 2172).
Why: Builds the exact 6-bone Chaos Vehicle rig (Root, Chassis, Wheel_FL/FR/RL/RR),
     bakes bevel modifiers, generates clean UVs, and exports glTF 2.0 (+X forward in UE 5.8).
Run: blender --background Art/Blender/SK_AutoRickshaw_Source.blend --python Tools/blender/export_auto_rickshaw.py
"""

import bpy
import math
import os
from mathutils import Vector

OUT_BLEND = r"F:\Projects\HazaribaghGaliz\Art\Blender\SK_AutoRickshaw.blend"
OUT_GLTF = r"F:\Projects\HazaribaghGaliz\Art\Export\Vehicles\SK_AutoRickshaw.gltf"

# Remove preview ground if present
if "_PreviewGround" in bpy.data.objects:
    bpy.data.objects.remove(bpy.data.objects["_PreviewGround"], do_unlink=True)

# Disconnect unbaked procedural noise so glTF exports clean PBR scalar values
for nm, rval in (("M_Auto_Green", 0.32), ("M_Auto_Yellow", 0.36)):
    m = bpy.data.materials.get(nm)
    if m and m.use_nodes:
        bsdf = m.node_tree.nodes.get("Principled BSDF")
        if bsdf:
            inp = bsdf.inputs["Roughness"]
            for lk in list(inp.links):
                m.node_tree.links.remove(lk)
            inp.default_value = rval

col = bpy.data.collections.get("AutoRickshaw") or bpy.context.scene.collection
ar_objs = [o for o in col.objects if o.type == 'MESH' and o.name.startswith("AR_")]
print(f"Found {len(ar_objs)} AR_* source mesh objects")

# Create exact 6-bone armature (Blender Z-up, +X fwd, +Y left -> glTF Y-up, +X fwd, -Z left)
arm_data = bpy.data.armatures.new("SK_AutoRickshaw_Armature")
arm_obj = bpy.data.objects.new("SK_AutoRickshaw", arm_data)
col.objects.link(arm_obj)

bpy.ops.object.select_all(action='DESELECT')
arm_obj.select_set(True)
bpy.context.view_layer.objects.active = arm_obj
bpy.ops.object.mode_set(mode='EDIT')

# Exact Section 5 wheel bone specs mapped from glTF (X, Y_up, Z_right) -> Blender (X, -Z_right, Y_up)
bones_spec = [
    ("Root",     (0.0,   0.0,  0.0),  (0.0,   0.0,  0.20), None),
    ("Chassis",  (0.0,   0.0,  0.0),  (0.30,  0.0,  0.0),  "Root"),
    ("Wheel_FL", (0.92,  0.48, 0.28), (0.92,  0.48, 0.45), "Root"),
    ("Wheel_FR", (0.92, -0.48, 0.28), (0.92, -0.48, 0.45), "Root"),
    ("Wheel_RL", (-0.92,  0.72, 0.28), (-0.92,  0.72, 0.45), "Root"),
    ("Wheel_RR", (-0.92, -0.72, 0.28), (-0.92, -0.72, 0.45), "Root"),
]
created = {}
for name, head, tail, parent_name in bones_spec:
    b = arm_data.edit_bones.new(name)
    b.head = Vector(head)
    b.tail = Vector(tail)
    b.roll = 0.0
    if parent_name:
        b.parent = created[parent_name]
    created[name] = b
bpy.ops.object.mode_set(mode='OBJECT')

# Bake modifiers, assign bone vertex groups, join into one multi-material skinned mesh
deps = bpy.context.evaluated_depsgraph_get()
baked_objs = []
for o in ar_objs:
    eo = o.evaluated_get(deps)
    me = bpy.data.meshes.new_from_object(eo, depsgraph=deps)
    me.name = o.name + "_Baked"
    new_o = bpy.data.objects.new(o.name + "_Baked", me)
    new_o.matrix_world = o.matrix_world.copy()
    col.objects.link(new_o)

    # Skinning: rear wheels to their respective wheel bones; body + central front wheel to Chassis
    # (prevents single central front wheel from orbiting around off-center physics bone Wheel_FL during steer)
    if o.name.startswith("AR_Wheel_RL"):
        bone_nm = "Wheel_RL"
    elif o.name.startswith("AR_Wheel_RR"):
        bone_nm = "Wheel_RR"
    else:
        bone_nm = "Chassis"
    vg = new_o.vertex_groups.new(name=bone_nm)
    vg.add(list(range(len(me.vertices))), 1.0, 'REPLACE')
    baked_objs.append(new_o)
    bpy.data.objects.remove(o, do_unlink=True)

bpy.ops.object.select_all(action='DESELECT')
for bo in baked_objs:
    bo.select_set(True)
bpy.context.view_layer.objects.active = baked_objs[0]
bpy.ops.object.join()

main_mesh = baked_objs[0]
main_mesh.name = "SK_AutoRickshaw_Mesh"
main_mesh.data.name = "SK_AutoRickshaw_Mesh"

bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
bpy.ops.object.mode_set(mode='EDIT')
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.01)
bpy.ops.object.mode_set(mode='OBJECT')

main_mesh.parent = arm_obj
mod = main_mesh.modifiers.new("Armature", 'ARMATURE')
mod.object = arm_obj

# Save final rigged .blend
os.makedirs(os.path.dirname(OUT_BLEND), exist_ok=True)
bpy.ops.wm.save_as_mainfile(filepath=OUT_BLEND)

# Export glTF 2.0 embedded
os.makedirs(os.path.dirname(OUT_GLTF), exist_ok=True)
bpy.ops.object.select_all(action='DESELECT')
arm_obj.select_set(True)
main_mesh.select_set(True)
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

verts = len(main_mesh.data.vertices)
tris = sum(max(0, len(p.vertices) - 2) for p in main_mesh.data.polygons)
size_kb = os.path.getsize(OUT_GLTF) / 1024.0
print(f"SUCCESS: Exported {OUT_GLTF} ({size_kb:.1f} KB) | verts={verts} tris={tris}")
for b in arm_data.bones:
    print(f"  Bone {b.name}: head_blender=({b.head_local.x:.3f}, {b.head_local.y:.3f}, {b.head_local.z:.3f}) -> glTF=({b.head_local.x:.3f}, {b.head_local.z:.3f}, {-b.head_local.y:.3f})")
