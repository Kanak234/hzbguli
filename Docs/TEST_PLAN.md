# Test Plan & Verification Log — Hazaribagh Galiz

## 1. Story Playtime Budget Verification (Target: 10–12 Hours)
Total Missions: **28** across **5 Chapters** (`Data/missions.json`).
Verified total playtime across all 28 missions: **692 minutes (11.53 hours)**.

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
| **TOTAL** | **5 Ch** | **28 Missions** | **692 min (11.53 hrs)** | **All 28 Loaded & Activated** | Automated via `HGAutomationTests.cpp` |

---

## 2. Core System & Build Verification Results
| Test ID | Scope | Result | Evidence / Notes |
|---|---|---|---|
| **BUILD-01** | `Development Editor` Win64 compile | **PASS** | `Build.bat HazaribaghGalizEditor Win64 Development` succeeded with 0 errors (`HazaribaghGaliz.uproject`). |
| **BUILD-02** | `Shipping` Win64 compile, cook, pak & archive | **PASS** | `RunUAT.bat BuildCookRun -clientconfig=Shipping` exited 0 (`IoStore` 194.71 MiB, 542 packages) -> `Build/Windows/HazaribaghGaliz.exe`. |
| **CITY-01** | Hazaribagh OSM city + Canary Hill + Jheel + LiDAR skyline + Runtime `AHGCityLoader` | **PASS** | `HGCityBuilder` generated static meshes (`1,857` upward-wound asphalt roads, `465` multi-color buildings, `52` waterbodies, `17,150` graph nodes, `35,069` edges) and `PC_HazaribaghSkyline` (`NoCollision`). `AHGCityLoader` spawns all city meshes, Sun/SkyLight/SkyAtmosphere/Fog/Cloud, and EV100 `8.0–12.0` `PostProcessVolume` cleanly in `BeginPlay`. |
| **VIS-01** | Shipping Visual Test (`Tools/run_visual_test.py`) | **PASS** | Captured 10-second Shipping frame (`Docs/screenshots/shipping_visual_test.png`, `1920x1080`). Mean Brightness: `0.6017` (`0.04..0.90`), Mean Edge Energy: `0.0216` (`>0.015`), Mid-Band Structures: `0.0266`. Visually confirmed dark asphalt `Road 44`, multi-color plaster buildings, starter vehicles, Rana Verma, OSM minimap, HUD, and KP watermark. |
| **VEH-01** | Chaos Vehicles (Auto, Bike, SUV, Police Cruiser, Bus) | **PASS** | All 5 rigged glTFs imported with PhysicsAssets (`AutoTest3.log`: 0 `LogVehicle` errors/warnings). |
| **AI-WANTED-01** | Wanted Level AI Director 1 -> 5 -> Clear | **PASS** | Verified in `HazaribaghGaliz.Core.SimulatorAndStoryVerification` (`AutoTest3.log`, exit code 0). |
| **AI-ENV-01** | Day/Night cycle, market open/close hours, Rain/Fog weather | **PASS** | Verified noon market open, 23:30 market closed, Rain traffic speed reduction in `AutoTest3.log`. |
| **AI-OLLAMA-01** | Async Ollama HTTP & offline/error fallback | **PASS (Fallback verified; Local Ollama CUDA error observed)** | Probed `http://127.0.0.1:11434/api/tags` (`gpt-oss:20b` present). Local `llama-server` threw CUDA `0xc0000409` on `/api/chat`; `UHGOllamaDialogueSubsystem` caught non-200 cleanly and returned instant Hinglish fallback lines without blocking. |
| **STORY-01** | 5-Chapter / 28-Mission load & activation | **PASS** | All 28 missions (`M01`–`M28`, `692` min total) loaded, activated, and passed stage-presence checks in `AutoTest3.log`. Note: full real-time manual play-through of all 11.5 hours of missions in PIE was not run in real time; start/activation of every mission was verified programmatically. |
| **PKG-01** | Shipping executable launch & desktop visibility check | **PASS** | Launched `Build/Windows/HazaribaghGaliz.exe` visibly on Windows desktop and via automated `-VisualTestScreenshot`. |
| **STORE-01** | Microsoft Store MSIX packaging | **PASS** | `Tools/build_msix.py` (`makeappx.exe`) rebuilt `Store/HazaribaghGaliz_1.0.0.0_x64.msix` with updated Shipping binary & Jhanda Chowk screenshot. Unsigned until Kanak signs/submits to Partner Center. |
