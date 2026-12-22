# Hazaribagh Galiz v1.2-2172 — Progress

Branch: `v1.2-2172` | Version: `1.2.0.0` | **NOT submitted to Microsoft Store**

## Done (verified with logs/numbers/clips)
- **Step 1 (Vehicles)**: `d6b05f5` + `5d862b2` (Shipping `Docs/step1_vehicle_report.json`: `all_passed: true`, 5/5 vehicles, 30 PNGs).
- **Step 2 (Traffic)**: `ac3b4f5`/`8a8609e` (`30 cars x 10 min = 69,018.5m`, `Spins=0`, `Flips=0`, `BldgBlocks=0`; Shipping `27/29` moving, `0` non-upright).
- **Step 3 (Collision/Flicker/Roads/Map)**: `ac3b4f5`/`8a8609e` (`CityBuilder_v12_indigo.log` 0 errors, mipmaps, smooth ribbons, `[M]` full map).
- **Step 4 (Offline Hinglish Dialogue)**: `ac3b4f5`/`8a8609e` (445 lines, 7 roles, Ollama OFF default, memory, GPS hint).
- **Step 5 (Low-End PCs & RAM)**: `ac3b4f5`/`8a8609e` (0 CVar warnings, RAM **22,225→3,446 MB**, build **4.89→0.45s**, Shipping **D3D12 PeakWS=3,888 MB**, **DX11 SM5 PeakWS=2,870.5 MB**).
- **Step 6 (Living World & Indigo Neon)**: `ac3b4f5`/`8a8609e` (8 fresh PNGs, zero `DrawDebug*`, PCM WAV cache fix, ped car-dodge).
- **Step 7 (Bug Hunt & RC `1.2.0.0`)**:
  - `28c98df`: `All36LifecycleAndSaveLoad` passed (`Missions=36 StagesStarted=98 RetryChecks=36 TalkAdvances=10`, save/load OK, `ExitCode=0`).
  - Shipping build: `777.8 MB` (`ExitCode=0`); D3D12 (`ExitCode=0`, `PeakWS=3888MB`); DX11 SM5 (`ExitCode=0`, `PeakWS=2870.5MB`).
  - MSIX built: `Store/HazaribaghGaliz_1.2.0.0_x64.msix` (**307.0 MB**, stale Authenticode stripped, `PE CheckSum=0x0003707a`).
  - Changelog written: `Docs/V1_2_CHANGELOG.md`.

## Not Tested
- Physical 8 GB iGPU low-end PC, full 60-min continuous wall-clock soak, human M01–M05 playthrough, signed `Add-AppxPackage` install.

## Next Action (for Kanak)
- Playtest `Build/Windows/HazaribaghGaliz.exe` or `Store/HazaribaghGaliz_1.2.0.0_x64.msix` before any Store submission.
- Hover car / photo mode intentionally left out until Kanak signs off on v1.2 RC.
