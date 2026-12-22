#!/usr/bin/env python3
"""
Hazaribagh Galiz — Original 16x16 Voxel Block Texture Generator
Generates 24 crisp 16x16 pixel-art PNG textures (zero mip blur, nearest-neighbor ready)
completely original for Hazaribagh's voxel city, roads, markets, and landmarks.
"""

import os
import random
import struct
import zlib

OUT_DIR = r"F:\Projects\HazaribaghGaliz\Data\VoxelTextures"


def write_png_16x16(path: str, pixels):
    """Write a 16x16 RGB or RGBA list of tuples to PNG."""
    w, h = 16, 16
    raw = bytearray()
    for y in range(h):
        raw.append(0)  # Filter type 0 (None)
        for x in range(w):
            px = pixels[y * w + x]
            r, g, b = px[0], px[1], px[2]
            a = px[3] if len(px) > 3 else 255
            raw.extend((max(0, min(255, r)), max(0, min(255, g)), max(0, min(255, b)), max(0, min(255, a))))

    def chunk(tag: bytes, data: bytes) -> bytes:
        crc = zlib.crc32(tag + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)

    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)  # 8-bit RGBA
    idat = zlib.compress(bytes(raw), 9)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def clamp_rgb(r, g, b):
    return (max(0, min(255, int(r))), max(0, min(255, int(g))), max(0, min(255, int(b))))


def make_noise(base, variance, seed):
    rng = random.Random(seed)
    out = []
    for _ in range(256):
        d = rng.randint(-variance, variance)
        out.append(clamp_rgb(base[0] + d, base[1] + d, base[2] + d))
    return out


def make_grass():
    rng = random.Random(101)
    out = []
    for y in range(16):
        for x in range(16):
            n = rng.randint(-9, 9)
            if (x * 7 + y * 13) % 19 == 0:
                out.append(clamp_rgb(76 + n, 114 + n, 54 + n))
            elif (x * 11 + y * 5) % 23 == 0:
                out.append(clamp_rgb(52 + n, 86 + n, 38 + n))
            else:
                out.append(clamp_rgb(64 + n, 100 + n, 46 + n))
    return out


def make_dirt():
    rng = random.Random(102)
    out = []
    for i in range(256):
        d = rng.randint(-14, 14)
        if rng.random() < 0.10:
            out.append(clamp_rgb(98 + d, 68 + d, 46 + d))
        else:
            out.append(clamp_rgb(128 + d, 88 + d, 58 + d))
    return out


def make_asphalt(stripe_color=None):
    rng = random.Random(103 if stripe_color is None else 104)
    out = []
    for y in range(16):
        for x in range(16):
            d = rng.randint(-7, 7)
            if stripe_color and x in (7, 8) and (y % 8 < 5 or stripe_color[0] > stripe_color[2]):
                # Crisp center white dash or continuous yellow divider
                sd = rng.randint(-5, 5)
                out.append(clamp_rgb(stripe_color[0] + sd, stripe_color[1] + sd, stripe_color[2] + sd))
            else:
                out.append(clamp_rgb(54 + d, 57 + d, 64 + d))
    return out


def make_footpath():
    rng = random.Random(105)
    out = []
    for y in range(16):
        for x in range(16):
            d = rng.randint(-8, 8)
            is_seam = (y in (0, 8)) or (x == (0 if (y // 8) % 2 == 0 else 8))
            if is_seam:
                out.append(clamp_rgb(112 + d, 112 + d, 114 + d))
            else:
                out.append(clamp_rgb(162 + d, 160 + d, 154 + d))
    return out


def make_brick():
    rng = random.Random(106)
    out = []
    for y in range(16):
        row = y // 4
        x_off = 4 if (row % 2 == 1) else 0
        for x in range(16):
            d = rng.randint(-10, 10)
            if (y % 4 == 0) or ((x + x_off) % 8 == 0):
                out.append(clamp_rgb(184 + d, 174 + d, 158 + d))  # Mortar
            else:
                out.append(clamp_rgb(168 + d, 72 + d // 2, 52 + d // 2))  # Clay brick
    return out


def make_plaster(rgb, seed):
    rng = random.Random(seed)
    out = []
    for y in range(16):
        for x in range(16):
            d = rng.randint(-8, 8)
            # Subtle top/bottom facade border line for crisp block readability
            if y in (0, 15):
                d -= 12
            out.append(clamp_rgb(rgb[0] + d, rgb[1] + d, rgb[2] + d))
    return out


def make_concrete():
    rng = random.Random(115)
    out = []
    for y in range(16):
        for x in range(16):
            d = rng.randint(-9, 9)
            if x == 0 or y == 0 or x == 15 or y == 15:
                d -= 10
            out.append(clamp_rgb(142 + d, 146 + d, 150 + d))
    return out


def make_window():
    out = []
    for y in range(16):
        for x in range(16):
            if x in (0, 15) or y in (0, 15) or x in (7, 8) or y in (7, 8):
                out.append((58, 46, 38))  # Dark teak/iron frame & cross mullion
            elif (x - y) in (-4, -3) and 2 <= x <= 13:
                out.append((195, 232, 250))  # Crisp pixel reflection glint
            else:
                out.append((92, 168, 214))  # Clean voxel window pane
    return out


def make_wood_door():
    rng = random.Random(117)
    out = []
    for y in range(16):
        for x in range(16):
            d = rng.randint(-6, 6)
            if x in (0, 15) or y == 0:
                out.append((66, 40, 22))
            elif y in (9, 10) and x in (11, 12):
                out.append((224, 186, 68))  # Brass handle
            elif x % 4 == 0:
                out.append(clamp_rgb(92 + d, 56 + d, 30 + d))
            else:
                out.append(clamp_rgb(128 + d, 78 + d, 42 + d))
    return out


def make_shop_shutter():
    out = []
    for y in range(16):
        for x in range(16):
            if x in (0, 15):
                out.append((58, 66, 76))
            elif y >= 14:
                out.append((44, 50, 58))
            elif y % 2 == 0:
                out.append((152, 164, 178))
            else:
                out.append((102, 114, 128))
    return out


def make_roof_slab():
    rng = random.Random(119)
    out = []
    for y in range(16):
        for x in range(16):
            d = rng.randint(-7, 7)
            if x == 0 or y == 0 or x == 8 or y == 8:
                out.append(clamp_rgb(108 + d, 104 + d, 98 + d))
            else:
                out.append(clamp_rgb(138 + d, 134 + d, 126 + d))
    return out


def make_water():
    rng = random.Random(120)
    out = []
    for y in range(16):
        for x in range(16):
            d = rng.randint(-8, 8)
            wave = ((x + y * 2) % 7 == 0)
            if wave:
                out.append(clamp_rgb(78 + d, 188 + d, 222 + d))
            else:
                out.append(clamp_rgb(36 + d, 136 + d, 186 + d))
    return out


def make_tree_log():
    rng = random.Random(121)
    out = []
    for y in range(16):
        for x in range(16):
            d = rng.randint(-8, 8)
            if x % 3 == 0:
                out.append(clamp_rgb(76 + d, 48 + d, 26 + d))
            else:
                out.append(clamp_rgb(108 + d, 72 + d, 42 + d))
    return out


def make_leaves():
    rng = random.Random(122)
    out = []
    for y in range(16):
        for x in range(16):
            v = rng.random()
            if v < 0.25:
                out.append((34, 72, 28))
            elif v < 0.72:
                out.append((46, 94, 36))
            else:
                out.append((62, 114, 46))
    return out


def make_macro_window_mask():
    """RGBA window patch (transparent border, opaque dark-slate framed glass panes in center 8x8)."""
    out = []
    for y in range(16):
        for x in range(16):
            if 4 <= x <= 11 and 4 <= y <= 11:
                if x in (4, 11) or y in (4, 11) or x == 8 or y == 8:
                    out.append((46, 52, 60, 255))     # Crisp dark window frame
                else:
                    out.append((96, 132, 162, 255))    # Cool daylight glass pane
            else:
                out.append((0, 0, 0, 0))               # Transparent -> shows building wall color
    return out


def make_lamp():
    out = []
    for y in range(16):
        for x in range(16):
            if x in (0, 15) or y in (0, 15):
                out.append((54, 58, 66))
            elif 3 <= x <= 12 and 3 <= y <= 12:
                out.append((252, 236, 168))
            else:
                out.append((235, 206, 112))
    return out


def make_awning():
    out = []
    for y in range(16):
        for x in range(16):
            stripe = (x // 4) % 2 == 0
            shade = -16 if y >= 14 else 0
            if stripe:
                out.append(clamp_rgb(208 + shade, 54 + shade, 42 + shade))
            else:
                out.append(clamp_rgb(242 + shade, 230 + shade, 198 + shade))
    return out


def make_signboard():
    out = []
    for y in range(16):
        for x in range(16):
            if x in (0, 15) or y in (0, 15):
                out.append((232, 148, 36))  # Saffron metal trim
            elif y in (4, 5, 6, 9, 10, 11) and x in (3, 4, 6, 7, 9, 10, 12):
                out.append((248, 244, 224))  # Crisp painted lettering pixels
            else:
                out.append((22, 68, 92))     # Deep teal sign backdrop
    return out


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    textures = {
        "T_Voxel_Grass": make_grass(),
        "T_Voxel_Dirt": make_dirt(),
        "T_Voxel_Asphalt": make_asphalt(None),
        "T_Voxel_RoadMarkWhite": make_asphalt((238, 238, 236)),
        "T_Voxel_RoadMarkYellow": make_asphalt((236, 184, 34)),
        "T_Voxel_FootpathStone": make_footpath(),
        "T_Voxel_Brick": make_brick(),
        # Step 6 logo-matched palette: deep indigo/twilight-slate facades so thin orange/magenta/cyan
        # neon rooflines & sparse lit windows stand out cleanly, matching Store/Assets_HG/Wide310x150Logo.png.
        "T_Voxel_PlasterCream": make_plaster((58, 52, 92), 201),
        "T_Voxel_PlasterPink": make_plaster((68, 42, 86), 202),
        "T_Voxel_PlasterBlue": make_plaster((36, 46, 88), 203),
        "T_Voxel_PlasterMint": make_plaster((34, 60, 82), 204),
        "T_Voxel_PlasterYellow": make_plaster((76, 60, 96), 205),
        "T_Voxel_PlasterWhite": make_plaster((64, 64, 102), 206),
        "T_Voxel_Concrete": make_concrete(),
        "T_Voxel_GlassWindow": make_window(),
        "T_Voxel_WoodDoor": make_wood_door(),
        "T_Voxel_ShopShutter": make_shop_shutter(),
        "T_Voxel_RoofSlab": make_roof_slab(),
        "T_Voxel_Water": make_water(),
        "T_Voxel_TreeLog": make_tree_log(),
        "T_Voxel_Leaves": make_leaves(),
        "T_Voxel_StreetlightLamp": make_lamp(),
        "T_Voxel_AwningStriped": make_awning(),
        "T_Voxel_Signboard": make_signboard(),
        "T_Voxel_MacroWindowMask": make_macro_window_mask(),
    }
    for name, px in textures.items():
        path = os.path.join(OUT_DIR, f"{name}.png")
        write_png_16x16(path, px)
    print(f"Generated {len(textures)} 16x16 voxel textures in {OUT_DIR}")


if __name__ == "__main__":
    main()
