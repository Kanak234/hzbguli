# Hazaribagh Galiz v2.1 — Low-Poly Comic & Retro-Future Status

Branch: `v2.1-lowpoly` (tagged `before-lowpoly` at `196a5c1`).  
Local commits only — NO push, NO Store upload, NO MSIX submission.  
Author: `Kanak Prabhakar <kanakprabhakar72@gmail.com>`.

## 1. Low-Poly Comic People (Completed & Verified In-Game)
- **Blender 5.3 Pass 3** (`Tools/blender/build_lowpoly_people.py`, commit `78dca9f`):
  - **60 modular unskinned FBX parts** exported to `Art/Export/LowPolyPeople/` and imported **60/60** with `0` errors into `/Game/Real3D/LowPolyPeople/` (`6dd2c45`).
  - **Triangle counts** (`Docs/lowpoly/tri_counts.txt`): **3,336–4,248 tris** per assembled person (within 1,500–5,000 target).
  - **Pass 3 fixes applied before import:**
    - Seamless continuous arms tucked inside torso shoulder curves (no floating ball joints); matching elbow radius `0.048 m` parent-child joints across idle, walk, aim, and sitting.
    - Sculpted hands sized to face height (~14 cm) with palm, thumb, and finger blocks in 3 variants: `LP_Hand` (open), `LP_Hand_Fist`, `LP_Hand_Grip`.
    - Removed cross pattern from Rishi's jacket (replaced with a single diagonal neon cyan accent + matte dark zip).
    - Refined women (`Kishu`, `Sari`, `Salwar`, `Dupatta`): narrower shoulders, softer sculpted face/jaw/brows, earring studs, front-visible hair (`KishuPonytail`, raised `Bun` with gajra, forward-draped `Braid`, open `DupattaWrap` with clear forehead).
    - Contoured torso-hugging cloth bands for `Roshan`, `Sachin`, `Shopkeeper`, `Worker`, and `Combine` (no floating chest/back plates).
    - Continuous ribbon-lofted diagonal pleated sari pallu and U-draped dupatta.
  - **6 showcase sheets rendered & inspected:** `Docs/lowpoly/people_sheet.png`, `heroes_closeup.png`, `heroes_side.png`, `heroes_back.png`, `women_closeup.png`, `poses_action.png`.
- **C++ Rig (`HGLowPolyRig.h/.cpp`, commit `b1eb262`):**
  - Wired into `AHGPlayerCharacter`, `AHGPedestrianNPC`, and `AHGVehicleBase` (auto driver, 1–2 sawari rear passengers, riding partner Rishi/Kishu, and drivers in other vehicles).
  - Code-driven idle, walk, run, aim, sit, jump + natural eye blinking every 3–5 s (scales `LP_Eyes` Z to `0.10` for `0.12 s`).
  - Auto occupant fix (`986d05b`): `BuildAutoOccupants()` now runs in `SpawnConfiguredVehicle()` and lazily in `UpdateDriverAndLightVisuals()`.

## 2. Comic Look & Retro-Future Light
- **Imported & captured in-game (`6dd2c45`, `a52b150`):**
  - `/Game/Real3D/PostProcess/M_ComicPostProcess` bound in `HGEnvironmentSubsystem`, controlled by **`Comic look: On / Off`** in Settings (`FHGUserSettingsData::bComicLook`, default `true`).
  - Soft night rim light on active hero (`NightRimLight` in `HGPlayerCharacter`) + lifted night sky/shop glow.
  - Side-by-side v2.0 vs v2.1 renders saved in `Docs/lowpoly/compare/cmp_*.png`.
- **Retro-future 3-palette update (committed at `5342725`, `4c48135` — pending final recompile & capture while `RISHI_Big` runs):**
  - `M_ComicPostProcess` updated with Morning (soft yellow), Evening (orange/amber light + turquoise shadows), and Night (indigo + magenta neon + warm shop light) weights + skin-tone protection mask + raised normal-edge threshold to stop outlining plaza paver seams.
  - `HGEnvironmentSubsystem`: default start set to `17:09` (low golden evening sun); clock slows to `0.45x` between `15:45–18:30` so evening lasts longer while day/night continue cycling.
  - `Tools/apply_bold_palettes.py` executed with `0` errors: 7 bold `MI_Wall_*` tints contrasting cooler slate `MI_Road_Asphalt`, plus stronger night signs/neon (`NightStrength` 8.5 / 28.0).

## 3. Interface & Wall Life
- **HUD (`HGHUD.cpp`, `HGStorySubsystem.cpp`, `b1eb262`, `354a002`, `5342725`):**
  - Mission box displays up to **5 s**, then collapses to one compact line at top.
  - Phone box and talk box **never appear together**.
  - Larger readable text across phone, dialogue, and mission cards.
- **Wall life (`HGCityLoader.cpp`, `e4c0495`):**
  - Added more painted Hindi ads, upper-floor balconies, windows, ground-floor corner shops, and sagging facade cables using existing 3D assets.

## 4. Test & FPS Results (Honest)
### Automation Tests (`Saved/Logs/automation_v2_1b.log`)
- `HazaribaghGaliz.Vehicles.AutoOccupants`: **PASS** (`DriverVisible=1 Passengers=2`)
- `HazaribaghGaliz.Dialogue.OfflineHinglishSystem`: **PASS**
- `HazaribaghGaliz.Story.All36LifecycleAndSaveLoad`: **PASS** (`Missions=36 StagesStarted=98 RetryChecks=36 TalkAdvances=10`)
- `HazaribaghGaliz.Traffic.TenMinute30CarFollower`: **PASS**
- `HazaribaghGaliz.Core.SimulatorAndStoryVerification`: **FAIL** (checked auto driver/passengers before explicit `Tick(0.05f)` after setting `bIsTrafficAI=true`; test fix committed at `5342725`, awaiting rerun after recompile)
- `HazaribaghGaliz.Vehicles.DriveManeuvers`: **FAIL** (known headless `-NullRHI` limitation — vehicle physics do not advance in headless world)

### 1080p FPS (`Docs/city8_fps.json`, `-City8Test`, `1920x1080`)
- `01_jhanda_chowk`: **60.0 fps** (133 frames)
- `03_jheel`: **60.0 fps** (133 frames)
- `08_highway`: **60.0 fps** (133 frames)

## 5. Known Flaws / Still Pending
- **Observed in `Docs/city8/` v2.1 first pass (`a52b150`):**
  1. Foreground plaza brick pavers show busy ink outlines due to sensitive `NormEdge` threshold — tuned higher in `4c48135`, awaiting re-capture.
  2. Walls still looked mostly beige/terracotta in the `a52b150` capture — bold wall tints applied in `4c48135`, awaiting re-capture.
  3. Collapsed top objective line ran wide across the top bar — shortened in `5342725`, awaiting recompile & capture.
  4. Shoulder cap on Rishi slightly reads as a crisp edge from straight behind — acceptable in comic ink style, worth checking in close-up.
  5. Distant roof clutter meshes appear briefly as tiny dark dots on the horizon (`02_bus_stand.png`, `07_village.png`).
- **Pending (waiting for `RISHI_Big` build/game tests to finish):**
  - Final incremental Editor compile (`-MaxParallelActions=2`) for `5342725`.
  - Re-run `SimulatorAndStoryVerification` to verify test fix passes.
  - Capture all 8 places across all **3 palettes** (`morning`, `evening`, `night`) and run `Tools/make_palette_compares.ps1`.
  - Real-play check of M01, M02, and entering/driving/exiting all 5 vehicles.
  - Clean Win64 Shipping package into **`Build/Win64_v2_1_lowpoly`** (keeping existing `Build/Win64_v2_Shipping` untouched).
