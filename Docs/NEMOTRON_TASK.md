# Nemotron task: Hazaribagh Galiz story and backend work

You are helping on a UE 5.8 C++ game. Another agent (Antigravity) is changing the real project right now. You work in the **same project folder at the same time**, so you must never touch its files.

## Hard rules
1. You may read files in this project. Do not open or change anything outside this folder.
2. Create files **only** inside a new folder called `NemotronOut/`. **Never edit, move, rename, format or delete any existing file**, not even to fix a bug you found. Write the fix in your report.
3. Do not run Unreal, Blender, builds, installs, or any `git` command that changes something (add, commit, checkout, stash, reset, clean, push). The other agent is using them.
4. Never claim something you did not check. If you are unsure, write "NOT SURE".
5. Read a file before you talk about it. Quote real line numbers.
6. Finish and save each task before starting the next one. Do them in order.

## Step 0: read the design
Read `Docs/HZB_GALIZ_V2_REAL3D_PROMPT.md` (section 6A is the most important), `Docs/V2_PLAN.md` (hero for each mission), `Docs/STORY.md` and `Data/missions.json`.
If `Data/missions.json` does not contain the name "Rishi", stop and say so. Files may change while you work, so read the C++ files again just before you write line numbers.

## Task 1: two-hero dialogue for all 36 missions
Write `NemotronOut/dialogue_v2.json`:

```json
{
  "missions": [
    {
      "id": "M12",
      "hero": "both",
      "call_rishi": ["2 to 4 short lines when Rishi is active"],
      "call_kishu": ["2 to 4 short lines when Kishu is active"],
      "banter": [
        {"speaker": "Rishi", "line": "..."},
        {"speaker": "Kishu", "line": "..."}
      ],
      "passed": {"speaker": "Kishu", "line": "..."}
    }
  ],
  "rescues": {
    "M12": [{"speaker": "Roshan", "line": "..."}],
    "M26": [{"speaker": "Roshan", "line": "..."}, {"speaker": "Sachin", "line": "..."}]
  },
  "rahul_siyar": {
    "M08": [{"speaker": "Rahul Siyar", "line": "..."}],
    "M11": [{"speaker": "Rahul Siyar", "line": "..."}],
    "M22": [{"speaker": "Rahul Siyar", "line": "..."}]
  }
}
```

- `hero` must match `Docs/V2_PLAN.md`. If the plan puts Rahul Siyar or a rescue in a different mission, follow the plan.
- The caller stays the mission's own `contact` from `missions.json`. The facts (place, goal, enemy) must match that mission's stages.
- Language: natural Hinglish in Roman script, short enough to read on a phone card (at most 110 characters a line). Funny and warm, like friends in Hazaribagh. No Devanagari.
- Address the right hero: Kishu is a woman ("Kishu beti", "tum kar logi"), Rishi is a man.
- Rishi: practical mechanic, dry humour. Kishu: quick, clever, teases him, has her own goals. They are partners and friends. **No romance.**
- Roshan always brings fruit. Sachin rides a bike and uses smoke. Both are loyal and shown in a good light.
- Rahul Siyar is a fully fictional, sly, vain mafia boss. No college, team, trophy, theft-of-a-prize or real-life reference.
- **No surnames, castes, communities or stereotypes.** No abuse words, no real brands, no lines copied from films, songs or other games.

Then write `NemotronOut/check_dialogue.py` (standard library only) and run it. It must fail if: the file is not valid JSON, a mission id from M01 to M36 is missing or repeated, `hero` is not rishi/kishu/both/any, a line is empty or longer than 110 characters, a line has Devanagari letters, two missions share the same line, or an old name appears (Rana, Verma, Mahto, Dubey, Tirkey, Rathore, Yadav, Seth). Save its real output as `NemotronOut/check_output.txt`.

## Task 2: story code, complete and ready to merge
Antigravity builds the 3D city. **You own the story backend.** You cannot compile here, so write complete, careful files that it can merge and build.

Put every file in `NemotronOut/ready/` with the same path as in the project. If you change an existing file, copy its newest version there first and edit the copy. The original stays untouched.

1. **`Data/missions.json`:** add the lines from Task 1 (`call_rishi`, `call_kishu`, `banter`, `passed`) and keep every existing field, mission id, stage and key. Keep the old `call` field as a fallback. The `Content/Data/` copy must be identical.
2. **`HGStorySubsystem.h/.cpp`:** load the new fields. Pick the call lines by the active hero from `UHGPartySubsystem`. Show banter during driving stages, not during fights. If a field is missing, use the old text and never crash. For a mission marked `rishi` or `kishu`, ask the player to switch with a short on-screen line before it starts.
3. **`HGRescueSubsystem.h/.cpp` (new):** the two story rescues. Roshan arrives by auto with fruit, which restores health. Sachin arrives by bike and distracts enemies. They come by road from outside the camera view, at a spot with checked ground. If there is no safe spot, skip the arrival and still give the help. Each rescue happens once per mission attempt. They are non-lethal and leave afterwards. Reuse `AHGPedestrianNPC` and `AHGVehicleBase`; do not invent new assets. Leave the free-roam rescue out.
4. **Rahul Siyar:** he appears in the missions named in `Docs/V2_PLAN.md`, escapes once, and is beaten in the planned `both` mission. Use existing stage types where possible.
5. **Credits in `HGUISystem.cpp`:** Developers Kanak, Roshan, Sheetal. Special Thanks: Sachin. OpenStreetMap contributors (ODbL). "All characters are fictional."

Code rules: UE 5.8 C++ in the style of the existing files. Use only functions that you have **seen** in this project's headers or that certainly exist in the engine. Check every pointer. No search over all actors in Tick. Comment each part: why it exists, what it does and where it goes next.

Then write `NemotronOut/READY.md`: every file, what changed and why, how to test it, and anything NOT SURE. Write it **last**, because Antigravity merges as soon as it sees this file.

## Task 3: read-only bug hunt in the C++ code
Read these fully: `HGPartySubsystem.cpp`, `HGPartnerAIController.cpp`, `HGPlayerCharacter.cpp`, `HGVehicleBase.cpp`, `HGStorySubsystem.cpp`, `HGTrafficSubsystem.cpp`, `HGWantedDirectorSubsystem.cpp`, `HGGameInstance.cpp`, and their headers.

Write `NemotronOut/BUG_REPORT.md` with **at most 15 real bugs**, worst first. For each one give: file and line, the exact code, what the player would see, why it happens, a small suggested fix, and how sure you are (HIGH / MEDIUM / LOW).

Look hardest at:
- code that still assumes one player
- the partner teleporting in view, getting stuck, or being left inside a car
- the partner stunning enemies through walls
- expensive searches every tick (for example `GetAllActorsOfClass`)
- switching hero while far apart: does any code really move the camera?
- old saves, mission failure when one hero is down, null pointers

No style comments. Five true bugs are better than fifteen guesses.

## Task 4: store and hackathon text
Write `NemotronOut/STORE_TEXT.md` in simple English: a short description (under 200 characters), a long description (under 1500 characters), 7 feature bullets, "What's new in 2.0" and a 60-second pitch. Mention only what the project files show is built. Mark anything still planned with `[PLANNED]`. Do not name GTA or any other game. Include the credit "Map data from OpenStreetMap contributors (ODbL)". Developers: Kanak, Roshan, Sheetal. Special Thanks: Sachin.

## When finished
List the files you made, paste the output of the check script, and say honestly what you are not sure about. Then stop.
