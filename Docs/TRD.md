# Technical Requirements Document (TRD) — Hazaribagh Galiz

## 1. Engine & Toolchain
- **Engine**: Unreal Engine 5.8.4 (C++20 + Blueprints)
- **IDE / Compiler**: Visual Studio Community (MSVC 14.52) + Windows SDK `10.0.26100.0`
- **Target Hardware**: Windows 11 x64, NVIDIA GeForce RTX 5060 Ti 16 GB (1080p High @ 60 FPS)
- **Drive & Cache Isolation**:
  - Project Root: `F:\Projects\HazaribaghGaliz`
  - UE Derived Data Cache: `F:\Projects\HazaribaghGaliz\DerivedDataCache` (configured in `Config/DefaultEngine.ini` + `UE-LocalDataCachePath`)
  - Temp / Build / Store: `F:\Projects\HazaribaghGaliz\Temp`, `Build\Windows`, `Store`

## 2. Enabled Engine Plugins
- `ChaosVehiclesPlugin` — Wheeled vehicle physics for 3-wheel auto, 2-wheel bike, 4-wheel car/police cruiser, and heavy bus.
- `StateTree` & `GameplayStateTree` — Pedestrian & AI Director state machines.
- `MassAI`, `MassCrowd`, `MassGameplay` — Crowd simulation & smart-object routines.
- `LidarPointCloud` — Distant non-colliding hill/skyline background point cloud.
- `EnhancedInput` — Responsive player & vehicle input mapping contexts.
- `ProceduralMeshComponent` — Runtime/Editor mesh utilities.
- `HTTP`, `Json`, `JsonUtilities` — Async Ollama LLM API & OSM JSON ingestion.

## 3. Architecture Overview
### 3.1 City & OSM Pipeline (`Tools/fetch_osm_hazaribagh.py` + `Tools/build_ue_city.py` + `UHGCityDataSubsystem`)
- Overpass API extracts Hazaribagh city bounding box (`23.972, 85.335, 24.015, 85.388`) centered on Jhanda Chowk / Hazaribagh Jheel (`23.9925, 85.3637`).
- Converts lat/lon to local Unreal centimeter coordinates (`1m = 100 UU`, X=East, Y=South/North-inverted per UE left-handed coords, Z=Up with Canary Hill elevation heightfield).
- Generates `Data/hazaribagh_osm.json` containing:
  - Road graph nodes & directed lane edges (`highway` types: trunk, primary, secondary, residential, service/gali).
  - Building footprint polygons with height estimates.
  - Water polygons (Hazaribagh Lake / Jheel) & landmark zones (Canary Hill, Bara Bazar Galiyaan, Bus Stand, Police Line).
- Editor builder generates Nanite-enabled StaticMesh assets (`Content/City/Meshes/`) with complex/simple collision, World Partition cells, HLODs, and a background `ALidarPointCloudActor` (`NoCollision`) for the distant Hazaribagh plateau ridge.

### 3.2 Core C++ Subsystems (`Source/HazaribaghGaliz/`)
- `UHGGameInstance`: Save/Load (`UHGSaveGame`), persistent settings, chapter/mission state, audio/radio preferences.
- `UHGCityDataSubsystem`: Loads `hazaribagh_osm.json`, provides A* shortest-path road routing, nearest road node/edge queries, lane coordinates, and district lookup.
- `UHGTrafficSubsystem`: Spawns and manages AI traffic vehicles along OSM road edges, intersection phasing, horn triggers, and player-proximity braking/evasion.
- `UHGPedestrianSubsystem` + `AHGPedestrianNPC`: StateTree-driven daily routines (stroll, shopkeeper stall, lakeside idle, flee on danger) + Ollama dialogue hook for key NPCs.
- `UHGWantedDirectorSubsystem`: 1–5 star tactical AI Director:
  - Witness detection & timed crime reporting.
  - LKP + velocity prediction cone.
  - Dynamic roadblock placement on predicted escape edges.
  - Tactical unit budgeting (Constables -> Cruisers -> Roadblocks -> Tactical SUVs -> City Lockdown).
  - Line-of-sight search & cooldown timer.
- `UHGOllamaDialogueSubsystem`: Async `FHttpModule` POST to `http://localhost:11434/api/chat` (auto-discovers local model via `/api/tags`, preferring `gpt-oss:20b` or available model) with 8-second timeout and instant Hinglish fallback library.
- `UHGStorySubsystem`: Loads all 28 missions across 5 chapters from `Data/missions.json`, manages active mission stage, 3D beacon actor, checkpoint saving, fail/retry, and telemetry.
- `UHGRadioSubsystem`: 3 original Hazaribagh stations (*91.4 Jheel FM*, *104.2 Gali Beats*, *88.8 Canary Rock*) synthesizing original ambient/music cues and DJ announcements.

### 3.3 Rendering & Performance Settings
- `r.Nanite=1`, `r.DynamicGlobalIlluminationMethod=1` (Lumen), `r.ReflectionMethod=1` (Lumen Reflections), `r.VirtualTextures=1`.
- World Partition streaming enabled on `HazaribaghCity` map with HLOD0/HLOD1 generation.
- Scalability defaults tuned for High @ 1080p targeting ≥ 60 FPS on RTX 5060 Ti 16 GB.
