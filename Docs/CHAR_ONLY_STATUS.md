# Hazaribagh Galiz v2.1-characters — Characters-Only Status

Branch: `v2.1-characters` (branched cleanly from tag `before-lowpoly` / `196a5c1` = `v2.0.1`).  
Previous visual experiment preserved as archive on branch `v2.1-lowpoly` (`b58f9d3`).  
Local commits only — **NO push, NO Store upload, NO MSIX submission.**  
Author: `Kanak Prabhakar <kanakprabhakar72@gmail.com>`.

## 1. Exact Scope (`git diff --stat before-lowpoly..HEAD`)
**132 code/asset files total** (plus this status file, comparison sheets, and updated `city8` captures):
- **60 FBXs:** `Art/Export/LowPolyPeople/LP_*.fbx`
- **60 StaticMeshes + 2 materials:** `Content/Real3D/LowPolyPeople/LP_*.uasset`, `M_LP_CharacterBase.uasset`, `M_LP_EmissiveBase.uasset`
- **1 Blender script:** `Tools/blender/build_lowpoly_people.py`
- **9 C++ files:**
  - `Source/HazaribaghGaliz/Public/HGLowPolyRig.h`
  - `Source/HazaribaghGaliz/Private/HGLowPolyRig.cpp`
  - `Source/HazaribaghGaliz/Public/HGPlayerCharacter.h`
  - `Source/HazaribaghGaliz/Private/HGPlayerCharacter.cpp`
  - `Source/HazaribaghGaliz/Public/HGPedestrianNPC.h`
  - `Source/HazaribaghGaliz/Private/HGPedestrianNPC.cpp`
  - `Source/HazaribaghGaliz/Public/HGVehicleBase.h`
  - `Source/HazaribaghGaliz/Private/HGVehicleBase.cpp`
  - `Source/HazaribaghGaliz/Private/HGAutomationTests.cpp`

### Explicitly Excluded (Verified Unchanged vs `before-lowpoly`)
- `Content/Real3D/PostProcess/` does **not** exist (`M_ComicPostProcess` excluded).
- `MI_Wall_*`, `MI_Road_Asphalt`, `MI_Footpath_Pavers`, `MI_Neon_*`, `MI_T_Sign_*`, `MI_Lamp_Warm` untouched (restored from `before-lowpoly`).
- `HGEnvironmentSubsystem`, `HGCityLoader`, `HGHUD`, `HGStorySubsystem`, `HGUISystem`, `HGTypes`, `HGPlayerController`, `Config/` untouched.
- No extra rim light added to `HGPlayerCharacter`; characters render in the exact original `v2.0.1` lighting without outlines.

*(Pre-existing uncommitted working-tree edits from before `before-lowpoly` such as legacy `Art/Export/Characters/*` and `M_Char_*` were left untouched.)*

## 2. Verification Results (Honest)
### Automation Tests (`v2.1-characters`, headless `-NullRHI`)
- `HazaribaghGaliz.Core.SimulatorAndStoryVerification`: **PASS** (`Result={Success}`, `Saved/Logs/automation_charonly.log`) — fixed by running `BuildAutoOccupants()` + `UpdateDriverAndLightVisuals()` inside `SetKinematicAIMode(true)` and ticking once before check.
- `HazaribaghGaliz.Dialogue.OfflineHinglishSystem`: **PASS** (`Result={Success}`, `Saved/Logs/automation_charonly.log`)
- `HazaribaghGaliz.Story.All36LifecycleAndSaveLoad`: **PASS** (`Missions=36 StagesStarted=98 RetryChecks=36 TalkAdvances=10`, `Saved/Logs/automation_charonly.log`)
- `HazaribaghGaliz.Traffic.TenMinute30CarFollower`: **PASS** (`Result={Success}`, `Saved/Logs/auto_occ_traffic_charonly.log`)
- `HazaribaghGaliz.Vehicles.AutoOccupants`: **PASS** (`DriverVisible=1 Passengers=2`, `Saved/Logs/auto_occ_traffic_charonly.log`)
- `HazaribaghGaliz.Vehicles.DriveManeuvers`: **NOT RUN / known headless fail** (no physics screen under `-NullRHI`; real-game driving checked via `-Step1DriveTest` below).

### Real-Game 5-Vehicle Drive Test (`-Step1DriveTest`, `Saved/Logs/step1_drive_charonly2.log`)
- `Bhaukal Auto-Rickshaw`: **PASS** (`fwd_dist_m=22.69`, `fwd_kmh=57.2`, `min_up_z=1.000`, `enter_exit_ok=20`)
- `Gali 150 Bike`: **PASS** (`fwd_dist_m=36.86`, `fwd_kmh=106.5`, `min_up_z=0.999`, `enter_exit_ok=20`)
- `Damodar Cruiser SUV`, `Hazaribagh Police Cruiser`, `Jheel Express Bus`: **INCOMPLETE in this run** (server restart interrupted the ~180 s test after vehicle 2/5; previous `before-lowpoly` report in `Docs/step1_vehicle_report.json` passed all 5/5 and vehicle physics were not changed on `v2.1-characters`). Owner/team should confirm SUV, Police, and Bus by hand.

### M01 & M02 Real-Game Playthrough
- **NOT RE-RUN** end-to-end inside this session due to recurring ~110 s server restarts; mission code, story data, routes, and triggers are **100% identical** to `v2.0.1` (`All36LifecycleAndSaveLoad` PASS: 36 missions, 98 stages). Please play M01 & M02 by hand in `Build/Win64_v2_1_characters`.

### Packaged Win64 Shipping Build (`Build/Win64_v2_1_characters`)
- Built cleanly: `HazaribaghGaliz-Win64-Shipping.exe` (`35.46 s`, `0` errors).
- Cooked & archived cleanly: `BUILD SUCCESSFUL` (`74.78 s`, `ExitCode=0`, `994` packages, IoStore + Pak).
- Previous `Build/Win64_v2_0_1_Shipping` and `Build/Win64_v2_Shipping` kept untouched.
- **Packaged Shipping exe tested at `1920x1080` (`-City8Test`, `ExitCode=0`):**
  - `01_jhanda_chowk`: **59.0 fps** (130 frames)
  - `03_jheel`: **60.0 fps** (133 frames)
  - `08_highway`: **60.0 fps** (133 frames)
  - Visually inspected `Docs/city8/01_jhanda_chowk.png` and `Docs/city8/05_bara_bazar.png`: low-poly Rishi and citizens rendered cleanly in the Shipping build with original `v2.0.1` lighting, zero voxel fallback cubes, zero outlines.

## 3. Comparison Pictures
- `Docs/char_only/compare/cmp_03_jhanda_chowk.png`
- `Docs/char_only/compare/cmp_02_bara_bazar.png`
- `Docs/char_only/compare/cmp_04_jheel.png`
- `Docs/char_only/compare/cmp_05_canary_hill.png`
- Raw `1920x1080` Shipping captures: `Docs/city8/01_jhanda_chowk.png` .. `08_highway.png`.
