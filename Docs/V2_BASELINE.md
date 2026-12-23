# Hazaribagh Galiz v2.0 — Baseline Build & Test Report

**Branch:** `v2.0-real3d` (branched from `v1.2-2172` commit `b413a49`)  
**Date:** 2026-12-23  
**Engine:** Unreal Engine 5.8 (`PCD3D_SM6` / `PCD3D_SM5`)  
**Blender:** 5.3.1 (`blender` MCP server connected & verified via `get_scene_info`)

## 1. Blender MCP Step 0 Verification

```
Scene 'Scene' | 1 camera, 1 light, 1 mesh | active Cube | selected Cube | mode OBJECT
Showing 3 of 3 (name | type | location | size | hidden | children):
Cube | mesh | at (0.0, 0.0, 0.0) | size 2.0x2.0x2.0
Light | light | at (4.08, 1.01, 5.9)
Camera | camera | at (7.36, -6.93, 4.96)
```

## 2. Baseline Compile (`HazaribaghGalizEditor Win64 Development`)

- **Command:** `Build.bat HazaribaghGalizEditor Win64 Development F:\Projects\HazaribaghGaliz\HazaribaghGaliz.uproject -WaitMutex -NoHotReloadFromIDE`
- **Result:** **Succeeded** (4 actions, 276.03s total)
- **Warnings:** 3× `C4996` deprecation warning on `UMaterial::bUsedWithInstancedStaticMeshes` in `HGCityBuilderCommandlet.cpp` (lines 311, 474, 534). Zero errors.

## 3. Baseline Automation Tests (`HazaribaghGaliz.*`)

- **Command:** `UnrealEditor-Cmd.exe ... -ExecCmds="Automation RunTests HazaribaghGaliz; Quit" -NullRHI -NoSound -NoSplash -Unattended -ReportExportPath="Temp\BaselineReport"`
- **Log:** `Temp\V2BaselineTests.log`
- **Report:** `Temp\BaselineReport\index.json`

| Test | State | Errors | Warnings | Notes |
|---|---|---:|---:|---|
| `HazaribaghGaliz.Core.SimulatorAndStoryVerification` | **Success** | 0 | 1 | Passed cleanly |
| `HazaribaghGaliz.Dialogue.OfflineHinglishSystem` | **Success** | 0 | 0 | Passed cleanly |
| `HazaribaghGaliz.Story.All36LifecycleAndSaveLoad` | **Success** | 0 | 8 | 36 missions, 98 stages, save/load OK |
| `HazaribaghGaliz.Traffic.TenMinute30CarFollower` | **Success** | 0 | 1 | Passed cleanly |
| `HazaribaghGaliz.Vehicles.DriveManeuvers` | **Fail (headless bare world)** | 30 | 0 | All 5 vehicles logged `Z=5.0 Begun=1 OnGnd=0 W0Susp=-5.0 Th=0.00 HB=1` (Chaos/vehicle tick did not advance in bare `UWorld` under `-NullRHI`). Re-verify live via `-Step1VehicleTest` / full map world! |

## 4. Phase 0 Completion Checklist

- [x] Committed v1.2.1 working tree on `v1.2-2172` (`b413a49`)
- [x] Created branch `v2.0-real3d` from `v1.2-2172`
- [x] Added `Content/ThirdParty/` and `Art/ThirdParty/` to `.gitignore`
- [x] Verified `blender` MCP `get_scene_info`
- [x] Verified baseline build & `HazaribaghGaliz.*` tests
- [x] Inventoried `F:\Projects\Jheelgarh` (368 assets) & `F:\Projects\ShraapKaalratri` (1,172 assets) read-only in `Docs/V2_JHEELGARH_REUSE.md`
- [x] Excluded `Deko_MatrixDemo` (1.74 GB, *Matrix Awakens* demo) pending licence confirmation
- [x] Copied `Characters/Mannequins` read-only to `Content/ThirdParty/Mannequins/`
- [x] Wrote `Docs/V2_PLAN.md`, `Docs/THIRD_PARTY_SETUP.md`, `Docs/ASSET_LICENSES.md`, updated `Docs/DECISIONS.md`
