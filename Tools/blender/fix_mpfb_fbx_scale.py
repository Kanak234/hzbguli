"""
Loads existing SK_{Rana_Verma,NPC_Kurta,NPC_Saree}.fbx, verifies pure Unreal cm scale
(so RefBonePose in UE 5.8 has thigh=39cm, calf=41cm, head=11cm instead of 0.01x meters!),
and re-exports with clean FBX_SCALE_NONE!
"""
import os
import bpy

EXP_DIR = r"F:\Projects\HazaribaghGaliz\Art\Export\Characters"

def fix_one(name):
    src = os.path.join(EXP_DIR, f"{name}.fbx")
    dst = os.path.join(EXP_DIR, f"{name}_cm.fbx")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=src)

    arm = [o for o in bpy.data.objects if o.type == 'ARMATURE'][0]
    meshes = [o for o in bpy.data.objects if o.type == 'MESH']

    # Check current scale & bone lengths before fix
    b_head = arm.data.bones.get("head")
    b_foot = arm.data.bones.get("foot_l")
    print(f"[{name}] BEFORE arm.scale={tuple(round(v,4) for v in arm.scale)} head.z={b_head.head_local.z:.4f} foot.z={b_foot.head_local.z:.4f}")

    # Scale armature object to 100x and APPLY scale to both armature & meshes so UE sees real cm!
    # Also ensure scene unit_settings.scale_length = 0.01 so FBX exporter writes exact cm values.
    bpy.context.scene.unit_settings.system = 'METRIC'
    bpy.context.scene.unit_settings.scale_length = 0.01

    arm.scale = (100.0, 100.0, 100.0)
    bpy.context.view_layer.update()

    # Apply scale on armature & meshes together
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    for m in meshes:
        m.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)

    b_head2 = arm.data.bones.get("head")
    b_foot2 = arm.data.bones.get("foot_l")
    b_calf2 = arm.data.bones.get("calf_l")
    z_all = [(m.matrix_world @ v.co).z for m in meshes for v in m.data.vertices]
    print(f"[{name}] AFTER  arm.scale={tuple(round(v,4) for v in arm.scale)} head.z={b_head2.head_local.z:.1f} calf.z={b_calf2.head_local.z:.1f} foot.z={b_foot2.head_local.z:.1f} meshZ=({min(z_all):.1f},{max(z_all):.1f})")

    bpy.ops.export_scene.fbx(
        filepath=dst,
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
    print(f"[{name}] EXPORTED -> {dst} ({os.path.getsize(dst)} bytes)")

if __name__ == "__main__":
    for nm in ("SK_Rana_Verma", "SK_NPC_Kurta", "SK_NPC_Saree"):
        fix_one(nm)
