# Hazaribagh Galiz — v1.1 "2172" update (2026-12-20)

Status: **code written, not yet compiled or play-tested** (the build machine is Kanak's PC). Follow
`Docs/ANTIGRAVITY_BUG_BOUNTY_PROMPT.md` to build, run and verify.

## Bugs reported by the team → root cause → fix

| # | Reported bug | Root cause found in code | Fix (file) |
|---|---|---|---|
| 1 | Gaadi me baithte hi neeche ka view dikhta hai | Chase SpringArm pivot at chassis root (road level). Its collision probe started inside the road blocks → camera collapsed under the car. Pitch unclamped; on-foot pitch carried into the car. | Pivot 1.3–3.0 m above roof per vehicle, roll not inherited, probe on; pitch −50°..+8°; snap behind on entry; auto-recentre (`HGVehicleBase.cpp`, `HGPlayerController.cpp`) |
| 2 | FPP + TPP chahiye | Only one chase camera existed | New cockpit camera (driver eye) + on-foot FPP camera, **[V]** toggles, preference remembered (`HGVehicleBase`, `HGPlayerCharacter`, `HGPlayerController`) |
| 3 | Gun hamesha haath me, hide nahi hota | Player spawned with gun drawn, no hint, gun stayed drawn into vehicles | Spawn holstered; **[Q]** or **[G]** draw/holster with clear toast + HUD text; auto-holster in vehicles; crosshair only when drawn / FPP (`HGPlayerCharacter`, `HGHUD`) |
| 4 | Goli chalte hi turant 3 star | Every shot AND every hit = separate +25..30 heat; stars = 1 + heat/42 → 4–5 shots = 3★ | Incidents within 6 s merge; witness needs line of sight; 3 s witness delay, dropped if you got 45 m away; thresholds 60/130/200/260; max +1★ per 10 s; heat cools out of sight; police sight needs LOS (walls hide you) (`HGWantedDirectorSubsystem`) |
| 5 | Police pakadti hai to gaadi character ke upar gir jaati hai | Cruisers spawned without ground/overlap check (inside buildings → roof → fall); auto-righting teleported cars to nearest road node even if the player stood there; wheel traces drove up character capsules; cruisers aimed straight at the player and braked at 11 m | Spawn on street-level road nodes 90–140 m away, out of view, overlap-checked; recovery spot never within 7 m of player & must be empty; wheel traces ignore Pawns; cars not step-up-able; speed-based stand-off braking (15 m when you're on foot) (`HGWantedDirectorSubsystem`, `HGVehicleBase`) |
| 6 | Gaadiyan apne aap gol gol ghoom rahi hain | Lane target rotated with the car + steering clamped to 0.30 → turning circle bigger than the 5.5 m arrival radius → endless orbit. Lane offset was actually the RIGHT side. Stabilizer teleported rotation every frame | Fixed-edge true-LEFT lane, 9 m pure-pursuit look-ahead, passed-node check, 4 s orbit watchdog, proportional steering + slow down for sharp turns, no hairpin picks, stabilizer only damps (`HGTrafficSubsystem`, `HGVehicleBase`) |
| 7 | Player car steering twitchy while accelerating | `OnVehicleThrottle` sent steering = 0 every frame W was held | Throttle keeps current steering (`HGPlayerController`) |
| 8 | Kabhi bahut lag, kabhi smooth | Crossing a 64 m sector built a whole ring of sectors in one frame AND cleared/re-added ~6,800 far buildings; police ran full A* over 193k nodes per cruiser per frame; traffic did O(n²) actor scans and spawned up to 10+ Chaos vehicles in one frame | 1 sector per frame, nearest first, hysteresis ring; far buildings built once; cached A* every 1.5 s; one vehicle list per frame; max 2 traffic spawns per refresh (`HGCityLoader`, `HGWantedDirectorSubsystem`, `HGTrafficSubsystem`) |
| 9 | Game flicker karta hai | Far buildings disappeared for a frame on every rebuild; far boxes coplanar with detailed walls/roofs (z-fighting); sun moved every frame (VSM + Lumen invalidation); exposure range 2.6–4.2 EV pumping; VSync off (tearing) | Far boxes inset & never rebuilt; sun applied every 0.02 h; ±0.45 EV window + slow adaptation; VSync on by default with one-time settings migration (`HGCityLoader`, `HGEnvironmentSubsystem`, `HGGameInstance`, `HGTypes.h`) |
| 10 | Story kaise aage badhega, koi direction nahi | Objective marker was `DrawDebugCylinder` — **compiled out of Shipping builds**, so the packaged game had no marker at all. Briefing = 5 s toast that other toasts overwrote. Free Roam had no entry into the story. Finishing a mission instantly teleported you into the next one. TalkNPC picked the nearest random pedestrian | GTA-IV flow: **Jugaad-Phone** contact calls, neon mission beacon (real mesh), magenta **GPS route** on minimap with distance + Hinglish turn hints, on-screen waypoint diamond / edge arrow, big mission cards, "Step 2/3", red enemy markers, **[T]** replay call, stop in marker to start, no auto-teleport chain, talk target prioritised, mission vehicles parked safely on a lane (`HGStorySubsystem`, `HGHUD`, `HGPlayerCharacter`, `missions.json`) |
| 11 | Mission vehicles fell from roofs | Spawned at objective + 80 cm with AdjustIfPossible | Parked on nearest road lane with ground trace + upright reset (`HGStorySubsystem`) |

## New: Hazaribagh 2172 (cyberpunk, still voxel)
- Story rewritten for Neo-Hazaribagh 2172 (`Docs/STORY.md`, `Data/missions.json`, `Content/Data/missions.json`):
  Koyla Combine, DRISHTI AI police grid, Jheel NeuroFM, Bijli EMP pistol, contacts + phone-call lines for all 36 missions.
- Neon strips over shop fronts, vertical blade signs, rooftop holo billboards (cyan / magenta / amber / lime),
  violet night smog, teal day haze, bloom/fringe/vignette grade, cyan/magenta street lights, start at dusk.
- New unlit neon materials (`MV_NeonCyan/Magenta/Amber/Lime/Beacon`) are generated by `HGCityBuilderCommandlet`
  — **re-run the commandlet once**. Until then the code falls back to the streetlight material (still works).

## New controls
`[V]` FPP/TPP · `[Q]`/`[G]` gun draw/holster · `[T]` replay phone call / briefing. Existing keys unchanged.

## Also fixed in the bug-bounty pass
- EMP pistol beam was `DrawDebugLine` (invisible in Shipping) -> real neon beam mesh (`HGPlayerCharacter`).
- Rain streaks were `DrawDebugLine` (invisible in Shipping) -> instanced rain mesh following the camera (`HGEnvironmentSubsystem`).
- Main menu: "Story Mode" now resets progress and starts the phone-call flow; "Continue Story" drops you in the city
  with the next mission offered; Mission Select still jumps straight in. Menu/credits/save text updated to
  6 chapters / 36 missions / 2172 (`HGUISystem`, `HGGameInstance`).
- Radio rebranded: 91.4 Jheel NeuroFM, 104.2 Gali Synthwave, 88.8 Canary Chrome Rock (`HGRadioSubsystem`).

## Limits
- Not compiled here. One engine API to watch: `WheelTraceCollisionResponses` on the Chaos wheeled movement
  component (if UE 5.8 renamed it, delete that one line in `HGVehicleBase.cpp`).
- Free-roam job waypoint still also draws a debug cylinder (invisible in Shipping) — the new HUD GPS line and
  on-screen marker cover jobs too, so it is harmless.
- Build + MSIX: double-click `BUILD_v1_1_AND_MSIX.bat` in the project root.
