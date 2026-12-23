# Jheelgarh & ShraapKaalratri Asset Reuse Inventory

**Source Projects (STRICTLY READ-ONLY — nothing saved, moved, edited, or deleted):**
- `F:\Projects\Jheelgarh\Content` — 368 non-external `.uasset`/`.umap` files
- `F:\Projects\ShraapKaalratri\Content` — 1,172 non-external `.uasset`/`.umap` files

> **Note on Visual Verification:** Folder listings, file counts, and byte sizes below are verified directly from disk. Exact mesh topology/material quality inside `.uasset` binaries is marked **Pending Editor visual check** where Unreal Editor has not yet opened the individual asset.

## 1. Jheelgarh (`F:\Projects\Jheelgarh\Content`)

| Folder / Asset Group | Files | Size (MB) | Licence | Quality / Decision | Planned Use in Hazaribagh Galiz v2 |
|---|---:|---:|---|---|---|
| `Characters/Mannequins/` (`SK_Mannequin`, `SKM_Manny_Simple`, `SKM_Quinn_Simple`, `ABP_Unarmed`, `BS_Idle_Walk_Run`, Death/HitReact/Jump/Walk/Jog/Pistol/Rifle/Unarmed anims) | 128 | 125.3 | Epic UE-Only Licence (ships with UE 5.8) | **KEEP** | **Phase 1:** Core skeleton, AnimBP/BlendSpace & animations for Rana Verma & NPCs. Re-material / clothe for Indian 2172 look. Migrate to `Content/ThirdParty/Mannequins/` (gitignored). |
| `Fab/` (`QMF_*`, `M_MS_*`, `QMPC_GlobalFoliageActor`, default textures) | 68 | 9.8 | Fab / Epic UE-Only | **KEEP** (dependency) | Needed only if Megascans/Fab materials are migrated. Placed in `Content/ThirdParty/Fab/` (gitignored). |
| `Meshes/Modular/` (16 files: `SM_Building_*`, `SM_Prop_*`, `SM_Road_Segment`, `SM_Utility_Wire`) | 16 | ~1.2 | Original (own project) | **Pending visual check** (73–82 KB each — likely simple blockouts; expect **REMODEL/REJECT**) | Reference dimensions only unless inspection shows real detail. |
| `Meshes/Foliage/` (`SM_Bush_Shrub`, `SM_Tree_Neem`, `SM_Tree_Palm`) | 3 | ~0.2 | Original (own project) | **Pending visual check** (75–79 KB each — likely simple blockouts; expect **REJECT/REPLACE**) | Prefer real Megascans / Blender-authored neem, peepal, sal trees. |
| `Materials/` (`Buildings/`, `Roads/`, `Effects/`, `Landscape/`, `Shraapgarh/`, `Vehicles/`) | 35 | 0.4 | Original (own project) | **Pending visual check** (tiny 5–15 KB procedural mats) | Inspect `M_Jheel_WaterSurface`, `DM_Pothole_Decal`, `M_Road_Asphalt` as reference. Do **not** keep flat single-colour mats. |
| `PCG/` (`PCG_Foliage_Lakeside`, `PCG_Street_Clutter`) | 2 | 0.1 | Original (own project) | **Pending visual check** | Useful reference for Zone B/C scatter in Phase 3–4. |
| `Levels/`, `Data/`, `ThirdPerson/`, `Variant_*`, `Input/`, `LevelPrototyping/` | 116 | ~40 | Mixed (template + own) | **REJECT** | Per prompt rule 3A.3: do NOT bring maps, game modes, story, input, or C++ code. |

## 2. ShraapKaalratri (`F:\Projects\ShraapKaalratri\Content`)

*(Includes everything from Jheelgarh plus the folders below.)*

| Folder / Asset Group | Files | Size (MB) | Licence | Quality / Decision | Planned Use in Hazaribagh Galiz v2 |
|---|---:|---:|---|---|---|
| `Megascans/3D_Plants/` (`ArecaPalm`, `TropicalPalm`, `CreeperIvy`, `DeadFinish`, `DryPlant`, `PricklyShieldFern`, `ThatchingGrass`) | ~183 | ~450 | Fab / Quixel Megascans Standard (UE use) | **KEEP (cherry-pick)** | `ArecaPalm`, `TropicalPalm`, `DryPlant`, `CreeperIvy`, `ThatchingGrass` for Zone A planters, Zone B Jheel & Canary Hill, Zone C roadside grass/bushes. Migrate to `Content/ThirdParty/Megascans/` (gitignored). |
| `Megascans/3D_Assets/` (temple stones, rocks, `BrokenConcreteSlab`, `ClayCup`, `OldJar`, `Cobblestone`, `Chain`, `JapaneseBell`, `IncenseBurner`, `VintageOilLamp`, `BrokenClayTile`, etc.) | ~266 | ~2,100 | Fab / Quixel Megascans Standard (UE use) | **KEEP (cherry-pick)** | Rocks/boulders for Canary Hill (Zone B); `ClayCup`, `OldJar`, `BrokenConcreteSlab`, `Cobblestone` for chai stall / street rubble (Zone A/B); `JapaneseBell` / `IncenseBurner` for temple scenes only. Skip candles/wax/horror props. |
| `Megascans/Surfaces/` (`IcelandicMossyRock`, `IcelandicStonyGround`, `QuarryGroundGravel`, `RockCliffLayered`, `Sand`) | 20 | ~285 | Fab / Quixel Megascans Standard (UE use) | **KEEP (cherry-pick)** | Ground/cliff detail for Zone B (Canary Hill, Jheel shore). Downscale from 4K to 2K where possible for size budget. |
| `FabProps/` (`BlackBrick`, `CobblestoneGranite`, `ConcreteBrick`, `PavestoneGrey`) | 30 | 198.8 | Fab Standard Licence (Quixel FabLibrary) | **KEEP** | `PavestoneGrey` for footpaths/chowk plaza; `CobblestoneGranite` for old Bara Bazar lanes; `ConcreteBrick`/`BlackBrick` for compound walls & older facades. Gitignored under `Content/ThirdParty/FabProps/`. |
| `Deko_MatrixDemo/` (AC window unit, awnings, banners, signs, clocks, wall lamps, chain-link fence, scaffolding, shipping containers, wooden pallets, material layer library) | 175 | 1,738.3 | **UNCLEAR / RESTRICTED — Matrix Awakens / City Sample (Dekogon Studios)** | **REJECT / HOLD pending Kanak's licence confirmation** | **Per Section 3A rule 4:** Origin confirmed in `ShraapKaalratri/Docs/PROPS_INVENTORY.md` as `VaultCache\CityStreb1b4baf10aceV1` (*Matrix Awakens / City Sample* promo demo props). Leaving **OUT** until licence for shipping in this hackathon game is explicitly confirmed. |
| `Vehicles/` (`OffroadCar`, `SportsCar`) | 55 | 37.2 | Epic UE-Only Licence (UE 5.8 Vehicle Template) | **REMODEL / REFERENCE ONLY** | Do not drop in directly as Western sports/offroad cars; keep as Chaos rigging/PhysicsAsset reference only while building Indian auto-rickshaw, bike, SUV, police cruiser, bus in Blender. |
| `CustomAssets/` (`Candles`, `WaxDecal`, `IncenseBurnerCustom`, `Rope`) | 35 | 52.3 | Original / GoddessTemple Sample | **REJECT (mostly horror)** | Leave out candles & wax decals per Section 3A rule 6. Only `SM_Rope` / `SM_Lantern` if a temple scene in Zone B needs it. |
| `Masters/` (`M_StandardMaster`, `M_FoliageCustomWind`, `M_BlendMaster`, `MF_*`, `RVT_*`, excludes `FX/Candle`) | 22 | 8.9 | GoddessTemple Sample (Epic) | **KEEP (selective)** | Material functions (`MF_NormalStrength`, `MF_Roughness`, `MF_UVManip`) useful as base PBR shaders if desired. |
| `Audio/SHRAAP/` (17 `.uasset` SFX: `SW_EngineLoop`, `SW_Footstep`, `SW_Horn`, `SW_Crash`, `SW_Wind`, `SW_Ghanta`, etc.) | 17 | 1.7 | Original synthesized | **Optional** | Existing game already has `HGRadioSubsystem` WAV audio; evaluate later if horn/footstep/bell SFX improve immersion. |
| `UI/T_KP_LogoMark` | 1 | 0.1 | Original (KP logo) | **KEEP** | Already matches Hazaribagh Galiz KP branding. |

## 3. Summary Recommendations

1. **Immediate Phase 1 migration (read-only copy from Jheelgarh/ShraapKaalratri):**
   - `Jheelgarh/Content/Characters/Mannequins` -> `HazaribaghGaliz/Content/ThirdParty/Mannequins` (Epic UE-Only — Mannequin skeleton, AnimBP, locomotion/hit/death anims!)
   - *(Note: Copy cleanly into `Content/ThirdParty/` without modifying a single byte in Jheelgarh or ShraapKaalratri.)*
2. **Held out pending licence check:**
   - `Deko_MatrixDemo` (1.74 GB) — confirmed Dekogon Studios *Matrix Awakens* demo assets; excluded per Section 3A rule 4 until Kanak confirms.
3. **For Phase 1 vertical slice look quality:**
   - Download **Poly Haven CC0** 2K PBR textures (`asphalt_02`, `painted_plaster_wall`, `concrete_wall_003`, `brick_wall_006`, `painted_metal_shutter`, concrete sidewalk paving) via Blender MCP.
   - Author hero **Auto-Rickshaw (`SK_AutoRickshaw`)**, **Jhanda Chowk Flag/Clock Pillar**, **modular 3m building kit pieces** (shopfront, balcony wall, chhajja window, parapet, roof, water tank, awning, AC unit, Hindi/English signage, 2172 neon strips), **smooth road/kerb/footpath meshes**, **neem tree**, and **street props** (chai stall, electric pole, streetlight, thela cart, bench, dustbin) in Blender.
   - Use **UE5 Mannequin** skeletal meshes (`SKM_Manny_Simple` & `SKM_Quinn_Simple`) with custom cobalt jacket / kurta / saree / shirt material instances (Phase 1!) — **zero cubes on player or NPCs** — and drive them via `UAnimSingleNodeInstance` / `ABP_Unarmed` blend space based on speed!
