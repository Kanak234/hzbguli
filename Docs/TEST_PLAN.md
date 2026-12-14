# Test Plan & Verification Log — Hazaribagh Galiz

## 1. Story Playtime Budget Verification (Target: 10–12 Hours)
Total Missions: **28** across **5 Chapters**.
Target total playtime: **690 minutes (11.5 hours)**.

| Mission ID | Chapter | Title | Est. Minutes | Status | Notes |
|---|---|---|---|---|---|
| M01 | Ch1 | Hazaribagh Express | 22 | Pending | Arrival at Bus Stand, auto drive to Jhanda Chowk |
| M02 | Ch1 | Gali Mechanic | 22 | Pending | Repair & test Bhaukal Auto in Bara Bazar |
| M03 | Ch1 | Chai Pe Charcha | 23 | Pending | Ollama NPC talk + market debt collection |
| M04 | Ch1 | Jheel Kinare | 24 | Pending | Lakeside courier intercept & chase |
| M05 | Ch1 | Pehla Dhamaka | 25 | Pending | Koyla Syndicate warehouse stun-raid + Wanted escape |
| M06 | Ch2 | Bara Bazar Blues | 23 | Pending | Defend shopkeepers in galiyaan |
| M07 | Ch2 | Chabi Wala | 24 | Pending | Bike heist through Boddom Bazar |
| M08 | Ch2 | Radio Mirch Masala | 23 | Pending | Escort Jheel FM van across Main Road |
| M09 | Ch2 | Canary Climb | 25 | Pending | Uphill chase to Canary Hill Watchtower |
| M10 | Ch2 | Munshi Ka Hisaab | 24 | Pending | Infiltrate Korrah yard & retrieve ledger |
| M11 | Ch2 | Galiyaan Ka Badshah | 26 | Pending | Turf defense against 3 rival squads |
| M12 | Ch3 | Daga At Matwari | 25 | Pending | Ambush survival & escape from Matwari |
| M13 | Ch3 | Bus Stand Blitz | 25 | Pending | Hijack Jheel Express Bus & evade blockade |
| M14 | Ch3 | Khufiya Khabar | 24 | Pending | Interrogate 3 informants (Ollama/fallback) |
| M15 | Ch3 | Damodar Dash | 26 | Pending | High-speed SUV pursuit across city ring |
| M16 | Ch3 | Jheel Ka Raaz | 25 | Pending | Recover sunken ledger crate at Jheel embankment |
| M17 | Ch3 | Toota Bharosa | 26 | Pending | Confront former mentor & escape 3-star heat |
| M18 | Ch4 | Khaki Raid | 25 | Pending | Evade 4-star police raid in Bara Bazar |
| M19 | Ch4 | Naka Tod | 26 | Pending | Smash through AI Director roadblocks |
| M20 | Ch4 | Police Line Leak | 25 | Pending | Sneak near PTC Police Line & steal evidence |
| M21 | Ch4 | Raat Ka Safar | 25 | Pending | Nighttime blackout escape around Jheel |
| M22 | Ch4 | Canary Hideout | 26 | Pending | Hold Canary Hill summit against Tactical Squad |
| M23 | Ch4 | Five Star Storm | 28 | Pending | Trigger & survive 5-star City Lockdown escape |
| M24 | Ch5 | Ekta Ki Aawaz | 24 | Pending | Rally Bara Bazar shopkeepers & contacts |
| M25 | Ch5 | Syndicate Convoy | 26 | Pending | Intercept Koyla Syndicate armored bus convoy |
| M26 | Ch5 | Jhanda Chowk Showdown | 26 | Pending | Multi-wave stun battle in city center |
| M27 | Ch5 | Canary Summit Finale | 28 | Pending | Final boss confrontation on Canary Hill |
| M28 | Ch5 | Naya Savera | 22 | Pending | Victory lap around Jheel & epilogue |
| **TOTAL** | **5 Ch** | **28 Missions** | **692 min (11.53 hrs)** | | |

## 2. Core System & Build Test Cases
- [ ] **BUILD-01**: `Development Editor` C++ compilation with 0 errors.
- [ ] **BUILD-02**: `Shipping` Win64 compilation & Packaging to `F:\Projects\HazaribaghGaliz\Build\Windows` with 0 errors.
- [ ] **CITY-01**: OSM Hazaribagh roads drivable, buildings solid with collision, Jheel/Canary Hill/Galiyaan landmarks present, LiDAR point cloud non-colliding background.
- [ ] **PLAYER-01**: Third-person walk, sprint, jump, melee, Bijli Stun Carbine fire, enter/exit vehicles.
- [ ] **VEH-01**: Chaos Vehicles driving & collision for Auto-Rickshaw, Bike, SUV/Police Car, and Bus.
- [ ] **AI-TRAFFIC-01**: Traffic AI follows OSM lanes, stops at intersections, honks and reacts to player.
- [ ] **AI-PED-01**: StateTree/Mass pedestrians roam, shopkeepers stay in galiyaan, flee on threat.
- [ ] **AI-WANTED-01**: Wanted Level 1 → 2 → 3 → 4 → 5 escalation (witness, LKP, roadblocks, tactical units) → hide/escape cooldown back to 0.
- [ ] **AI-OLLAMA-01**: Async Ollama Hinglish dialogue returns live reply when Ollama is running without freezing FPS.
- [ ] **AI-OLLAMA-02**: Ollama-off fallback returns contextual Hinglish lines cleanly when Ollama is stopped/unreachable.
- [ ] **STORY-01**: All 28 missions launch, progress through stages, handle fail/retry & checkpoints, and complete cleanly.
- [ ] **UI-01**: Splash, Main Menu, Pause, Settings, Save/Load, OSM Minimap, Wanted Stars, and bottom-right KP watermark verified.
- [ ] **PERF-01**: Stable 60 FPS @ 1080p High on RTX 5060 Ti 16 GB with Nanite, Lumen, World Partition, HLODs.
- [ ] **STORE-01**: MSIX package built cleanly and validated in `Store/`.
