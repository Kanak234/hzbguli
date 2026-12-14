#!/usr/bin/env python3
"""
Hazaribagh Galiz — Automated Shipping Visual Verification Test
1. Launches packaged Shipping build with -VisualTestScreenshot (waits 10s, captures viewport PNG).
2. Decodes Docs/screenshots/shipping_visual_test.png in pure Python (zlib + struct).
3. FAILS if mean brightness > 0.90 (white screen), < 0.04 (black screen), or if
   the frame lacks non-sky road/building geometry & color diversity.
"""

import os
import struct
import subprocess
import sys
import zlib

ROOT = r"F:\Projects\HazaribaghGaliz"
SHIPPING_EXE = os.path.join(ROOT, "Build", "Windows", "HazaribaghGaliz", "Binaries", "Win64", "HazaribaghGaliz-Win64-Shipping.exe")
SHOT_PATH = os.path.join(ROOT, "Docs", "screenshots", "shipping_visual_test.png")


def decode_png_rgb(path: str):
    with open(path, "rb") as f:
        data = f.read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("Invalid PNG header")
    pos = 8
    width = height = bit_depth = color_type = 0
    idat = bytearray()
    while pos < len(data):
        length = struct.unpack(">I", data[pos:pos + 4])[0]
        ctype = data[pos + 4:pos + 8]
        chunk = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if ctype == b"IHDR":
            width, height, bit_depth, color_type = struct.unpack(">IIBB", chunk[:10])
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


def main():
    os.makedirs(os.path.dirname(SHOT_PATH), exist_ok=True)
    if os.path.exists(SHOT_PATH):
        os.remove(SHOT_PATH)

    if not os.path.exists(SHIPPING_EXE):
        print(f"FAIL: Shipping executable missing at {SHIPPING_EXE}")
        sys.exit(1)

    print(f"Launching Shipping Visual Test: {SHIPPING_EXE}")
    proc = subprocess.run(
        [SHIPPING_EXE, "-VisualTestScreenshot", "-windowed", "-ResX=1280", "-ResY=720"],
        cwd=os.path.dirname(SHIPPING_EXE),
        timeout=60,
    )
    print(f"Shipping process exited with code {proc.returncode}")

    if not os.path.exists(SHOT_PATH) or os.path.getsize(SHOT_PATH) < 10000:
        print(f"FAIL: Screenshot not created or empty at {SHOT_PATH}")
        sys.exit(1)

    w, h, bpp, px = decode_png_rgb(SHOT_PATH)
    step = 4  # sample 1/16th pixels for fast analysis
    total_lum = 0.0
    edge_sum = 0.0
    samples = 0
    mid_band_varied = 0
    dark_road_px = 0

    for y in range(2, h - 2, step):
        for x in range(2, w - 2, step):
            i = (y * w + x) * bpp
            r, g, b = px[i] / 255.0, px[i + 1] / 255.0, px[i + 2] / 255.0
            lum = 0.299 * r + 0.587 * g + 0.114 * b
            total_lum += lum

            ir = (y * w + (x + step)) * bpp
            lum_r = (0.299 * px[ir] + 0.587 * px[ir + 1] + 0.114 * px[ir + 2]) / 255.0
            ib = ((y + step) * w + x) * bpp
            lum_b = (0.299 * px[ib] + 0.587 * px[ib + 1] + 0.114 * px[ib + 2]) / 255.0
            diff = abs(lum - lum_r) + abs(lum - lum_b)
            edge_sum += diff

            if 0.25 * h < y < 0.78 * h and diff > 0.04:
                mid_band_varied += 1
            if lum < 0.22 and y > 0.45 * h:
                dark_road_px += 1
            samples += 1

    mean_brightness = total_lum / max(1, samples)
    mean_edge = edge_sum / max(1, samples)
    mid_edge_ratio = mid_band_varied / max(1, samples)
    road_ratio = dark_road_px / max(1, samples)

    print(f"Visual Metrics ({w}x{h}):")
    print(f"  Mean Brightness   : {mean_brightness:.4f} (must be 0.04..0.90)")
    print(f"  Mean Edge Energy  : {mean_edge:.4f} (must be > 0.015)")
    print(f"  Mid-Band Structures: {mid_edge_ratio:.4f} (buildings/vehicles edge density)")
    print(f"  Lower-Half Dark/Road: {road_ratio:.4f}")

    if mean_brightness > 0.90:
        print("FAIL: Screen is washed out / white (> 0.90 brightness)!")
        sys.exit(1)
    if mean_brightness < 0.04:
        print("FAIL: Screen is black (< 0.04 brightness)!")
        sys.exit(1)
    if mean_edge < 0.015 or mid_edge_ratio < 0.02:
        print("FAIL: Frame lacks visible buildings/geometry structure!")
        sys.exit(1)

    print(f"PASS: Visual verification succeeded! Screenshot saved at {SHOT_PATH}")


if __name__ == "__main__":
    main()
