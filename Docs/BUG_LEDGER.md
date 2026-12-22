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
