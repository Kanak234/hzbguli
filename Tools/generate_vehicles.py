#!/usr/bin/env python3
"""
Hazaribagh Galiz — Procedural Skinned glTF 2.0 Chaos Vehicle Generator
Creates 5 original, rigged multi-material glTF 2.0 vehicles (Chassis + 4 Wheel bones)
ready for native UE 5.8 Interchange import into /Game/Vehicles/.
"""

import base64
import json
import math
import os
import struct

OUT_DIR = r"F:\Projects\HazaribaghGaliz\Data\Vehicles"


def make_box_geometry(cx, cy, cz, sx, sy, sz, joint_idx, mat_idx):
    """Build a 24-vertex (6-face) box in glTF Y-up meters, skinned to joint_idx."""
    hx, hy, hz = sx * 0.5, sy * 0.5, sz * 0.5
    # 6 faces: (normal, 4 corners)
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


def make_wheel_geometry(cx, cy, cz, radius, width, joint_idx, mat_idx, segs=12):
    """Build a cylinder along X (width) in glTF Y-up meters, skinned to wheel joint."""
    positions, normals, indices, joints, weights = [], [], [], [], []
    hw = width * 0.5
    for s in range(segs):
        a0 = (s / segs) * math.tau
        a1 = ((s + 1) / segs) * math.tau
        y0, z0 = math.cos(a0) * radius, math.sin(a0) * radius
        y1, z1 = math.cos(a1) * radius, math.sin(a1) * radius
        ny, nz = math.cos((a0 + a1) * 0.5), math.sin((a0 + a1) * 0.5)
        b = len(positions)
        positions.extend([
            (cx - hw, cy + y0, cz + z0),
            (cx + hw, cy + y0, cz + z0),
            (cx + hw, cy + y1, cz + z1),
            (cx - hw, cy + y1, cz + z1),
        ])
        normals.extend([(0, ny, nz)] * 4)
        joints.extend([(joint_idx, 0, 0, 0)] * 4)
        weights.extend([(1.0, 0.0, 0.0, 0.0)] * 4)
        indices.extend([b, b + 1, b + 2, b, b + 2, b + 3])
    return positions, normals, indices, joints, weights, mat_idx


def build_vehicle_gltf(filename: str, body_color, accent_color, chassis_parts, wheel_specs):
    """
    Create a rigged glTF 2.0 file with joints:
      0: Root
      1: Chassis
      2: Wheel_FL, 3: Wheel_FR, 4: Wheel_RL, 5: Wheel_RR
    Note: UE Interchange converts glTF (+Y up, +Z forward) to UE (+Z up, +X forward).
    """
    # Joint rest translations (in meters, glTF Y-up, Z-forward)
    # wheel_specs = [(name, x_lat, y_up, z_fwd, rad, width), ...]
    joint_defs = [
        ("Root",     [0.0, 0.0, 0.0], [1, 2, 3, 4, 5]),
        ("Chassis",  [0.0, 0.0, 0.0], []),
        ("Wheel_FL", [wheel_specs[0][1], wheel_specs[0][2], wheel_specs[0][3]], []),
        ("Wheel_FR", [wheel_specs[1][1], wheel_specs[1][2], wheel_specs[1][3]], []),
        ("Wheel_RL", [wheel_specs[2][1], wheel_specs[2][2], wheel_specs[2][3]], []),
        ("Wheel_RR", [wheel_specs[3][1], wheel_specs[3][2], wheel_specs[3][3]], []),
    ]

    # Inverse bind matrices (column-major 4x4 translation^-1)
    ibm_bytes = bytearray()
    for name, pos, _ in joint_defs:
        tx, ty, tz = -pos[0], -pos[1], -pos[2]
        mat = [
            1, 0, 0, 0,
            0, 1, 0, 0,
            0, 0, 1, 0,
            tx, ty, tz, 1
        ]
        ibm_bytes.extend(struct.pack("<16f", *mat))

    # Build mesh primitives grouped by material (0=Body, 1=Accent/Glass, 2=Tire)
    all_parts = []
    for cx, cy, cz, sx, sy, sz, mat_idx in chassis_parts:
        all_parts.append(make_box_geometry(cx, cy, cz, sx, sy, sz, 1, mat_idx))
    for idx, (_, wx, wy, wz, rad, wid) in enumerate(wheel_specs):
        all_parts.append(make_wheel_geometry(wx, wy, wz, rad, wid, 2 + idx, 2))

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

    # Nodes 0..5 = Joints, Node 6 = Skinned Mesh
    nodes = []
    for name, pos, children in joint_defs:
        nd = {"name": name, "translation": pos}
        if children:
            nd["children"] = children
        nodes.append(nd)
    nodes.append({"name": "VehicleMesh", "mesh": 0, "skin": 0})

    gltf = {
        "asset": {"version": "2.0", "generator": "HazaribaghGaliz-VehicleGen"},
        "scene": 0,
        "scenes": [{"nodes": [0, 6]}],
        "nodes": nodes,
        "skins": [{"inverseBindMatrices": 0, "skeleton": 0, "joints": [0, 1, 2, 3, 4, 5]}],
        "meshes": [{"name": filename, "primitives": primitives}],
        "materials": [
            {"name": "M_Body", "pbrMetallicRoughness": {"baseColorFactor": body_color, "metallicFactor": 0.35, "roughnessFactor": 0.4}},
            {"name": "M_Accent", "pbrMetallicRoughness": {"baseColorFactor": accent_color, "metallicFactor": 0.1, "roughnessFactor": 0.3}},
            {"name": "M_Tire", "pbrMetallicRoughness": {"baseColorFactor": [0.06, 0.06, 0.07, 1.0], "metallicFactor": 0.05, "roughnessFactor": 0.85}},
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
    print(f"Generated {out_path}")


if __name__ == "__main__":
    # 1. Bhaukal Auto-Rickshaw (Iconic green lower body + yellow/black canopy)
    build_vehicle_gltf(
        "SK_AutoRickshaw.gltf",
        [0.06, 0.48, 0.20, 1.0], [0.95, 0.78, 0.08, 1.0],
        [
            (0.0, 0.55, 0.0, 1.32, 0.55, 2.35, 0),   # Lower green hull
            (0.0, 1.25, -0.15, 1.26, 0.85, 1.75, 1), # Yellow canopy roof
            (0.0, 1.05, 0.85, 1.15, 0.55, 0.12, 1),  # Front windshield cowl
        ],
        [
            ("Wheel_FL", -0.18, 0.26,  1.02, 0.26, 0.14),
            ("Wheel_FR",  0.18, 0.26,  1.02, 0.26, 0.14),
            ("Wheel_RL", -0.65, 0.26, -0.95, 0.26, 0.16),
            ("Wheel_RR",  0.65, 0.26, -0.95, 0.26, 0.16),
        ],
    )

    # 2. Gali 150 Commuter/Sport Bike
    build_vehicle_gltf(
        "SK_Bike.gltf",
        [0.85, 0.14, 0.14, 1.0], [0.15, 0.17, 0.22, 1.0],
        [
            (0.0, 0.68, 0.05, 0.36, 0.42, 1.45, 0),  # Red fuel tank & frame
            (0.0, 0.92, 0.58, 0.68, 0.10, 0.14, 1),  # Handlebars
            (0.0, 0.75, -0.45, 0.32, 0.16, 0.65, 1), # Seat
        ],
        [
            ("Wheel_FL", -0.10, 0.30,  0.76, 0.30, 0.10),
            ("Wheel_FR",  0.10, 0.30,  0.76, 0.30, 0.10),
            ("Wheel_RL", -0.10, 0.30, -0.76, 0.30, 0.12),
            ("Wheel_RR",  0.10, 0.30, -0.76, 0.30, 0.12),
        ],
    )

    # 3. Damodar Cruiser SUV
    build_vehicle_gltf(
        "SK_DamodarSUV.gltf",
        [0.88, 0.38, 0.08, 1.0], [0.12, 0.18, 0.26, 1.0],
        [
            (0.0, 0.68, 0.0, 1.82, 0.68, 4.10, 0),   # Main SUV body
            (0.0, 1.32, -0.25, 1.62, 0.62, 2.35, 1), # Cabin & tinted glasshouse
        ],
        [
            ("Wheel_FL", -0.84, 0.38,  1.42, 0.38, 0.24),
            ("Wheel_FR",  0.84, 0.38,  1.42, 0.38, 0.24),
            ("Wheel_RL", -0.84, 0.38, -1.42, 0.38, 0.24),
            ("Wheel_RR",  0.84, 0.38, -1.42, 0.38, 0.24),
        ],
    )

    # 4. Hazaribagh Police Cruiser
    build_vehicle_gltf(
        "SK_PoliceCruiser.gltf",
        [0.92, 0.94, 0.98, 1.0], [0.10, 0.24, 0.65, 1.0],
        [
            (0.0, 0.68, 0.0, 1.82, 0.68, 4.10, 0),   # White patrol body
            (0.0, 1.32, -0.22, 1.62, 0.60, 2.30, 1), # Blue police cabin stripe
            (0.0, 1.68, -0.15, 0.95, 0.14, 0.25, 1), # Lightbar mount
        ],
        [
            ("Wheel_FL", -0.84, 0.38,  1.42, 0.38, 0.24),
            ("Wheel_FR",  0.84, 0.38,  1.42, 0.38, 0.24),
            ("Wheel_RL", -0.84, 0.38, -1.42, 0.38, 0.24),
            ("Wheel_RR",  0.84, 0.38, -1.42, 0.38, 0.24),
        ],
    )

    # 5. Jheel Express City Bus
    build_vehicle_gltf(
        "SK_JheelBus.gltf",
        [0.95, 0.55, 0.12, 1.0], [0.92, 0.94, 0.98, 1.0],
        [
            (0.0, 1.15, 0.0, 2.35, 1.35, 8.40, 0),   # Saffron lower coach body
            (0.0, 2.20, 0.0, 2.30, 0.85, 8.20, 1),   # White upper window deck
        ],
        [
            ("Wheel_FL", -1.08, 0.52,  2.85, 0.52, 0.32),
            ("Wheel_FR",  1.08, 0.52,  2.85, 0.52, 0.32),
            ("Wheel_RL", -1.08, 0.52, -2.85, 0.52, 0.32),
            ("Wheel_RR",  1.08, 0.52, -2.85, 0.52, 0.32),
        ],
    )
