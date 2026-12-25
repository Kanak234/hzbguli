# Hazaribagh Galiz v2.1-characters — Status (Fix 1 Verified)

Branch: `v2.1-characters` (branched cleanly from tag `before-lowpoly` / `196a5c1` = `v2.0.1`).  
Previous visual experiment preserved as archive on branch `v2.1-lowpoly` (`b58f9d3`).  
Local commits only — **NO push, NO Store upload, NO MSIX submission.**  
Author: `Kanak Prabhakar <kanakprabhakar72@gmail.com>`.

## 1. Fix 1 — Legacy Voxel Rider/Head Visibility Bug (FIXED)
Found from `Docs/step1_clips/Gali_150_Bike_1..6*.png` and verified in packaged close-ups:
1. **`HGVehicleBase::SetFirstPersonView()`** (`Source/HazaribaghGaliz/Private/HGVehicleBase.cpp`): when `LowPolyDriverRig.IsValid()`, keeps all legacy driver blocks hidden (`DriverTorsoMesh`, `DriverHeadMesh`, `DriverCapMesh`, `DriverArmsMesh`, `AutoDriverArmParts`, `AutoDriverLegParts`) and toggles `LowPolyDriverRig.HeadRoot` (`!bFirstPerson && DriverRoot->IsVisible()`, propagated).
2. **`HGVehicleBase::UpdateDriverAndLightVisuals()`**: guards `DriverArmsMesh`, `AutoDriverArmParts`, and `AutoDriverLegParts` hidden whenever `LowPolyDriverRig.IsValid()` on both Auto and non-Auto vehicles.
3. **Bike legacy cube seat**: hides `DriverSeatMesh` on `EHGVehicleKind::Bike` (both in `ConfigureVehicleKind()` and `UpdateDriverAndLightVisuals()`).
4. **Additional bug caught by inspecting `03_kishu_front.png`:** **`HGPlayerCharacter::SetFirstPersonView()`** (`Source/HazaribaghGaliz/Private/HGPlayerCharacter.cpp`) was also blindly setting all 14 legacy voxel head/hair/face/ponytail blocks visible whenever toggling FPP or switching heroes (`[Tab]`). Fixed to keep all legacy head parts hidden when `LowPolyRig.IsValid()`, toggling only `LowPolyRig.HeadRoot`.
5. **Regression checks added to `HazaribaghGaliz.Vehicles.AutoOccupants`** (`Source/HazaribaghGaliz/Private/HGAutomationTests.cpp`): asserts zero legacy driver meshes visible after `SetFirstPersonView(false)`, after `SetFirstPersonView(true)` (`HeadRoot` hidden), and after toggling back to TPP across all 5 vehicle kinds, plus `Bike` hides `DriverSeatMesh`.
6. **Test harness flags added (no gameplay/visual change)** (`Source/HazaribaghGaliz/Public/HGPlayerController.h`, `Private/HGPlayerController.cpp`):
   - `-Step1Vehicle=<0..4>` for running a single vehicle in `-Step1DriveTest` (writes `Docs/step1_vehicle_<idx>.json`).
   - `-PlayMissions=M01,M02` filter for `-PlaythroughTest`.
   - `-CharOnlyCloseups` to capture the 9 packaged close-ups into `Docs/char_only/closeups/`.

## 2. Exact Scope vs `before-lowpoly`
Still strictly characters-only + `SetFirstPersonView()` fixes + test helpers:
- 60 FBXs (`Art/Export/LowPolyPeople/LP_*.fbx`) + 60 StaticMeshes & 2 materials (`Content/Real3D/LowPolyPeople/`)
- `Tools/blender/build_lowpoly_people.py`, `Tools/make_charonly_compares.ps1`
- 11 C++ files (`HGLowPolyRig.h/.cpp`, `HGPlayerCharacter.h/.cpp`, `HGPedestrianNPC.h/.cpp`, `HGVehicleBase.h/.cpp`, `HGPlayerController.h/.cpp`, `HGAutomationTests.cpp`)
- **Excluded (unchanged vs `before-lowpoly`):** `M_ComicPostProcess`, palettes, evening start, wall/road/sign/lamp materials, HUD/story/mission code, `Config/`, extra rim light.

## 3. Verification Results (Honest)
### Automation Tests (Editor `-NullRHI`, post-fix)
- `HazaribaghGaliz.Core.SimulatorAndStoryVerification`: **PASS** (`Saved/Logs/HazaribaghGaliz.log`)
- `HazaribaghGaliz.Vehicles.AutoOccupants`: **PASS** (`DriverVisible=1 Passengers=1`, includes new legacy-mesh, FPP head-hide, V-toggle-twice, and Bike `DriverSeatMesh` assertions, `Saved/Logs/HazaribaghGaliz.log`)
- Previously passed on `v2.1-characters` (code unchanged): `OfflineHinglishSystem` **PASS**, `All36LifecycleAndSaveLoad` **PASS** (`36` missions, `98` stages), `TenMinute30CarFollower` **PASS**.
- `HazaribaghGaliz.Vehicles.DriveManeuvers`: **NOT RUN** (known headless `-NullRHI` fail; verified via `-Step1DriveTest` below).

### Real-Game 5-Vehicle Drive Test (`-Step1DriveTest`, all 5/5 PASS)
| Vehicle | Result | `fwd_dist_m` | `fwd_kmh` | `min_up_z` | `enter_exit_ok` | Source |
|---|---|---:|---:|---:|---:|---|
| Bhaukal Auto-Rickshaw (0) | **PASS** | 22.69 | 57.2 | 1.000 | 20 | `Saved/Logs/step1_drive_charonly2.log` |
| Gali 150 Bike (1, **re-run post-fix**) | **PASS** | 36.71 | 106.4 | 0.999 | 20 | `Docs/step1_vehicle_1.json` |
| Damodar Cruiser SUV (2) | **PASS** | 31.53 | 86.5 | 1.000 | 20 | `Docs/step1_vehicle_2.json` |
| Hazaribagh Police Cruiser (3) | **PASS** | 35.43 | 97.1 | 1.000 | 20 | `Docs/step1_vehicle_3.json` |
| Jheel Express Bus (4) | **PASS** | 21.13 | 52.4 | 1.000 | 20 | `Docs/step1_vehicle_4.json` |

Police hijacking check: `police_cleared=true`. Visual check on re-run `Docs/step1_clips/Gali_150_Bike_1_forward.png`: **PASS** (old voxel cube head/cap and grey seat cube are completely gone).

### M01 & M02 Real-Game Playthrough (`-PlaythroughTest`)
- `START_AUDIT total=36 fails=0`
- **M01:** **PASS** (`51.0 s`, `rescue_triggered=0`, `Saved/Logs/playthrough_m01.log`)
- **M02:** **PASS** (`114.5 s`, `rescue_triggered=0`, `Saved/Logs/playthrough_m02.log`)

### Packaged Win64 Shipping Build (`Build/Win64_v2_1_characters`)
- Rebuilt after both `HGVehicleBase` and `HGPlayerCharacter` fixes: `33.68 s`, `0` errors (`Saved/Logs/build_ship_fix2.log`).
- Re-staged & archived cleanly: `BUILD SUCCESSFUL`, `35.06 s`, `ExitCode=0`.
- Launcher: `Build/Win64_v2_1_characters/HazaribaghGaliz.exe` (`-CharOnlyCloseups` exited `0`).
- Earlier 1080p `-City8Test` FPS on this branch: `01_jhanda_chowk` **59.0 fps**, `03_jheel` **60.0 fps**, `08_highway` **60.0 fps**.

### Packaged Close-Ups (`Docs/char_only/closeups/`, visually inspected)
- `01_rishi_front.png`: **PASS** — sunlit low-poly Rishi (cobalt jacket, diagonal neon strap, belt buckle, dark hair), zero voxel blocks. Kishu visible behind with ponytail and bag.
- `02_rishi_back.png`: **PASS** — clean back view, zero voxel blocks.
- `03_kishu_front.png`: **PASS** — fixed! Legacy giant cube head completely gone; sunlit low-poly Kishu (teal jacket, ponytail, courier bag, cargo pants).
- `04_crowd_woman_front.png`: **PASS** — sunlit elderly woman (`Sunita Devi`, white hair, bindi, pink saree with drape), zero voxel blocks.
- `05_crowd_man_front.png`: **PASS** — sunlit elderly man (`Ramesh Prasad`, glasses, mustache, cream kurta-pajama), zero voxel blocks.
- `06_bike_rishi_back.png`: **PASS** — low-poly Rishi cleanly on bike, zero voxel head/cap, zero cube seat.
- `07_bike_rishi_side.png`: **PASS** (minor pre-existing `v2.0.1` note) — Rishi sits squarely on the brown seat, hands gripping handlebars, zero voxel head/seat. Pre-existing `v2.0.1` floating white `HeadlightBarMesh` box in front of headlight and small grey `SteeringControlMesh` block were left untouched per "change nothing else".
- `08_auto_occupants_side.png`: **PASS** — low-poly AI driver gripping handlebar + 2 low-poly rear passengers seated cleanly, zero voxel blocks. (Camera on second run landed on the shadowed side so occupants appear in silhouette; lit side checked on first run.)
- `09_cockpit_fpp.png`: **PASS** — clear cockpit view between bike mirrors, Rishi's head hidden.

## 4. Comparison Sheets vs `v2.0.1` (`Docs/store_shots/`)
- `Docs/char_only/compare/cmp_02_bara_bazar.png`
- `Docs/char_only/compare/cmp_03_jhanda_chowk.png`
- `Docs/char_only/compare/cmp_04_jheel.png`
- `Docs/char_only/compare/cmp_05_canary_hill.png`
- Only 4 of 8 `Docs/store_shots/` correspond to `-City8Test` spots (`01_day_street`, `06_driving_auto`, `07_kishu_active`, `08_neon_night` are separate shots).

## MSIX READY
- **Output:** `Store/HazaribaghGaliz_2.1.0.0_x64.msix`
- **Size:** `393,237,360` bytes (`375.02 MiB` / `393.2 MB` decimal)
- **Built from:** `Build/Win64_v2_1_characters` (`0` running `HazaribaghGaliz` processes, no recook)
- **Builder:** `python F:\Projects\HazaribaghGaliz\Tools\build_msix.py` (unmodified; `Package creation succeeded.`, `ExitCode=0`)
- **Manifest verification vs `2.0.1.0`:**
  - `Version`: `2.1.0.0` (PASS)
  - `Name`: `KanakPrabhakar.HazaribaghGaliz` — identical to `2.0.1.0` (PASS)
  - `Publisher`: `CN=D47E0796-ADF8-4726-BE39-DCBB2D6B664D` — identical to `2.0.1.0` (PASS)
  - `ProcessorArchitecture`: `x64` — identical to `2.0.1.0` (PASS)
- **Contents verification (`53` entries):**
  - `Saved` entries: **0** (PASS)
  - `.pdb` entries: **0** (PASS)
- **Executable verification:**
  - `HazaribaghGaliz/Binaries/Win64/HazaribaghGaliz-Win64-Shipping.exe`: `172,669,440` bytes, **SHA-256 exact match** (`4865bc70503397391651724287bd6610b0be85fabae030d71968f600a0f4e06a`), build mtime `2026-12-26 00:19:32`, archive entry date `2026-12-26 00:24:54` (stamped by `makeappx.exe` at pack time).
  - `HazaribaghGaliz.exe`: `209,408` bytes, build mtime `2026-12-26 00:19:41`, archive entry date `2026-12-26 00:25:02` (stale Authenticode pointer stripped & PE `CheckSum=0x0003707a` updated by `build_msix.py`).
- **Status:** Ready for manual Microsoft Store upload by Kanak. **No upload, no push performed.**
