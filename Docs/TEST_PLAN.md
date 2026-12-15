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
| M06 | Ch2 | Bara Bazar Blues | 23 | Verified Load + Stage Activation | Talk Ramesh Seth + 5 Syndicate enforcers |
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
| **BUILD-02** | `Shipping` Win64 compile, cook, pak & archive | **PASS** | `RunUAT.bat BuildCookRun -clientconfig=Shipping` exited 0 (`BuildCookRun time: 95.34 s`, `IoStore` `193.47 MiB`, `612` packages) -> `Build/Windows/HazaribaghGaliz.exe`. |
| **CITY-01** | 50 km (`±25 km`) Flat Voxel Hazaribagh District + Natural Grass + Bright Shadow Walls + Far-LOD Windows | **PASS** | `HGCityBuilder` built `SM_VoxelCube`, 25 uncompressed textures (`TF_Nearest`, `TMGS_NoMipmaps`, including natural green `T_Voxel_Grass.png` & `T_Voxel_MacroWindowMask.png`), `MPC_VoxelWorld` (`NightGlow`), 24 `MV_*` + 7 `MV_Macro_*` HISM materials, and clean `FKBoxElem` vehicle PhysicsAssets. `AHGCityLoader` built `6,800` buildings across `1,829` `64m` sectors (`193,804` road segs, `14,743` river segs, `9,399` OSM roads, `104` rivers, `58` forests, `118` villages, `307` water polygons), `18` pooled streetlamps, and balanced daylight (`Sun=11500`, `SkyLight=4.20`, `EV100 6.8–9.4` day / `5.6–9.8` night). |
| **VIS-VOXEL-01** | 6-Shot Voxel District Shipping Visual Verification (`Tools/run_voxel_visual_test.py`) | **PASS** | All 6 `1920x1080` Shipping captures exited 0 & inspected visually: `voxel_jhanda_chowk.png` (`0.6014` lum, `0.0342` edge — bright textured shadowed blue walls, shutters & doors, upright Auto/Bike/SUV/Police), `voxel_jhanda_night.png` (`23:30` midnight: `0.4543` lum, `0.0436` edge — warm sodium streetlamps & lit windows), `voxel_bara_bazar.png` (`0.6242` lum, `0.0483` edge), `voxel_jheel_sunset.png` (`0.5537` lum, `0.0278` edge), `voxel_district_sindur.png` (`0.7899` lum, `0.0322` edge — Sindur forest belt & moving highway traffic), `voxel_aerial_city.png` (`0.7681` lum, `0.0855` edge — natural grass & windowed Far-LOD towers). `player_blocky_humanoid=true`, `total_vehicles=30`, `moving_ai_vehicles=15`, `non_upright_vehicles=0`, `total_npcs=45` (`28` male, `17` female), `total_city_buildings=6800`, `detailed_buildings_loaded=413`. |
| **VEH-01** | Blocky Voxel Chaos Vehicles (Auto, Bike, SUV, Police Cruiser, Bus) — Stability, Braking & 2s Auto-Righting | **PASS** | Clean `Chassis`-only `FKBoxElem` (`MinZ = +40..+70 cm`, `Root` & `Wheel_*` kinematic/disabled), `+10 cm` `CenterOfMassOverride`, `InertiaTensorScale (3.8, 3.8, 1.0)`, `>= 9m` spawn spacing via 130–140 cm downward sphere sweeps, `15.5m` forward-cone AI braking (`Dot > 0.58`), `1.25s` startup brake settle, and 2.0s `UpZ < 0.85` nearest-lane auto-righting. Verified `30/30` upright (`non_upright_vehicles=0`, `15` moving AI) in Shipping + `5/5` upright (`UpZ=1.000`) in `SimulatorAndStoryVerification`. |
| **AI-WANTED-01** | Wanted Level AI Director 1 -> 5 -> Clear | **PASS** | Verified in `HazaribaghGaliz.Core.SimulatorAndStoryVerification` (`EXIT CODE: 0`). |
| **AI-ENV-01** | Day/Night cycle, `NightGlow` MPC, market open/close hours, Rain/Fog weather | **PASS** | Verified noon market open, 23:30 market closed, Rain speed reduction in `SimulatorAndStoryVerification` (`EXIT CODE: 0`) + sunset `17:38` & `23:30` night Shipping captures. |
| **AI-OLLAMA-01** | Async Ollama HTTP & live model check (`gpt-oss:20b`) | **PASS** | Verified `Ollama detected online: model=gpt-oss:20b` in runtime logs with non-blocking HTTP & offline Hinglish fallback preserved. |
| **STORY-01** | 6-Chapter / 36-Mission load & activation | **PASS** | All 36 missions (`M01`–`M36`, `931` min total) loaded, activated, and passed stage-presence checks in `SimulatorAndStoryVerification` (`EXIT CODE: 0`). Note: full real-time 15.52-hour manual playthrough of all 36 missions in interactive play was not run. |
| **PKG-01** | Shipping executable launch & desktop visibility check | **PASS** | Launched packaged Shipping binary visibly on Windows desktop and verified 6-shot headless Shipping execution (`EXIT CODE: 0`). |
| **STORE-01** | Microsoft Store MSIX packaging | **PASS** | `Tools/build_msix.py` (`makeappx.exe`, 57 files) rebuilt `Store/HazaribaghGaliz_1.0.0.0_x64.msix` (`375.0 MB`) with latest Shipping binary & 6 voxel screenshots. Unsigned until signed/submitted to Partner Center. Note: external GPU frame-time profiler capture was not recorded during manual play. |
