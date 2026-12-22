#!/usr/bin/env python3
"""
Hazaribagh Galiz — Procedural Skinned Voxel glTF 2.0 Chaos Vehicle Generator
Creates 5 original, rigged multi-material BLOCKY VOXEL glTF 2.0 vehicles
(Chassis + 4 Voxel Wheel bones) ready for native UE 5.8 Interchange import
into /Game/Vehicles/.

Every wheel center sits cleanly at y_up = wheel_radius so wheel bottoms rest
at y_up = 0.0 (UE Z = 0.0), preventing floating or tipping on flat voxel asphalt.
"""

import base64
import json
import os
import struct

OUT_DIR = r"F:\Projects\HazaribaghGaliz\Data\Vehicles"


def make_box_geometry(cx, cy, cz, sx, sy, sz, joint_idx, mat_idx):
    """Build a 24-vertex (6-face) crisp voxel box in glTF Y-up meters, skinned to joint_idx."""
    hx, hy, hz = sx * 0.5, sy * 0.5, sz * 0.5
    faces = [
        ((0, 0, 1),  [(-hx, -hy,  hz), ( hx, -hy,  hz), ( hx,  hy,  hz), (-hx,  hy,  hz)]),
        ((0, 0, -1), [( hx, -hy, -hz), (-hx, -hy, -hz), (-hx,  hy, -hz), ( hx,  hy, -hz)]),
        ((1, 0, 0),  [( hx, -hy,  hz), ( hx, -hy, -hz), ( hx,  hy, -hz), ( hx,  hy,  hz)]),
        ((-1, 0, 0), [(-hx, -hy, -hz), (-hx, -hy,  hz), (-hx,  hy,  hz), (-hx,  hy, -hz)]),
        ((0, 1, 0),  [(-hx,  hy,  hz), ( hx,  hy,  hz), ( hx,  hy, -hz), (-hx,  hy, -hz)]),
        ((0, -1, 0), [(-hx, -hy, -hz), ( hx, -hy, -hz), ( hx, -hy,  hz), (-hx, -hy,  hz)]),
    ]
    positions, normals, indices, joints, weights = [], [], [], [], []
    base = 0
    for n, corners in faces:
        for px, py, pz in corners:
            positions.append((px + cx, py + cy, pz + cz))
            normals.append(n)
            joints.append((joint_idx, 0, 0, 0))
            weights.append((1.0, 0.0, 0.0, 0.0))
        indices.extend([base, base + 1, base + 2, base, base + 2, base + 3])
        base += 4
    return positions, normals, indices, joints, weights, mat_idx


def append_voxel_wheel(all_parts, cx, cy, cz, radius, width, joint_idx, mat_tire=2, mat_hub=3):
    """Build a stepped blocky voxel wheel (crossed tire oct-block + grey pixel hubcap)."""
    d = radius * 2.0
    # Tall vertical voxel bar & wide horizontal voxel bar forming stepped blocky wheel silhouette
    all_parts.append(make_box_geometry(cx, cy, cz, width, d, d * 0.72, joint_idx, mat_tire))
    all_parts.append(make_box_geometry(cx, cy, cz, width, d * 0.72, d, joint_idx, mat_tire))
    # Bright grey voxel hubcap protruding slightly outside rim
    all_parts.append(make_box_geometry(cx, cy, cz, width * 1.12, d * 0.36, d * 0.36, joint_idx, mat_hub))


def build_vehicle_gltf(filename: str, body_color, accent_color, glass_color, chassis_parts, wheel_specs):
    """
    Create a rigged glTF 2.0 voxel vehicle with joints:
      0: Root
      1: Chassis
      2: Wheel_FL, 3: Wheel_FR, 4: Wheel_RL, 5: Wheel_RR
    Materials:
      0: M_Body, 1: M_Accent, 2: M_Tire, 3: M_GlassHub (trimmed grey/glass), 4: M_Headlamp
    """
    # v1.2 ROOT-CAUSE FIX (BUG-009): UE 5.8 Interchange glTF import maps (glTF X, Y, Z) -> (UE X, Z, Y).
    # Previously length was on glTF Z -> UE Y, so ALL 5 vehicles & wheel bones were 90 degrees sideways!
    # Rotating (x, y, z) -> (z, y, -x) puts length on glTF X -> UE +X (forward), width on glTF Z -> UE +Y (right),
    # height on glTF Y -> UE +Z (up), preserving det=+1 right-handed winding.
    def rot_v(x, y, z):
        return (z, y, -x)

    # Swap FL<->FR / RL<->RR labels after +90 deg Y-rotation so Wheel_FL is genuinely Front-Left (UE +X, -Y).
    swap_label = {"Wheel_FL": "Wheel_FR", "Wheel_FR": "Wheel_FL", "Wheel_RL": "Wheel_RR", "Wheel_RR": "Wheel_RL"}
    rot_wheels = []
    for name, wx, wy, wz, rad, wid in wheel_specs:
        rwx, rwy, rwz = rot_v(wx, wy, wz)
        rot_wheels.append((swap_label.get(name, name), rwx, rwy, rwz, rad, wid))
    rot_wheels.sort(key=lambda w: ["Wheel_FL", "Wheel_FR", "Wheel_RL", "Wheel_RR"].index(w[0]))

    joint_defs = [
        ("Root",     [0.0, 0.0, 0.0], [1, 2, 3, 4, 5]),
        ("Chassis",  [0.0, 0.0, 0.0], []),
        ("Wheel_FL", [rot_wheels[0][1], rot_wheels[0][2], rot_wheels[0][3]], []),
        ("Wheel_FR", [rot_wheels[1][1], rot_wheels[1][2], rot_wheels[1][3]], []),
        ("Wheel_RL", [rot_wheels[2][1], rot_wheels[2][2], rot_wheels[2][3]], []),
        ("Wheel_RR", [rot_wheels[3][1], rot_wheels[3][2], rot_wheels[3][3]], []),
    ]

    ibm_bytes = bytearray()
    for _, pos, _ in joint_defs:
        tx, ty, tz = -pos[0], -pos[1], -pos[2]
        mat = [
            1, 0, 0, 0,
            0, 1, 0, 0,
            0, 0, 1, 0,
            tx, ty, tz, 1
        ]
        ibm_bytes.extend(struct.pack("<16f", *mat))

    all_parts = []
    for cx, cy, cz, sx, sy, sz, mat_idx in chassis_parts:
        rcx, rcy, rcz = rot_v(cx, cy, cz)
        # Box sizes swap X and Z to match rotated orientation.
        all_parts.append(make_box_geometry(rcx, rcy, rcz, sz, sy, sx, 1, mat_idx))
    for idx, (_, wx, wy, wz, rad, wid) in enumerate(rot_wheels):
        # Wheel box helper expects width along X; rotate vertices & normals inside all_parts below.
        tmp_parts = []
        append_voxel_wheel(tmp_parts, 0.0, 0.0, 0.0, rad, wid, 2 + idx, mat_tire=2, mat_hub=3)
        for positions, normals, indices, joints, weights, mat_idx in tmp_parts:
            rpos = [tuple(map(sum, zip(rot_v(*p), (wx, wy, wz)))) for p in positions]
            rnrm = [rot_v(*n) for n in normals]
            all_parts.append((rpos, rnrm, indices, joints, weights, mat_idx))

    buf = bytearray(ibm_bytes)
    buffer_views = [{"buffer": 0, "byteOffset": 0, "byteLength": len(ibm_bytes)}]
    accessors = [{
        "bufferView": 0,
        "componentType": 5126,
        "count": len(joint_defs),
        "type": "MAT4",
    }]

    primitives = []
    for positions, normals, indices, joints, weights, mat_idx in all_parts:
        def append_view(raw_bytes, target=None):
            while len(buf) % 4 != 0:
                buf.append(0)
            off = len(buf)
            buf.extend(raw_bytes)
            bv = {"buffer": 0, "byteOffset": off, "byteLength": len(raw_bytes)}
            if target:
                bv["target"] = target
            buffer_views.append(bv)
            return len(buffer_views) - 1

        p_min = [min(p[k] for p in positions) for k in range(3)]
        p_max = [max(p[k] for p in positions) for k in range(3)]

        pos_bv = append_view(b"".join(struct.pack("<3f", *p) for p in positions), 34962)
        nrm_bv = append_view(b"".join(struct.pack("<3f", *n) for n in normals), 34962)
        jnt_bv = append_view(b"".join(struct.pack("<4B", *j) for j in joints), 34962)
        wgt_bv = append_view(b"".join(struct.pack("<4f", *w) for w in weights), 34962)
        idx_bv = append_view(b"".join(struct.pack("<H", i) for i in indices), 34963)

        p_acc = len(accessors); accessors.append({"bufferView": pos_bv, "componentType": 5126, "count": len(positions), "type": "VEC3", "min": p_min, "max": p_max})
        n_acc = len(accessors); accessors.append({"bufferView": nrm_bv, "componentType": 5126, "count": len(normals), "type": "VEC3"})
        j_acc = len(accessors); accessors.append({"bufferView": jnt_bv, "componentType": 5121, "count": len(joints), "type": "VEC4"})
        w_acc = len(accessors); accessors.append({"bufferView": wgt_bv, "componentType": 5126, "count": len(weights), "type": "VEC4"})
        i_acc = len(accessors); accessors.append({"bufferView": idx_bv, "componentType": 5123, "count": len(indices), "type": "SCALAR"})

        primitives.append({
            "attributes": {
                "POSITION": p_acc,
                "NORMAL": n_acc,
                "JOINTS_0": j_acc,
                "WEIGHTS_0": w_acc,
            },
            "indices": i_acc,
            "material": mat_idx,
        })

    nodes = []
    for name, pos, children in joint_defs:
        nd = {"name": name, "translation": pos}
        if children:
            nd["children"] = children
        nodes.append(nd)
    nodes.append({"name": "VoxelVehicleMesh", "mesh": 0, "skin": 0})

    gltf = {
        "asset": {"version": "2.0", "generator": "HazaribaghGaliz-VoxelVehicleGen"},
        "scene": 0,
        "scenes": [{"nodes": [0, 6]}],
        "nodes": nodes,
        "skins": [{"inverseBindMatrices": 0, "skeleton": 0, "joints": [0, 1, 2, 3, 4, 5]}],
        "meshes": [{"name": filename, "primitives": primitives}],
        "materials": [
            {"name": "M_Body",     "pbrMetallicRoughness": {"baseColorFactor": body_color,           "metallicFactor": 0.08, "roughnessFactor": 0.72}},
            {"name": "M_Accent",   "pbrMetallicRoughness": {"baseColorFactor": accent_color,         "metallicFactor": 0.05, "roughnessFactor": 0.65}},
            {"name": "M_Tire",     "pbrMetallicRoughness": {"baseColorFactor": [0.06, 0.06, 0.07, 1], "metallicFactor": 0.02, "roughnessFactor": 0.90}},
            {"name": "M_GlassHub", "pbrMetallicRoughness": {"baseColorFactor": glass_color,          "metallicFactor": 0.15, "roughnessFactor": 0.30}},
            {"name": "M_Lamp",     "pbrMetallicRoughness": {"baseColorFactor": [0.98, 0.92, 0.55, 1], "metallicFactor": 0.0, "roughnessFactor": 0.25}, "emissiveFactor": [0.9, 0.8, 0.35]},
        ],
        "buffers": [{
            "uri": "data:application/octet-stream;base64," + base64.b64encode(bytes(buf)).decode("ascii"),
            "byteLength": len(buf),
        }],
        "bufferViews": buffer_views,
        "accessors": accessors,
    }

    os.makedirs(OUT_DIR, exist_ok=True)
    out_path = os.path.join(OUT_DIR, filename)
    with open(out_path, "w", encoding="utf-8") as f:
        json.dump(gltf, f)
    print(f"Generated Voxel glTF: {out_path}")


if __name__ == "__main__":
    # 1. Bhaukal Auto-Rickshaw (Crisp green body + bright yellow voxel canopy + windshield + headlights)
    build_vehicle_gltf(
        "SK_AutoRickshaw.gltf",
        [0.05, 0.54, 0.22, 1.0], [0.96, 0.78, 0.06, 1.0], [0.42, 0.68, 0.84, 1.0],
        [
            (0.0, 0.48,  0.00, 1.40, 0.52, 2.30, 0),  # Lower green chassis box
            (0.0, 0.95,  0.98, 1.24, 0.46, 0.24, 0),  # Front cowling nose
            (0.0, 1.38,  0.88, 1.16, 0.42, 0.12, 3),  # Front voxel windshield
            (0.0, 1.62, -0.08, 1.34, 0.18, 2.00, 1),  # Iconic yellow canopy roof block
            (-0.58, 1.24, -0.92, 0.14, 0.62, 0.14, 1),# Rear left canopy pillar
            ( 0.58, 1.24, -0.92, 0.14, 0.62, 0.14, 1),# Rear right canopy pillar
            (-0.56, 1.24,  0.76, 0.14, 0.62, 0.14, 1),# Front left pillar
            ( 0.56, 1.24,  0.76, 0.14, 0.62, 0.14, 1),# Front right pillar
            (0.0, 0.84, -0.55, 1.14, 0.22, 0.46, 2),  # Passenger seat block
            (0.0, 0.78,  1.12, 0.28, 0.20, 0.08, 4),  # Center glowing voxel headlamp
        ],
        [
            # Wide front stabilizer axle (0.48m) ensures Chaos 4-wheel stability without tipping
            ("Wheel_FL", -0.48, 0.28,  0.92, 0.28, 0.16),
            ("Wheel_FR",  0.48, 0.28,  0.92, 0.28, 0.16),
            ("Wheel_RL", -0.72, 0.28, -0.92, 0.28, 0.18),
            ("Wheel_RR",  0.72, 0.28, -0.92, 0.28, 0.18),
        ],
    )

    # 2. Gali 150 Bike (Blocky street motorcycle with stable hidden/wide physics wheel bases)
    build_vehicle_gltf(
        "SK_Bike.gltf",
        [0.86, 0.14, 0.14, 1.0], [0.16, 0.18, 0.22, 1.0], [0.68, 0.72, 0.76, 1.0],
        [
            (0.0, 0.54,  0.00, 0.34, 0.34, 1.38, 1),  # Frame block
            (0.0, 0.80,  0.22, 0.38, 0.28, 0.54, 0),  # Crimson fuel tank voxel
            (0.0, 0.74, -0.44, 0.32, 0.16, 0.62, 2),  # Stepped black saddle
            (0.0, 1.00,  0.60, 0.76, 0.10, 0.12, 3),  # Handlebar cross-bar
            (0.0, 0.84,  0.74, 0.18, 0.18, 0.12, 4),  # Square voxel headlamp
        ],
        [
            ("Wheel_FL", -0.36, 0.30,  0.76, 0.30, 0.12),
            ("Wheel_FR",  0.36, 0.30,  0.76, 0.30, 0.12),
            ("Wheel_RL", -0.36, 0.30, -0.76, 0.30, 0.14),
            ("Wheel_RR",  0.36, 0.30, -0.76, 0.30, 0.14),
        ],
    )

    # 3. Damodar Cruiser SUV (Bold saffron-rust voxel offroader with spare tire & roof rack)
    build_vehicle_gltf(
        "SK_DamodarSUV.gltf",
        [0.90, 0.38, 0.08, 1.0], [0.16, 0.18, 0.22, 1.0], [0.46, 0.74, 0.88, 1.0],
        [
            (0.0, 0.64,  0.00, 1.88, 0.62, 4.10, 0),  # Lower main body
            (0.0, 0.34,  2.08, 1.84, 0.20, 0.14, 1),  # Front bumper
            (0.0, 0.34, -2.08, 1.84, 0.20, 0.14, 1),  # Rear bumper
            (0.0, 1.24, -0.35, 1.66, 0.58, 2.45, 0),  # Upper cabin box
            (0.0, 1.24, -0.35, 1.70, 0.38, 2.20, 3),  # Wraparound voxel window band
            (0.0, 1.58, -0.35, 1.40, 0.10, 1.90, 1),  # Roof rack block
            (-0.68, 0.72, 2.06, 0.24, 0.18, 0.06, 4), # Left headlight
            ( 0.68, 0.72, 2.06, 0.24, 0.18, 0.06, 4), # Right headlight
        ],
        [
            ("Wheel_FL", -0.88, 0.38,  1.38, 0.38, 0.26),
            ("Wheel_FR",  0.88, 0.38,  1.38, 0.38, 0.26),
            ("Wheel_RL", -0.88, 0.38, -1.38, 0.38, 0.26),
            ("Wheel_RR",  0.88, 0.38, -1.38, 0.38, 0.26),
        ],
    )

    # 4. Hazaribagh Police Cruiser (Crisp white patrol SUV + blue side stripes + red/blue lightbar)
    build_vehicle_gltf(
        "SK_PoliceCruiser.gltf",
        [0.94, 0.96, 0.98, 1.0], [0.10, 0.26, 0.68, 1.0], [0.42, 0.70, 0.88, 1.0],
        [
            (0.0, 0.62,  0.00, 1.86, 0.58, 4.10, 0),  # White patrol hull
            (0.0, 0.64,  0.00, 1.90, 0.20, 2.20, 1),  # Navy blue patrol stripe along doors
            (0.0, 1.20, -0.25, 1.64, 0.54, 2.30, 0),  # White cabin roof
            (0.0, 1.18, -0.25, 1.68, 0.34, 2.05, 3),  # Tinted police windows
            (-0.32, 1.54, -0.15, 0.44, 0.16, 0.26, 1),# Left lightbar block
            ( 0.32, 1.54, -0.15, 0.44, 0.16, 0.26, 4),# Right amber/strobe block
            (-0.68, 0.68,  2.06, 0.24, 0.16, 0.06, 4),# Headlights
            ( 0.68, 0.68,  2.06, 0.24, 0.16, 0.06, 4),
        ],
        [
            ("Wheel_FL", -0.86, 0.38,  1.38, 0.38, 0.26),
            ("Wheel_FR",  0.86, 0.38,  1.38, 0.38, 0.26),
            ("Wheel_RL", -0.86, 0.38, -1.38, 0.38, 0.26),
            ("Wheel_RR",  0.86, 0.38, -1.38, 0.38, 0.26),
        ],
    )

    # 5. Jheel Express City Bus (Saffron lower deck + cream upper body + voxel window band)
    build_vehicle_gltf(
        "SK_JheelBus.gltf",
        [0.95, 0.52, 0.10, 1.0], [0.94, 0.94, 0.90, 1.0], [0.36, 0.66, 0.84, 1.0],
        [
            (0.0, 1.10, 0.00, 2.38, 1.25, 8.20, 0),   # Saffron lower bus deck
            (0.0, 2.25, 0.00, 2.34, 1.05, 8.10, 1),   # Cream upper coach deck
            (0.0, 2.15, 0.00, 2.38, 0.62, 7.60, 3),   # Continuous voxel window strip
            (0.0, 2.86, 0.40, 1.60, 0.22, 1.20, 1),   # Rooftop AC unit voxel
            (0.0, 0.72, 4.12, 0.44, 0.22, 0.08, 4),   # Front destination sign / headlamp
        ],
        [
            ("Wheel_FL", -1.10, 0.52,  2.80, 0.52, 0.34),
            ("Wheel_FR",  1.10, 0.52,  2.80, 0.52, 0.34),
            ("Wheel_RL", -1.10, 0.52, -2.80, 0.52, 0.34),
            ("Wheel_RR",  1.10, 0.52, -2.80, 0.52, 0.34),
        ],
    )
