# Product Requirements Document (PRD) — Hazaribagh Galiz

## 1. Overview
- **Title**: Hazaribagh Galiz
- **Genre**: Third-person open-world action-adventure
- **Platform**: Windows PC (64-bit, Unreal Engine 5.8) — Packaged Shipping & Microsoft Store MSIX
- **Hackathon / Team**: HACK CITY AI — Team **Wanted Level AI**
- **Author**: Kanak Prabhakar

## 2. Vision & Originality
*Hazaribagh Galiz* drops players into a faithful, stylized open-world recreation of **Hazaribagh city** (Jharkhand, India) built directly from OpenStreetMap (ODbL) road networks, building footprints, **Hazaribagh Lake (Jheel)**, **Canary Hill**, and the dense market lanes (**galiyaan**) around **Bara Bazar** and **Jhanda Chowk**.

All characters, factions, vehicle brands, radio stations, and storylines are 100% original and fictional. Inspired by the open-world crime-action genre solely in gameplay mechanics, the game uses zero third-party franchise names, assets, characters, UI layouts, or copyrighted material.

## 3. Core Pillars
1. **Authentic Hazaribagh Cityscape**: Real OSM road graph & buildings, hand-crafted landmark zones (Jheel, Canary Hill, Bara Bazar galiyaan), and a non-colliding LiDAR Point Cloud distant skyline.
2. **AI-Driven Living City (Hackathon Core)**:
   - **Traffic AI**: Lane-following on the OSM road graph, intersection signal/yield logic, horns, and reactive braking/evasion.
   - **Pedestrian AI**: StateTree & Mass AI crowd routines, market shopkeepers, and dynamic danger reactions.
   - **Wanted Level AI Director (1–5 Stars)**: Utility-based AI coordinator tracking witnesses, Last-Known Position (LKP), expanding search cones, dynamic OSM roadblocks, tactical escalation, and search-to-cooldown evasion.
   - **Async Hinglish LLM NPCs**: Local Ollama integration (`http://localhost:11434`) giving key NPCs unscripted Hinglish dialogue with instant fallback lines when Ollama is unavailable.
3. **Chaos Vehicles with Indian-Road Feel**: Auto-rickshaw, commuter bike, sedan/SUV (plus police cruiser), and city bus.
4. **10–12 Hour Original Storyline**: 5 Chapters, 28 Missions (~22–28 min each, totaling ~11.5 hours), mission markers, checkpoints, fail/retry, and chapter/mission replay.
5. **60 FPS Performance**: Target 60 FPS at 1080p High on RTX 5060 Ti 16 GB using Nanite, Lumen, World Partition, and HLODs.

## 4. Non-Functional Requirements
- All project files, caches (`DerivedDataCache`), temp files (`Temp`), builds (`Build`), and Store assets (`Store`) remain strictly inside `F:\Projects\HazaribaghGaliz`.
- Every build displays the KP orbit watermark (`logo-mark.svg`) in the HUD bottom-right and on the splash screen.
- Credits and splash include `© OpenStreetMap contributors` (ODbL).
- Moderate non-gory action (stun/rubber-pellet blaster & melee; zero gore).
