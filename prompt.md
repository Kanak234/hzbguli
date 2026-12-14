# Antigravity build prompt — Hazaribagh Galiz (HACK CITY entry)

> Drive: F: (2 TB hard drive). Save this file as F:\Projects\HazaribaghGaliz\prompt.md

---

You are building **Hazaribagh Galiz**, an original open-world action game in **Unreal Engine 5.8 (C++ + Blueprints)** for the HACK CITY AI hackathon (team "Wanted Level AI"). Build it complete, end to end, autonomously. Do not stop to ask small questions; make sensible decisions, log them in `Docs/DECISIONS.md`, and keep going.

## 0. Drive rule (hard requirement)
- ALL work happens on the 2 TB drive `F:`. Nothing goes on C: except the UE/Visual Studio installs that already exist there.
- Project root: `F:\Projects\HazaribaghGaliz`
- Also put these on `F:`: Unreal Derived Data Cache (`F:\UE_DDC`, set in `Config/DefaultEngine.ini` and via `UE-LocalDataCachePath`), build intermediates, packaged builds (`F:\Projects\HazaribaghGaliz\Build`), downloaded OSM data and any temp files (`F:\Temp`).
- Before starting, check free space on `F:` and print it.

## 1. Legal / originality (hard requirement)
- Inspired by the GTA genre ONLY in gameplay style. Use NO Rockstar code, assets, names, logos, fonts, music, characters, vehicle names, UI layouts or extracted APK content.
- All characters, gangs, brands, radio stations and story are original and fictional. The city is Hazaribagh, built from OpenStreetMap data (ODbL — add attribution "© OpenStreetMap contributors" in credits).
- Only use assets with a clear free/commercial licence (Fab free assets, Quixel/Megascans via Fab, CC0). Record each one in `Docs/ASSET_LICENSES.md`.
- Every build carries the KP orbit watermark from `logo-mark.svg` (small, bottom-right of HUD and on the splash screen).

## 2. Docs first (create before code, keep updated)
`Docs/PRD.md`, `Docs/TRD.md`, `Docs/UI_UX_BRIEF.md`, `Docs/DECISIONS.md`, `Docs/ASSET_LICENSES.md`, `Docs/TEST_PLAN.md`.

## 3. Core game (scope for this build)

**Build order — SIMULATOR FIRST.** The game is primarily an open-world **Hazaribagh city simulator**: a free-roam sandbox where the city lives on its own (AI traffic, pedestrians, shops, day/night cycle, weather, police that react to the player). Items 1–4, 6 and 7 below make the simulator and must be finished, tested and packaged as a playable **Simulator / Free Roam mode** before any story work starts. The storyline (item 5) stays exactly as written: write the full story bible in `Docs/STORY.md`, then build its missions on top of the finished simulator as a separate **Story mode** in the main menu. If time runs out, ship the simulator with whatever story chapters are complete.

Extra simulator features:
- **Day/night cycle and weather** (sun, rain, fog), with AI routines that change by time of day (markets busy in the evening, empty roads late at night).
- **City life systems**: shops open/close, buses run fixed routes, auto-rickshaws pick up and drop passengers.
- **Free-roam activities**: taxi/auto-rickshaw driver jobs, delivery jobs, races — so the simulator is fun without the story.
- **Simulator debug/demo panel** (toggle key): change time, weather, traffic density and wanted level live — useful for the hackathon demo.
1. **City**: Hazaribagh city area only (not the district). Import OSM roads + building footprints (Cesium/OSM or a Python importer → procedural meshes). Roads drivable, buildings solid with collision. Landmarks get simple hand-placed detail: Hazaribagh Lake (Jheel), Canary Hill, main market lanes ("galiyaan"). Distant skyline/background can use the existing photo→depth point-cloud approach via the LiDAR Point Cloud plugin — background only, never anything the player drives on or collides with.
2. **Player**: third-person on foot (walk, run, jump, enter/exit vehicles), basic melee and one non-gory weapon type; moderate violence, no gore.
3. **Vehicles**: Chaos Vehicles — auto-rickshaw, bike, car, bus with Indian-road handling. Enter/steal/drive/crash.
4. **AI (the hackathon focus — everything AI-driven)**:
   - **Traffic AI**: lane following on OSM road graph, intersections, horns, reacting to player.
   - **Pedestrian AI** (StateTree / Mass AI for crowds): daily routines, flee/react to danger, shopkeepers in galiyaan.
   - **Wanted Level AI Director**: 1–5 star system where police response is decided by an AI director (witnesses, last-seen position, search zones, roadblocks, escalation and cool-down) — not a fixed script.
   - **LLM NPC dialogue**: key NPCs talk through a local Ollama model (HTTP to `localhost:11434`), Hinglish replies, with a short fallback line set if Ollama isn't running. Keep calls async so the game never freezes.
5. **Story**: an original storyline of **10–12 hours** of play, organised as **5 story chapters** (Ch1 intro/arrival, Ch2 rise in the galiyaan, Ch3 betrayal & chases, Ch4 police crackdown/escape, Ch5 finale). Each chapter has about 5–6 missions (≈25–30 main missions total, ~20–25 min each), plus cutscene dialogue (Ollama-driven for side NPCs, scripted for key story beats), mission markers, fail/retry and checkpoints. Write the full story bible first in `Docs/STORY.md` (characters, chapter outline, every mission's goal and length estimate), then build missions in order. Track estimated playtime per mission in `Docs/TEST_PLAN.md` so the 10–12 hour total can be checked.
6. **UI**: main menu, pause, settings (graphics, audio, controls), HUD (minimap from OSM, health, wanted stars, mission text), save/load.
7. **Performance**: stable 60 FPS at 1080p High on RTX 5060 Ti 16 GB; use Nanite, Lumen, World Partition, HLODs.

## 4. Code rules
- Heavy inline comments after every part: why it was written, what it does, where it flows next — so Kanak can explain it in the presentation.
- Git repo in project root; commit author AND committer `Kanak Prabhakar <kanakprabhakar72@gmail.com>`; no AI/Claude/Antigravity attribution anywhere in commits.
- `.gitignore` for UE (Binaries, Intermediate, Saved, DerivedDataCache).

## 5. Verify before calling anything done
- Project compiles in Development Editor and Shipping with zero errors.
- Play-test each mission start to finish; test wanted level 1→5→escape; test Ollama-off fallback.
- Write results in `Docs/TEST_PLAN.md` (what was tested, pass/fail, known bugs). If something could not be verified, say so plainly.

## 6. Package
- Package a Windows Shipping build to `F:\Projects\HazaribaghGaliz\Build\Windows`.
- Prepare an MSIX package + Store listing text (description, features, screenshots from in-game) in `F:\Projects\HazaribaghGaliz\Store` for Microsoft Store. Do NOT submit to Partner Center — Kanak submits it himself after playing it.
- Final report in `Docs/BUILD_REPORT.md`: what was built, files/systems, how it was verified, known issues, and the 3 add-ons: visualize (architecture diagram), worst-case plan (what breaks and fallback), victory plan (how to present it to judges).
