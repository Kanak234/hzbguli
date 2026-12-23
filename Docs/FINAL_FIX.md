# FINAL FIX - v2.0 release blockers (only these; no new features)

Checked by reading the code and opening Docs/playthrough/*.png.

## 1. Player starts inside or against a landmark (M01, M12, M22)
M01_start/mid/end and M12_mid are mostly a black wall: the camera is in or behind the structure.
The menu start uses a fixed offset, StartLoc + (0,-450,120), in HGStorySubsystem::StartMissionByIndex.
- Replace it with a search for an open spot: ground hit, no capsule overlap, and at least 6 m of clear
  space behind the hero for the camera. Prefer the road/plaza side. Face the hero along the route.
- Use the same helper for NEW GAME, loading a save, respawn and retry.
- Do it for all 36 mission starts and log any that fail.

## 2. Rescue fires in the wrong place (M12, M26)
MaybeTriggerRescue has a "guarantee" branch: StageEnemies.Num() >= 1. That is true as soon as the stage
begins, even when the hero is 1-2 km away (M12_mid shows 1.8 km, M26_mid shows 1.9 km).
- Trigger only when the hero is within 60 m of the living stage enemies AND (health < 30%, or 2+ enemies
  within 20 m, or 20 s of fighting have passed). Do not mark it as done before it really starts.
- A mission retry must be able to trigger it again.

## 3. The playthrough test is not a playthrough
TickPlaythroughTest jumps to stage 1, calls TriggerScriptedRescue directly and ends with
ForceCompleteActiveMission(). It cannot show that a mission can be finished.
- Write an autopilot for M01, M12, M22 and M26 that starts from the mission marker and finishes every stage
  through the normal game rules: walk, enter vehicle with the real interact function, drive the GPS route,
  aim/fire the real weapon, talk with the real interact.
- Forbidden in this test: ForceCompleteActiveMission, setting the stage index, calling the rescue directly,
  teleporting to an objective. A time limit per stage; if it is hit, report FAIL with stage and position.
- In RELEASE_STATUS.md change gate 4 to NOT PROVEN now. Only a passing new run may set it to PASS.
  Report failures honestly; a FAIL with details is more useful than a PASS that is not real.

## 4. Partner AI (HGPartnerAIController ~line 111)
Stuns NPCs with no line-of-sight check. Add a visibility trace before ApplyStunDamage and only target hostile
NPCs. Use the story subsystem's stage enemy list instead of GetAllActorsOfClass where possible.

## 5. Save load ignores a failed hero switch (HGPartySubsystem::ApplyPartyStateFrom)
The TrySwitchHero result is thrown away. On failure retry for a few ticks, then log a warning. The HUD, camera
and active hero must agree after loading. Also check that load waits until both hero pawns exist.

## 6. Shade is too dark
The Bus Stand canopy and the heroes' backs are almost black by day. Raise skylight/ambient fill slightly.
Keep night mood and the sunny side as they are.

## 7. Git
Committing binary assets gave "Permission denied" under .git/objects. Find the cause read-only first (file
attributes, owner, a running git process) and report it. Do not delete, reset, re-init or change ownership
of .git. If it needs admin rights, stop and write down what the owner must do.

## Finish
Docs/STORE_TEXT_FINAL.md is the store text; do not use NemotronOut/STORE_TEXT.md.
Rebuild Shipping, then the MSIX. Take new shots FROM THE SHIPPING BUILD: M01, M12, M22, M26 start and end.
Update RELEASE_STATUS.md with file times and real results. Commit locally.
No push. No Store submission. No installs. Do not touch other projects.
