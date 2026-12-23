# Hazaribagh Galiz v2.0 — Real 3D Plan (PRD / TRD / Art Direction)

**Branch:** `v2.0-real3d` (branched from `v1.2-2172` snapshot commit `b413a49`)  
**Goal:** Replace every visible voxel with real, bevelled, PBR-textured 3D models (Poly Haven CC0 + Epic UE5 Mannequin + custom Blender models), while keeping 100% of the working gameplay brain intact.

---

## 1. Code Audit vs Prompt Table (Verified Against Real Code)

Every row in `Docs/HZB_GALIZ_V2_REAL3D_PROMPT.md` §1 matches the actual codebase, with these exact findings:

| Visible Voxel | Verified Location in Code | Replacement Plan |
|---|---|---|
| Ground, roads, buildings, props, trees, lamps | `HGCityLoader.cpp`: `LoadVoxelAssets` (L259), `BuildStaticMacroAndCloudHISMs` (L1004), `AddNeonDetailsForSector` (L1294), `PopulateRegionHISMs` (L1393) | Smooth road meshes + kerbs/footpaths, modular 3 m building kit (real OSM polygons + road-aligned infill), real street props, trees, lamps, 2172 neon trim |
| Flying cars, clouds, moon, stars | `HGCityLoader.cpp`: `UpdateSkyTraffic` (L150), sky HISMs in `BuildStaticMacroAndCloudHISMs` | Real Blender sky car (Phase 4), UE `AVolumetricCloud` + `ASkyAtmosphere` |
| Player body made of cubes | `HGPlayerCharacter.h/.cpp`: `BuildCharacterMeshRig`, `IsUsingBlockyHumanoidRig` | UE5 Mannequin skeletal mesh (`SKM_Manny_Simple`) + custom cobalt jacket/jeans materials + `ABP_Unarmed` speed-driven animation (Phase 1) |
| NPC bodies made of cubes | `HGPedestrianNPC.h/.cpp`: `BuildVisualBodyParts` | UE5 Mannequin skeletal meshes (`SKM_Manny_Simple`, `SKM_Quinn_Simple`) + custom outfit material instances + speed-driven animation (Phase 1: 2 looks; Phase 3: 8+ looks) |
| 5 box vehicles, box driver & lights | `Data/Vehicles/*.gltf`, `HGVehicleBase.cpp`: `UpdateDriverAndLightVisuals` (L342) | Blender-modelled rigged vehicles with exact bones & wheel positions facing UE +X (Phase 1: `SK_AutoRickshaw`; Phase 2: remaining 4) |
| Mission & job beacons, rain cubes | `HGStorySubsystem.cpp` (L737), `HGFreeRoamActivitySubsystem.cpp` (L168), `HGEnvironmentSubsystem.cpp` (L286) | Cylinder/ring glow shaft beacon + Niagara/ribbon rain streaks |
| Player-facing word "voxel" | `HGUISystem.cpp:150`, `Data/missions.json:7, 70` | Rewrite to natural Neo-Hazaribagh 2172 phrasing |
| **Discrepancy noted:** `GetTerrainZAt` | Prompt lists it under `HGCityLoader`; actually defined on `UHGCityDataSubsystem::GetTerrainZAt` (`HGCityDataSubsystem.h:27`) | Keep `UHGCityDataSubsystem::GetTerrainZAt` unchanged |

---

## 2. Art Direction (Sunny Crime-City by Day, Cyberpunk by Night — Neo-Hazaribagh 2172)

- **One city, two faces:** Modern open-world crime-city sunlight mixed with cyberpunk 2172 in Hazaribagh (inspiration only — zero GTA/Vice City assets, names, logos, or fonts; everything reads unmistakably as Hazaribagh: Hindi signs, autos, chai, temples, neem trees).
- **Smooth Time-of-Day Palette** (driven continuously by `UHGEnvironmentSubsystem` clock, no hard switch):
  - **Day (06:00–17:00):** Strong warm sun, crisp shadows, clear blue sky, light haze; bright, saturated building walls in **turquoise, coral, yellow, pink, cream, terracotta**; calm 2172 layer (solar panels, cable trays, low holograms).
  - **Sunset (17:00–19:00):** Long **pink, orange, and violet** gradient sky, warm sun glare on glass; warm walls against **purple shadows**; neon/holograms and street lights smoothly fading on.
  - **Rainy Night (19:00–06:00):** Deep **blue-violet** ambient (never pure black!), **wet reflective roads** (lowered roughness / puddle sheen driven by rain/night MPC), steam/rain streaks, glowing food stalls; full **magenta, cyan, and amber** neon signs, vehicle underglow, and sky-traffic light trails.
- **District Roles:** Jheel = beach-side strip (palms, promenade, food stalls, sunset reflections); Bara Bazar = dense neon market; Canary Hill = panoramic overlook.
- **Materials:** PBR (Base Color, Normal, ORM/Roughness). 2K textures primarily from Poly Haven (CC0) tinted cleanly into the turquoise/coral/yellow/pink palette.
- **Lighting:** Lumen + Virtual Shadow Maps (High/Medium; Low disables Lumen cleanly), Sky Atmosphere, Volumetric Clouds, Exponential Height Fog. Shadow sides never pure black.
- **HUD/Phone/Map:** Clean modern accents in magenta, orange, and cyan matching sunset; readable in bright noon sun and at night.
- **Phase 1 Screenshot Requirement:** Show **the same Jhanda Chowk street three times: noon, sunset, and rainy night**.
- **Zero Voxels:** No `SM_VoxelCube`, `MV_*`, `T_Voxel_*`, or `/Engine/BasicShapes/Cube` visible in finished areas.

---

## 3. Architecture & Strategy (Phase 1 Vertical Slice — 150 m Around Jhanda Chowk)

**Target Area:** ~150 m radius around Jhanda Chowk (`-335.6 m, 144.0 m`, i.e., `(-33561, 14398)` cm).
- OSM data check: 6 real OSM building footprints + 1 primary road (`10.5 m` wide) + 10 residential roads (`5.8 m` wide) intersect this zone, plus procedural infill plots.

### Phase 1 Real 3D Asset List

| Asset | Source / Tool | Output Path | Notes |
|---|---|---|---|
| **Hero Auto-Rickshaw (`SK_AutoRickshaw`)** | Blender 5.3 (custom bevelled design, round wheels, panel gaps, windshield, canopy, seats, mirrors, headlamp, taillights, dashboard, neon trim) | `Art/Blender/SK_AutoRickshaw.blend` -> `Art/Export/SK_AutoRickshaw.gltf` -> `/Game/Vehicles/SK_AutoRickshaw/...` | Exact bones (`Root`, `Chassis`, `Wheel_FL`, `Wheel_FR`, `Wheel_RL`, `Wheel_RR`), FL/FR `(0.92, 0.28, ±0.48)`, RL/RR `(-0.92, 0.28, ±0.72)` glTF Y-up, facing **UE +X**. Visually 3-wheeled (single front wheel + fork), 4 physics bones. Verify with `DriveManeuvers` test! |
| **Modular Building Kit (Phase 1 core set)** | Blender 5.3 headless script + Poly Haven 2K CC0 PBR textures | `Art/Blender/building_kit_p1.blend` -> `Art/Export/SM_Bldg_*.fbx` -> `/Game/Real3D/Buildings/` | 3 m floor height, bevelled edges, recessed windows with grilles & chhajja shades, ground-floor shopfronts (open/closed rolling shutters, tin awnings), balcony wall, parapet, roof slab, black Sintex-style water tank, AC unit, Hindi/English signboard frames, neon trim strips & blade signs. |
| **Smooth Road, Kerb & Footpath Segments** | Blender 5.3 + procedural spline/segment generation in UE (`HGCityLoader`) | `Art/Export/SM_Road_Tile.fbx` -> `/Game/Real3D/Roads/` | Uses `asphalt_02` (CC0) & `concrete_pavers_02` (CC0); exact same road height (`Z=0`) as physics expects. No staircase edges! |
| **Jhanda Chowk Flag & Clock Landmark** | Blender 5.3 (hero centerpiece) | `Art/Blender/jhanda_chowk.blend` -> `/Game/Real3D/Landmarks/SM_JhandaChowkPillar` | Stepped stone plinth, octagonal clock tower/column, mast & tricolour/2172 band, railings, warm uplights. |
| **Street Props** | Poly Haven CC0 (`modular_electricity_poles`, `street_lamp_01`, `modular_street_seating`) + custom Blender (`chai_stall`, `thela_cart`, `neem_tree`) | `Art/Export/Props/` -> `/Game/Real3D/Props/` | Real utility poles, streetlamps, benches, chai stall (Bhola Chacha's corner!), handcart, neem trees. |
| **Player (`Rana Verma`)** | UE5 Mannequin (`SKM_Manny_Simple` migrated from Jheelgarh) + custom PBR material instances (cobalt jacket, dark jeans, skin, boots) | `/Game/ThirdParty/Mannequins/` + `/Game/Real3D/Characters/MI_Rana_*` | Driven by `ABP_Unarmed` (`BS_Idle_Walk_Run`) — speed-driven, no sliding cubes! |
| **2 NPC Looks (Phase 1)** | UE5 Mannequins (`SKM_Manny_Simple` & `SKM_Quinn_Simple`) + custom PBR material instances (kurta/shopkeeper & saree/salwar) | `/Game/Real3D/Characters/MI_NPC_*` | Driven by `ABP_Unarmed` (`BS_Idle_Walk_Run`). Zero cube bodies! |
| **Objective Beacon** | Bevelled cylinder/ring light shaft material (translucent unlit glow, no cube!) | `/Game/Real3D/VFX/` | Shipping-safe glow ring/pillar. |

### Quality Gate & Verification for Phase 1
- Three renders (front, 3/4, close-up) of hero Auto-Rickshaw and Jhanda Chowk pillar saved to `Docs/v2_assets/`.
- `HazaribaghGaliz.Vehicles.DriveManeuvers` passed on the new `SK_AutoRickshaw`.
- `IsUsingBlockyHumanoidRig` renamed/inverted check: fails if a cube body is present, passes with skeletal mesh.
- All `HazaribaghGaliz.*` tests run and compared with `Docs/V2_BASELINE.md`.
- Screenshots captured in-game at Jhanda Chowk (street view, player close-up, auto-rickshaw close-up, NPCs, driving view, dusk/night), opened & visually inspected.
- **STOP after Phase 1 and wait for user approval before Phase 2.**

---

## 4. Phase Schedule

| Phase | Target Date | Scope |
|---|---|---|
| Phase 0 | 23 Dec | Safety, baseline tests, reuse inventory, plan, `.gitignore` |
| Phase 1 | 25 Dec | **Vertical Slice:** 150 m Jhanda Chowk, `SK_AutoRickshaw`, Rana Verma, 2 NPC looks -> **STOP for approval** |
| Phase 2 | 28 Dec | Zone A complete (Bara Bazar, Bus Stand), all 5 vehicles, Mission M01 playable |
| Phase 3 | 30 Dec | All 8+ NPC looks (MPFB/MetaHuman or tailored Mannequin variants), Zone B landmarks |
| Phase 4 | 1 Jan | Zone C + 25 km district, real sky traffic, Niagara rain/VFX |
| Phase 5 | 2 Jan | Final audits, 60 fps @ 1080p High check, 10-min drive, Shipping MSIX v2.0.0.0 |
