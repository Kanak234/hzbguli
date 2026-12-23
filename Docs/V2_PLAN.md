# Hazaribagh Galiz v2.0 — Real 3D Plan (PRD / TRD / Art Direction)

**Branch:** `v2.0-real3d` (branched from `v1.2-2172` snapshot commit `b413a49`)  
**Hard Stop:** **2 January 2027** (owner's exams follow)  
**Goal:** Replace every visible voxel with real, bevelled, PBR-textured 3D models while keeping 100% of the working gameplay brain intact — AND deliver the owner's **two-hero design (Rishi & Kishu)**, **no-caste-markers rename**, **Rahul Siyar**, and **Roshan & Sachin rescues**.

---

## 1. Code Audit vs Prompt Table (Verified Against Real Code)

| Visible Voxel / System | Verified Location in Code | Plan |
|---|---|---|
| Ground, roads, buildings, props, trees, lamps | `HGCityLoader.cpp` | Phase 1 vertical slice done around Jhanda Chowk (150 m); full Zone A/B/C in Phases 2–4 |
| Flying cars, clouds, moon, stars | `HGCityLoader.cpp`: `UpdateSkyTraffic` | Real sky car + volumetric clouds (Phase 4) |
| Player body | `HGPlayerCharacter.h/.cpp` | **Single `AHGPlayerCharacter` class** driven by hero data (`Rishi` & `Kishu` MPFB2 meshes, clean animations, `hand_r` attachment) |
| NPC bodies | `HGPedestrianNPC.h/.cpp` | MPFB2 `SK_NPC_Kurta` & `SK_NPC_Saree` done; more variants in Phase 3 |
| 5 vehicles | `HGVehicleBase.cpp`, `Content/Vehicles/` | `SK_AutoRickshaw_V2` with saved `SK_AutoRickshaw_PhysicsAsset` done & capped ~60 km/h; remaining 4 in Phase 2 |
| Mission/job beacons, rain cubes | `HGStorySubsystem.cpp`, `HGFreeRoamActivitySubsystem.cpp`, `HGEnvironmentSubsystem.cpp` | Glow shaft beacons + streak rain |
| Player-facing "voxel" text | `HGUISystem.cpp`, `Data/missions.json` | Removed |
| Party / switching | New `UHGPartySubsystem` + `AHGPartnerAIController` | Owns both heroes, active hero, `[Tab]` switching, shared money/story/garage, per-hero health/pos/weapon/vehicle |
| Save format | `HGGameInstance.h/.cpp` | Versioned save (`SaveVersion = 2`) loading v1 saves with Kishu spawned safely beside Rishi |

---

## 2. Two Playable Heroes & Story Design (§6A)

### Heroes (original, fictional, equal partners — no romance)
- **Rishi** (replaces old hero everywhere, no surname): cyber-mechanic returning to save his father's Boddom Bazar garage. Cobalt jacket, dark jeans, sneakers. Slightly stronger in driving, repair, and hand-to-hand.
- **Kishu**: courier and drone pilot who knows every gali and roof. Original MPFB2 model dressed practically (olive/teal utility jacket, cargo trousers, sneakers, tied hair, 2172 wrist device — non-sexualised). Slightly stronger in stealth, camera/drone hacking, and foot escape.

### Switching Rules (`[Tab]`)
- Free key verified before binding; works on foot and in vehicles.
- **Together (<60 m):** instant switch with short camera blend.
- **Apart (≥60 m):** fast camera rise, travel, stream city around destination, drop down (`<3 s`). Never drops hero through ground.
- **Blocked (short HUD reason):** knocked out, falling, or scripted lock.
- **Inactive Hero Partner AI:** follows, takes cover, rides/drives along, fights lightly, never blocks doors/vehicles, catches up safely when left behind.
- **State rules:** shared money, story progress, and garage; per-hero health, position, weapon state, current vehicle. Wanted level is per hero when apart and shared when together. Knock-out auto-switches to the other hero; mission fails only if both are down.

### Villain & Friends (original, fictional, no caste markers)
- **Kaala Heera** — main boss (codename only, replaces old boss name).
- **Rahul Siyar** — smuggling & illegal toll boss in the galiyaan working under Kaala Heera. Introduced in Ch 2 (M07/M09), escapes once, defeated in existing `both` mission **M22 (`Canary Hideout`)** in Ch 4. Zero extra missions.
- **Roshan** (auto/jeep + fruit/health restore) & **Sachin** (bike + smoke/distraction): non-playable loyal friends. Early intro call/chai scene in Ch 1/2; scripted non-lethal road rescues in **M12** (Ch 3 ambush — Roshan alone) and **M26** (Ch 5 showdown — both together). Arrive by road outside camera view. Free-roam rescue (10 min cooldown) is optional / cut first if late.
- **Credits:** Developers stay Kanak, Roshan, Sheetal + **Special Thanks: Sachin** + "all characters are fictional".

### No-Caste-Markers Rename Table
| Old name | New name |
|---|---|
| Rohan "Rana" Verma | Rishi |
| Shankar "Koyla" Mahto | Kaala Heera |
| Vikram "Munshi" Dubey | Vikram "Munshi" |
| Naina Tirkey | Naina |
| Ramesh Seth | Ramesh Bhaiya |
| Guddu "Spark" Yadav | Guddu Spark |
| SP Arvind Rathore | SP Toofan |

Real OpenStreetMap street/shop/place names and real developer names in credits stay untouched.

---

## 3. Hero Marking for All 36 Missions (`rishi` / `kishu` / `both` / `any`)

**Distribution:** `rishi`: **10** | `kishu`: **10** | `both`: **12** | `any`: **4** (Total = **36**)

| ID | Ch | Title | Hero | Why / Notes |
|---|---|---|---|---|
| M01 | 1 | Hazaribagh Express 2172 | `rishi` | Introduces Rishi arriving at Bus Stand -> Jhanda Chowk |
| M02 | 1 | Gali Mechanic | `kishu` | **Kishu becomes playable** — galiyaan parts run for garage |
| M03 | 1 | Chai Pe Charcha | `both` | Meet Bhola Chacha + clear 3 collectors (intro call mentions Roshan & Sachin) |
| M04 | 1 | Jheel Kinare | `kishu` | Fast foot chase along Jheel promenade for garage chip |
| M05 | 1 | Pehla Dhamaka | `both` | **Needs both:** Rishi drives getaway while Kishu grabs Korrah AI ledger |
| M06 | 2 | Bara Bazar Blues | `rishi` | Back up Ramesh Bhaiya & stun 5 enforcers |
| M07 | 2 | Chabi Wala | `kishu` | Roof/gali stealth lift of Gali 150 e-bike (Rahul Siyar's toll crew spotted) |
| M08 | 2 | Neuro Mirch Masala | `kishu` | Disable Combine signal jammers for Naina |
| M09 | 2 | Canary Climb | `both` | **Rahul Siyar intro & first escape** at Canary Hill relay |
| M10 | 2 | Munshi Ka Hisaab | `kishu` | Hack encrypted bribe ledger at Korrah yard |
| M11 | 2 | Galiyaan Ka Badshah | `rishi` | Heavy hold at Jhanda Chowk |
| M12 | 3 | Daga At Matwari | `both` | **Scripted rescue #1:** Roshan arrives by road with fruit/auto in ambush |
| M13 | 3 | Bus Stand Blitz | `rishi` | High-speed vehicle intercept at Bus Stand |
| M14 | 3 | Khufiya Khabar | `kishu` | Quiet drop & intel pick-up |
| M15 | 3 | Damodar Dash | `rishi` | Precision driving run along Damodar route |
| M16 | 3 | Jheel Ka Raaz | `kishu` | Camera/drone scan around Jheel |
| M17 | 3 | Toota Bharosa | `both` | **Needs both:** one distracts Munshi's guard while the other extracts data |
| M18 | 4 | Khaki Raid | `kishu` | Slip past DRISHTI AI police grid |
| M19 | 4 | Naka Tod | `rishi` | Break roadblocks at SP Toofan's nakas |
| M20 | 4 | Police Line Leak | `kishu` | Stealth terminal hack inside Police Line |
| M21 | 4 | Raat Ka Safar | `any` | Night free-choice courier run |
| M22 | 4 | Canary Hideout | `both` | **Needs both — Beat Rahul Siyar!** Rishi holds road exit, Kishu flushes hideout |
| M23 | 4 | Five Star Storm | `both` | **Needs both:** twin evasion across 5-star DRISHTI heat |
| M24 | 5 | Ekta Ki Aawaz | `both` | Protect Naina's city-wide broadcast from two flanks |
| M25 | 5 | Combine Convoy | `rishi` | Ram/disable convoy escort vehicles |
| M26 | 5 | Jhanda Chowk Showdown | `both` | **Scripted rescue #2:** Roshan (auto+fruit) & Sachin (bike+smoke) arrive together |
| M27 | 5 | Canary Summit Finale | `both` | **Needs both:** final shutdown of Kaala Heera's relay |
| M28 | 5 | Naya Savera | `any` | Epilogue victory ride |
| M29 | 6 | Sindur Highway Express | `rishi` | Long highway sprint |
| M30 | 6 | Chharwa Dam Patrol | `kishu` | Dam perimeter sweep & hack |
| M31 | 6 | Katkamsandi Jungle Trail | `both` | Off-road partner trail run |
| M32 | 6 | Barkagaon Koyla Run | `rishi` | Heavy hauling intercept |
| M33 | 6 | Ichak & Padma Express | `any` | Open district express |
| M34 | 6 | Churchu & Daru Woods | `any` | Open district woods patrol |
| M35 | 6 | Mandu Frontier Lockdown | `both` | Two-point lockdown break |
| M36 | 6 | Jila Samrat Rally | `rishi` | Final district driving rally |

---

## 4. Art Direction — Day / Sunset / Rainy Night Theme (§7)

- **Day (06:00–17:00):** Strong warm sun, crisp shadows, turquoise/coral/yellow/pink/terracotta walls, busy street life, calm 2172 solar/cable/hologram layer.
- **Sunset (17:00–19:00):** Pink, orange, violet sky & purple shadows; warm glow fading in.
- **Rainy Night (19:00–06:00):** Deep blue-violet ambient (never pure black), wet reflective roads, glowing Devanagari magenta/cyan/amber neon signs, holographic fare displays.
- **Phase 1 shots verified:** `p1_jhanda_noon.png`, `p1_jhanda_sunset.png`, `p1_jhanda_rainy_night.png`.

---

## 5. Honest Schedule & Time Estimate vs 2 January Hard Stop

Today is **23 December** -> **10 days** remaining until the **2 January hard stop**.

| Phase | Target Date | Scope | Honest Estimate | Risk |
|---|---|---|---|---|
| Phase 0 | 23 Dec | Safety, baseline, plan | Done | None |
| Phase 1 | 25 Dec | 150 m Jhanda Chowk, Auto, Rishi, 2 NPC looks | Done (awaiting look sign-off; minor idle-arm polish deferred) | Low |
| **Owner Request (C)–(E)** | 24–25 Dec | Rename commit + Rishi/Kishu party, Tab switch, Partner AI, HUD, versioned saves, Rahul Siyar, Roshan & Sachin story rescues, credits | **~1.5–2 days** of C++/Blender/test work | Medium (tight before Phase 2) |
| Phase 2 | 28 Dec | Zone A complete (Bara Bazar, Bus Stand), remaining 4 vehicles, M01 playable end-to-end | **~2.5–3 days** | High (biggest asset workload) |
| Phase 3 | 30 Dec | Remaining NPC looks, Zone B landmarks | **~2 days** | Medium |
| Phase 4 | 1 Jan | Zone C + sky traffic + Niagara VFX | **~2 days** | High — likely candidate for cuts |
| Phase 5 | 2 Jan | Final audits, 60 fps @ 1080p High, packaged MSIX v2.0.0.0 | **~1 day** | Critical |

### Cut Order if Late (per §8)
1. Zone C variety
2. Sky traffic detail
3. Zone B detail
4. Extra `both` missions (keep at least 3)
5. Long-distance switching (keep instant close switching)
6. Free-roam Roshan/Sachin rescue (keep scripted M12 & M26 story rescues)

**Never cut:** second hero (Kishu), basic `[Tab]` switching, collision, Phase 1 vertical slice, or automated tests.
