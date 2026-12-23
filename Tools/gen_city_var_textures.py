"""
Pure-Python generator for 3 seamless 256x256 textures (zero external deps):
  - T_Grass_Var.png         : deep mottled Jharkhand grass (never flat pale white-green!)
  - T_Soil_Var.png          : rich dry ochre/earth field variation
  - T_FarFacade_Windows.png : warm weathered plaster with multi-floor recessed window grid
"""
import math
import os
import struct
import zlib

OUT_DIR = r"F:\Projects\HazaribaghGaliz\Art\Export\Textures\PBR"
os.makedirs(OUT_DIR, exist_ok=True)


def write_png(path, w, h, rgb_bytes):
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    raw = bytearray()
    stride = w * 3
    for y in range(h):
        raw.append(0)
        raw.extend(rgb_bytes[y * stride:(y + 1) * stride])
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(bytes(raw), 6)) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def tile_hash(x, y, seed):
    n = (x * 374761393 + y * 668265263 + seed * 1442695041) & 0xFFFFFFFF
    n = ((n ^ (n >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((n ^ (n >> 16)) & 0xFFFF) / 65535.0


def smooth_noise(u, v, freq, seed):
    fx = (u * freq) % freq
    fy = (v * freq) % freq
    x0, y0 = int(fx), int(fy)
    x1, y1 = (x0 + 1) % freq, (y0 + 1) % freq
    tx, ty = fx - x0, fy - y0
    sx = tx * tx * (3 - 2 * tx)
    sy = ty * ty * (3 - 2 * ty)
    a = tile_hash(x0, y0, seed)
    b = tile_hash(x1, y0, seed)
    c = tile_hash(x0, y1, seed)
    d = tile_hash(x1, y1, seed)
    return (a * (1 - sx) + b * sx) * (1 - sy) + (c * (1 - sx) + d * sx) * sy


def fbm(u, v, seed):
    return (
        0.50 * smooth_noise(u, v, 4, seed)
        + 0.28 * smooth_noise(u, v, 8, seed + 17)
        + 0.14 * smooth_noise(u, v, 16, seed + 31)
        + 0.08 * smooth_noise(u, v, 32, seed + 53)
    )


def clamp8(x):
    return max(0, min(255, int(round(x * 255.0))))


def gen_grass(w=256, h=256):
    buf = bytearray(w * h * 3)
    for y in range(h):
        v = y / h
        for x in range(w):
            u = x / w
            n1 = fbm(u, v, 101)
            n2 = fbm(u, v, 211)
            # Rich dark-to-medium tropical grass patches (with dry khaki tufts!)
            r = 0.08 + 0.13 * n1 + 0.05 * n2
            g = 0.16 + 0.18 * n1 + 0.04 * (1.0 - n2)
            b = 0.05 + 0.06 * n1
            i = (y * w + x) * 3
            buf[i], buf[i + 1], buf[i + 2] = clamp8(r), clamp8(g), clamp8(b)
    write_png(os.path.join(OUT_DIR, "T_Grass_Var.png"), w, h, buf)


def gen_soil(w=256, h=256):
    buf = bytearray(w * h * 3)
    for y in range(h):
        v = y / h
        for x in range(w):
            u = x / w
            n1 = fbm(u, v, 307)
            n2 = fbm(u, v, 419)
            furrow = 0.03 * math.sin(v * math.pi * 24.0)
            r = 0.24 + 0.17 * n1 + furrow
            g = 0.17 + 0.13 * n1 + 0.04 * n2 + furrow * 0.7
            b = 0.10 + 0.07 * n1
            i = (y * w + x) * 3
            buf[i], buf[i + 1], buf[i + 2] = clamp8(r), clamp8(g), clamp8(b)
    write_png(os.path.join(OUT_DIR, "T_Soil_Var.png"), w, h, buf)


def gen_far_facade(w=256, h=256):
    buf = bytearray(w * h * 3)
    cols, rows = 4, 4
    cw, rh = w // cols, h // rows
    for y in range(h):
        v = y / h
        ry = (y % rh) / rh
        row_i = y // rh
        for x in range(w):
            u = x / w
            cx = (x % cw) / cw
            col_i = x // cw
            grime = 0.86 + 0.16 * fbm(u, v, 521)
            # Warm cream-terracotta plaster wall
            r, g, b = 0.62 * grime, 0.56 * grime, 0.49 * grime
            # Subtle horizontal floor ledge slab
            if ry < 0.07 or ry > 0.94:
                r, g, b = r * 0.72, g * 0.70, b * 0.68
            # Recessed dark window pane with slight curtain/interior tint
            if 0.24 < cx < 0.76 and 0.22 < ry < 0.74:
                hsh = tile_hash(col_i, row_i, 887)
                if 0.24 < cx < 0.29 or 0.71 < cx < 0.76 or 0.22 < ry < 0.27 or 0.69 < ry < 0.74:
                    # Window frame
                    r, g, b = 0.24, 0.20, 0.17
                elif 0.48 < cx < 0.52:
                    # Center mullion
                    r, g, b = 0.22, 0.19, 0.16
                else:
                    if hsh > 0.78:
                        # Subtle warm lit room
                        r, g, b = 0.72, 0.56, 0.34
                    else:
                        # Dark reflective glass pane
                        r, g, b = 0.08 + 0.04 * hsh, 0.11 + 0.05 * hsh, 0.15 + 0.06 * hsh
            i = (y * w + x) * 3
            buf[i], buf[i + 1], buf[i + 2] = clamp8(r), clamp8(g), clamp8(b)
    write_png(os.path.join(OUT_DIR, "T_FarFacade_Windows.png"), w, h, buf)


if __name__ == "__main__":
    gen_grass()
    gen_soil()
    gen_far_facade()
    print("Generated T_Grass_Var.png, T_Soil_Var.png, T_FarFacade_Windows.png")
