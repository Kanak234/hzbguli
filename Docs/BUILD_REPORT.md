# Build Report — Hazaribagh Galiz (HACK CITY AI)

- **Project**: Hazaribagh Galiz
- **Team**: Wanted Level AI — **Kanak Prabhakar** (`kanakprabhakar72@gmail.com`)
- **Engine**: Unreal Engine 5.8.4 (C++20 + UMG/Canvas + Chaos Vehicles + StateTree + LiDAR Point Cloud + World Partition)
- **Project Root & Cache Isolation**: Strictly contained inside `F:\Projects\HazaribaghGaliz` (including `DerivedDataCache`, `Temp`, `Build\Windows`, `Store`).

---

## 1. What Was Built
1. **Authentic Flat Voxel Hazaribagh City (OpenStreetMap + Chunked HISM + Lumen)**:
   - Enriched Overpass API extraction (`25,650` open OSM elements in `hazaribagh_osm_raw_v2.json` -> [hazaribagh_osm.json](file:///F:/Projects/HazaribaghGaliz/Data/hazaribagh_osm.json): `1,857` roads, `465` OSM buildings with `building:levels`/category, `52` waterbodies, `19` parks/playgrounds, `196` named POIs including temples, churches, mosques, schools, hospitals, bus stations, and shops). Created `Data/ReferencePhotos/` ([extract_reference_palette.py](file:///F:/Projects/HazaribaghGaliz/Tools/extract_reference_palette.py)) for user-owned street photo palettes (`© OpenStreetMap contributors` attribution only, zero proprietary map imagery).
   - Generated **24 original 16x16 nearest-neighbor voxel textures** (`TF_Nearest`, no mip blur), `MPC_VoxelWorld` (`NightGlow`), `SM_VoxelCube`, and 24 `MV_*` HISM materials via [HGCityBuilderCommandlet.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGCityBuilderCommandlet.cpp).
   - Runtime [HGCityLoader.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGCityLoader.cpp) streams `16x16` block chunks (`64x64m` HISM sectors) + Macro LOD building/ground HISMs (`5,500` buildings across Jhanda Chowk plaza, Bara Bazar stalls & arch, flat Canary Park watchtower, Hazaribagh Jheel stone promenade, blocky sky clouds, Lumen + EV100 `8.0–12.0` PostProcessVolume).
   - Converted Player ([HGPlayerCharacter.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGPlayerCharacter.cpp)) & NPCs ([HGPedestrianNPC.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGPedestrianNPC.cpp)) to articulated blocky cube humanoids with limb swing animations and Indian outfits (kurta, saree, school uniform, Jharkhand police khaki), and rebuilt all 5 Chaos Vehicles as upright blocky voxel meshes ([generate_vehicles.py](file:///F:/Projects/HazaribaghGaliz/Tools/generate_vehicles.py), [HGVehicleBase.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGVehicleBase.cpp)).
2. **Simulator / Free Roam Mode (Built & Verified First)**:
   - **Day/Night Cycle & Weather** ([HGEnvironmentSubsystem.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGEnvironmentSubsystem.cpp)): Dynamic 24-hour sun rotation, Moonlight, Clear Sun / Monsoon Rain / Winter Fog, and time-of-day market hours (`08:00–21:30`).
   - **Chaos Vehicles** ([HGVehicleBase.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGVehicleBase.cpp)): 5 rigged glTF 2.0 vehicles with PhysicsAssets & Indian-road handling curves (*Bhaukal Auto-Rickshaw*, *Gali 150 Bike*, *Damodar Cruiser SUV*, *Hazaribagh Police Cruiser*, *Jheel Express Bus*).
   - **Traffic AI** ([HGTrafficSubsystem.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGTrafficSubsystem.cpp)): Left-hand Indian lane following on the OSM road graph, intersection pauses, player-proximity braking & horns, plus fixed-route *Jheel Express* buses.
   - **StateTree Crowd & NPC AI** ([HGPedestrianNPC.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGPedestrianNPC.cpp), [HGPedestrianSubsystem.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGPedestrianSubsystem.cpp)): Strolling crowds, Bara Bazar shopkeepers opening/closing with markets, danger flee reactions, and non-gory stun takedowns.
   - **Wanted Level AI Director (1–5 Stars)** ([HGWantedDirectorSubsystem.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGWantedDirectorSubsystem.cpp)): Witness crime reporting delay, Last-Known Position (LKP) velocity cone, A* OSM interceptor routing, dynamic roadblocks (Stars 3–5), and LOS search-to-cooldown evasion.
   - **Async Hinglish Ollama NPCs** ([HGOllamaDialogueSubsystem.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGOllamaDialogueSubsystem.cpp)): Non-blocking HTTP calls to `http://127.0.0.1:11434` (`gpt-oss:20b` auto-detected) with contextual Hinglish fallback lines when offline.
   - **Free-Roam Activities & Judge Demo Panel `[F8]`** ([HGFreeRoamActivitySubsystem.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGFreeRoamActivitySubsystem.cpp), [HGUISystem.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGUISystem.cpp)): Auto-Taxi passenger jobs, Bara Bazar deliveries, Street Races, live time/weather/traffic/wanted controls, OSM Vector Minimap HUD, 3 original radio stations, and KP orbit watermark (`logo-mark.svg`).
3. **Story Mode (5 Chapters, 28 Missions, ~11.53 Hours)**:
   - Full story bible in [STORY.md](file:///F:/Projects/HazaribaghGaliz/Docs/STORY.md) and data-driven campaign in [missions.json](file:///F:/Projects/HazaribaghGaliz/Data/missions.json) + [HGStorySubsystem.cpp](file:///F:/Projects/HazaribaghGaliz/Source/HazaribaghGaliz/Private/HGStorySubsystem.cpp).
4. **Shipping Package & Store Bundle**:
   - Packaged Windows Shipping build in `F:\Projects\HazaribaghGaliz\Build\Windows\HazaribaghGaliz.exe`.
   - Built Microsoft Store MSIX (`HazaribaghGaliz_1.0.0.0_x64.msix`, `367.7 MB`) and Store listing text + 4 voxel screenshots in `F:\Projects\HazaribaghGaliz\Store\`.

---

## 2. Add-On 1: Visualize — System Architecture Diagram
```mermaid
flowchart TD
    OSM["OpenStreetMap Overpass API<br/>(24,856 Hazaribagh elements)"] --> JSON["hazaribagh_osm.json<br/>1,857 roads · 17,150 nodes"]
    JSON --> CityBuilder["HGCityBuilderCommandlet<br/>Nanite Meshes + LiDAR Skyline + glTF Vehicles"]
    JSON --> CitySub["UHGCityDataSubsystem<br/>A* Routing & District Queries"]

    CitySub --> Traffic["UHGTrafficSubsystem<br/>OSM Lanes + Fixed-Route Buses"]
    CitySub --> Wanted["UHGWantedDirectorSubsystem<br/>Witnesses · LKP · Roadblocks · 1-5★"]
    CitySub --> Story["UHGStorySubsystem<br/>5 Chapters · 28 Missions"]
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
| **Chaos Vehicle flips or gets wedged in narrow galiyaan** | Press `[F]` to exit immediately on foot, walk a few meters, and board any passing Bhaukal Auto / Bike / SUV in traffic (or press `[F8]` / Story Checkpoint Retry). |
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
4. **Scale & Polish (30s)**: Open **Chapter & Mission Select** to showcase the **5-Chapter, 28-Mission (~11.5h)** original story, `© OpenStreetMap contributors` ODbL compliance, and the packaged **Microsoft Store MSIX** ready in `Store/`.
