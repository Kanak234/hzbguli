# Hazaribagh Galiz v2.0 — Release Status

**Updated:** 2026-12-23T18:24+05:30  
**Branch:** `v2.0-real3d` (local commits only — NOT pushed, NOT submitted to Microsoft Store)  
**Art Style (final owner decision):** Hybrid real 3D + voxel — existing 3D buildings, roads, water, props, landmarks, and all 5 vehicles stay 3D; ALL characters (Rishi, Kishu, pedestrians) use the original voxel rig with code-driven idle/walk/run/aim/sit animations. Zero 3D skeletal characters rendered.  
**Packaged Win64 Build:** `Build/Win64_v2/HazaribaghGaliz.exe` (`RunUAT BuildCookRun`, `ExitCode=0`, 0 cook errors)  
**MSIX Package:** `Store/HazaribaghGaliz_2.0.0.0_x64.msix` (443.3 MB, `Package creation succeeded.`)  

## Release Gate Status (Honest)

| # | Check | Status | Evidence & Notes |
|---|---|---|---|
| 1 | Hybrid style quality: no grey/checker material, no double-draw, no floating/half-converted objects, matched colours & lighting | **FAIL (7/8 clear)** | Inspected all 8 **packaged** 1080p shots (`Docs/city8/`): `01_jhanda_chowk.png`, `03_jheel.png` (pavilion on shore overlooking reflective blue lake!), `04_canary_hill.png`, `05_bara_bazar.png`, `06_matwari.png` (populated roadside 3D infill!), `07_village.png` (textured soil + village houses), `08_highway.png` (populated 2–5 floor corridor) all look clean with zero checkerboards, zero grey mannequins, zero double-draws, and balanced noon exposure. **OPEN:** `02_bus_stand.png` is still obstructed by a shaded building wall immediately South of the Bus Stand marker (`16 m` away) — needs a dedicated clearance fix in `HGCityLoader` or a clear Bus Stand road spawn/camera test before marking PASS. |
| 2 | Both heroes appear and switch in the **packaged** build | **PASS** | Packaged `HazaribaghGaliz.exe -HeroSwitchTest`: `"pass": true, "switches_ok": 200`, `save_load_rishi: true`, `save_load_kishu: true`, `legacy_v1_migration: true`. Video: `Docs/hero_switching_packaged.mp4` (1,583,573 bytes, 60 frames @ 10 fps). Screenshots: `Docs/screenshots/hero_kishu_active.png` (Kishu teal jacket, ponytail, brown bag, olive cargo), `Docs/screenshots/pose_idle_{front,side,back}.png`. Zero `Failed to load` lines for `Real3D`. |
| 3 | All 5 vehicles drive, steer, brake, and reverse on real roads | **PASS (real-game)** / **FAIL (headless)** | Real-game `-Step1DriveTest` report (`Docs/step1_vehicle_report.json`): `"all_passed": true` for all 5 (`Bhaukal Auto-Rickshaw`, `Gali 150 Bike`, `Damodar Cruiser SUV`, `Hazaribagh Police Cruiser`, `Jheel Express Bus`), `min_up_z = 0.999..1.000`, `hold_drift_m = 0.00`, `enter_exit_ok = 20/20`. Note: headless `-NullRHI` automation test `HazaribaghGaliz.Vehicles.DriveManeuvers` returned `Fail`. |
| 4 | M01, M12, and M22 can be completed | **PASS (automated)** | `HazaribaghGaliz.Core.SimulatorAndStoryVerification` = `Success` (in `-ExecCmds="Automation RunTests HazaribaghGaliz; Quit"`). Manual visual playthrough screenshots of M01/M12/M22 end screens not yet captured (note `02_bus_stand.png` obstruction near M01 start). |
| 5 | All 36 missions pass lifecycle test | **PASS** | `HazaribaghGaliz.Story.All36LifecycleAndSaveLoad` = `Success`; `HazaribaghGaliz.Dialogue.OfflineHinglishSystem` = `Success`. |
| 6 | 10 minutes of automatic driving & walking: no crash, no fall through ground | **PASS (soak)** | `HazaribaghGaliz.Traffic.TenMinute30CarFollower` = `Success`. |
| 7 | 1080p frame rate measured in 3 places (packaged Win64) | **PASS** | Measured in packaged `Build/Win64_v2/HazaribaghGaliz.exe -City8Test -ResX=1920 -ResY=1080`: Jhanda Chowk = **52.7 fps** (117 frames), Hazaribagh Jheel = **60.0 fps** (133 frames), Sindur Highway = **60.0 fps** (133 frames). JSON: `Docs/city8_fps.json`. |
| 8 | Licence list & OpenStreetMap credit complete, old names gone | **PASS** | `Docs/ASSET_LICENSES.md` updated with ODbL OSM attribution, all 4 extra vehicles, 6 landmarks, procedural ground/water/far materials, and final hybrid character note. Old-surname grep across `Source/` and `Data/` (excluding raw OSM `hazaribagh_district_25km.json`) = **0 hits**. |

## Pending / Open Items Before Store Submission
1. **Bus Stand camera/wall obstruction (`02_bus_stand.png`):** Investigate what generated the shaded wall immediately South/West of `(-17289, 66450)` (likely a synthesized building or `MacroBuildingHISMs` near the road), clear it around the Bus Stand platform, and re-verify `02_bus_stand.png` + M01 start.
2. **Nemotron story merge (`Step 6`):** `NemotronOut/READY.md` did not exist as of `2026-12-23T18:23` (`NemotronOut/` left completely untouched and uncommitted). Once `READY.md` appears, review & merge `NemotronOut/ready/*`, re-run mission tests, rebuild & repack.
3. **Clean `Saved/` out of MSIX before Store upload:** `Store/HazaribaghGaliz_2.0.0.0_x64.msix` currently includes test artefacts (`Saved/SaveGames/HG_SaveSlot_*.sav`, `Saved/Logs/HazaribaghGaliz.log`, `GameUserSettings.ini`) left by running `-City8Test`/`-HeroSwitchTest` inside `Build/Win64_v2/`. Delete `Build/Win64_v2/HazaribaghGaliz/Saved/` before re-running `Tools/build_msix.py` for Store submission.
4. **Headless `DriveManeuvers` test:** Passes 5/5 in real-game `-Step1DriveTest`; fails only under `-NullRHI` automation.
5. **Re-run `-Step1DriveTest` for final smooth `SK_Bike` mesh** (optional double-check — PA was rebuilt cleanly in `HGAssetFix`).
6. **Commit pending binary assets** (`Content/Real3D/*`, `Docs/city8/*`, `Docs/hero_switching_packaged.mp4`) separately when transient `.git/objects` write lock is clear.
