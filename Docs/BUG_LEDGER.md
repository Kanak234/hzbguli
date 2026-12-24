# Hazaribagh Galiz — Bug Ledger (v1.2-2172)

Branch: `v1.2-2172` (base commit `1251c36`)  
Author: Kanak Prabhakar `<kanakprabhakar72@gmail.com>`

Legend: **OPEN** | **IN PROGRESS** | **FIXED (VERIFIED)** | **NOT TESTED**

---

## Step 1 — Vehicles & Driving Physics

### Comparison: UE 5.8 `TP_VehicleAdv` vs `HGVehicleBase` (before fix)

| Setting | UE 5.8 `TP_VehicleAdv` (ref) | `HGVehicleBase` (before) | Action |
|---|---|---|---|
| Ground `AngularDamping` | `0.0f` (`3.0f` airborne) | `5.2f` always | Set `0.0f` on ground, `3.0f` airborne |
| `LinearDamping` | `0.01f` default | `0.28f` | Set `0.05f` |
| `InertiaTensorScale` | `(1,1,1)` default | `(3.8,4.5,1)` / Bike `(7.5,9.5,1)` | Lower to `(1.8,1.8,1)` / Bike `(2.2,2.2,1)` |
| `FrictionForceMultiplier` | Front `3.0`, Rear `4.0` (Sports) | `0.92–1.25` | Raise to `2.8–3.8` per vehicle |
| `CorneringStiffness` | `1000.0` (Chaos default) | `340–520` | Raise to `950–1200` per vehicle |
| `MaxBrakeTorque` | `4500.0` (Front) | `1500.0` default | Set `3200–7500` scaled to mass |
| `MaxHandBrakeTorque` | `6000.0` | `3000.0` default | Set `4500–10000` scaled to mass |
| `SteeringSetup.SteeringType` | `ESteeringType::Ackermann` (`0.7`) | Default (`SingleAngle`) | Set `Ackermann` (`0.7`) |
| `TransmissionSetup` | `bUseAutoReverse=true`, `FinalRatio=2.81`, 5 fwd + 1 rev ratios | Missing ratios & `bUseAutoReverse` | Set full explicit ratios per archetype |
| `EngineSetup` | `EngineBrakeEffect=0.2`, `EngineRevUpMOI=5.0`, `EngineRevDownRate=600` | Defaults | Set explicit engine params |
| `bLegacyWheelFrictionPosition` | `true` (Sports) | `false` default | Set `true` |
| `bReverseAsBrake` + S input | `bReverseAsBrake=true`, `BrakeInput>0`, never neg throttle | Sent `Throttle=-1` under 5 km/h (clamped to `0` by Chaos!) + parked cars sent `Brake=1` | Real 4-state machine (`Forward`/`Braking`/`StoppedHold`/`Reverse`), parked = `Brake=0, Handbrake=true` |
| `v1.0` steering bug (`7737ff2`) | N/A | `OnVehicleThrottle` passed `Steering=0` every frame W was held | Never zero steering on W/S; smooth steering interpolation |
| `ConfigureVehicleKind` calls | Once | Twice per spawn (`BeginPlay` + spawner) | Use `SpawnConfiguredVehicle` deferred spawn + idempotency guard |
| `MaxSteer`/`WheelRad`/`WheelOffset` | Applied via wheels | Dead unused locals | Apply `MaxSteer` & `WheelRad` via wheel classes/instances; remove dead locals |
| Stolen police car | N/A | `bIsPoliceAI` stayed `true` | Clear `bIsPoliceAI`, `bIsTrafficAI`, `bIsFixedRouteBus`, `bIsPassengerAuto` on player enter |

### Bugs Tracked

| ID | Step | Summary | Root Cause | Status | Evidence |
|---|---|---|---|---|---|
| BUG-001 | 1 | v1.0 Store car refuses to turn when holding W | `HGPlayerController::OnVehicleThrottle` in commit `7737ff2` sent `Steering = 0.0f` every frame W was held | FIXED (VERIFIED) | `git show 7737ff2`; `step1_vehicle_report.json` R90 `+90.0..+90.7°`, L90 `-90.0..-90.3°` |
| BUG-002 | 1 | Cars cannot reverse with S | `bReverseAsBrake=true` clamps `RawThrottleInput` to `[0,1]` in UE 5.8 `ChaosVehicleMovementComponent.cpp:1174`, ignoring `-1.0f` | FIXED (VERIFIED) | `step1_vehicle_report.json` rev `-17.95m..-30.87m` (`-47.7..-89.2 km/h`), rev turn `-128.5..-224.1°` |
| BUG-003 | 1 | Parked/stopped cars try to drive backwards | `ExitVehicle()` and `ResetPhysicsUprightZeroVelocity()` sent `Brake=1.0f` with `bReverseAsBrake=true` | FIXED (VERIFIED) | `step1_vehicle_report.json` `hold_drift_m: 0.00` across all 5 vehicles |
| BUG-004 | 1 | Cars barely turn / pivot sluggishly | `AngularDamping=5.2`, `CorneringStiffness=340-520`, `FrictionForceMultiplier=0.92-1.25`, `InertiaTensorScale=3.8-9.5` | FIXED (VERIFIED) | Tuned to UE 5.8 `TP_VehicleAdv`; all 5 vehicles hit 360° circle (`360.0..360.6°`, `min_up_z: 0.999..1.000`) |
| BUG-005 | 1 | `ConfigureVehicleKind` rebuilds physics twice per spawn | `BeginPlay()` called it as `AutoRickshaw`, then spawner called it again with real kind | FIXED (VERIFIED) | `SpawnConfiguredVehicle` + guard; `cfg_count: 1` for all 5 vehicles |
| BUG-006 | 1 | `MaxSteer`, `WheelRad`, `WheelOffset` unused dead locals | Local vars assigned in `ConfigureVehicleKind()` and never applied | FIXED (VERIFIED) | Applied `MaxSteerDeg` and wheel radii to wheel class CDOs before `RecreatePhysicsState()` |
| BUG-007 | 1/2 | Stolen police car remains under police AI control | `TryEnterVehicle()` only cleared `bIsTrafficAI`, never `bIsPoliceAI` | FIXED (VERIFIED) | `police_cleared: true` in `step1_vehicle_report.json` (Step 2 will also prune from `ActivePoliceCruisers`) |
| BUG-008 | 1/7 | Editor/Dev crash on phone chime / horn / radio WAV load | `HGRadioSubsystem::LoadSoundWaveFromWavFile()` called `ConditionalPostLoad()` on transient `USoundWave` with no bulk/compressed data (`SoundWave.cpp:5260`) | FIXED (VERIFIED) | `Step1LiveGame2/3/4/5` ran to ExitCode=0 with zero audio crash |
| BUG-009 | 1 | **ROOT CAUSE**: ALL 5 vehicles imported 90° sideways (+Y forward, not +X forward) | `Tools/generate_vehicles.py` authored length on glTF Z, which UE 5.8 Interchange imports as UE +Y (width on X). Chassis collider, seats, lights, camera, and Chaos thrust all assumed UE +X forward! | FIXED (VERIFIED) | `CheckVehicleBones2.log` verified `X=length, Y=width, Z=height` for all 5; `step1_vehicle_report.json` `all_passed: true` + 30/30 PNGs in `Docs/step1_clips/` |
| BUG-010 | 1/3 | Random rural trees spawned outside `±25 km` world bounds with no ground | `HGCityLoader.cpp:1597` omitted `InWorldBounds(gx, gy)` check | FIXED (VERIFIED) | `Step1LiveGame5` ran clean outside 25 km with zero trees obstructing vehicles |

---

## Steps 2–6 — Traffic, Visuals, Dialogue, Low-End PCs & Living World

| ID | Step | Summary | Root Cause | Status | Evidence |
|---|---|---|---|---|---|
| BUG-011 | 2 | AI traffic spun in circles and blocked streets | Physics steering on 1-node look-ahead over short `<6m` OSM segments | FIXED (VERIFIED) | `SetKinematicAIMode(true)` + `≥40m` left-lane follower; `Steps2to4_AutoTests_v2.log`: **30 cars × 10 min = 69,018.5 m route dist (avg 2,300.6 m/car), Spins=0, Flips=0, BldgBlocks=0**; live `voxel_test_report.json`: 30 total, 22 moving, 0 non-upright |
| BUG-012 | 2 | Stolen police cars stayed tracked by police AI | `UHGWantedDirectorSubsystem` never pruned player-entered cruisers | FIXED (VERIFIED) | Prunes `!bIsPoliceAI || HasPlayerDriver()`; `DespawnAllPolice()` skips stolen cars |
| BUG-013 | 3 | Player/camera passed through cars & lamp poles; rooftop flicker; zigzag road lines; no full map | Lamp poles disabled collision; macro roof overlapped detailed slab; voxel textures lacked mipmaps; road lines painted in 1 m blocks; no `[M]` map | FIXED (VERIFIED) | Cars/poles block `ECC_Pawn`/`ECC_Camera`; macro roofs dropped 75 cm; `TMGS_SimpleAverage` mipmaps (`CityBuilder_v12_indigo.log`: 0 errors); smooth HISM ribbons visible in `voxel_jhanda_chowk.png` & `voxel_jhanda_night.png`; full `[M]` map verified in `voxel_map_full.png` |
| BUG-014 | 4 | Offline NPC dialogue had only a handful of lines & showed "Ollama Offline" | No built-in dialogue bank; Ollama probe ran unconditionally | FIXED (VERIFIED) | 445 unique Hinglish lines in `Data/npc_dialogue_hinglish.json` across 7 roles, 4 choices, LRU non-repeat, session memory, GPS hint, Ollama OFF default (`Steps2to4_AutoTests_v2.log` Success + `voxel_dialogue_offline.png`) |
| BUG-015 | 4 | `OfflineHinglishSystem` automation test hit ensure on `NewObject<UHGOllamaDialogueSubsystem>()` | `UGameInstanceSubsystem` requires a `UGameInstance` outer | FIXED (VERIFIED) | Passed transient `UGameInstance` outer; `Steps2to4_AutoTests_v2.log` exit code 0 |
| BUG-016 | 5 | Low preset couldn't turn off Lumen, VSM, Reflections, or toggle VSync | `DefaultEngine.ini` set `r.Shadow.Virtual.Enable`, `r.DynamicGlobalIlluminationMethod`, `r.ReflectionMethod`, `r.VSync` via `SetByProjectSetting` (higher priority than `SetByScalability` and `SetByGameSetting`!) | FIXED (VERIFIED) | Removed from `DefaultEngine.ini`; `VoxelVisualTest_v12_s6.log` has **0** `LogConsoleManager` warnings; real Low/Med/High/Epic + `65/80/100/100` scale + `PCD3D_SM5` added |
| BUG-017 | 5 | **CRITICAL**: City layout loaded at **22.2 GB RAM** (4.89s) | `HGCityLoader::IndexPolygonToSectors` deep-copied entire forest & water `TArray<FVector2D>` polygons into every 64×64 m sector in their bounding box | FIXED (VERIFIED) | Indexed via `TArray<int32>` into single `WaterPolys`/`ForestPolys` storage; RAM dropped **22,225 MB → 3,446 MB (-18.8 GB!)** and build time **4.89s → 0.45s (10.8× faster!)** in `VoxelVisualTest_v12_s6.log` |
| BUG-018 | 6 | Free-roam job waypoint used `DrawDebugCylinder` (invisible in Shipping) | `HGFreeRoamActivitySubsystem.cpp:37` still called `DrawDebugCylinder` | FIXED (VERIFIED) | Replaced with real Shipping-safe amber emissive beacon pillar mesh; recursive grep confirms zero `DrawDebug*` calls remain in `Source/` |
| BUG-019 | 6 | Audio WAV waves played silently on reuse / leaked per call | `HGRadioSubsystem` cached consumed `USoundWaveProcedural` objects | FIXED (VERIFIED) | Cached decoded 16-bit PCM bytes (`CachedPcm`) and spawn fresh `USoundWaveProcedural` under `TransientPackage` so repeated horns/chimes/radio replay cleanly and GC |
| BUG-020 | 1 | Every auto-rickshaw drove around empty (no driver, no passengers) | v2.0 `UpdateDriverAndLightVisuals()` hid `DriverRoot` together with the legacy cube overlays for `AutoRickshaw` | FIXED (VERIFIED) | Seated voxel driver + 1-2 passengers built in `BuildAutoOccupants()`; partner hero shown on the rear seat while the player drives (`ShowPartnerInRearSeat()`); driver, passengers and rear-seat partner confirmed in-game by the owner on 2026-12-24; seat fit also checked in Blender; regression check added to the automation test (not run yet) |

### Not Tested (Honest Tracking)
- Physical low-end 8 GB integrated GPU PC (no low-end hardware on this workstation): **NOT TESTED** (measured city-load RAM dropped from 22.2 GB to 3.45 GB; packaged Shipping PeakWS: **D3D12 = 3,888 MB**, **DX11 SM5 = 2,870.5 MB**).
- Live D3D11 (`-dx11` SM5) launch test: **FIXED (VERIFIED)** — packaged Shipping ran `-dx11 -VoxelVisualTest` (`ExitCode=0`, `PeakWS=2,870.5 MB`, screenshots verified clean).
- 60-minute continuous wall-clock soak test: **NOT TESTED** (ran 10-min 30-car sim + 45s D3D12 & 45s DX11 Shipping runs).
- Interactive human playthrough of M01–M05 end-to-end & local MSIX `Add-AppxPackage` install (unsigned MSIX): **NOT TESTED** (`All36LifecycleAndSaveLoad` automated test passed: 36 missions, 98 stages started, 36 KO/retry checks, 10 TalkNPC advances, save/load round-trip OK, `ExitCode=0`).

