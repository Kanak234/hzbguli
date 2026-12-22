# Build Report — Hazaribagh Galiz (HACK CITY AI)

> **v1.1 update (2026-12-20) — code changes made, NOT yet compiled or play-tested.** See
> `Docs/V1_1_CHANGELOG.md` for every fix and `Docs/ANTIGRAVITY_BUG_BOUNTY_PROMPT.md` for the build + test
> pass. Everything below this note describes v1.0 and was not re-verified for v1.1.

- **Project**: Hazaribagh Galiz
- **Team**: Wanted Level AI — **Kanak Prabhakar** (`kanakprabhakar72@gmail.com`)
- **Engine**: Unreal Engine 5.8.4 (C++20 + UMG/Canvas + Chaos Vehicles + StateTree + LiDAR Point Cloud + World Partition)
- **Project Root & Cache Isolation**: Strictly contained inside `F:\Projects\HazaribaghGaliz` (including `DerivedDataCache`, `Temp`, `Build\Windows`, `Store`).

---

## 1. What Was Built
1. **Authentic `±25 km` (`50 km x 50 km`) Flat Voxel Hazaribagh District (OpenStreetMap + On-Demand Sectors + Lumen)**:
   - Merged district-wide Overpass API extraction (`hazaribagh_osm.json`: `9,399` roads, `193,037` nodes, `389,124` edges, `1,801` OSM/village buildings, `118` villages, `307` waterbodies, `104` rivers/streams, `58` forests/woods, `21` named landmarks covering Hazaribagh, Sindur, Katkamsandi, Barkagaon, Ichak, Padma, Daru, Mandu, Churchu, and Chharwa Dam). Strictly zero proprietary map imagery (`© OpenStreetMap contributors` ODbL attribution only).
   - Generated **25 uncompressed nearest-neighbor textures** (`TF_Nearest`, no mip blur), including natural earthy grass (`T_Voxel_Grass.png`) and repeating `2.5m x 3.0m` window mask (`T_Voxel_MacroWindowMask.png`), plus `MPC_VoxelWorld` (`NightGlow`), `SM_VoxelCube`, 24 `MV_*` architectural materials with daytime ambient sky-bounce, and 7 `MV_Macro_*` world-aligned windowed Far-LOD materials via [HGCityBuilderCommandlet.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGCityBuilderCommandlet.cpp).
   - Runtime [HGCityLoader.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGCityLoader.cpp) streams `64m x 64m` HISM sectors on demand around the camera + renders `6,800` Far-LOD windowed buildings across `1,829` sectors, `193,804` road segments, `14,743` river segments with bridges, `58` forests, alternating streetlights + `18` pooled warm amber night lights, blocky sky clouds, and balanced Lumen + EV100 (`6.8–9.4` day / `5.6–9.8` night).
   - Converted Player ([HGPlayerCharacter.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGPlayerCharacter.cpp)) & NPCs ([HGPedestrianNPC.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGPedestrianNPC.cpp)) to articulated blocky cube humanoids with crisp facial features, shoes, and Male/Female outfits (`28M / 17F` sampled) + anti-push stance (`ECC_Vehicle` overlap to prevent ped-capsule vehicle flings).
2. **Simulator / Free Roam Mode (Built & Verified First)**:
   - **Day/Night Cycle & Weather** ([HGEnvironmentSubsystem.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGEnvironmentSubsystem.cpp)): Dynamic 24-hour sun/moon cycle, balanced sky fill so shadowed street facades stay textured, Clear Sun / Monsoon Rain / Winter Fog, and market hours (`08:00–21:30`).
   - **Chaos Vehicles** ([HGVehicleBase.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGVehicleBase.cpp)): 5 rigged blocky glTF 2.0 vehicles with visible seats, steering wheel, headlights/taillights, seated drivers, clean ground-clear `Chassis`-only `FKBoxElem` PhysicsAssets, `+10 cm` `CenterOfMassOverride`, `3.8x` roll/pitch inertia, and automatic 2.0s `UpZ < 0.85` nearest-lane auto-righting (`30/30` upright in Shipping!).
   - **Traffic AI** ([HGTrafficSubsystem.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGTrafficSubsystem.cpp)): Left-hand Indian lane following (`>= 9m` spawn spacing, `1.25s` startup settle, `15.5m` forward-cone braking + intersection slowdown), player-proximity horns, and fixed-route *Jheel Express* buses.
   - **StateTree Crowd, Wanted AI Director (1–5★) & Async Ollama**: O(1) `512m` spatial grid + sparse `TMap` A* routing across `193k` nodes, LKP interceptors, roadblocks, and non-blocking Ollama (`gpt-oss:20b` detected online) with Hinglish fallback.
   - **Free-Roam Activities & HUD**: District Auto-Taxi, Delivery, Street Races, Judge Demo Panel `[F8]`, AABB-culled OSM Vector Minimap with rivers & forests, 3 original radio stations, and KP orbit watermark (`logo-mark.svg`).
3. **Story Mode (6 Chapters, 36 Missions, ~15.52 Hours)**:
   - Full story bible in [STORY.md](file:///F:/Projects/HazaribaghGaliz/Docs/STORY.md) and 36-mission district campaign (`M01`–`M36`, `931` min) in [missions.json](file:///F:/Projects/HazaribaghGaliz/Data/missions.json) + [HGStorySubsystem.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGStorySubsystem.cpp).
4. **Shipping Package & Store Bundle**:
   - Packaged Windows Shipping build in `F:\Projects\HazaribaghGaliz\Build\Windows\HazaribaghGaliz.exe` (`IoStore` `193.50 MiB`).
   - Built Microsoft Store MSIX (`HazaribaghGaliz_1.0.0.0_x64.msix`, `56` files, `0` `.pdb` files verified via `makeappx unpack`) with Partner Center `AppxManifest.xml` identity (`KanakPrabhakar.HazaribaghGaliz`) and `Store/Screenshots/` in `F:\Projects\HazaribaghGaliz\Store\`.

---

## 2. Add-On 1: Visualize — System Architecture Diagram
```mermaid
flowchart TD
    OSM["OpenStreetMap Overpass API<br/>(50 km Hazaribagh District)"] --> JSON["hazaribagh_osm.json<br/>9,399 roads · 193,037 nodes"]
    JSON --> CityBuilder["HGCityBuilderCommandlet<br/>25 Voxel Textures · MV_Macro_* · FKBoxElem Vehicles"]
    JSON --> CitySub["UHGCityDataSubsystem<br/>512m Grid + Sparse A* & District Queries"]

    CitySub --> Traffic["UHGTrafficSubsystem<br/>OSM Lanes + Fixed-Route Buses"]
    CitySub --> Wanted["UHGWantedDirectorSubsystem<br/>Witnesses · LKP · Roadblocks · 1-5★"]
    CitySub --> Story["UHGStorySubsystem<br/>6 Chapters · 36 Missions"]
    CitySub --> FreeRoam["UHGFreeRoamActivitySubsystem<br/>Auto-Taxi · Delivery · Race"]

    Env["UHGEnvironmentSubsystem<br/>24h Day/Night + Sun/Rain/Fog"] --> Traffic
    Env --> Peds["UHGPedestrianSubsystem<br/>StateTree Crowds & Shopkeepers"]

    Player["AHGPlayerCharacter / AHGVehicleBase<br/>Chaos Vehicles + Bijli Stunner"] --> Wanted
    Player --> Ollama["UHGOllamaDialogueSubsystem<br/>Async localhost:11434 (gpt-oss:20b)<br/>+ Hinglish Fallback"]

    Wanted --> HUD["AHGHUD + UHGInGameOverlayWidget<br/>OSM Vector Minimap · Stars · Demo Panel [F8] · KP Mark"]
    Ollama --> HUD
    Story --> HUD
```

---

## 3. Add-On 2: Worst-Case Plan (Live Demo Failure Modes & Fallbacks)
| Failure Scenario | Automatic Mitigation / Manual Fallback |
|---|---|
| **Ollama server stops, lags, or model isn't loaded** | `UHGOllamaDialogueSubsystem` uses a 2.5s probe + 10s request timeout on background HTTP threads. Game thread never blocks; immediately serves character- & wanted-level-aware Hinglish fallback lines and allows `[F8]` → **Re-Probe Ollama** once restarted. |
| **Chaos Vehicle flips or gets wedged in narrow galiyaan** | Auto-righting resets any vehicle with `UpZ < 0.85` for 2s upright onto the nearest road lane; press `[F]` anytime to exit and board passing vehicles. |
| **Frame rate drops on weaker laptop/projector GPU** | Open Pause `[Esc]` → **Settings** → **Cycle Graphics Preset** down to Medium/Low and keep VSync/60 FPS cap active. |
| **MSIX requires trusted certificate on another PC** | Run the raw unpackaged Shipping binary directly from `F:\Projects\HazaribaghGaliz\Build\Windows\HazaribaghGaliz.exe` with zero install needed. |

---

## 4. Add-On 3: Victory Plan (How Kanak Presents to HACK CITY AI Judges)
1. **Hook (30s)**: Launch straight into **Simulator / Free Roam** at Jhanda Chowk. Point out the live **OSM Vector Minimap** matching real Hazaribagh streets, **Hazaribagh Jheel**, **Canary Hill**, and the **KP Orbit Watermark**.
2. **Chaos Vehicles & City Life (45s)**: Hop into the **Bhaukal Auto-Rickshaw** (`[F]`), honk (`[H]`), cycle **91.4 Jheel FM** (`[R]`), and trigger an **Auto-Taxi** job (`[J]`) while AI traffic & fixed-route *Jheel Express* buses navigate around you.
3. **AI Showcase — Demo Panel `[F8]` (90s)**:
   - Switch **Time** (`18:00 Evening Rush` → `23:00 Late Night`) and **Weather** (`Monsoon Rain`) to show live market hours & AI density/speed adaptation.
   - Talk (`[E]`) to **Bhola Chacha** to show live **Ollama Hinglish** dialogue (and mention the zero-freeze async fallback).
   - Trigger **3-Star → 5-Star Wanted Level** and show the **AI Director** telemetry: Witness reporting → LKP search circle expanding on the minimap → dynamic roadblocks placed ahead of your escape vector → evade to clear!
4. **Scale & Polish (30s)**: Open **Chapter & Mission Select** to showcase the **6-Chapter, 36-Mission (931 min / ~15.5h)** original district story, `© OpenStreetMap contributors` ODbL compliance, and the packaged **Microsoft Store MSIX** ready in `Store/`.
