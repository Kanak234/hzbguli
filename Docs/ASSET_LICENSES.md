# Asset Licences Log — Hazaribagh Galiz v2.0

Every external or reused asset is logged on the day it is added.
Hackathon honesty: downloaded or reused assets are **never** described as made from scratch.

| Asset | Creator / Source | Page / Local Origin | Licence | Date Added | What We Changed | Where Used |
|---|---|---|---|---|---|---|
| UE5 Mannequins (`SK_Mannequin`, `SKM_Manny_Simple`, `SKM_Quinn_Simple`, `ABP_Unarmed`, `BS_Idle_Walk_Run`, locomotion/hit/death anims) | Epic Games | UE 5.8 Engine / Template (`F:\Projects\Jheelgarh\Content\Characters\Mannequins`) | Epic UE-Only Licence (ships with UE 5.8) | 2026-12-23 | Reused skeleton & animations; custom clothing/materials planned for Rana Verma & Hazaribagh NPCs | Player & NPC rigs (`Content/ThirdParty/Mannequins/`, gitignored) |
| `asphalt_02` (2K PBR) | Rob Tuytel (Poly Haven) | https://polyhaven.com/a/asphalt_02 | CC0 | 2026-12-23 | Added dynamic wetness roughness control for rainy nights | Roads (`Art/Blender/Textures/asphalt_02/`, `/Game/Real3D/Roads/`) |
| `concrete_pavers_02` (2K PBR) | Amal Kumar (Poly Haven) | https://polyhaven.com/a/concrete_pavers_02 | CC0 | 2026-12-23 | Tiled for Jhanda Chowk footpaths & kerbs | Footpaths (`Art/Blender/Textures/concrete_pavers_02/`) |
| `painted_plaster_wall` (2K PBR) | Amal Kumar (Poly Haven) | https://polyhaven.com/a/painted_plaster_wall | CC0 | 2026-12-23 | Tinted into turquoise, coral, yellow, pink, cream, terracotta MIs | Modular buildings (`Art/Blender/Textures/painted_plaster_wall/`) |
| `painted_metal_shutter` (2K PBR) | C. Baglioni, D. Barresi, R. Cilliers (Poly Haven) | https://polyhaven.com/a/painted_metal_shutter | CC0 | 2026-12-23 | Applied to shopfront shutters | Shopfronts (`Art/Blender/Textures/painted_metal_shutter/`) |
| `brick_wall_006` (2K PBR) | Jan Burghardt (Poly Haven) | https://polyhaven.com/a/brick_wall_006 | CC0 | 2026-12-23 | Applied to weathered brick facades | Modular buildings (`Art/Blender/Textures/brick_wall_006/`) |
| `concrete_wall_003` (2K PBR) | D. Savva, R. Cilliers (Poly Haven) | https://polyhaven.com/a/concrete_wall_003 | CC0 | 2026-12-23 | Applied to parapets & slabs | Modular buildings (`Art/Blender/Textures/concrete_wall_003/`) |
| `SK_AutoRickshaw` v2.0 (`JH 02 BZ 2172`) | Original (Kanak Prabhakar / Blender 5.3) | `Art/Blender/SK_AutoRickshaw.blend`, `Tools/blender/upgrade_auto_rickshaw_v2.py` | Project Original | 2026-12-23 | Custom weathered PBR textures, reflector headlights, rexine canopy, Hindi art, holo fare display, exact 6-bone Chaos rig | `/Game/Vehicles/SK_AutoRickshaw/` |
| Phase 1 Modular City Kit (23 FBXs: buildings, roads, Jhanda Chowk clock/flag tower, chai stall, thela, lamps, poles, neem/palm trees) | Original (Kanak Prabhakar / Blender 5.3) | `Tools/blender/build_phase1_kit.py` | Project Original | 2026-12-23 | Built bevelled modular kit on 3 m floor height + organic trees | `/Game/Real3D/{Buildings,Roads,Landmarks,Props}/` |
| 6 Devanagari/English Shop Signboards (`T_Sign_*.png`) | Original (invented Hazaribagh 2172 shop names) | Generated via Windows WPF + Nirmala UI | Project Original | 2026-12-23 | Original invented names (zero real brands) | `/Game/Real3D/Textures/` |

## Phase 1 Fix Pass Assets (2026-12-23)
| Asset | Source | Licence | Notes |
|---|---|---|---|
| `SK_Rana_Verma`, `SK_NPC_Kurta`, `SK_NPC_Saree` | Generated with MPFB2 (`20261010`) in Blender 5.3 + custom garments | CC0 1.0 (MPFB2 base mesh) | Rigged to UE5 Mannequin `game_engine` bone names (`root`, `pelvis`, `spine_01..03`, etc.) |
| `T_ClockFace.png`, `T_IndianFlag.png`, `T_LeafNeem.png`, `T_LeafPalm.png`, `T_WallAd_1..2.png`, `T_Hoarding_1..2.png` | Generated locally via `Tools/generate_phase1_fix_textures.ps1` | Original (Hazaribagh Galiz) | Invented fictional brands; Nirmala UI Devanagari text |
| `SM_JhandaChowkPillar`, `SM_Tree_Neem`, `SM_Tree_Palm`, `SM_Prop_BikeParked`, `SM_Prop_Hoarding`, `SM_Prop_WallAd`, `SM_Prop_CableSag`, `SM_Bldg_Mumty`, `SM_Bldg_DishAntenna` | Procedural Blender 5.3 (`Tools/blender/upgrade_phase1_kit.py`) | Original (Hazaribagh Galiz) | Alpha-cutout foliage, clock dial, waving tricolour flag, street life & roof clutter |

## v2.0 Hybrid Release Push Additions (2026-12-23)
| Asset / Data | Source | Licence | Notes |
|---|---|---|---|
| Hazaribagh Road/Building/Water/Land-Use Map Data | OpenStreetMap contributors (`hazaribagh_osm.json`, `hazaribagh_district_25km.json`) | ODbL 1.0 (© OpenStreetMap contributors, https://www.openstreetmap.org/copyright) | Used to place real roads, junctions, lakes/rivers, forests, and villages |
| `SK_Bike` (smooth bevelled Gali 150), `SK_DamodarSUV`, `SK_PoliceCruiser`, `SK_JheelBus` | Original (Kanak Prabhakar / Blender 5.3, `Tools/blender/build_other_4_vehicles.py`) | Project Original | Original fictional designs, zero real brands |
| 6 City Landmarks (`SM_LM_BusStand`, `SM_LM_JheelPavilion`, `SM_LM_CanaryTower`, `SM_LM_BaraBazarGate`, `SM_LM_Garage`, `SM_LM_PoliceGate`) | Original (Kanak Prabhakar / Blender 5.3, `Tools/blender/build_6_landmarks.py`) | Project Original | Placed at real OSM coordinates across Hazaribagh |
| `M_R3D_GrassGround`, `M_R3D_SoilField`, `M_R3D_WaterSmooth`, `M_R3D_FarFacade` | Project procedural UE materials (`Tools/create_city_ground_water_mats.py`) | Project Original | Land-use ground, smooth water surface, far facade shells |
| Hybrid Characters (Rishi, Kishu, Pedestrians) | Original UE cube voxel rig (`HGPlayerCharacter`, `HGPedestrianNPC`) | Project Original | Final owner-approved hybrid style: real 3D city/vehicles + voxel characters (zero 3D characters loaded at runtime) |
