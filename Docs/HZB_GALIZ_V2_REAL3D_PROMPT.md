# Hazaribagh Galiz v2.0: voxel to real 3D (Antigravity prompt)

Paste everything below the line into Antigravity with `F:\Projects\HazaribaghGaliz` open as the project, Blender running, and the `blender` MCP server connected.

---

You are the lead technical artist and Unreal C++ engineer on **Hazaribagh Galiz** (UE 5.8, C++), an open-world game set in Hazaribagh, Jharkhand, in the year 2172. It is an entry for the HACK CITY hackathon, which does not accept voxel graphics. Replace **every visible voxel** with real 3D models: free, properly licensed models that you download and remodel in Blender, plus models you build yourself, all through the `blender` MCP server. The target feel is a GTA-style third-person open world: a believable Indian small city with a cyberpunk 2172 layer on top.

## 1. The most important rule: new visuals, same brain

"From scratch" means **all art, meshes, materials, characters and world rendering**. It does not mean the game logic. These systems work and have tests. Do not rewrite them:

- Traffic (`HGTrafficSubsystem`), wanted level (`HGWantedDirectorSubsystem`), story and 36 missions (`HGStorySubsystem`, `Data/missions.json`)
- Vehicle physics tuning (`HGVehicleBase`), dialogue, radio, HUD, map, save/load
- OpenStreetMap data (`Data/hazaribagh_osm.json`) and the road graph

Where voxels actually live, so you know what to replace:

| Visible voxel | Code | Replace with |
|---|---|---|
| Ground, roads, buildings, props, trees, lamps | `HGCityLoader.cpp`: `LoadVoxelAssets`, `BuildStaticMacroAndCloudHISMs`, `PopulateRegionHISMs`, `AddNeonDetailsForSector` | Real meshes (section 4) |
| Flying cars, clouds, moon, stars | `HGCityLoader.cpp`: `UpdateSkyTraffic`, sky HISMs | Blender sky car; UE Sky Atmosphere and Volumetric Clouds |
| Player body made of cubes | `HGPlayerCharacter::BuildCharacterMeshRig` | Skeletal mesh with animations |
| NPC bodies made of cubes | `HGPedestrianNPC::BuildVisualBodyParts` | Skeletal meshes with animations |
| 5 box vehicles, box driver and lights | `Data/Vehicles/*.gltf`, `HGVehicleBase::UpdateDriverAndLightVisuals` | Modelled vehicles (section 5) |
| Mission and job beacons, rain made of cubes | `HGStorySubsystem`, `HGFreeRoamActivitySubsystem`, `HGEnvironmentSubsystem` | Glow ring or light shaft, Niagara rain |
| Words such as "voxel" shown to the player | `HGUISystem.cpp` menu line, `Data/missions.json` (M01 subtitle and Bhola's first call) | Rewrite the line |

Check this table against the real code before you start. If the code disagrees, trust the code and tell me.

## 2. Step 0: safety and connection check (do this first)

1. Close nothing that I have open. Run `git status`. If there is uncommitted work, commit it. Create branch `v2.0-real3d` from `v1.2-2172`. Never push to `main`. Never force-push.
2. Commits use author and committer `Kanak Prabhakar <kanakprabhakar72@gmail.com>`, with no AI attribution anywhere.
3. Call `get_scene_info` on the `blender` server. If it fails, stop and show me the exact error. **Do not silently fall back to cubes or primitives.**
4. Build the current branch and run the `HazaribaghGaliz.*` automation tests. Save the result as the baseline in `Docs/V2_BASELINE.md`.
5. Write `Docs/V2_PLAN.md`: a short PRD/TRD/art-direction update, the asset list, and decisions. Add new decisions to `Docs/DECISIONS.md`. Then continue without waiting for me.

Keep everything inside `F:\Projects\HazaribaghGaliz`. Blender sources go in `Art/Blender/`, exports in `Art/Export/`, scripts in `Tools/blender/`.

## 3. How to use Blender

- **Blender MCP is for hero assets**: build in small steps, take a viewport screenshot after each step, look at it, fix it. Large single calls time out. Save the `.blend` before each code run.
- **Headless scripts are for bulk work**: `blender --background --python Tools/blender/<script>.py`. Use this for building kit variants, LODs, collision and exports, so any asset can be rebuilt with one command.
- Only one client may use the Blender MCP server at a time.
- Units are metres; apply all transforms before export. Clean topology, bevelled edges, correct normals, UVs with even texel density (about 512 px/m for hero assets, 256 px/m for the city).
- Materials are PBR (base colour, normal, ORM). Use trim sheets and shared materials to keep draw calls low.
- Textures: 2K for most things, Poly Haven (CC0) first.

**Quality gate for every asset:** three renders (front, 3/4, close-up) saved to `Docs/v2_assets/`. Reject it and redo it if it looks like boxes stuck together, has no bevels, has flat single-colour surfaces, or has stretched textures.

## 3A. Free online models: use them, then make them ours

Do not model from zero what a good free model already gives you. Download, remodel in Blender, then import.

**First, reuse what we already own: the unpublished Jheelgarh work.** It is the same city in the same engine (UE 5.8), made in a realistic style:

- `F:\Projects\Jheelgarh\Content`: `Meshes/Modular`, `Meshes/Foliage`, `Materials`, `PCG`, `Characters`, `Fab`
- `F:\Projects\ShraapKaalratri\Content` (the later, merged version): also `Megascans` (3D assets, plants, surfaces), `FabProps`, `Deko_MatrixDemo`, `Vehicles`, `CustomAssets`, `Audio`

Rules for this:
1. In Step 0, make an inventory in `Docs/V2_JHEELGARH_REUSE.md`: asset, folder, size, licence, quality (keep, remodel, reject), where it will be used. Open the assets and look at them. These folder names were seen from outside; the quality of the contents has not been checked.
2. Use Unreal's Migrate tool, so that dependencies come along. **Both source projects are read-only: copy from them, never move, edit or delete anything there.**
3. Take art only: meshes, materials, plants, props, characters, animations, PCG graphs. Do not bring their maps, game modes, story or C++ code. Hazaribagh Galiz keeps its own systems and the 2172 story.
4. Confirm the licence of every pack, especially `Deko_MatrixDemo`. If you cannot confirm that it came from Fab or Epic with a licence for games, leave it out and tell me.
5. Fab and Megascans assets go in `Content/ThirdParty/` and follow the public-repo rule below.
6. Leave out horror items such as candles and wax decals unless a temple or shop scene needs them.

**Then, for what is still missing, look in this order:**
1. **Poly Haven** (CC0) through the Blender MCP: props, plants, textures, skies.
2. **Fab** free listings: street props, vegetation, buildings, vehicles, characters.
3. **Quaternius, Kenney** and other CC0 sources: only as a base shape, because their simple low-poly style does not match this game as it is.
4. **Sketchfab, Poly Pizza**: only models marked CC0 or CC-BY.
5. **Mixamo**: extra animations.
6. Nothing suitable after a short search: build it yourself.

**Licence check, on the model's own page, before every download:**

| Licence | Use it? |
|---|---|
| CC0 | Yes |
| CC-BY | Yes, with the creator's name and link in the in-game credits, even after remodelling |
| Fab Standard or UE-Only | Yes, in this Unreal game. Read the listing's terms first |
| Mixamo | Yes, inside the game |
| NC (non-commercial), ND (no changes), SA (share-alike), "editorial use" | No |
| Licence missing or unclear | No |

Never use: models taken from GTA or any other game (many uploads are ripped, so be suspicious of a famous car or character even when it is marked free), real car brands or logos, or Google Maps and Street View imagery.

**The GitHub repo is public.** Raw Fab and Mixamo files may be used in the game but must not be shared as files. Put them in `Content/ThirdParty/` and `Art/ThirdParty/`, including remodelled versions, and add both folders to `.gitignore` **before the first download**. Keep a list in `Docs/THIRD_PARTY_SETUP.md` so the project can be rebuilt. CC0 and CC-BY files may be committed.

**Record every asset** in `Docs/ASSET_LICENSES.md` on the day you add it: name, creator, page link, licence, date, what we changed, where it is used.

**Remodel each visible model** so that the game has one look:
- Match scale (metres), texel density and material style to the rest of the city.
- Change shape and detail: Indian body work, paint, wear, dust, invented Hindi and English signs, and the 2172 neon and tech layer.
- Remove real logos and brand names.
- Fix normals and UVs, reduce the polygon count, and add collision and LODs.
- Small background props such as bins, stones and plants only need the scale and material match.

**Downloads that need a login** (Fab, Mixamo, Sketchfab): do not ask me for passwords or keys. Give me one list per phase, with exact page links and the folder for each file. I will download them. Keep working on other items meanwhile.

**Hackathon honesty:** never describe a downloaded model as made from scratch. Keep the asset list ready for the judges.

## 4. The city

**Do not model 7,000 buildings by hand.** Build a modular kit and assemble it from the map data.

1. **Building kit (downloaded pieces remodelled in Blender, or built there), about 40 pieces on a 3 m floor height:** ground-floor shopfronts (rolling shutter open and closed, chai shop, mobile shop, medical store), plain and balcony wall sections, window types with grilles and chhajja shades, doors, corners, staircase tower (mumty), parapets, roof slabs, black water tanks, drying clothes, AC units, pipes, electric meters, hand-painted signboards in Hindi and English with invented shop names, tin awnings.
2. **2172 layer:** neon strips, holographic signs, cable trays, solar and antenna clusters, drone pads. Add it to the older buildings, so the city reads as old Hazaribagh with a future on top.
3. **Real footprints, not the 1 m grid.** `FHGVoxelBuildingDef` stores axis-aligned boxes, which is why everything looks blocky. Use the actual `buildings[].polygon` outlines from the OSM file. For the procedural infill buildings, rotate each plot to face its nearest road.
4. **Roads as smooth meshes** built along `roads[].points` using `width_cm`: proper junctions, kerbs, footpaths, drains, potholes and patches by decal, and lane lines that follow the curve. There must be no staircase edges. Keep the road surface at the same height as now, because vehicle physics depend on it.
5. **Keep the logic grid.** `GroundGrid`, `IsAsphaltAt`, `IsWaterAt`, `GetTerrainZAt`, `ForceStreamAroundLocation` and `GetTotalBuildingCount` are used by other systems. Keep them working, invisibly. Only the rendering and the building collision change.
6. **Streaming:** keep the time-sliced sector streaming. Use instanced Nanite meshes, with a simplified mesh per building for distance. Provide LODs too, because the DX11 path cannot use Nanite.
7. **Collision:** simple boxes or convex hulls per building piece. Player, car and camera must never pass through walls, poles or parked cars.
8. **Street props:** electric poles with sagging wires, streetlights, chai stall, thela carts, hand pump, benches, bins, hoardings, temple bells and flags, parked bikes, neem, peepal and sal trees, grass.

**Detail zones (coordinates in metres, the game's own X/Y):**

| Zone | Area | Detail |
|---|---|---|
| A: hero | About 600 m around Jhanda Chowk (-336, 144), which includes Bara Bazar (-580, 55) and the Bus Stand (-173, 664) | Full kit, all props, unique landmark models |
| B: landmarks | Hazaribagh Jheel (376, -554), Canary Hill (2136, -78), Matwari Crossing (1017, 808), Korrah (1119, -1141) | One unique model each, normal kit around it |
| C: rest of the city and 25 km district | Everything else | Same kit, fewer variants, simple props |

Finish Zone A completely before you touch Zone C. No zone may contain a visible voxel at the end.

## 5. Vehicles

Make all five in Blender, starting from licensed free models where good ones exist (section 3A), and change them into invented designs: auto-rickshaw, 150 cc bike, SUV, police cruiser, bus. Also make one flying car for the sky traffic. Each has panel gaps, separate glass, lights, mirrors, a basic interior and round wheels.

Physics depend on the rig, so keep it **exactly**:

- Same asset names (`SK_AutoRickshaw`, `SK_Bike`, `SK_DamodarSUV`, `SK_PoliceCruiser`, `SK_JheelBus`) and content paths
- Bones: `Root`, `Chassis`, `Wheel_FL`, `Wheel_FR`, `Wheel_RL`, `Wheel_RR`
- Wheel bone positions in glTF space (metres, Y up, +X forward, Z sideways):

| Vehicle | Front wheels X, Y, ±Z | Rear wheels X, Y, ±Z |
|---|---|---|
| Auto-rickshaw | 0.92, 0.28, 0.48 | -0.92, 0.28, 0.72 |
| Bike | 0.76, 0.30, 0.36 | -0.76, 0.30, 0.36 |
| SUV | 1.38, 0.38, 0.88 | -1.38, 0.38, 0.88 |
| Police cruiser | 1.38, 0.38, 0.86 | -1.38, 0.38, 0.86 |
| Bus | 2.80, 0.52, 1.10 | -2.80, 0.52, 1.10 |

- FL and RL are at negative Z, FR and RR at positive Z.
- The auto-rickshaw should look three-wheeled and the bike two-wheeled. Keep all four physics bones, and show one central visual wheel where needed.
- **The vehicle must face +X in Unreal.** A previous import came in rotated 90° (BUG-009 in `Docs/BUG_LEDGER.md`). Import the auto-rickshaw first and run `HazaribaghGaliz.Vehicles.DriveManeuvers` on it before making the other four.
- Keep the existing physics asset setup: one flat-bottomed box above ground clearance.

## 6. Characters

Modelling a good human from nothing through MCP is slow and usually looks bad, so do not try. Free licensed characters are fine under section 3A.

- **Rig and animation:** use the UE5 Mannequin skeleton and Epic's animations that ship with UE 5.8 (idle, walk, run, jump, sit, hit, fall). They are licensed for use in Unreal games.
- **Bodies:** generate in Blender with the MPFB (MakeHuman) add-on, after confirming its asset licence. Rig to the Mannequin skeleton. If this fails after two honest attempts, use MetaHuman, and tell me.
- **Clothes and hair in Blender:** both heroes (Rishi: cobalt jacket, dark jeans; Kishu: see section 6A); at least 8 pedestrian looks (kurta, saree, salwar, school uniform, shirt and trousers, gamcha, elderly man, shopkeeper); police; gang members.
- Colour variation through material instances, so 8 looks read as many more.
- Replace arm and leg swinging code with an animation blueprint or a C++ anim instance driven by speed. Feet must not slide.
- Keep capsule sizes, NPC behaviour, knock-down and holster logic. Rename `IsUsingBlockyHumanoidRig` and invert its test: it must now fail if a cube body is present.

## 6A. Two playable heroes: Rishi and Kishu (owner's final decision)

The game has **two full heroes, and the player switches between them**, as in modern two-lead open-world crime games. Kishu is not a side character: every ability, mission system and control works for both.

**Who they are (original, fictional characters):**
- **Rishi** replaces the old hero (Rohan "Rana") everywhere. Same backstory: cyber-mechanic, back in Hazaribagh to save his father's garage. Stronger in driving, repair and hand-to-hand.
- **Kishu**, a courier and drone pilot who knows every gali and roof. She has her own goals, her own calls and her own opinions. Stronger in stealth, hacking cameras and drones, and foot escape.
- They are equal partners who trust and tease each other. Do not write a romance.
- Kishu's face and body are generated and original. Never model her on a photo, name or detail of a real person. Dress her practically: jacket, cargo trousers or kurta with sneakers, tied hair, 2172 wrist device. No sexualised design or camera.
- Only small differences in strength. Neither hero may make a mission impossible for the other.

**Switching:**
- `[Tab]` switches hero on foot and in vehicles. Check that the key is free first. Show both portraits, health and the active hero on the HUD, in the existing magenta and cyan style.
- Together (within about 60 m): instant switch with a short camera move.
- Apart: a quick camera rise, move and drop to the other hero, under 3 seconds, with city streaming ready before control returns. Never drop a hero through the ground.
- Blocked, with a short on-screen reason, while knocked out, falling, or at a scripted moment.
- The other hero stays in the world: follows, takes cover, drives or rides along, fights back lightly, never blocks doors or the player's car, and catches up safely when left behind.

**Rules:** money, story progress and garage are shared. Health, position, weapon state and current vehicle are per hero. Wanted level is per hero when apart and shared when together. If one is knocked out, control passes to the other, who can help them up; the mission fails only if both are down.

**Story:** 36 missions stay. Mark each one in `Data/missions.json` as `rishi`, `kishu`, `both` (switch allowed) or `any`. Aim for roughly 10 / 10 / 12 / 4. At least 6 `both` missions must really need two people: one drives while the other hacks, one distracts while the other enters, two places at once. M01 introduces Rishi, and Kishu becomes playable by M02 or M03. Write new Hinglish calls and lines so both are addressed by name.

**New villain: Rahul Siyar.** A mafia boss who runs smuggling and illegal toll points in the galiyaan for the Koyla Combine. Sly, well dressed, always has an escape plan ("Siyar" means jackal). He works under the main boss, Kaala Heera, and does not replace him. Introduce him in Chapter 2, let him escape once, and beat him in one existing `both` mission in Chapter 4 or 5. Do not add extra missions for him. He is fully fictional: invent his face, age, voice and history, and give him no college, team, job or real-life reference. Keep the "all characters are fictional" line on the credits screen.

**No caste markers (owner's rule, applies to everything).** No character may have a surname, title, accent, job, look or line that points to a caste, community or tribe. No caste words, jokes or stereotypes, and no villain or criminal linked to any community. Use a first name or an invented nickname only. If a chat message says "Rishi Verma", this rule is newer: he is just **Rishi**.

| Old name | New name |
|---|---|
| Rohan "Rana" Verma | Rishi |
| Shankar "Koyla" Mahto | Kaala Heera (main boss, codename only) |
| Vikram "Munshi" Dubey | Vikram "Munshi" (his job as the Combine's accountant) |
| Naina Tirkey | Naina |
| Ramesh Seth | Ramesh Bhaiya |
| Guddu "Spark" Yadav | Guddu Spark |
| SP Arvind Rathore | SP Toofan |

Change these in `Data/missions.json`, `Data/npc_dialogue_hinglish.json`, their packaged copies in `Content/Data/`, `HGOllamaDialogueSubsystem.cpp`, `HGPedestrianSubsystem.cpp`, `HGPlayerCharacter.*`, `HGPlayerController.*`, docs and store text. Also check random pedestrian names and tell the local AI dialogue prompt to follow this rule. Contact names are used as lookup keys, so change code and data together and rerun the mission tests. Finish with a search for every old surname and show that none is left in story, dialogue or code. Do not change real street, shop or place names from OpenStreetMap, or the real developers' names in the credits.

**Rescue friends: Roshan and Sachin.** Two loyal friends who turn up when Rishi and Kishu are in real trouble. They are not playable.
- **Story rescues:** two scripted ones inside existing missions, no extra missions. First, one of them alone in Chapter 3 (suggested: M12, the ambush). Then both together in Chapter 5 (suggested: M26). Introduce them early with one friendly phone call or chai-stall scene, so the rescue feels earned.
- **Free-roam rescue:** when a hero is nearly knocked out, or the partner is down and enemies are close, they may arrive in a vehicle, stun or distract the enemies, help the hero up, offer a lift and leave. Cooldown about 10 minutes, so it stays special and never removes the challenge.
- They arrive by road from outside the camera view. Never spawn them in view, inside walls or on top of the player. If no safe road point exists, skip the rescue. Non-lethal, like the heroes.
- Roshan drives (auto or jeep) and always brings fruit, which restores health. Sachin rides a bike and handles distraction and smoke.
- Reuse the partner AI. Build the story rescues first; the free-roam rescue is the first of the two to be cut if time is short.
- First names only. Invent their faces, voices and histories. Do not copy the real people's photos or private details, and write them only in a positive light.

**Credits:** developers stay Kanak, Roshan and Sheetal. Add a "Special Thanks" line: Sachin.

**Code (check before changing):** today many files assume one player, for example `HGPlayerController`, `HGStorySubsystem`, `HGWantedDirectorSubsystem`, `HGTrafficSubsystem`, `HGHUD`, `HGCityLoader` streaming and `HGGameInstance` saves.
- One `AHGPlayerCharacter` class with data for each hero, not two copied classes. One small party subsystem owns both heroes, the active one and the switch. Other systems ask it instead of caching a single pawn.
- An AI controller drives the inactive hero.
- Save format gets a version number. Old saves must load, with Kishu placed safely beside Rishi.
- Replace "Rana" in missions, dialogue, code, docs, credits and store text.

**Tests:** switch 200 times on foot, in cars, at night, in rain and during a chase: no crash, no lost hero, no fall through the ground, no stuck input. Save and load as each hero. Complete at least one `rishi`, one `kishu` and one `both` mission from start to finish. All 36 missions still pass their lifecycle test.

## 7. Look and feel

**Theme: sunny crime-city by day, cyberpunk by night.** HACK CITY has a GTA VI-inspired theme. We take the mood of a modern open-world crime game and mix it with cyberpunk 2172, in Hazaribagh. This is one city with two faces, not two styles side by side.

| | Day (about 6:00 to 17:00) | Sunset (about 17:00 to 19:00) | Night |
|---|---|---|---|
| Light | Strong warm sun, crisp shadows, clear blue sky, light haze | Long pink, orange and violet gradient sky, sun glare on glass | Deep blue-violet ambient, neon as the main light |
| Colour | Bright, saturated walls in turquoise, coral, yellow and pink, lively bazaar cloth and fruit | Warm walls against purple shadows | Magenta, cyan and amber signs, dark walls |
| Street | Busy: crowds, vendors, traffic, music from shops | Lights switching on one by one, Jheel lakeside crowd | Wet reflective roads after rain, steam, food stalls glowing |
| 2172 layer | Visible but calm: solar panels, drones, cable trays, holograms switched low | Neon and holograms fade in | Full: holographic billboards, neon under-glow on vehicles, flying cars with light trails |

- Drive the change from the existing day and night clock, smoothly, with no sudden switch.
- **Jheel is the city's beach-side strip:** palms, promenade, food stalls, sunset reflections. Bara Bazar is the dense neon market. Canary Hill is the view over the whole skyline.
- Colour variety and life in the street matter more than extra polygons.
- HUD, map and phone: clean modern layout with magenta, orange and cyan accents that match the sunset. Text must stay readable in bright sun and at night.
- **Inspiration only.** No GTA or Vice City names, logo, fonts, characters, map, music, radio names, mission copies, or loading-screen art style. Everything must read as Hazaribagh: Hindi signs, autos, chai, temples, neem trees.
- Phase 1 screenshots must show the same Jhanda Chowk street three times: noon, sunset and rainy night.

- Lumen, Virtual Shadow Maps, Sky Atmosphere, volumetric clouds, exponential height fog.
- Warm dusty daylight; pink and orange dusk; wet neon night. Shadow sides must never be pure black.
- GTA-style third-person camera: shoulder offset, light lag, field of view widens with speed, collision-safe.
- Impact sparks, tyre smoke, skid marks, dust, rain on roads.
- Low, Medium and High presets must still work.

## 8. Phases and hard dates

Work in this order. Commit at the end of each phase. After each phase give me at most 10 lines: what works, what does not, the screenshots, and the frame rate.

| Phase | Finish by | Done when |
|---|---|---|
| 0. Check, baseline, plan | 23 Dec | Blender MCP answers, baseline tests recorded |
| 1. **Vertical slice:** 150 m of street at Jhanda Chowk, the auto-rickshaw, the player, 2 NPC looks | 25 Dec | I can walk, enter the auto and drive the street with zero voxels in view |
| 2. Zone A complete, all 5 vehicles | 28 Dec | Mission M01 can be played from start to finish. **Both heroes exist and switching works** on foot and in the auto |
| 3. All characters, Zone B landmarks | 30 Dec | No cube bodies left in the game. Partner AI, HUD, saves and hero marking of all 36 missions done |
| 4. Zone C, sky traffic, props, effects | 1 Jan | A 10-minute drive shows zero voxels |
| 5. Bugs, performance, packaged build | 2 Jan | Section 9 passes |

**2 January is a hard stop because my exams follow.** If you are late, cut in this order: Zone C variety, sky traffic detail, Zone B detail, the extra `both` missions (keep at least 3), and long-distance switching (keep switching when close). Never cut the second hero, basic switching, collision, the vertical slice or the tests. A small area that looks great beats a large ugly one.

**Stop after Phase 1 and wait for my approval of the look.** All other phases continue without asking.

## 9. Final checks

1. Search `Source/` and the packaged asset list: no reference to `SM_VoxelCube`, `MV_*`, `T_Voxel_*` or `/Engine/BasicShapes/Cube` for anything visible. Delete the old voxel assets only after this passes.
2. Every file in the two `ThirdParty` folders has a row in `Docs/ASSET_LICENSES.md`, all CC-BY creators appear in the in-game credits, and `git ls-files` shows nothing from the `ThirdParty` folders.
3. All `HazaribaghGaliz.*` tests pass, compared with the baseline. Do not weaken or delete a test to make it pass.
4. New visual test, replacing `-VoxelVisualTest`: screenshots at Jhanda Chowk by day and night, Bara Bazar, the Jheel at sunset, an aerial view, inside a vehicle, and a crowd close-up. **Open each image and look at it.** List anything that still looks blocky, floating, stretched, flickering or black.
5. Frame rate: at least 60 fps at 1080p High on the main desktop in Zone A. Report average and worst 1%, measured in the packaged build.
6. Drive for 10 minutes: no falling through roads, no passing through walls, no spinning cars.
7. Package the Shipping build. Raise the version to 2.0.0.0 in `Tools/build_msix.py` and rename voxel-named screenshots. **Do not submit to the Microsoft Store. I will play it first.**

## 10. Honesty and code rules

- "Done" needs evidence: a log line, a test result or a screenshot. Otherwise write **NOT TESTED**.
- If something fails twice, stop repeating it. Show me the exact error, your best explanation, and one alternative.
- Never fake a result, hide an error or replace a failed model with a cube.
- Comment each new code section: why it exists, what it does, how it is used, and where the data goes next. I have to explain this code to judges.
- Keep `© OpenStreetMap contributors`, the KP logo and the credits (Kanak Prabhakar, Roshan, Sheetal).
- Close the Unreal Editor before cooking or packaging.

Start with Step 0 now.
