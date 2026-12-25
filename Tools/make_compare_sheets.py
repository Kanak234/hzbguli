# Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.
"""Composes before (Docs/store_shots/) vs after (Docs/lowpoly/after/) side-by-side PNGs into Docs/lowpoly/compare/."""
import os
from PIL import Image, ImageDraw

ROOT = r"F:\Projects\HazaribaghGaliz"
BEFORE_DIR = os.path.join(ROOT, "Docs", "store_shots")
AFTER_DIR = os.path.join(ROOT, "Docs", "lowpoly", "after")
OUT_DIR = os.path.join(ROOT, "Docs", "lowpoly", "compare")
os.makedirs(OUT_DIR, exist_ok=True)

SHOTS = [
    "01_day_street.png",
    "02_bara_bazar.png",
    "03_jhanda_chowk.png",
    "04_jheel.png",
    "05_canary_hill.png",
    "06_driving_auto.png",
    "07_kishu_active.png",
    "08_neon_night.png",
]

def main():
    if not os.path.isdir(BEFORE_DIR):
        print(f"Missing {BEFORE_DIR}")
        return
    # Match whatever PNGs exist in both dirs
    before_files = sorted([f for f in os.listdir(BEFORE_DIR) if f.lower().endswith(".png")])
    count = 0
    for fn in before_files:
        bp = os.path.join(BEFORE_DIR, fn)
        ap = os.path.join(AFTER_DIR, fn)
        if not os.path.isfile(ap):
            continue
        b = Image.open(bp).convert("RGB")
        a = Image.open(ap).convert("RGB")
        tw, th = 960, 540
        b_s = b.resize((tw, th), Image.Resampling.LANCZOS)
        a_s = a.resize((tw, th), Image.Resampling.LANCZOS)
        out = Image.new("RGB", (tw * 2 + 8, th + 38), (18, 20, 28))
        out.paste(b_s, (0, 38))
        out.paste(a_s, (tw + 8, 38))
        draw = ImageDraw.Draw(out)
        draw.text((16, 12), f"BEFORE (v2.0 Voxel)  |  {fn}", fill=(240, 240, 250))
        draw.text((tw + 24, 12), f"AFTER (v2.1 Low-Poly + Comic)  |  {fn}", fill=(80, 235, 255))
        op = os.path.join(OUT_DIR, f"cmp_{fn}")
        out.save(op)
        print(f"[COMPARE OK] {op}")
        count += 1
    print(f"[DONE] Composed {count} side-by-side comparison PNGs in {OUT_DIR}")

if __name__ == "__main__":
    main()
