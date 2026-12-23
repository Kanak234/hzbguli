# Third-Party Assets Setup — Hazaribagh Galiz v2.0

Because the GitHub repository is public, **raw Fab, Megascans, Quixel, Mixamo, and Epic Sample packs live strictly inside `.gitignore`d folders**:

- `Content/ThirdParty/` (Unreal Engine `.uasset` / `.umap` files)
- `Art/ThirdParty/` (source `.blend`, `.fbx`, `.gltf`, textures before/after remodelling)

This file tracks every non-committed pack so the project can be reproduced cleanly on a fresh clone.

## Required Local Packs (NOT committed to Git)

| Folder | Pack / Source | Licence | How to Restore |
|---|---|---|---|
| `Content/ThirdParty/Mannequins/` | UE 5.8 Third-Person Template Mannequins (`SKM_Manny_Simple`, `SKM_Quinn_Simple`, `SK_Mannequin`, `ABP_Unarmed`, `BS_Idle_Walk_Run`, locomotion/hit/death/attack anims) | Epic UE-Only Content Licence (ships with UE 5.8) | Migrate from `F:\Projects\Jheelgarh\Content\Characters\Mannequins` or add Epic's Third Person Feature Pack in UE 5.8. |
| `Content/ThirdParty/Vehicles_Ref/` *(optional reference)* | UE 5.8 Vehicle Template (`OffroadCar`, `SportsCar`) | Epic UE-Only Content Licence | Migrate from `F:\Projects\ShraapKaalratri\Content\Vehicles` (read-only) or add Vehicle Feature Pack. |
| `Content/ThirdParty/Megascans/` *(cherry-picked subsets only)* | Quixel Megascans (`ArecaPalm`, `TropicalPalm`, `DryPlant`, `CreeperIvy`, `ThatchingGrass`, `RockGranite`, `RockSandstone`, `SmallRock`, `BrokenConcreteSlab`, `ClayCup`, `OldJar`, `Cobblestone`, `JapaneseBell`) | Fab / Quixel Megascans Standard Licence (inside UE) | Migrate selected folders from `F:\Projects\ShraapKaalratri\Content\Megascans` (read-only). |
| `Content/ThirdParty/FabProps/` *(cherry-picked subsets only)* | Fab Quixel Library (`BlackBrick`, `CobblestoneGranite`, `ConcreteBrick`, `PavestoneGrey`) | Fab Standard Licence | Migrate from `F:\Projects\ShraapKaalratri\Content\FabProps` (read-only). |
| `Content/ThirdParty/Fab/` | Fab plugin base materials/functions/MPC (`QMF_*`, `M_MS_*`) | Fab / Epic UE-Only | Migrate from `F:\Projects\Jheelgarh\Content\Fab` (read-only) or via Fab plugin. |

## Excluded Packs (Pending Licence Confirmation)

- `Deko_MatrixDemo` (`F:\Projects\ShraapKaalratri\Content\Deko_MatrixDemo`, 1.74 GB): Originated from Epic's *Matrix Awakens* / *City Sample* demo (Dekogon Studios). **NOT migrated yet** pending explicit confirmation of game-shipping licence terms with Kanak (per Section 3A rule 4 of `Docs/HZB_GALIZ_V2_REAL3D_PROMPT.md`).

## CC0 / Original Assets (Committed Normally)

- Poly Haven CC0 textures, HDRIs, and models live in `Art/Blender/Textures/` and `Content/Real3D/` (tracked in git, documented in `Docs/ASSET_LICENSES.md`).
- Blender-authored Hero assets (auto-rickshaw, building kit, Jhanda Chowk pole, neon signs, props) live in `Art/Blender/`, exports in `Art/Export/`, and UE assets in `Content/Real3D/`.
