# Asset Licenses & Attribution — Hazaribagh Galiz

All assets used in *Hazaribagh Galiz* are either newly created original works, Unreal Engine 5.8 built-in engine content, or OpenStreetMap open geodata under ODbL. Zero third-party copyrighted game assets, logos, characters, or audio are used.

| Asset / Data | Source | License | Usage | Attribution Required |
|---|---|---|---|---|
| Hazaribagh City Road Network, Buildings, Water & Landmarks (`Data/hazaribagh_osm.json`) | OpenStreetMap via Overpass API | Open Database License (ODbL 1.0) | City geometry, AI traffic graph, pedestrian zones, minimap | Yes — `"© OpenStreetMap contributors"` (shown on Splash Screen & Credits) |
| KP Orbit Watermark (`Data/logo-mark.svg`, `T_KP_LogoMark`) | Original asset by Kanak Prabhakar | Project Original (All Rights Reserved to Author) | Splash screen & HUD bottom-right watermark | Author watermark |
| City Meshes, Landmarks (Jheel, Canary Hill, Bara Bazar Galiyaan), Distant LiDAR Point Cloud | Generated procedurally via `Tools/build_ue_city.py` & UE Editor | Original / CC0 equivalent | Environment & background skyline | None |
| Vehicles (Bhaukal Auto, Gali 150 Bike, Damodar SUV, Jharkhand Police Cruiser, Jheel Express Bus) | Generated procedurally in UE 5.8 (`SkeletalMesh` + `PhysicsAsset`) | Original | Chaos Vehicles gameplay | None |
| Character & NPC Models | Articulated UE5 procedural/Engine-primitive rigs + original materials | Original / Epic UE EULA (Engine Content) | Player, Police, Gang & Pedestrians | Epic UE EULA |
| Audio (SFX, Horns, Sirens, 3 Original Radio Station Loops) | Procedurally synthesized via `Tools/generate_audio.py` | Original (CC0) | Sound effects & in-vehicle radio | None |
| Fonts | Unreal Engine Roboto default font | Apache 2.0 (via UE 5.8 Engine Content) | UI & HUD typography | Included in UE |
