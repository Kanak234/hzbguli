# Hazaribagh Galiz: from voxel people to a low-poly comic look

Project: `F:\Projects\HazaribaghGaliz` (UE 5.8, module `HazaribaghGaliz`). An experiment for the HACK CITY team: they do not like the voxel look. Read `Docs/DECISIONS.md`, `Docs/BUG_LEDGER.md`, `Docs/RELEASE_STATUS.md` and `Docs/ASSET_LICENSES.md` first.

**Where it stands:** city, roads, landmarks and all five vehicles are already 3D. Only the PEOPLE are voxel: Rishi, Kishu, walkers, drivers, passengers, police and enemies. They look like boxes with square heads and hardly a face. That is what the team means.

**Goal:** voxel idea + low poly + cel shading in one own style. Friendly, clear, strong colours, a slightly comic city of 2172. Not photoreal. No look, character, logo or model copied from GTA, Fortnite or any other game.

## Rules
- New git branch `v2.1-lowpoly` from the present state; tag `before-lowpoly`. Commit locally, author Kanak Prabhakar <kanakprabhakar72@gmail.com>, no AI attribution. No push, no Store upload, no MSIX submission, no sign-in, no purchase.
- Write only inside this project folder. Do not touch RISHI_Big, ProjectXY or others.
- Story, missions, controls, names and credits stay. No caste-linked names. All characters fictional.
- Do not run it at the same time as a RISHI build. Compile with `-MaxParallelActions=2`.

## 1. People (most important)
The present figures move by code: idle, walk, run, aim, sit. **Keep this rig and replace only the shapes.** In Blender make low-poly parts with the same pivots: head, hair, chest, hips, upper and lower arms, hands, thighs, shins, shoes. No skinning, so nothing can stretch.
- Human proportions, rounded with few facets; no cubes. 1,500 to 5,000 triangles for each person.
- A real, simple face: eyes, brows, nose, mouth, blinking. Visible from the normal camera.
- **Rishi:** short black hair, jacket with a neon line, jeans, sneakers. **Kishu:** ponytail, teal jacket, courier bag. Roshan and Sachin recognisably different.
- Walkers from a kit: at least 6 heads, 8 hair styles or head coverings, 10 tops, 6 lower parts, different heights and body shapes, ages, skin tones: kurta, sari, salwar, shirt, school uniform, shopkeeper, worker. Show everybody with respect.
- Police and enemies must be recognisable from far away.
- Drivers, passengers and Kishu on the rear seat of the auto must still fit (BUG-020). Check it in every vehicle.
- Instancing or LODs, so that 60 fps at 1080p remain.
- One picture sheet of all people in `Docs/lowpoly/`, looked at before the import.

## 2. Comic look over everything
- One post-process material: two or three light steps, thin dark outlines on people and vehicles, thinner or none on distant houses. Nothing may flicker while driving.
- One menu switch: `Comic look: On / Off`.
- Flat walls get a little life: painted advertisements with invented names, balconies, cloth lines, plants, cables, small shops. Fewer empty squares.
- The night in the picture `08_neon_night.png` is too dark: Rishi is a blue block. Give him a soft rim light and more shop light.

## 3. Interface
Several boxes cover the road and each other. Show the mission box for 5 seconds, then only one line at the top; the phone box and the talk box never together; larger text.

## 4. Check
- All existing automation tests, plus the auto occupant check that was never run.
- Missions M01 and M02 played for real; each vehicle entered, driven and left.
- The same 8 camera positions as in `Docs/store_shots`, before and after side by side in `Docs/lowpoly/compare/`.
- FPS in the three known places.
- Packaged Shipping build in `Build/Win64_v2_1_lowpoly`. Keep the old build.
- `Docs/LOWPOLY_STATUS.md`: what is done, what is not, with test results. The truth, no "looks awesome".

## Order
People first, complete, with pictures. Then the comic look. Then interface. Then walls. If time runs out, stop after a finished part. Kanak, Sheetal and Roshan decide afterwards from the comparison pictures whether it is published.

# State on 25 December 2026, 21:58 (paused by Kanak) and corrections
Done: branch `v2.1-lowpoly`, 60 low-poly people parts in Blender (`Art/Export/LowPolyPeople`), picture sheets, import script `Tools/import_lowpoly_and_comic.py` written. NOT done: import into Unreal, C++ rig change, comic look, interface, tests. Nothing committed yet: commit this first.
Correct before the import:
1. **Rishi's jacket:** the two light lines form a cross and look like a religious sign. Use one diagonal or side line.
2. **Kishu and the other women:** they look like the men. Softer face, visible hair (ponytail seen from the front, bun, braid), narrower shoulders. The hair parts exist but are hardly visible.
3. **ARMS AND HANDS: Kanak's main complaint, do this first.**
   - The arms hang outside the body like those of a jointed doll: a big ball at the shoulder, then a gap to the chest. Move the shoulder pivot inward, let the sleeve begin inside the chest shape, no visible ball.
   - The forearm is a second separate tube with a ball at the elbow. Upper arm and forearm must overlap and have the same width at the elbow, so that it reads as one bent arm.
   - The hands are tiny smooth eggs without fingers, with a gap to the sleeve. Low-poly hands with a palm, a thumb and one or two finger blocks, about as long as the face from chin to brow, a wrist that goes into the sleeve. One open hand, one fist, one grip for steering wheel and weapon.
   - Arms hang close to the body, elbows slightly bent. Check idle, walk, run, aim and sitting in the auto from front and side.
4. Clothes parts float as plates on the chest (Roshan's jacket, worker, enemy). Shape them to the body.
5. Sari and dupatta need a real drape shape, not a bar.

# Addition, 25 December 2026, 22:05: bold retro-future light
Kanak likes the painted, strongly coloured retro-future mood of modern stylised action games. We take only the MOOD through light and colour. No new hand-painted textures, no rebuilding of the city, no logo, sign, poster, character or interface of any other game.
Do it together with section 2 (Comic look), after the people:
- **Colour grading** in the one post-process material or volume: warm orange and amber light, blue-green shadows, clear strong colours, a little more contrast. Skin tones stay natural.
- **Low evening sun** as the main mood: long shadows, warm edges on houses, slight haze in the distance. Day and night continue to change; the evening simply lasts longer and is the start time for M01.
- **Three palettes:** morning (soft yellow), evening (orange and turquoise), night (indigo, magenta neon, warm shop light). Walls and road must differ more in colour: at present almost everything is beige.
- Flat colour areas on some house fronts in 5 or 6 bold tones, by material parameters only, with big simple shapes and invented Hindi shop names.
- The switch `Comic look: On / Off` also switches this grading.
- Readability first: people, vehicles, road and the GPS line stay clearly visible in all three palettes. No more than 1 ms on the GPU at 1080p.
- Comparison pictures: the same 8 places, before and after, in all three palettes.
This must not delay the people. If it costs more than about one hour, finish the evening palette only.
