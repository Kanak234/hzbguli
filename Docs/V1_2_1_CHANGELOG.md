# Hazaribagh Galiz v1.2.1.0

Status when written: code reviewed, NOT yet compiled or play-tested. See the build log for results.

| # | Problem | Cause | Fix |
|---|---|---|---|
| 1 | Some AI cars still circle | The aim point 12 m ahead folded back onto the car at dead ends and hairpins | Rail follower: car sits on the lane line, heading from rear/front axle points (`HGTrafficSubsystem`) |
| 2 | The old test reported "0 spins" | It only counted a >20 degree jump in one frame | Counts a full turn inside a 12 m circle |
| 3 | M01 marker about 49 m from the auto | Objective stayed on the landmark | Objective follows the mission vehicle, all 8 stages (`HGStorySubsystem`) |
| 4 | Fast travel lands between buildings, city half loaded | Landmark used as-is; lagging camera pulled streaming away | Lands beside the nearest road; camera lag capped; short fade |
| 5 | Shadow sides pure black | Sky fill was cut in v1.2.0 | Two shadowless fill lights, stronger sky light |
| 6 | Roof or neon sign fills the screen | Camera pivot inside the cabin; signs did not block the camera | Pivot above the roof; signs block the camera only |
| 7 | 1 m thick lamp pillars | Full voxel cells | 25 cm poles, flat heads |
| 8 | Reverse at 48-89 km/h | No limit | About 25 km/h |
| 9 | F8 panel runs off screen | No scrolling | Scroll box |

## Simulation evidence for #1
`Tools/sim/traffic_spin_sim.cpp`, a port of both followers on the real road graph, 400 cars x 10 minutes:
old logic 400/400 cars circled at some point, new logic 0/400. It has no other cars, walls or physics,
so the in-game test `HazaribaghGaliz.Traffic.TenMinute30CarFollower` must confirm it.

## Added after the second playtest
| # | Problem | Fix |
|---|---|---|
| 10 | Traffic stands still in the street | New rules: follow, one side yields, drive around parked cars. Simulation, 35 cars x 10 min at 4 places: moving 30% of the time before, ~100% after; longest wait 600 s before, 4 s after (`Tools/sim/traffic_jam_sim.cpp`) |
| 11 | Dusk and night too dark, wanted a GTA-like mood | Pink/orange sunset haze, slightly brighter night |
| 12 | Wanted flying cars | 28 scenery cars on sky lanes at 42-76 m. The player cannot fly one yet |

## People and traffic (last fix of 1.2.1)
- AI traffic no longer knocks people down: they hop aside. Only the player's own driving can.
- Street walkers stay on their footpath instead of crossing at random.
- Knocked-down people lie on the ground instead of floating.
- Accidents caused by AI vehicles no longer give the player witnesses or stars.
- Main menu and credits list the developers: Kanak Prabhakar, Roshan, Sheetal (BCA Students, AISECT University).
