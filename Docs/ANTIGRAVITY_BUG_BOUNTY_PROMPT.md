# Antigravity — Bug Bounty + Final Update Pass (Hazaribagh Galiz v1.1 "2172")

Paste everything below into Antigravity with the project `F:\Projects\HazaribaghGaliz` open.

---

You are the QA + build engineer for the UE 5.8 C++ game in `F:\Projects\HazaribaghGaliz`. Claude already
wrote the v1.1 code fixes (read `Docs/V1_1_CHANGELOG.md` and `Docs/DECISIONS.md` DEC-016..021 first).
Your job: BUILD it, PLAY-TEST it, hunt every remaining bug, fix it, and prepare the final update.
Do NOT rewrite systems that work. Do NOT revert Claude's v1.1 fixes — if one is wrong, fix it minimally and
explain why in `Docs/BUG_BOUNTY_REPORT.md`.

## Hard rules
- Stay inside `F:\Projects\HazaribaghGaliz` (DDC, Temp, Build, Store paths already point there).
- Heavy inline comments on every change (why / what / where it flows next).
- No PASS without proof: every claim needs a log line, screenshot or test output.
- Git commits (if you commit) must be authored by `Kanak Prabhakar <kanakprabhakar72@gmail.com>`, no AI attribution lines.

## Step 1 — Build
1. Regenerate project files, then build **Development Editor** and **Shipping** (Win64).
2. If compile fails, fix only the failing line. Known risk: `MoveComp->WheelTraceCollisionResponses.SetResponse(...)`
   in `HGVehicleBase.cpp` — if that member doesn't exist in UE 5.8, find the 5.8 equivalent for "suspension trace
   ignores Pawn" or remove the line and note it.
3. Run the city builder commandlet once so the new neon materials exist:
   `UnrealEditor-Cmd.exe "F:\Projects\HazaribaghGaliz\HazaribaghGaliz.uproject" -run=HGCityBuilder -unattended -nop4`
   Confirm `/Game/City/Voxel/Materials/MV_NeonCyan`, `MV_NeonMagenta`, `MV_NeonAmber`, `MV_NeonLime`, `MV_NeonBeacon` exist.

## Step 2 — Verify each reported bug (screenshot each to `Docs/screenshots/v11_*.png`)
1. Enter 5 vehicle types ([F]): camera must be BEHIND and ABOVE the car, never under it. Look around with the
   mouse; pitch must never go below the car. Drive over bumps / crash: camera stays sane.
2. [V] in a car → driver-seat FPP (no own head visible), [V] again → TPP. [V] on foot → FPP/TPP.
3. Spawn: gun holstered. [Q] draws (prop visible), [Q] holsters (prop hidden). Enter a car → holstered.
4. Fire the EMP pistol 5 times near civilians, no police: at most 1★ immediately; must be able to run around a
   corner and lose it. Stars must not jump 0→3.
5. Get 3★, stand still on foot on a road: cruisers stop ~15 m away; no car lands on the player; flip a car near
   the player — it must not teleport onto the player.
6. Watch AI traffic for 5 minutes at Jhanda Chowk and Main Road: no car circling a point, cars keep LEFT.
7. Drive fast across the city 3 minutes with `stat unit` + `stat fps`: record worst frame time; target no
   spikes > 50 ms when crossing sectors. Look for any flicker (buildings popping, shadow shimmer, brightness pumping).
8. Story flow from a NEW save: within ~5 s a phone call from Bhola Chacha appears (right side); magenta GPS line
   on minimap + distance + turn hint; on-screen diamond/arrow; neon pillar at Bus Stand; stopping in it starts
   M01 with a mission card; objectives show "Step x/y"; after MISSION PASSED no teleport, next call arrives.
   [T] replays the call. Play M01–M05 end to end.
9. Night (F8 demo panel → 23:00): neon strips/signs/billboards visible and glowing, city readable.

## Step 3 — Bug bounty (find what nobody reported)
Hunt for: crashes, null derefs, physics launches, stuck AI, input conflicts (V/T/G/Q vs existing keys), UI
overlaps on 1280x720 and 2560x1440, missions that can't complete, NPCs spawning in walls, save/load breaking story
progress (CompletedMissionIds), wanted level never clearing, memory growth over 20 minutes.
Known leftovers to fix if you can: `DrawDebugLine` EMP beam + rain streaks are invisible in Shipping (replace with
a real mesh/Niagara beam + simple rain); radio station names still v1.0.
For each bug: repro steps → root cause (file:line) → fix → proof. Write all of it to `Docs/BUG_BOUNTY_REPORT.md`.

## Step 4 — Final update package
1. Rebuild Shipping, run `Tools/run_voxel_visual_test.py` (must pass), bump version to 1.1.0.0, rebuild the MSIX
   with `Tools/build_msix.py`.
2. Update `Docs/TEST_PLAN.md` and `Docs/BUILD_REPORT.md` honestly: what passed, what failed, what wasn't tested.
