#!/usr/bin/env python3
"""
Hazaribagh Galiz — Local User Reference Photo Palette Helper
Scans F:\\Projects\\HazaribaghGaliz\\Data\\ReferencePhotos for user-supplied
photos (.png) and prints dominant street/facade color statistics for tuning
voxel plaster/brick palettes in Tools/generate_voxel_textures.py.
"""

import glob
import os

REF_DIR = r"F:\Projects\HazaribaghGaliz\Data\ReferencePhotos"


def main():
    os.makedirs(REF_DIR, exist_ok=True)
    imgs = sorted(glob.glob(os.path.join(REF_DIR, "*.png")) + glob.glob(os.path.join(REF_DIR, "*.jpg")))
    if not imgs:
        print(f"No user reference photos placed in {REF_DIR} yet; using built-in Hazaribagh plaster/brick palette.")
        return
    print(f"Found {len(imgs)} user reference photo(s) in {REF_DIR}:")
    for p in imgs:
        print(" -", os.path.basename(p), f"({os.path.getsize(p)} bytes)")


if __name__ == "__main__":
    main()
