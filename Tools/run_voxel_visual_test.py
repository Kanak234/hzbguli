#!/usr/bin/env python3
"""
Hazaribagh Galiz — Automated 4-Shot Voxel Verification Test
1. Launches packaged Shipping build with -VoxelVisualTest:
   - Docs/screenshots/voxel_jhanda_chowk.png   (Street level at Jhanda Chowk)
   - Docs/screenshots/voxel_bara_bazar.png     (Bara Bazar market stalls & awnings)
   - Docs/screenshots/voxel_jheel_sunset.png   (Hazaribagh Jheel promenade at Sunset)
   - Docs/screenshots/voxel_aerial_city.png    (High aerial view of whole 3,000+ building city)
2. Validates Docs/screenshots/voxel_test_report.json and every PNG pixel buffer.
3. FAILS if any shot has brightness > 0.90 or < 0.04, lacks structure/edges,
   any vehicle is non-upright on the road, < 1,000 buildings exist in city,
   or the player character uses a capsule/cylinder instead of blocky voxel limbs.
"""

import json
import os
import struct
import subprocess
import sys
import zlib

ROOT = r"F:\Projects\HazaribaghGaliz"
SHIPPING_EXE = os.path.join(ROOT, "Build", "Windows", "HazaribaghGaliz", "Binaries", "Win64", "HazaribaghGaliz-Win64-Shipping.exe")
SHOT_DIR = os.path.join(ROOT, "Docs", "screenshots")
REPORT_PATH = os.path.join(SHOT_DIR, "voxel_test_report.json")

SHOTS = [
    ("voxel_jhanda_chowk.png",  "Street level at Jhanda Chowk", 0.08),
    ("voxel_jhanda_night.png",  "Midnight visibility at Jhanda Chowk (23:30)", 0.12),
    ("voxel_bara_bazar.png",    "Bara Bazar market", 0.08),
    ("voxel_jheel_sunset.png",  "Hazaribagh Jheel at sunset", 0.08),
    ("voxel_district_sindur.png", "District expansion Sindur highway & forests", 0.08),
    ("voxel_aerial_city.png",   "High aerial view of whole city", 0.08),
]


def decode_png_rgb(path: str):
    with open(path, "rb") as f:
        data = f.read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"Invalid PNG header: {path}")
    pos = 8
    width = height = color_type = 0
    idat = bytearray()
    while pos < len(data):
        length = struct.unpack(">I", data[pos:pos + 4])[0]
        ctype = data[pos + 4:pos + 8]
        chunk = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if ctype == b"IHDR":
            width, height, _, color_type = struct.unpack(">IIBB", chunk[:10])
        elif ctype == b"IDAT":
            idat.extend(chunk)
        elif ctype == b"IEND":
            break

    raw = zlib.decompress(bytes(idat))
    bpp = 4 if color_type == 6 else 3
    stride = width * bpp
    pixels = bytearray(height * stride)

    def paeth(a, b, c):
        p = a + b - c
        pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
        if pa <= pb and pa <= pc:
            return a
        return b if pb <= pc else c

    idx = 0
    for y in range(height):
        flt = raw[idx]
        idx += 1
        row_start = y * stride
        prev_start = (y - 1) * stride
        for x in range(stride):
            val = raw[idx]
            idx += 1
            a = pixels[row_start + x - bpp] if x >= bpp else 0
            b = pixels[prev_start + x] if y > 0 else 0
            c = pixels[prev_start + x - bpp] if (y > 0 and x >= bpp) else 0
            if flt == 0:
                recon = val
            elif flt == 1:
                recon = (val + a) & 0xFF
            elif flt == 2:
                recon = (val + b) & 0xFF
            elif flt == 3:
                recon = (val + ((a + b) >> 1)) & 0xFF
            elif flt == 4:
                recon = (val + paeth(a, b, c)) & 0xFF
            else:
                raise ValueError(f"Unsupported PNG filter {flt}")
            pixels[row_start + x] = recon
    return width, height, bpp, pixels


def analyze_shot(path: str):
    w, h, bpp, px = decode_png_rgb(path)
    lum_sum = 0.0
    edge_sum = 0.0
    samples = 0
    edge_samples = 0
    stride = w * bpp
    for y in range(4, h - 4, 2):
        row = y * stride
        prev = (y - 2) * stride
        for x in range(4, w - 4, 2):
            off = row + x * bpp
            lum = (0.299 * px[off] + 0.587 * px[off + 1] + 0.114 * px[off + 2]) / 255.0
            lum_sum += lum
            samples += 1

            off_l = row + (x - 2) * bpp
            off_u = prev + x * bpp
            lum_l = (0.299 * px[off_l] + 0.587 * px[off_l + 1] + 0.114 * px[off_l + 2]) / 255.0
            lum_u = (0.299 * px[off_u] + 0.587 * px[off_u + 1] + 0.114 * px[off_u + 2]) / 255.0
            edge_sum += abs(lum - lum_l) + abs(lum - lum_u)
            edge_samples += 1
    return w, h, lum_sum / max(1, samples), edge_sum / max(1, edge_samples)


def main():
    os.makedirs(SHOT_DIR, exist_ok=True)
    for fname, _, _ in SHOTS:
        p = os.path.join(SHOT_DIR, fname)
        if os.path.exists(p):
            os.remove(p)
    if os.path.exists(REPORT_PATH):
        os.remove(REPORT_PATH)

    if not os.path.exists(SHIPPING_EXE):
        print(f"FAIL: Shipping exe missing at {SHIPPING_EXE}")
        sys.exit(1)

    print(f"Launching 6-shot Voxel District Shipping Visual Test: {SHIPPING_EXE}")
    proc = subprocess.run(
        [SHIPPING_EXE, "-VoxelVisualTest", "-windowed", "-ResX=1280", "-ResY=720"],
        cwd=os.path.dirname(SHIPPING_EXE),
        timeout=120,
    )
    print(f"Shipping process exited with code {proc.returncode}")

    if not os.path.exists(REPORT_PATH):
        print(f"FAIL: Telemetry report missing at {REPORT_PATH}")
        sys.exit(1)

    with open(REPORT_PATH, "r", encoding="utf-8") as f:
        report = json.load(f)
    print("Runtime Telemetry:", json.dumps(report, indent=2))

    failed = False
    if not report.get("player_blocky_humanoid", False):
        print("FAIL: Player character is NOT using blocky humanoid cube rig!")
        failed = True
    if report.get("non_upright_vehicles", 1) != 0 or report.get("total_vehicles", 0) < 5:
        print(f"FAIL: Vehicle upright/count check failed: {report}")
        failed = True
    if report.get("moving_ai_vehicles", 0) < 1:
        print(f"FAIL: Zero AI traffic vehicles actually moving on road: {report}")
        failed = True
    if report.get("total_city_buildings", 0) < 1000:
        print(f"FAIL: Fewer than 1,000 city buildings ({report.get('total_city_buildings')})!")
        failed = True
    if report.get("total_npcs", 0) < 15 or report.get("male_npcs", 0) < 2 or report.get("female_npcs", 0) < 2:
        print(f"FAIL: NPC count or gender diversity check failed ({report})!")
        failed = True

    for fname, label, min_bright in SHOTS:
        p = os.path.join(SHOT_DIR, fname)
        if not os.path.exists(p) or os.path.getsize(p) < 15000:
            print(f"FAIL: Screenshot missing or empty: {p}")
            failed = True
            continue
        w, h, mean_b, mean_e = analyze_shot(p)
        print(f"  [{label}] {fname} ({w}x{h}) -> Brightness={mean_b:.4f}, EdgeEnergy={mean_e:.4f}")
        if mean_b > 0.90 or mean_b < min_bright:
            print(f"FAIL: {fname} brightness {mean_b:.4f} out of range [{min_bright}..0.90]")
            failed = True
        if mean_e < 0.014:
            print(f"FAIL: {fname} lacks voxel edge/structural detail (EdgeEnergy={mean_e:.4f})")
            failed = True

    if failed:
        sys.exit(1)
    print("PASS: All 6 Voxel visual verification screenshots & structural assertions succeeded!")


if __name__ == "__main__":
    main()
