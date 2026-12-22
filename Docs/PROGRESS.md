# Hazaribagh Galiz v1.2-2172 — Progress

Branch: `v1.2-2172` | Last Editor build: Succeeded (21.73s) | Last Shipping build: Succeeded (`777.8 MB`, `ExitCode=0`)

## Done (verified with logs/numbers/clips)
- **Step 1 (Vehicles)**: `d6b05f5` + fresh Shipping run `Docs/step1_vehicle_report.json` (`all_passed: true`, all 5 vehicles: `cfg_count=1`, R90/L90 `90.3..90.7°`, 360° `360.1..360.5°`, brake `1.15..2.00s`, reverse `-18.23..-31.78m`, rev turn `-131.5..-256.3°`, hold drift `0.00m`, `min_up_z=0.999..1.000`, 20 enter/exit, `police_cleared=true`, 30 PNG clips).
- **Step 2 (Traffic)**: `ac3b4f5`/`8a8609e`, `Steps2to4_AutoTests_v2.log` (`30 cars x 10 min = 69,018.5m route dist`, `Spins=0`, `Flips=0`, `BldgBlocks=0`; live 30 total, 22 moving, 0 non-upright).
- **Step 3 (Collision/Flicker/Roads/Map)**: `ac3b4f5`/`8a8609e`, `CityBuilder_v12_indigo.log` (0 errors, mipmaps on), smooth road ribbons + `[M]` full map (`Docs/screenshots/voxel_map_full.png`).
- **Step 4 (Offline Hinglish Dialogue)**: `ac3b4f5`/`8a8609e`, `Steps2to4_AutoTests_v2.log` (445 lines, 7 roles, Ollama OFF default, memory, GPS hint) + `Docs/screenshots/voxel_dialogue_offline.png`.
- **Step 5 (Low-End PCs & RAM)**: `ac3b4f5`/`8a8609e`, `VoxelVisualTest_v12_s6.log` (0 CVar warnings, RAM **22,225 MB → 3,446 MB**, build **4.89s → 0.45s**, `PCD3D_SM5` enabled). Low-end 8 GB iGPU PC: **NOT TESTED** (hardware unavailable).
- **Step 6 (Living World & Neon Indigo)**: `ac3b4f5`/`8a8609e`, 8 fresh 1920×1080 screenshots, zero `DrawDebug*` in `Source/`, PCM WAV cache fix (`BUG-019`), pedestrian car-dodge.

## In Progress
- **Step 7 (Full Bug Hunt & Release Candidate `1.2.0.0`)**:
  - Next action: add `HazaribaghGaliz.Story.All36LifecycleAndSaveLoad` test in `Source/HazaribaghGaliz/Private/HGAutomationTests.cpp` (`FHazaribaghOfflineDialogueTest` area) to verify M01–M36 start, stage advance, finish, retry/fail, save & load.
  - Then: test `Build/Windows/HazaribaghGaliz/Binaries/Win64/HazaribaghGaliz-Win64-Shipping.exe` directly (`-VoxelVisualTest` + `-dx11` SM5 fallback + measure real WorkingSet RAM).
  - Then: run soak check, note honestly anything not run for full 60 min wall-clock, build `Store/HazaribaghGaliz_1.2.0.0_x64.msix` via `Tools/build_msix.py`, verify manifest/local install, write `Docs/V1_2_CHANGELOG.md`, commit, and `git push origin v1.2-2172`. Do NOT submit to Store.
