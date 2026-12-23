"""
Download Poly Haven CC0 2K PBR textures (BaseColor, Normal DX, Roughness/AO)
into F:/Projects/HazaribaghGaliz/Art/Blender/Textures/ for Phase 1.
All textures are CC0 (https://polyhaven.com/license).
"""
import json
import os
import urllib.request

OUT_DIR = r"F:\Projects\HazaribaghGaliz\Art\Blender\Textures"
os.makedirs(OUT_DIR, exist_ok=True)

ASSETS = [
    "asphalt_02",
    "concrete_pavers_02",
    "painted_plaster_wall",
    "painted_metal_shutter",
    "brick_wall_006",
    "concrete_wall_003",
]

HEADERS = {"User-Agent": "HazaribaghGaliz-V2-AssetTool/1.0"}

def fetch_json(url):
    req = urllib.request.Request(url, headers=HEADERS)
    with urllib.request.urlopen(req, timeout=30) as resp:
        return json.loads(resp.read().decode("utf-8"))

def download(url, path):
    if os.path.exists(path) and os.path.getsize(path) > 10000:
        print(f"  [skip exists] {os.path.basename(path)}")
        return
    req = urllib.request.Request(url, headers=HEADERS)
    with urllib.request.urlopen(req, timeout=60) as resp, open(path, "wb") as f:
        f.write(resp.read())
    print(f"  [ok] {os.path.basename(path)} ({os.path.getsize(path)/1024:.0f} KB)")

for asset_id in ASSETS:
    print(f"Downloading Poly Haven CC0: {asset_id} (2k)")
    info = fetch_json(f"https://api.polyhaven.com/files/{asset_id}")
    asset_dir = os.path.join(OUT_DIR, asset_id)
    os.makedirs(asset_dir, exist_ok=True)
    # Grab Diffuse, nor_dx (DirectX normal for Unreal Engine!), Rough, AO
    for key, out_suffix in (("Diffuse", "BaseColor"), ("nor_dx", "Normal"), ("Rough", "Roughness"), ("AO", "AO")):
        entry = info.get(key, {}).get("2k", {})
        fmt = "jpg" if "jpg" in entry else ("png" if "png" in entry else None)
        if not fmt:
            continue
        url = entry[fmt]["url"]
        out_path = os.path.join(asset_dir, f"T_{asset_id}_{out_suffix}.{fmt}")
        download(url, out_path)

print("Done downloading Poly Haven CC0 2K textures!")
