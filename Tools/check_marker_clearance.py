"""
Checks every landmark, mission start point, and mission stage marker across ALL 36 missions
against all buildings in Content/Data/hazaribagh_osm.json (flags any < 5m or < 25m!).
"""
import json
import math

OSM_PATH = r"F:\Projects\HazaribaghGaliz\Content\Data\hazaribagh_osm.json"
MISSIONS_PATH = r"F:\Projects\HazaribaghGaliz\Docs\missions_v2_final.json"

osm = json.load(open(OSM_PATH, encoding="utf-8"))
ms = json.load(open(MISSIONS_PATH, encoding="utf-8"))
arr = ms if isinstance(ms, list) else ms.get("missions", [])
lm_map = {l["name"]: (float(l["x"]), float(l["y"])) for l in osm["landmarks"]}

points = []
for nm, (x, y) in lm_map.items():
    points.append(("LANDMARK", nm, x, y))
for m in arr:
    sl = m.get("start_landmark", "")
    if sl in lm_map:
        points.append(("START", f"{m['id']}:{sl}", lm_map[sl][0], lm_map[sl][1]))
    for idx, st in enumerate(m.get("stages", [])):
        l2 = st.get("landmark", "")
        if l2 in lm_map:
            points.append(("STAGE", f"{m['id']}[{idx}]:{l2}", lm_map[l2][0], lm_map[l2][1]))

# Dedupe by coordinates
unique = {}
for kind, label, x, y in points:
    key = (round(x), round(y))
    if key not in unique:
        unique[key] = (kind, label, x, y)

close5 = []
close25 = []
for (kind, label, tx, ty) in unique.values():
    min_d = 1e9
    for b in osm["buildings"]:
        pts = b.get("polygon") or []
        if not pts:
            continue
        xs = [p[0] for p in pts]
        ys = [p[1] for p in pts]
        dx = max(min(xs) - tx, 0.0, tx - max(xs))
        dy = max(min(ys) - ty, 0.0, ty - max(ys))
        d = math.hypot(dx, dy) / 100.0
        if d < min_d:
            min_d = d
    if min_d < 5.0:
        close5.append((round(min_d, 1), kind, label, round(tx), round(ty)))
    elif min_d < 25.0:
        close25.append((round(min_d, 1), kind, label, round(tx), round(ty)))

close5.sort()
close25.sort()
print(f"Unique landmarks/mission points checked: {len(unique)}")
print(f"OSM buildings <= 5m (or inside): {len(close5)}")
for r in close5:
    print("  <=5m:", r)
print(f"OSM buildings 5..25m: {len(close25)}")
for r in close25:
    print("  <25m:", r)
