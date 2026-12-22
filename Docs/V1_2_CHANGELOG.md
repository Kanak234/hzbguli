# Hazaribagh Galiz — v1.2.0.0 Changelog (`v1.2-2172`)

Author: Kanak Prabhakar `<kanakprabhakar72@gmail.com>`  
Branch: `v1.2-2172` (base commit `1251c36`) — **NOT submitted to Microsoft Store (RC for playtest)**

## Step 1 — Driving & Vehicles
- Fixed **BUG-009** (root cause): rotated all 5 vehicle glTF meshes (`Tools/generate_vehicles.py`) so UE 5.8 Interchange imports length along `+X`, re-imported `SK_*` + PhysicsAssets.
- Tuned Chaos physics to UE 5.8 `TP_VehicleAdv` values (`AngularDamping=0.0` ground / `3.0` airborne, `LinearDamping=0.05`, `FrictionForceMultiplier=2.8–3.8`, `CorneringStiffness=950–1200`, `Ackermann=0.7`, explicit 5-fwd/1-rev gears, applied `MaxSteer`/`WheelRad`).
- Added real 4-state drive machine (`StoppedHold / Forward / Braking / Reverse`) + smooth steering interpolation. Fixed v1.0 steering reset on `W` (`BUG-001`), negative throttle clamp (`BUG-002`), parked reverse creep (`BUG-003`), double `ConfigureVehicleKind` (`BUG-005`), and WAV `ConditionalPostLoad` crash (`BUG-008`).
- Evidence (`Docs/step1_vehicle_report.json` from packaged Shipping build): `all_passed: true`, all 5 vehicles (`cfg_count=1`, R90/L90 `90.3–90.7°`, 360° `360.1–360.5°`, brake `1.15–2.00s`, rev `-18.23..-31.78m`, rev turn `-131.5..-256.3°`, hold drift `0.00m`, `min_up_z=0.999..1.000`, 20 enter/exit, `police_cleared=true`, 30 PNGs in `Docs/step1_clips/`).

## Step 2 — Traffic & Police
- Switched AI traffic/police to smooth kinematic multi-segment left-lane follower (`≥40m` look-ahead across short OSM edges); full Chaos physics engages only when player enters.
- Stolen police cars permanently leave `ActivePoliceCruisers` / `DespawnAllPolice()`.
- Evidence: `Steps2to4_AutoTests_v2.log` (`30 cars × 10 min = 69,018.5m` route distance, avg `2,300.6m/car`, `Spins=0`, `Flips=0`, `BldgBlocks=0`); Shipping `voxel_test_report.json` (`27/29` moving, `0` non-upright).

## Step 3 — Collision, Flicker, Roads & World Map
- Cars and lamp poles block `ECC_Pawn`/`ECC_Camera`; macro roofs dropped 75 cm; voxel textures switched to `TMGS_SimpleAverage` mipmaps; HISMs call `AddInstances()` before `RegisterComponent()`.
- Smooth oriented road marking & curb strips replace 1 m zigzag blocks; buildings stay voxel.
- Added full interactive `[M]` World Map (pan, zoom, 21 landmarks, click-to-GPS, fast travel when unwanted & off-mission). Verified in `Docs/screenshots/voxel_map_full.png`.

## Step 4 — Offline Hinglish Dialogue
- Added 445-line original Hinglish dialogue bank (`Data/npc_dialogue_hinglish.json`, 7 roles) as default with 4 choices (`Greet`, `Ask Work`, `Ask Directions (GPS)`, `Ask News`), LRU non-repeat, session memory, and landmark GPS pinning.
- Optional Ollama is **OFF by default** inside `[F8]` only; removed `"Ollama Offline"` from normal HUD. Verified in `Steps2to4_AutoTests_v2.log` & `Docs/screenshots/voxel_dialogue_offline.png`.

## Step 5 — Low-End PCs & RAM Optimization
- Fixed **BUG-017**: `HGCityLoader::IndexPolygonToSectors` no longer deep-copies full forest/water polygons per sector. City load RAM dropped **22,225 MB → 3,446 MB (−18.8 GB)** and build time **4.89s → 0.45s (10.8× faster)**.
- Single-pass 68 MB OSM JSON parse shared between `UHGCityDataSubsystem` and `AHGCityLoader`, released immediately after city build.
- Real Low/Medium/High/Epic `DefaultScalability.ini` (`65/80/100/100` render scale), removed overriding `SetByProjectSetting` CVars from `DefaultEngine.ini` (**0** CVar warnings), added Render Scale & FPS Limit to Settings + first-launch auto-detect + `PCD3D_SM5` fallback.
- Measured packaged Shipping peak WorkingSet RAM: **D3D12 = 3,888 MB**, **DX11 SM5 = 2,870.5 MB** (`ExitCode=0`, visually verified).

## Step 6 — Living World & Indigo Neon Aesthetic
- Logo-matched dark indigo facades + thin neon roofline trims + calibrated daylight exposure (no whiteout) while keeping Jhanda Chowk, Bara Bazar, Jheel, and Canary Hill recognizable.
- Pedestrians sidestep approaching vehicles; fixed **BUG-018** (replaced last `DrawDebugCylinder` in `HGFreeRoamActivitySubsystem` with Shipping-safe amber beacon pillar — 0 `DrawDebug*` calls remain in `Source/`); fixed **BUG-019** (decoded PCM WAV cache prevents silent reuse/leaks).

## Step 7 — Bug Hunt, Packaging & Honest Test Status
- Added `HazaribaghGaliz.Story.All36LifecycleAndSaveLoad` (`Step7_Story36.log`: **36 missions, 98 stages started, 36 KO/retry checks, 10 TalkNPC advances, save/load round-trip OK, ExitCode=0**).
- All 6 mission `TalkNPC` IDs and all 21 landmarks validated against `missions.json` & `HGPedestrianSubsystem.cpp`.
- Package version bumped to `1.2.0.0`. `Build/Windows` total: **777.8 MB** (under 2 GB target). MSIX packed via `Tools/build_msix.py` keeping existing `Store/Assets_HG/` logo and KP watermark.
- Optional hover car & photo mode intentionally deferred per prompt rules.

### NOT TESTED
- Physical 8 GB integrated GPU low-end PC (unavailable on dev workstation).
- Full 60-minute continuous wall-clock soak test (ran automated 10-min 30-car sim + 45s D3D12 & 45s DX11 Shipping runs).
- Interactive human playthrough of M01–M05 end-to-end and local MSIX `Add-AppxPackage` install (unsigned MSIX requires Store/dev cert).
