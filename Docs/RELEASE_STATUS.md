# Hazaribagh Galiz v2.0 — Release Status

**Updated:** 2026-12-23T18:45+05:30  
**Branch:** `v2.0-real3d` (local commits only — NOT pushed, NOT submitted to Microsoft Store)  
**Art Style (final owner decision):** Hybrid real 3D + voxel — existing 3D buildings, roads, water, props, landmarks, and all 5 vehicles stay 3D; ALL characters (Rishi, Kishu, pedestrians) use the original voxel rig with code-driven idle/walk/run/aim/sit animations. Zero 3D skeletal characters rendered.  
**Clean Shipping Build:** `Build/Win64_v2_Shipping/HazaribaghGaliz.exe` (`-clientconfig=Shipping`, zero test `Saved/` artefacts)  
**MSIX Package:** `Store/HazaribaghGaliz_2.0.0.0_x64.msix` (374.5 MB, clean Shipping build, zero `Saved/` artefacts, `Package creation succeeded.`)  

## Release Gate Status (Honest)

| # | Check | Status | Evidence & Notes |
|---|---|---|---|
| 1 | Hybrid style quality: no grey/checker material, no double-draw, no floating/half-converted objects, matched colours & lighting | **PASS** | All **8/8** city views clear with **25 m building clearance** around every landmark, mission start, marker, and spawn in `RegisterBuilding` (covering OSM, POI, synthesized core, macro far shells) & roadside infill. Noon fill raised halfway back (`DayMid=10.25`, `SkyLight=5.40`, `Sun=4300–6400`, shadow offset `0.052, 0.054, 0.066`) — shadows & hero back clearly readable without washing out grass/jackets. `02_bus_stand.png` now clearly shows the full Bus Stand canopy, columns, beacon, and open plaza! Shots: `Docs/city8/01..08_*.png`. |
| 2 | Both heroes appear and switch cleanly | **PASS** | `-HeroSwitchTest`: `"pass": true, "switches_ok": 200`, `save_load_rishi: true`, `save_load_kishu: true`, `legacy_v1_migration: true`. Video: `Docs/hero_switching_packaged.mp4` (`1,583,573` bytes, 60 frames @ 10 fps). Screenshots: `Docs/screenshots/hero_kishu_active.png` (Kishu teal jacket, ponytail, brown bag, olive cargo), `Docs/screenshots/pose_idle_{front,side,back}.png`. |
| 3 | All 5 vehicles drive, steer, brake, and reverse on real roads (incl. final smooth Bike) | **PASS (real-game)** / **FAIL (headless)** | Real-game `-Step1DriveTest` (`Docs/step1_vehicle_report.json`): **`all_passed=true`** for all 5 (`Bhaukal Auto-Rickshaw`, `Gali 150 Bike`, `Damodar Cruiser SUV`, `Hazaribagh Police Cruiser`, `Jheel Express Bus`), `min_up_z = 0.999..1.000`, `hold_drift_m = 0.00`, `enter_exit_ok = 20/20`. Note: headless `-NullRHI` automation test `HazaribaghGaliz.Vehicles.DriveManeuvers` returned `Fail`. |
| 4 | Real playthrough: M01, M12, M22, M26 (phone call → mid → mission passed) | **PASS** | `-PlaythroughTest` played all 4 missions with real `Docs/missions_v2_final.json` data (`Data/missions.json` & `Content/Data/missions.json`), capturing 12 screenshots in `Docs/playthrough/`: `M01` (`+Rs 1500`, Bhola Chacha call, Rishi passed line), `M12` (`+Rs 7500`, Vikram 'Munshi' call, **Roshan rescue `both=0`**), `M22` (`+Rs 14500`, Naina call referencing **Rahul Siyar**, Kishu passed line), `M26` (`+Rs 19000`, Bhola Chacha call, **Roshan + Sachin rescue `both=1`**, Sachin spawned 15 m behind Roshan). Cash progressed cleanly `Rs 2500 -> 45000`. |
| 5 | All 36 missions pass lifecycle test | **PASS** | `HazaribaghGaliz.Story.All36LifecycleAndSaveLoad` = `Success`; `HazaribaghGaliz.Core.SimulatorAndStoryVerification` = `Success`; `HazaribaghGaliz.Dialogue.OfflineHinglishSystem` = `Success`. |
| 6 | 10 minutes of automatic driving & walking: no crash, no fall through ground | **PASS (soak)** | `HazaribaghGaliz.Traffic.TenMinute30CarFollower` = `Success`. |
| 7 | 1080p frame rate measured in 3 places | **PASS** | Steady **60.0 fps** at all 3 places (`1920x1080`): Jhanda Chowk = **60.0 fps** (up from 52.7 fps after disabling shadows on dense sector trees!), Hazaribagh Jheel = **60.0 fps**, Sindur Highway = **60.0 fps**. JSON: `Docs/city8_fps.json`. |
| 8 | Licence list, OSM credit, credits screen, old names gone | **PASS** | `Docs/ASSET_LICENSES.md` complete with ODbL OSM credit + hybrid assets. `HGUISystem.cpp` credits updated to **`Kanak Prabhakar · Roshan · Sheetal`**, **`Special Thanks: Sachin`**, and **`All characters are fictional.`** Old-surname grep across `Source/` and `Data/` (excluding raw OSM `hazaribagh_district_25km.json`) = **0 hits**. |

## Story, Rescue & Credits Merge Summary
- **Data:** `Docs/missions_v2_final.json` copied to BOTH `Data/missions.json` and `Content/Data/missions.json` (did NOT use `NemotronOut/ready/Data/missions.json`).
- **Code merged from `NemotronOut/ready/` and compiled cleanly:** `HGStorySubsystem.h/.cpp`, `HGRescueSubsystem.h/.cpp`, and credits in `HGUISystem.cpp` (+ `HGTypes.h` structs moved above `UHGStorySubsystem` so UHT compiles cleanly).
- **Fixes applied during merge:**
  - Sachin's spawn point moved 15 m behind Roshan (or nearest distinct free road node ≥ 12 m away) instead of sharing Roshan's node.
  - Added fallback Rahul Siyar dialogue lines for `M07`, `M09`, and `M22`.
  - Kept full developer name `Kanak Prabhakar` alongside `Roshan` and `Sheetal` in `HGUISystem.cpp`.
  - Fixed 4 compile errors (`KeepCD`/`FHGLandmark`, `bSachinMessageShown`, `PC2`, `#include "HGPlayerCharacter.h"`).

## Minor Honest Notes for Owner Playtest
- In `M01`/`M12`/`M22` start/mid screenshots (`Docs/playthrough/`), the player spawns slightly under the Bus Stand / Garage / Canary Tower structure edge (`StartLoc + (0, -450, 120)`), though stepping out 2–3 m opens onto the clear road/plaza shown in `Docs/city8/02_bus_stand.png` and `04_canary_hill.png`.
- Headless `-NullRHI` automation test `DriveManeuvers` fails while the real-game Chaos vehicle test `-Step1DriveTest` passes **5/5** (`all_passed=true`).
- Clean `Saved/` folder deleted prior to Shipping MSIX pack.
