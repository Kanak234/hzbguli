# Release push: whole city in real 3D (owner approved, 23 Dec)

The owner wants a releasable v2.0 build as soon as possible. Speed matters, but nothing may be faked. This file replaces the phase dates in the main prompt. The quality and honesty rules stay.

## Who does what
| | Antigravity (you) | Nemotron (OpenCode, same folder) |
|---|---|---|
| Work | 3D city, vehicles, characters, light, builds, tests, git | Story data, two-hero dialogue, Rahul Siyar, rescues, credits, bug report |
| Writes to | the project | only `NemotronOut/` |

- Do **not** do step (E) yourself any more. Nemotron prepares it in `NemotronOut/ready/`. When `NemotronOut/READY.md` exists, review its files, merge them, compile and test. If it is not there when you reach step 6, carry on and merge later.
- Until then do not edit `HGStorySubsystem.*`, `HGUISystem.*` or `Data/missions.json`, unless a build is broken.

## Order of work (commit locally after every step)
**1. Finish the arm pose fix.** Short check with front, side and back shots. No long polishing.

**2. Turn on real 3D for the whole city.** The kit already exists. `AHGCityLoader::IsInPhase1Real3DZone()` limits it to sectors X -9..-2, Y -1..6. Make it cover the whole city, then fix what that reveals:
- **Ground:** `PopulateReal3DRegionHISMs()` puts pavers under every sector. Use pavers only in dense sectors. Elsewhere use smooth grass, dry soil and field materials (Poly Haven CC0) chosen from the OSM land use.
- **Water, forest, fields and villages:** today only the voxel path draws these. Smooth water surface for Hazaribagh Jheel and the rivers, real trees in forests, simple village houses from the same kit.
- **Far view:** `bMacroBuildingsBuilt` skips the 3D zone, so distant buildings would vanish. Give every building a cheap smooth far version (one box with a facade and window texture, matching colour and the same floor count as the near one). No voxel boxes and no popping gap.
- **Junctions:** no lamps, poles, trees or footpaths standing on a crossing road. Pull them back near junctions.
- **Hero dressing** (`SpawnJhandaChowkHeroDressing`) must stay at Jhanda Chowk only.
- **Performance:** keep a sensible stream radius, spread the work over frames, share materials, no shadows on small props. Target 60 fps at 1080p High on the RTX 5060 Ti; 30 fps is the lowest acceptable.
- Remove the remaining voxel trees, lamps, clouds, props, pedestrians and the old grey block body.

**3. The other four vehicles** (bike, SUV, police cruiser, bus): real models with the same bones, wheel positions and collision as now. Reuse one modelling script. Original designs, no real brands. Rerun the drive tests.

**4. Landmarks:** Bus Stand, Hazaribagh Jheel, Canary Hill, Bara Bazar, Boddom Bazar garage, Police Line. One recognisable real-3D version of each. Simple is fine.

**5. Characters:** at least 6 pedestrian looks by changing clothes and colours of the existing bodies. Both heroes must look right from the front too.

**6. Merge Nemotron's work.** Then fix its HIGH bugs that you can confirm in the code.

**7. Packaged build and MSIX v2.0.0.0** using the existing Store identity and `Store/` scripts. Build and install-test it locally if possible. **Do not submit, upload or push.**

## Release gate (all must be true)
| # | Check | Proof |
|---|---|---|
| 1 | No voxel or grey block visible | Packaged screenshots at 8 places: Jhanda Chowk, Bus Stand, Jheel, Canary Hill, Bara Bazar, Matwari, a village, a highway |
| 2 | Both heroes appear and switch in the **packaged** build | Video |
| 3 | All 5 vehicles drive, steer, brake and reverse on real roads | JSON report |
| 4 | M01, M12 and M22 can be completed | Log and screenshots |
| 5 | All 36 missions pass the lifecycle test | Test log |
| 6 | 10 minutes of automatic driving and walking: no crash, no fall through the ground | Log |
| 7 | 1080p frame rate measured in 3 places | Numbers |
| 8 | Licence list and OpenStreetMap credit complete, old names gone | File |

Never lower a check to make it pass. If something fails, say so.

## If time or quota runs short, cut in this order
Extra pedestrian looks, village detail, sky traffic, landmark detail, free-roam rescue. **Never cut:** steps 1 and 2, the packaged test, or this gate.

## Finish
Write `Docs/RELEASE_STATUS.md` with every gate line marked PASS or FAIL and a link to the proof, update it after every step, and stop. The owner plays the build and decides about the Store.
