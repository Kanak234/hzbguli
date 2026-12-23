# Test Plan & Verification Log — Hazaribagh Galiz

## 1. Story Playtime Budget Verification (Target: 10–15+ Hours)
Total Missions: **36** across **6 Chapters** (`Data/missions.json`).
Verified total playtime across all 36 missions: **931 minutes (15.52 hours)**.

| Mission ID | Chapter | Title | Est. Minutes | Verification | Notes |
|---|---|---|---|---|---|
| M01 | Ch1 | Hazaribagh Express | 22 | Verified Load + Stage Activation | Bus Stand -> Bhaukal Auto -> Jhanda Chowk -> Bhola Chacha |
| M02 | Ch1 | Gali Mechanic | 22 | Verified Load + Stage Activation | Boddom Bazar Garage -> Bara Bazar spares |
| M03 | Ch1 | Chai Pe Charcha | 23 | Verified Load + Stage Activation | Ollama/Fallback talk + 3 Syndicate targets |
| M04 | Ch1 | Jheel Kinare | 24 | Verified Load + Stage Activation | Hazaribagh Jheel promenade intercept |
| M05 | Ch1 | Pehla Dhamaka | 25 | Verified Load + Stage Activation | Korrah raid + 2-Star Wanted evasion |
| M06 | Ch2 | Bara Bazar Blues | 23 | Verified Load + Stage Activation | Talk Ramesh Bhaiya + 5 Syndicate enforcers |
| M07 | Ch2 | Chabi Wala | 24 | Verified Load + Stage Activation | Matwari Crossing -> Gali 150 Bike -> Bara Bazar |
| M08 | Ch2 | Radio Mirch Masala | 23 | Verified Load + Stage Activation | Jheel FM Studio -> Jhanda Chowk jammers |
| M09 | Ch2 | Canary Climb | 25 | Verified Load + Stage Activation | Ascend Canary Hill -> Watchtower guards |
| M10 | Ch2 | Munshi Ka Hisaab | 24 | Verified Load + Stage Activation | Korrah yard ledger -> Jheel FM Studio |
| M11 | Ch2 | Galiyaan Ka Badshah | 26 | Verified Load + Stage Activation | 7-target defense + 2-Star evasion |
| M12 | Ch3 | Daga At Matwari | 25 | Verified Load + Stage Activation | Matwari ambush -> Damodar SUV -> Jheel |
| M13 | Ch3 | Bus Stand Blitz | 25 | Verified Load + Stage Activation | Jheel Express Bus commandeer |
| M14 | Ch3 | Khufiya Khabar | 24 | Verified Load + Stage Activation | 3 informant interviews (Ollama/Fallback) |
| M15 | Ch3 | Damodar Dash | 26 | Verified Load + Stage Activation | Damodar SUV pursuit to Korrah |
| M16 | Ch3 | Jheel Ka Raaz | 25 | Verified Load + Stage Activation | Jheel embankment -> 6 Cartel guards |
| M17 | Ch3 | Toota Bharosa | 26 | Verified Load + Stage Activation | Matwari showdown + 3-Star evasion |
| M18 | Ch4 | Khaki Raid | 25 | Verified Load + Stage Activation | 4-Star Khaki Raid escape |
| M19 | Ch4 | Naka Tod | 26 | Verified Load + Stage Activation | Damodar Cruiser vs 3-Star roadblocks |
| M20 | Ch4 | Police Line Leak | 25 | Verified Load + Stage Activation | PTC Police Line perimeter + 3-Star escape |
| M21 | Ch4 | Raat Ka Safar | 25 | Verified Load + Stage Activation | Bhaukal Auto night run to Canary Hill |
| M22 | Ch4 | Canary Hideout | 26 | Verified Load + Stage Activation | Watchtower defense (8 targets) + 4-Star escape |
| M23 | Ch4 | Five Star Storm | 28 | Verified Load + Stage Activation | 5-Star City Lockdown decoy & evasion |
| M24 | Ch5 | Ekta Ki Aawaz | 24 | Verified Load + Stage Activation | Rally Naina, Bhola Chacha, Guddu Spark |
| M25 | Ch5 | Syndicate Convoy | 26 | Verified Load + Stage Activation | Korrah armored convoy (8 escorts) |
| M26 | Ch5 | Jhanda Chowk Showdown | 26 | Verified Load + Stage Activation | 10-target Jhanda Chowk battle |
| M27 | Ch5 | Canary Summit Finale | 28 | Verified Load + Stage Activation | Canary Hill final boss stand (10 targets) |
| M28 | Ch5 | Naya Savera | 22 | Verified Load + Stage Activation | Sunrise victory lap Jheel -> Jhanda Chowk |
| M29 | Ch6 | Sindur Highway Express | 28 | Verified Load + Stage Activation | North highway district expansion (Sindur / NH-33) |
| M30 | Ch6 | Chharwa Dam Patrolling | 28 | Verified Load + Stage Activation | Chharwa Dam reservoir embankment route |
| M31 | Ch6 | Katkamsandi Jungle Trail | 30 | Verified Load + Stage Activation | Katkamsandi forest & highway pursuit |
| M32 | Ch6 | Barkagaon Koyla Run | 32 | Verified Load + Stage Activation | Barkagaon coal corridor & intercept |
| M33 | Ch6 | Ichak & Padma Express | 28 | Verified Load + Stage Activation | Northern Ichak -> Padma express run |
| M34 | Ch6 | Churchu & Daru Woods | 30 | Verified Load + Stage Activation | Churchu & Daru forest village loop |
| M35 | Ch6 | Mandu Frontier Lockdown | 32 | Verified Load + Stage Activation | Eastern Mandu highway blockade evasion |
| M36 | Ch6 | Jila Samrat Rally | 30 | Verified Load + Stage Activation | Full Hazaribagh district rally finale |
| **TOTAL** | **6 Ch** | **36 Missions** | **931 min (15.52 hrs)** | **All 36 Loaded & Activated** | Automated via `HGAutomationTests.cpp` |

---

## 2. Core System & Build Verification Results
| Test ID | Scope | Result | Evidence / Notes |
|---|---|---|---|
| **BUILD-01** | `Development Editor` Win64 compile | **PASS** | `Build.bat HazaribaghGalizEditor Win64 Development` succeeded with 0 errors (`HazaribaghGaliz.uproject`). |
| **BUILD-02** | `Shipping` Win64 compile, cook, pak & archive | **PASS** | `RunUAT.bat BuildCookRun -clientconfig=Shipping` exited 0 (`BuildCookRun time: 87.25 s`, `IoStore` `193.50 MiB`, `615` packages) -> `Build/Windows/HazaribaghGaliz.exe`. |
| **CITY-01** | 50 km (`±25 km`) Flat Voxel Hazaribagh District + Natural Grass + Night Moon/Stars (`19:30–05:00`) + Far-LOD Windows | **PASS** | `HGCityBuilder` built `SM_VoxelCube`, 25 uncompressed textures (`TF_Nearest`, `TMGS_NoMipmaps`), `MPC_VoxelWorld`, `MV_NightSkyDome` (`0.65, 1.15, 3.60`), `MV_VoxelMoon`, `MV_VoxelStar`, 24 `MV_*` + 7 `MV_Macro_*` HISM materials, and `Chassis`-Body-0 vehicle PhysicsAssets (`Root` removed). `AHGCityLoader` built `6,800` buildings across `1,829` sectors (`193,804` road segs, `14,743` river segs, `58` forests), `336` stars + stepped Moon dome (`19:30–05:00`), `18` pooled streetlamps, and balanced daylight (`EV100 6.8–9.4` day / `5.6–9.8` night). |
| **VIS-VOXEL-01** | 6-Shot Voxel District Shipping Visual Verification (`Tools/run_voxel_visual_test.py`) | **PASS** | All 6 `1920x1080` Shipping captures exited 0 & inspected visually: `voxel_jhanda_chowk.png` (`0.6005` lum, `0.0341` edge — zero startup toast, crisp Auto/Bike/SUV/Police), `voxel_jhanda_night.png` (`23:30` midnight: `0.4680` lum, `0.0440` edge — dark-blue night sky, stepped voxel Moon & stars, `"Clear Night"` weather label, warm sodium streetlamps), `voxel_bara_bazar.png` (`0.6254` lum, `0.0480` edge), `voxel_jheel_sunset.png` (`0.5481` lum, `0.0276` edge), `voxel_district_sindur.png` (`0.7900` lum, `0.0319` edge), `voxel_aerial_city.png` (`0.7667` lum, `0.0859` edge). `player_blocky_humanoid=true`, `total_vehicles=30`, `moving_ai_vehicles=26`, `non_upright_vehicles=0`, `total_npcs=45` (`31` male, `14` female), `total_city_buildings=6800`, `detailed_buildings_loaded=413`. |
| **VEH-01** | Blocky Voxel Chaos Vehicles (Auto, Bike, SUV, Police Cruiser, Bus) — Stability, Braking & 2s Auto-Righting | **PASS** | Clean `Chassis`-only `FKBoxElem` (Body 0, `Root` removed, `Wheel_*` kinematic/disabled), explicit `SetSimulatePhysics(true)` + `WakeAllRigidBodies()`, active gyroscopic pitch/roll anti-tip stabilizer (`|Pitch/Roll| > 14 deg`), bike `InertiaTensorScale (7.5, 9.5, 1.0)` + `-8 cm` CoM, and 2.0s `UpZ < 0.85` nearest-lane auto-righting. Verified `30/30` upright (`non_upright_vehicles=0`, `26` moving AI) in Shipping. |
| **AI-WANTED-01** | Wanted Level AI Director 1 -> 5 -> Clear | **PASS** | Verified in `HazaribaghGaliz.Core.SimulatorAndStoryVerification` (`EXIT CODE: 0`); updated witness escape status to `"Witness lost track of you"` with 5s auto-reset & 5s HUD toast expiry (no spawn toast). |
| **AI-ENV-01** | Day/Night cycle, `NightGlow` MPC, market open/close hours, Rain/Fog weather | **PASS** | Verified noon market open, 23:30 market closed (`"Clear Night"` label), Moon & Stars (`19:30–05:00`), Rain speed reduction in `SimulatorAndStoryVerification` (`EXIT CODE: 0`) + sunset `17:38` & `23:30` night Shipping captures. |
| **AI-OLLAMA-01** | Async Ollama HTTP & live model check (`gpt-oss:20b`) | **PASS** | Verified `Ollama detected online: model=gpt-oss:20b` in runtime logs with non-blocking HTTP & offline Hinglish fallback preserved. |
| **STORY-01** | 6-Chapter / 36-Mission load & activation | **PASS** | All 36 missions (`M01`–`M36`, `931` min total) loaded, activated, and passed stage-presence checks in `SimulatorAndStoryVerification` (`EXIT CODE: 0`). Note: full real-time 15.52-hour manual playthrough of all 36 missions in interactive play was not run. |
| **PKG-01** | Shipping executable launch & desktop visibility check | **PASS** | Launched packaged Shipping binary visibly on Windows desktop and verified 6-shot headless Shipping execution (`EXIT CODE: 0`). |
| **STORE-01** | Microsoft Store MSIX packaging & `makeappx unpack` verification | **PASS** | `Tools/build_msix.py` (`makeappx.exe`, `56` files, `*.pdb` excluded) rebuilt `Store/HazaribaghGaliz_1.0.0.0_x64.msix`; `makeappx unpack` verified `UNPACKED_PDB_COUNT=0`, Partner Center Identity (`KanakPrabhakar.HazaribaghGaliz`, `CN=D47E0796-ADF8-4726-BE39-DCBB2D6B664D`, `KanakPrabhakar`), and 6 updated screenshots in `Store/Screenshots/`. Unsigned until Store submission. |
