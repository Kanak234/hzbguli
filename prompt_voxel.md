# Hazaribagh Galiz — VOXEL ART-STYLE CONVERSION

Current state (verified by screenshot Docs/screenshots/shipping_visual_test.png): the game runs, AI systems work, but visuals are grey-box placeholders (capsule player, flat boxes, floating/flipped vehicles). Convert the WHOLE game to a Minecraft-like **voxel** art style. Keep every working gameplay/AI system; only the world, characters, vehicles and lighting look change.

## Hard rules
- All work stays in `F:\Projects\HazaribaghGaliz` (same project, same DDC/Temp/Build paths).
- Original voxel art only — no Minecraft textures, block names, logos, UI or sounds. "Minecraft-like" means blocky style only.
- Keep: OSM road graph, Traffic AI, Pedestrian AI, Wanted Level AI Director, Ollama NPC dialogue, day/night + weather, free-roam jobs, F8 demo panel, minimap, story data (STORY.md, missions.json), KP watermark.
- Heavy inline comments (why / what / where it flows next) on all new code.

## 1. World = flat voxel city
- **Ground is completely flat** (no Canary Hill height, no slopes). One block = 1 m (100 UU).
- Generate the city from `Data/hazaribagh_osm.json` as voxel blocks using **Hierarchical Instanced Static Mesh** components (one HISM per block type), built at runtime by the city loader so it never depends on saved level actors.
- Block types (own simple 16×16 pixel textures, nearest-neighbour filtering, no mip blur): grass, dirt, asphalt, road-marking white/yellow, footpath stone, brick, plaster (5–6 colours: cream, pink, light-blue, mint, yellow, white), concrete, glass/window, wooden door, shop shutter (metal), roof slab, water, tree log, leaves.
- **Roads**: asphalt blocks along OSM ways with width by road type, lane markings, footpaths on both sides.
- **Buildings**: from OSM footprints, rasterised to the block grid; height 2–5 floors (3 blocks per floor, use OSM `building:levels` if present, else random by area). Each building gets: wall colour, window blocks every 2 blocks per floor, door + shop shutter at ground floor on road-facing side, flat roof with parapet and water tank. Fill empty city plots (no OSM building) with procedurally generated voxel houses/shops so the city is DENSE, like real Hazaribagh galiyaan — target 3,000+ buildings.
- **Landmarks**: Hazaribagh Jheel as a water-block lake with a stone promenade; Jhanda Chowk as a block plaza with a flag pole; Canary Hill becomes a flat voxel park with trees and a watchtower; Bara Bazar with stalls, awnings and carts.
- Voxel trees, streetlights, electric poles, signboards in Hindi/English (original text), chai stalls.

## 2. Voxel characters & vehicles
- Player and all NPCs: blocky humanoid (head, torso, arms, legs as cubes) with simple swing animation for walk/run; varied clothing colours (kurta, shirt, saree, school uniform, police khaki).
- Vehicles rebuilt as voxel meshes (auto-rickshaw yellow-green, bike, SUV, police car, bus). FIX the current bug where vehicles float/flip: correct wheel setup and centre of mass, spawn vehicles snapped onto road lanes with a ground line-trace, upright.

## 3. Look & lighting
- Bright, clean voxel look: Lumen on, soft sun shadows, blue sky with blocky clouds, ambient occlusion, slight bloom; fixed auto-exposure (EV100 8–12) so it never goes white.
- Night: streetlights and window lights turn on (emissive blocks).
- Performance: 60 FPS at 1080p on RTX 5060 Ti (HISM, culling, LOD/merge far chunks into chunked meshes, 16×16 block chunks streamed around the player).

## 4. Verify (no PASS without proof)
1. Rebuild Development Editor + Shipping.
2. Launch Shipping and capture 4 screenshots to `Docs/screenshots/voxel_*.png`: street level at Jhanda Chowk, Bara Bazar market, Jheel at sunset, high aerial view of the whole city.
3. Test FAILS if: average brightness > 0.9, any vehicle is not upright on the road, fewer than 1,000 buildings are visible in the aerial shot, or the player is a capsule/cylinder.
4. Update `Docs/DECISIONS.md` (voxel art decision), `Docs/TEST_PLAN.md`, `Docs/BUILD_REPORT.md` honestly — say clearly what was and was not verified.
5. Repackage the MSIX in `Store/`.
