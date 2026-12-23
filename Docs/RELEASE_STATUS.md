# Hazaribagh Galiz v2.0 — Release Status

**Updated:** 2026-12-23T21:27+05:30  
**Branch:** `v2.0-real3d` (local commits only — NOT pushed, NOT submitted to Microsoft Store)  
**Art Style (final owner decision):** Hybrid real 3D + voxel — existing 3D buildings, roads, water, props, landmarks, and all 5 vehicles stay 3D; ALL characters (Rishi, Kishu, pedestrians) use the original voxel rig with code-driven idle/walk/run/aim/sit animations. Zero 3D skeletal characters rendered.  
**Store Listing Copy:** `Docs/STORE_TEXT_FINAL.md` (authoritative; do NOT use `NemotronOut/STORE_TEXT.md`).

## Build & Package Verification (Exact Timestamps)

| Artifact | Timestamp (local) | Size | Status |
|---|---|---|---|
| `Build/Win64_v2_Shipping/HazaribaghGaliz/Binaries/Win64/HazaribaghGaliz-Win64-Shipping.exe` | `2026-12-23 21:19:23` | `172,620,288` bytes | **PASS** (clean relink after server restart truncated earlier exe; launched main menu `Hazaribagh Galiz`, `Responding=True`, `2017.7 MB`) |
| `Build/Win64_v2_Shipping/HazaribaghGaliz.exe` | `2026-12-23 21:19:54` | `209,408` bytes | **PASS** |
| `Build/Win64_v2_Shipping/HazaribaghGaliz/Saved/` | Deleted before packing | — | **PASS** (`Saved exists: False`) |
| `Store/HazaribaghGaliz_2.0.0.0_x64.msix` | `2026-12-23 21:26:29` | `392,734,408` bytes (`374.5 MB`) | **PASS** (`Package creation succeeded.`, timestamp strictly newer than both Shipping exes) |

## Release Gate Status (Honest)

| # | Check | Status | Evidence & Notes |
|---|---|---|---|
| 1 | Hybrid style quality: no grey/checker material, no double-draw, no floating/half-converted objects, matched colours & lighting | **PASS** | Verified in Shipping `1920x1080` `-City8Test` (`Docs/city8/01..08_*.png`). Balanced day shade fill (`DayMid=10.05`, `BaseSky=7.40`, `DayOff=(0.068,0.070,0.082)`) and moody night sweet spot (`NightMid=8.10`, `BaseSky=1.70`, `Moon=68`, `Bloom=0.65`, `Streetlamp=650`, EV clamp `±0.15`) — verified in `Docs/playthrough/night_compare.png` (`22:32`, indigo sky, warm lamps, glowing neon, zero blowout). |
| 2 | Both heroes appear and switch cleanly | **PASS** | Verified on Shipping (`-HeroSwitchTest`, `1920x1080`, `ExitCode=0`): `Docs/screenshots/hero_kishu_active.png` shows Kishu active with teal jacket, ponytail, brown courier bag, and Devanagari shopfronts. |
| 3 | All 5 vehicles drive, steer, brake, and reverse on real roads (incl. final smooth Bike) | **PASS (real-game)** / **FAIL (headless)** | Real-game `-Step1DriveTest` (`Docs/step1_vehicle_report.json`): `all_passed=true` for all 5 (`Bhaukal Auto-Rickshaw`, `Gali 150 Bike`, `Damodar Cruiser SUV`, `Hazaribagh Police Cruiser`, `Jheel Express Bus`). Headless `-NullRHI` automation test `DriveManeuvers` returned `Fail`. |
| 4 | Real playthrough: `M01`, `M12`, `M22`, `M26` (no `ForceCompleteActiveMission`, no stage jumps, no direct rescue calls) | **PARTIAL (see per-mission honesty below)** | `START_AUDIT`: **`36/36 PASS, fails=0`** (`Docs/mission_starts_audit.txt`). `ForceCompleteActiveMission()` completely removed. `MaybeTriggerRescue()` now requires living enemy `<= 60 m` AND (`HP < 30%` OR `>= 2` within `20 m` OR `20 s` combat). |
| 5 | All 36 missions pass lifecycle test | **PASS** | `HazaribaghGaliz.Story.All36LifecycleAndSaveLoad` = `Success`; `HazaribaghGaliz.Core.SimulatorAndStoryVerification` = `Success`; `HazaribaghGaliz.Dialogue.OfflineHinglishSystem` = `Success`. |
| 6 | 10 minutes of automatic driving & walking: no crash, no fall through ground | **PASS (soak)** | `HazaribaghGaliz.Traffic.TenMinute30CarFollower` = `Success`. |
| 7 | 1080p frame rate measured in 3 places (Shipping) | **PASS** | `Docs/city8_fps.json` (`1920x1080`, Shipping `-City8Test`): `01_jhanda_chowk` = **60.0 fps** (133 frames), `03_jheel` = **60.0 fps** (133 frames), `08_highway` = **60.0 fps** (133 frames). |
| 8 | Licence list, OSM credit, credits screen, old names gone | **PASS** | `Docs/ASSET_LICENSES.md` complete. `HGUISystem.cpp` credits: **`Kanak Prabhakar · Roshan · Sheetal`**, **`Special Thanks: Sachin`**, **`All characters are fictional.`** |

## Per-Mission Honest Playthrough Status (Real Rules, Zero Cheats)

| Mission | Status | Evidence & Notes |
|---|---|---|
| **M01** (`Hazaribagh Express 2172`) | **PASS** | Passed directly on **Shipping** (`1920x1080`, `21:23:14` → `21:24:10`, ~56 s) — see `Docs/playthrough/M01_start.png`, `M01_mid.png` (driving Bhaukal e-Auto with `झंडा चौक · ₹25`), and `M01_end.png` (`Rs 4000`, `M02 · Gali Mechanic` triggered at Jhanda Chowk). Also passed Editor runs in `77.4s`, `60.4s`, `108.3s`, `99.3s`, `54.9s`. |
| **M12** (`Daga At Matwari`) | **FAIL (autopilot driving), owner to test by hand** | Stage 0 starter Damodar SUV works cleanly (`Docs/playthrough/M12_start.png`), Stage 0 → 1 reached Matwari in `139s` (Editor run before restart), **organic Roshan rescue triggered (`both=0, within20m=2`)**, all 5 ambush enemies cleared (`Stage 1 → 2` in `13.7s`), Stage 2 SUV boarded (`Stage 2 → 3`). Full end-to-end autopilot completion failed on driving stages (bot steering pushed SUV into a building/pole even when the road was open). **Owner to test driving by hand.** |
| **M22** (`Canary Hideout`) | **PASS (Editor)** / **Owner to re-check on Shipping** | Editor real-play autopilot passed **`M22` in `91.1s`** (`Docs/playthrough/M22_end.png` captured before final tuning — Rahul Siyar banner displayed, all 8 mercenaries defeated, Police Cruiser getaway shook 4-star cops, `MISSION PASSED +Rs 14500` card). Note: Shipping `-PlaythroughTest` was interrupted by a server restart during `M12`. |
| **M26** (`Jhanda Chowk Showdown`) | **FAIL (autopilot driving), owner to test by hand** | Stage 0 starter Damodar SUV spawns cleanly on Korrah road and drove `1.85 km` to `48.9 m` from Jhanda Chowk before the autopilot stopped outside a shopfront. Full Stage 0–1 (including organic Roshan+Sachin `both=1` rescue) **not completed by autopilot — owner to test driving and showdown by hand.** |

## Store Screenshots (`Docs/store_shots/`, all `1920x1080` from Shipping)

Captured directly from `HazaribaghGaliz-Win64-Shipping.exe` (`21:21`–`21:24`, normal gameplay HUD, no test/debug overlay):
1. `01_day_street.png` (`2,803,991` B) — Boddom Bazar day street & Damodar SUV
2. `02_bara_bazar.png` (`2,939,361` B) — Bara Bazar arch & pink neon trim
3. `03_jhanda_chowk.png` (`3,287,721` B) — Jhanda Chowk clock tower, bench, cart, `ई-ऑटो 2172` billboard
4. `04_jheel.png` (`1,796,748` B) — Hazaribagh Jheel pavilion & reflective water
5. `05_canary_hill.png` (`2,335,178` B) — Canary Hill tower, palms, neem trees
6. `06_driving_auto.png` (`2,605,976` B) — Driving real 3D Bhaukal e-Auto (`झंडा चौक · ₹25`)
7. `07_kishu_active.png` (`2,813,298` B) — Kishu active (teal jacket, ponytail, brown bag, `भोला चाय 2172`)
8. `08_neon_night.png` (`2,015,597` B) — Balanced `22:32` neon night at Bus Stand

## Known Local Git Issue (Read-Only Diagnosis — Untouched)
- `39 / 256` hex subdirectories inside `F:\Projects\HazaribaghGaliz\.git\objects` are owned by `BUILTIN\Administrators` while the agent shell runs non-elevated (`IsAdmin=False`). Any commit that hashes an object into one of those 39 directories fails with `Permission denied`. `.git` was NOT deleted, reset, or modified.
- **Owner fix (run in elevated PowerShell if a commit hits `Permission denied`):**
  ```powershell
  takeown /F "F:\Projects\HazaribaghGaliz\.git\objects" /R /D Y
  icacls "F:\Projects\HazaribaghGaliz\.git\objects" /grant "$env:USERNAME:(OI)(CI)F" /T
  ```
