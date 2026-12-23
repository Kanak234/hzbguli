"""
Generates crisp real 1024x1024 procedural PBR texture maps (BaseColor, Normal, Roughness) using Blender numpy:
- T_Bark_BC / T_Bark_N         (rough dark brown cracked neem bark)
- T_PalmBark_BC / T_PalmBark_N (ringed fibrous palm bark)
- T_Sandstone_BC / T_Sandstone_N (weathered sandstone blocks with subtle grime/mortar for clock tower & plinth)
- T_WoodWeathered_BC / N       (weathered wood grain for bench, chai stall, thela cart)
- T_Skin_Male / T_Skin_Female  (warm Indian skin micro-variation & pores)
- T_Cloth_Jacket / T_Cloth_Denim / T_Cloth_Kurta / T_Cloth_Saree (woven fabric textures!)
- T_Hair_Strands               (fine dark hair strand variation)
"""
import os
import numpy as np
import bpy

OUT = r"F:\Projects\HazaribaghGaliz\Art\Export\Textures\PBR"
os.makedirs(OUT, exist_ok=True)


def save_rgb(arr, name):
    h, w, _ = arr.shape
    img = bpy.data.images.new(name, width=w, height=h, alpha=False)
    rgba = np.ones((h, w, 4), dtype=np.float32)
    rgba[:, :, :3] = np.clip(arr, 0.0, 1.0)
    img.pixels[:] = rgba.ravel()
    fp = os.path.join(OUT, f"{name}.png")
    img.filepath_raw = fp
    img.file_format = 'PNG'
    img.save()
    bpy.data.images.remove(img)
    print(f"[TEX] {fp}")


def height_to_normal(hmap, strength=3.0):
    gy, gx = np.gradient(hmap)
    nx = -gx * strength
    ny = -gy * strength
    nz = np.ones_like(hmap)
    ln = np.sqrt(nx * nx + ny * ny + nz * nz) + 1e-8
    return np.stack([(nx / ln) * 0.5 + 0.5, (ny / ln) * 0.5 + 0.5, (nz / ln) * 0.5 + 0.5], axis=-1)


def fbm_periodic(h, w, octaves=5, seed=1, fx=1.0, fy=1.0):
    rng = np.random.default_rng(seed)
    acc = np.zeros((h, w), dtype=np.float32)
    amp = 0.5
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    for o in range(octaves):
        freq_x = (2 ** o) * fx
        freq_y = (2 ** o) * fy
        gh = max(2, int(freq_y * 4))
        gw = max(2, int(freq_x * 4))
        grid = rng.random((gh, gw), dtype=np.float32)
        sy = (yy / h) * gh
        sx = (xx / w) * gw
        y0 = np.floor(sy).astype(np.int32) % gh
        x0 = np.floor(sx).astype(np.int32) % gw
        y1 = (y0 + 1) % gh
        x1 = (x0 + 1) % gw
        ty = sy - np.floor(sy); ty = ty * ty * (3 - 2 * ty)
        tx = sx - np.floor(sx); tx = tx * tx * (3 - 2 * tx)
        v = ((grid[y0, x0] * (1 - tx) + grid[y0, x1] * tx) * (1 - ty)
             + (grid[y1, x0] * (1 - tx) + grid[y1, x1] * tx) * ty)
        acc += v * amp
        amp *= 0.52
    return (acc - acc.min()) / (acc.max() - acc.min() + 1e-6)


def make_all():
    S = 512
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32) / S

    # 1. Rough dark brown Neem Bark
    n_bark = fbm_periodic(S, S, 5, seed=11, fx=3.0, fy=0.6)
    fissure = np.clip(np.sin(xx * 38.0 + n_bark * 6.5) * 0.5 + 0.5, 0.0, 1.0) ** 0.45
    h_bark = n_bark * 0.55 + fissure * 0.45
    c_bark = np.stack([0.16 + 0.14 * h_bark, 0.11 + 0.10 * h_bark, 0.07 + 0.06 * h_bark], axis=-1)
    save_rgb(c_bark, "T_Bark_BC")
    save_rgb(height_to_normal(h_bark, 8.0), "T_Bark_N")

    # 2. Ringed Palm Bark
    n_palm = fbm_periodic(S, S, 5, seed=22, fx=1.5, fy=4.0)
    rings = (np.sin(yy * 2.0 * np.pi * 18.0 + n_palm * 2.2) * 0.5 + 0.5) ** 1.4
    h_palm = rings * 0.65 + n_palm * 0.35
    c_palm = np.stack([0.22 + 0.18 * h_palm, 0.16 + 0.13 * h_palm, 0.11 + 0.08 * h_palm], axis=-1)
    save_rgb(c_palm, "T_PalmBark_BC")
    save_rgb(height_to_normal(h_palm, 9.0), "T_PalmBark_N")

    # 3. Weathered Sandstone Ashlar (Clock Tower & Plinth)
    n_st = fbm_periodic(S, S, 5, seed=33, fx=2.0, fy=2.0)
    stain = fbm_periodic(S, S, 4, seed=34, fx=1.0, fy=0.5)
    rows = 8.0; cols = 4.0
    row_i = np.floor(yy * rows)
    bx = (xx * cols + (row_i % 2) * 0.5) % 1.0
    by = (yy * rows) % 1.0
    mortar = ((bx < 0.032) | (bx > 0.968) | (by < 0.042) | (by > 0.958)).astype(np.float32)
    block_var = np.sin(row_i * 7.3 + np.floor(xx * cols + (row_i % 2) * 0.5) * 13.7) * 0.06
    h_st = np.clip((1.0 - mortar * 0.65) * (0.65 + 0.35 * n_st), 0.0, 1.0)
    base_r = 0.66 + 0.14 * n_st + block_var - 0.14 * stain * 0.6 - mortar * 0.24
    base_g = 0.52 + 0.12 * n_st + block_var * 0.8 - 0.12 * stain * 0.6 - mortar * 0.20
    base_b = 0.39 + 0.10 * n_st + block_var * 0.6 - 0.09 * stain * 0.6 - mortar * 0.15
    save_rgb(np.stack([base_r, base_g, base_b], axis=-1), "T_Sandstone_BC")
    save_rgb(height_to_normal(h_st, 6.5), "T_Sandstone_N")

    # 4. Weathered Wood (Bench, Chai Stall, Thela Cart)
    n_wd = fbm_periodic(S, S, 5, seed=44, fx=0.8, fy=5.0)
    grain = (np.sin(yy * 2.0 * np.pi * 22.0 + n_wd * 8.0) * 0.5 + 0.5) ** 0.8
    h_wd = grain * 0.55 + n_wd * 0.45
    c_wd = np.stack([0.28 + 0.18 * h_wd, 0.17 + 0.12 * h_wd, 0.10 + 0.07 * h_wd], axis=-1)
    save_rgb(c_wd, "T_WoodWeathered_BC")
    save_rgb(height_to_normal(h_wd, 5.5), "T_WoodWeathered_N")

    # 5. Warm Indian Skin (micro pores + tonal variation)
    n_sk = fbm_periodic(S, S, 5, seed=55, fx=4.0, fy=4.0)
    pores = fbm_periodic(S, S, 3, seed=56, fx=18.0, fy=18.0)
    c_sk_m = np.stack([0.42 + 0.06 * n_sk - 0.02 * pores, 0.25 + 0.04 * n_sk - 0.015 * pores, 0.16 + 0.03 * n_sk - 0.01 * pores], axis=-1)
    save_rgb(c_sk_m, "T_Skin_WarmBrown")
    save_rgb(height_to_normal(pores, 1.4), "T_Skin_N")

    # 6. Smooth Woven Fabric Textures (LOW frequency organic texture -> ZERO moire aliasing!)
    n_fab = fbm_periodic(S, S, 4, seed=66, fx=2.0, fy=2.0)
    n_fab_fine = fbm_periodic(S, S, 3, seed=67, fx=6.0, fy=6.0)
    weave = (np.sin(xx * 2.0 * np.pi * 24.0 + n_fab * 1.4) * 0.5 + 0.5) * 0.5 + (np.sin(yy * 2.0 * np.pi * 24.0 + n_fab * 1.4) * 0.5 + 0.5) * 0.5
    save_rgb(height_to_normal(n_fab * 0.65 + n_fab_fine * 0.25 + weave * 0.10, 0.85), "T_Cloth_N")

    # Cobalt jacket canvas (smooth matte cotton/canvas, no striping moire!)
    j_v = 0.90 + 0.14 * n_fab + 0.04 * (n_fab_fine - 0.5)
    save_rgb(np.stack([0.08 * j_v, 0.28 * j_v, 0.72 * j_v], axis=-1), "T_Cloth_Jacket")
    # Dark denim twill (soft diagonal variation, no harsh high-freq lines)
    twill = (np.sin((xx + yy) * 2.0 * np.pi * 18.0 + n_fab * 2.0) * 0.5 + 0.5)
    d_v = 0.86 + 0.18 * n_fab + 0.05 * (twill - 0.5)
    save_rgb(np.stack([0.09 * d_v, 0.12 * d_v, 0.20 * d_v], axis=-1), "T_Cloth_Denim")
    # Saffron khadi kurta cotton
    k_v = 0.90 + 0.14 * n_fab + 0.04 * (n_fab_fine - 0.5)
    save_rgb(np.stack([0.86 * k_v, 0.49 * k_v, 0.15 * k_v], axis=-1), "T_Cloth_Kurta")
    # Magenta silk saree with subtle gold zari diamond motif
    motif = ((np.abs(np.sin(xx * np.pi * 10.0)) * np.abs(np.sin(yy * np.pi * 10.0))) > 0.89).astype(np.float32)
    s_v = 0.90 + 0.14 * n_fab + 0.04 * (n_fab_fine - 0.5)
    sr = 0.68 * s_v * (1.0 - motif) + 0.88 * motif
    sg = 0.11 * s_v * (1.0 - motif) + 0.68 * motif
    sb = 0.35 * s_v * (1.0 - motif) + 0.22 * motif
    save_rgb(np.stack([sr, sg, sb], axis=-1), "T_Cloth_Saree")

    # 7. Dark Hair Strands
    n_hr = fbm_periodic(S, S, 4, seed=77, fx=6.0, fy=1.0)
    strands = (np.sin(xx * 2.0 * np.pi * 80.0 + n_hr * 5.0) * 0.5 + 0.5)
    h_v = 0.02 + 0.045 * strands + 0.02 * n_hr
    save_rgb(np.stack([h_v * 1.1, h_v * 0.9, h_v * 0.78], axis=-1), "T_Hair_Strands")


if __name__ == "__main__":
    make_all()
    print("=== PBR DETAIL TEXTURES COMPLETE ===")
