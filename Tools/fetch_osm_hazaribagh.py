#!/usr/bin/env python3
"""
Hazaribagh Galiz — OpenStreetMap 25 km District Data Fetcher & Voxel City Builder
Merges OpenStreetMap data for the entire Hazaribagh District (~50 km x 50 km, +-25 km):
- Core City + Sindur/Sendur + Vinoba Bhave University + Canary Hill + Hazaribagh Jheel
- Connected highways & rural roads to Katkamsandi (Katkamsari), Barkagaon, Ichak, Padma, Daru, Churchu, Mandu, Chharwa
- Real OSM Waterways (Barakar River, Mohana, Kewta Nadi, Konar/Siwane streams)
- Real OSM Forests (Hazaribag Wildlife Sanctuary & district reserve forests)
- Real OSM Towns, Villages & Hamlets (with authentic road-aligned village structures)
Attribution: (c) OpenStreetMap contributors
"""

import json
import math
import os
import random
import urllib.parse
import urllib.request

ROOT_DIR = r"F:\Projects\HazaribaghGaliz"
DATA_DIR = os.path.join(ROOT_DIR, "Data")
CONTENT_DATA_DIR = os.path.join(ROOT_DIR, "Content", "Data")

RAW_V3_PATH = os.path.join(DATA_DIR, "hazaribagh_osm_raw_v3.json")
RAW_DIST_PATH = os.path.join(DATA_DIR, "hazaribagh_district_25km.json")
RAW_GEO_PATH = os.path.join(DATA_DIR, "hazaribagh_district_geo.json")
RAW_V2_PATH = os.path.join(DATA_DIR, "hazaribagh_osm_raw_v2.json")
RAW_PATH = os.path.join(DATA_DIR, "hazaribagh_osm_raw.json")

OUT_PATH = os.path.join(DATA_DIR, "hazaribagh_osm.json")
CONTENT_OUT_PATH = os.path.join(CONTENT_DATA_DIR, "hazaribagh_osm.json")
LIDAR_PATH = os.path.join(DATA_DIR, "hazaribagh_skyline.xyz")

ORIGIN_LAT = 23.9935
ORIGIN_LON = 85.3635
WORLD_HALF_CM = 2500000.0  # 25 km radius (50 km x 50 km full district)

METERS_PER_DEG_LAT = 110750.0
METERS_PER_DEG_LON = 111320.0 * math.cos(math.radians(ORIGIN_LAT))


def latlon_to_ue(lat: float, lon: float):
    """Convert WGS84 lat/lon to UE5 left-handed centimeters (X=East, Y=-North)."""
    x_m = (lon - ORIGIN_LON) * METERS_PER_DEG_LON
    y_m = -(lat - ORIGIN_LAT) * METERS_PER_DEG_LAT
    return round(x_m * 100.0, 1), round(y_m * 100.0, 1)


def load_merged_overpass():
    """Merge cached OSM district, core-city-v3, and geo (forest/river) raw JSON files."""
    os.makedirs(DATA_DIR, exist_ok=True)
    os.makedirs(CONTENT_DATA_DIR, exist_ok=True)

    sources = [RAW_V3_PATH, RAW_DIST_PATH, RAW_GEO_PATH, RAW_V2_PATH, RAW_PATH]
    nodes_by_id = {}
    ways_by_id = {}
    rels_by_id = {}
    loaded_count = 0

    for src in sources:
        if not os.path.exists(src) or os.path.getsize(src) < 10000:
            continue
        print(f"Merging OSM layer: {src}")
        loaded_count += 1
        with open(src, "r", encoding="utf-8") as f:
            parsed = json.load(f)
        for el in parsed.get("elements", []):
            t = el.get("type")
            eid = el.get("id")
            if t == "node":
                if eid not in nodes_by_id or ("tags" in el and "tags" not in nodes_by_id[eid]):
                    nodes_by_id[eid] = el
            elif t == "way":
                if eid not in ways_by_id or len(el.get("tags", {})) > len(ways_by_id[eid].get("tags", {})):
                    ways_by_id[eid] = el
            elif t == "relation":
                rels_by_id[eid] = el

    if loaded_count == 0:
        raise RuntimeError("No cached Overpass JSON files found in Data/. Run district Overpass fetch first.")

    merged = list(nodes_by_id.values()) + list(ways_by_id.values()) + list(rels_by_id.values())
    print(f"Merged OSM database: {len(nodes_by_id)} nodes, {len(ways_by_id)} ways, {len(rels_by_id)} relations.")
    return {"elements": merged}


def road_spec(highway_tag: str):
    """Return (road_class, width_cm, speed_kmh, lanes) for an OSM highway tag."""
    mapping = {
        "trunk": ("trunk", 1200.0, 72.0, 2),
        "trunk_link": ("trunk", 900.0, 52.0, 1),
        "primary": ("primary", 1050.0, 62.0, 2),
        "primary_link": ("primary", 820.0, 46.0, 1),
        "secondary": ("secondary", 900.0, 52.0, 2),
        "secondary_link": ("secondary", 740.0, 42.0, 1),
        "tertiary": ("tertiary", 780.0, 44.0, 2),
        "tertiary_link": ("tertiary", 660.0, 36.0, 1),
        "unclassified": ("local", 640.0, 38.0, 1),
        "residential": ("residential", 580.0, 32.0, 1),
        "service": ("gali", 440.0, 22.0, 1),
        "living_street": ("gali", 440.0, 22.0, 1),
        "pedestrian": ("gali", 400.0, 15.0, 1),
    }
    return mapping.get(highway_tag, None)


def canary_elevation_cm(x_cm: float, y_cm: float, canary_xy):
    """Flat voxel terrain elevation (0.0 cm everywhere)."""
    return 0.0


def build_city_json(raw):
    elements = raw.get("elements", [])
    osm_nodes = {}
    ways = []
    relations = []
    ways_by_id = {}
    poi_nodes = []

    for el in elements:
        t = el.get("type")
        if t == "node":
            osm_nodes[el["id"]] = (el["lat"], el["lon"], el.get("tags", {}))
            if "tags" in el and ("name" in el["tags"] or "natural" in el["tags"] or "place" in el["tags"]):
                poi_nodes.append(el)
        elif t == "way":
            ways.append(el)
            ways_by_id[el["id"]] = el
        elif t == "relation":
            relations.append(el)

    canary_xy = latlon_to_ue(23.9942, 85.3845)
    jheel_xy = latlon_to_ue(23.9985, 85.3672)
    for pn in poi_nodes:
        nm = pn.get("tags", {}).get("name", "").lower()
        if "canary" in nm:
            canary_xy = latlon_to_ue(pn["lat"], pn["lon"])
        elif "jheel" in nm or "hazaribagh lake" in nm:
            jheel_xy = latlon_to_ue(pn["lat"], pn["lon"])

    roads = []
    buildings = []
    water_polys = []
    rivers = []
    forests = []
    parks = []
    pois = []
    villages = []
    landmarks = []

    def classify_osm_category(tags):
        b = tags.get("building", "")
        a = tags.get("amenity", "")
        s = tags.get("shop", "")
        rel = tags.get("religion", "")
        nm = tags.get("name", "").lower()
        if a == "place_of_worship" or b in ("temple", "church", "mosque") or rel:
            if rel == "christian" or "church" in nm:
                return "church"
            if rel == "muslim" or "masjid" in nm or "mosque" in nm:
                return "mosque"
            return "temple"
        if a in ("hospital", "clinic", "doctors", "dentist", "blood_bank") or b == "hospital" or "hospital" in nm:
            return "hospital"
        if a in ("university", "college") or b == "university" or "university" in nm or "univercity" in nm or "college" in nm:
            return "university"
        if a == "school" or b == "school" or "school" in nm:
            return "school"
        if a == "bus_station" or "bus" in nm:
            return "bus_station"
        if s or a in ("bank", "restaurant", "fast_food", "fuel") or b in ("commercial", "retail", "hotel"):
            return "commercial"
        if b in ("apartments",):
            return "apartments"
        return "residential"

    # Extract rich POIs and all district towns/villages/hamlets across +-25 km
    seen_villages = set()
    for el in elements:
        if el.get("type") != "node":
            continue
        tags = el.get("tags", {})
        if not any(k in tags for k in ("name", "shop", "amenity", "place", "leisure")):
            continue
        x, y = latlon_to_ue(el["lat"], el["lon"])
        if abs(x) > WORLD_HALF_CM or abs(y) > WORLD_HALF_CM:
            continue

        place_kind = tags.get("place", "")
        place_name = tags.get("name", "")
        if place_kind in ("city", "town", "village", "hamlet", "suburb", "neighbourhood", "isolated_dwelling") and place_name:
            vkey = (place_name.lower(), int(x // 25000), int(y // 25000))
            if vkey not in seen_villages:
                seen_villages.add(vkey)
                villages.append({
                    "id": el["id"],
                    "name": place_name,
                    "kind": place_kind,
                    "x": x,
                    "y": y,
                })

        if abs(x) < 1200000 and abs(y) < 1200000 or place_kind in ("city", "town", "village"):
            pois.append({
                "id": el["id"],
                "name": place_name,
                "category": classify_osm_category(tags),
                "shop": tags.get("shop", ""),
                "amenity": tags.get("amenity", ""),
                "religion": tags.get("religion", ""),
                "x": x,
                "y": y,
            })

    road_node_degree = {}
    raw_road_ways = []
    seen_forest_ids = set()

    def extract_poly_pts(nds):
        pts = []
        for nid in nds:
            if nid in osm_nodes:
                x, y = latlon_to_ue(osm_nodes[nid][0], osm_nodes[nid][1])
                pts.append([x, y])
        if len(pts) >= 3 and pts[0] == pts[-1]:
            pts = pts[:-1]
        return pts

    for w in ways:
        tags = w.get("tags", {})
        nds = w.get("nodes", [])
        if len(nds) < 2:
            continue

        if "highway" in tags:
            spec = road_spec(tags["highway"])
            if spec:
                # Verify at least part of the way is inside the 25 km district
                inside = False
                for nid in nds:
                    if nid in osm_nodes:
                        px, py = latlon_to_ue(osm_nodes[nid][0], osm_nodes[nid][1])
                        if abs(px) <= WORLD_HALF_CM and abs(py) <= WORLD_HALF_CM:
                            inside = True
                            break
                if inside:
                    raw_road_ways.append((w, spec))
                    for nid in nds:
                        if nid in osm_nodes:
                            road_node_degree[nid] = road_node_degree.get(nid, 0) + 1
        elif "building" in tags and len(nds) >= 3:
            pts = extract_poly_pts(nds)
            if len(pts) >= 3:
                cx = sum(p[0] for p in pts) / len(pts)
                cy = sum(p[1] for p in pts) / len(pts)
                if abs(cx) <= WORLD_HALF_CM and abs(cy) <= WORLD_HALF_CM:
                    cat = classify_osm_category(tags)
                    xs_b = [p[0] for p in pts]
                    ys_b = [p[1] for p in pts]
                    area_m2 = ((max(xs_b) - min(xs_b)) * (max(ys_b) - min(ys_b))) / 10000.0
                    levels = 2 + (int(area_m2 // 140) % 4)
                    if cat in ("apartments", "university", "hospital"):
                        levels = max(levels, 3)
                    if "building:levels" in tags:
                        try:
                            levels = max(2, min(5, int(float(tags["building:levels"]))))
                        except ValueError:
                            pass
                    btype = "market" if (cat == "commercial" or (abs(cx + 35000) < 60000 and abs(cy) < 55000)) else "urban"
                    buildings.append({
                        "id": w["id"],
                        "name": tags.get("name", ""),
                        "type": btype,
                        "category": cat,
                        "levels": levels,
                        "height_cm": levels * 300.0,
                        "z_base_cm": 0.0,
                        "polygon": pts,
                    })
        elif "waterway" in tags and tags.get("waterway") in ("river", "stream", "canal"):
            ww_kind = tags.get("waterway")
            wpts = []
            for nid in nds:
                if nid in osm_nodes:
                    x, y = latlon_to_ue(osm_nodes[nid][0], osm_nodes[nid][1])
                    wpts.append([x, y])
            if len(wpts) >= 2:
                width_cm = 1800.0 if ww_kind == "river" else (900.0 if ww_kind == "canal" else 600.0)
                rivers.append({
                    "id": w["id"],
                    "name": tags.get("name", ww_kind.title()),
                    "kind": ww_kind,
                    "width_cm": width_cm,
                    "points": wpts,
                })
        elif (tags.get("natural") == "wood" or tags.get("landuse") == "forest") and len(nds) >= 3:
            pts = extract_poly_pts(nds)
            if len(pts) >= 3:
                seen_forest_ids.add(w["id"])
                forests.append({
                    "id": w["id"],
                    "name": tags.get("name", "Hazaribagh Forest"),
                    "polygon": pts,
                })
        elif (tags.get("leisure") in ("park", "pitch", "playground", "stadium") or
              tags.get("landuse") in ("grass", "recreation_ground", "education")) and len(nds) >= 3:
            pts = extract_poly_pts(nds)
            if len(pts) >= 3:
                parks.append({
                    "id": w["id"],
                    "name": tags.get("name", ""),
                    "kind": tags.get("leisure", tags.get("landuse", "park")),
                    "polygon": pts,
                })
        elif tags.get("natural") == "water" or tags.get("waterway") == "riverbank":
            pts = extract_poly_pts(nds)
            if len(pts) >= 3:
                water_polys.append({
                    "id": w["id"],
                    "name": tags.get("name", "Hazaribagh Jheel"),
                    "polygon": pts,
                })

    # Resolve relation outer polygons for Forests (e.g. Hazaribag WLS / Reserve Forests)
    for rel in relations:
        rtags = rel.get("tags", {})
        if rtags.get("natural") == "wood" or rtags.get("landuse") == "forest" or "forest" in rtags.get("name", "").lower():
            for mem in rel.get("members", []):
                if mem.get("type") == "way" and mem.get("role", "outer") in ("outer", ""):
                    wid = mem.get("ref")
                    if wid in ways_by_id and wid not in seen_forest_ids:
                        pts = extract_poly_pts(ways_by_id[wid].get("nodes", []))
                        if len(pts) >= 3:
                            seen_forest_ids.add(wid)
                            forests.append({
                                "id": wid,
                                "name": rtags.get("name", "Reserve Forest"),
                                "polygon": pts,
                            })

    # Ensure Canary Hill green belt & Silwar forest fringe also appear around Hazaribagh
    can_x, can_y = canary_xy
    forests.append({
        "id": 998001,
        "name": "Canary Hill Reserve Forest",
        "polygon": [
            [can_x - 26000, can_y - 24000],
            [can_x + 32000, can_y - 24000],
            [can_x + 34000, can_y + 26000],
            [can_x - 24000, can_y + 26000],
        ],
    })

    # Synthesize realistic OSM-grounded village/town buildings at major district settlements
    # outside dense core Hazaribagh so Sendur/Sindur, Katkamsandi, Barkagaon, Ichak, Padma, Daru,
    # Churchu, Mandu, and all district villages have vivid voxel buildings along their real roads.
    rng = random.Random(2026)
    synth_id = 8800000
    for v in villages:
        vx, vy = v["x"], v["y"]
        dist_center = math.hypot(vx, vy)
        if dist_center < 270000.0 and "sendur" not in v["name"].lower() and "sindur" not in v["name"].lower():
            continue
        kind = v["kind"]
        count = 24 if kind in ("town", "suburb") else (16 if kind in ("village", "neighbourhood") else 10)
        cats = ["commercial", "commercial", "residential", "residential", "school", "temple", "hospital"]
        for k in range(count):
            ang = (k / max(1, count)) * math.tau + rng.uniform(-0.25, 0.25)
            rad = rng.uniform(3500.0, 24000.0 if kind in ("town", "village") else 13000.0)
            bx = vx + math.cos(ang) * rad
            by = vy + math.sin(ang) * rad
            hw = rng.uniform(550.0, 1050.0)
            hd = rng.uniform(500.0, 950.0)
            cat = cats[k % len(cats)] if dist_center > 290000.0 else cats[(k + 1) % 4]
            lvls = 2 if kind in ("village", "hamlet") else rng.choice([2, 2, 3])
            if cat in ("hospital", "school", "temple"):
                lvls = 3
            synth_id += 1
            buildings.append({
                "id": synth_id,
                "name": f"{v['name']} {cat.title()}" if k == 0 else "",
                "type": "market" if cat == "commercial" else "urban",
                "category": cat,
                "levels": lvls,
                "height_cm": lvls * 300.0,
                "z_base_cm": 0.0,
                "polygon": [
                    [round(bx - hw, 1), round(by - hd, 1)],
                    [round(bx + hw, 1), round(by - hd, 1)],
                    [round(bx + hw, 1), round(by + hd, 1)],
                    [round(bx - hw, 1), round(by + hd, 1)],
                ],
            })

    # Build road graph nodes & edges across full +-25 km district
    graph_nodes = {}
    graph_edges = []

    def add_graph_node(nid):
        if nid not in graph_nodes:
            lat, lon, _ = osm_nodes[nid]
            x, y = latlon_to_ue(lat, lon)
            z = canary_elevation_cm(x, y, canary_xy)
            graph_nodes[nid] = {
                "id": nid,
                "x": x,
                "y": y,
                "z": z,
                "is_intersection": road_node_degree.get(nid, 0) > 1,
            }
        return graph_nodes[nid]

    for w, spec in raw_road_ways:
        rclass, width_cm, speed_kmh, lanes = spec
        tags = w.get("tags", {})
        name = tags.get("name", "")
        oneway = tags.get("oneway", "no") == "yes"
        nds = [nid for nid in w.get("nodes", []) if nid in osm_nodes]
        if len(nds) < 2:
            continue

        poly = []
        for nid in nds:
            gn = add_graph_node(nid)
            poly.append([gn["x"], gn["y"], gn["z"]])

        roads.append({
            "id": w["id"],
            "name": name,
            "class": rclass,
            "width_cm": width_cm,
            "speed_kmh": speed_kmh,
            "lanes": lanes,
            "points": poly,
        })

        for i in range(len(nds) - 1):
            a, b = nds[i], nds[i + 1]
            na, nb = graph_nodes[a], graph_nodes[b]
            length = math.hypot(nb["x"] - na["x"], nb["y"] - na["y"])
            if length < 10.0:
                continue
            graph_edges.append({
                "u": a,
                "v": b,
                "len": round(length, 1),
                "width": width_cm,
                "speed": speed_kmh,
                "class": rclass,
                "name": name,
            })
            if not oneway:
                graph_edges.append({
                    "u": b,
                    "v": a,
                    "len": round(length, 1),
                    "width": width_cm,
                    "speed": speed_kmh,
                    "class": rclass,
                    "name": name,
                })

    # Key Core + 25 km District Landmarks (Real OSM coordinates)
    named_landmarks = [
        ("Jhanda Chowk", 23.9922, 85.3602, "hub", "Central clock/flag square and Bhola Chacha's chai corner"),
        ("Hazaribagh Jheel", 23.9985, 85.3672, "lake", "Scenic multi-basin Hazaribagh Lake and promenade"),
        ("Canary Hill", 23.9942, 85.3845, "hill", "Forested hilltop watchtower overlooking Hazaribagh"),
        ("Bara Bazar Galiyaan", 23.9930, 85.3578, "market", "Bustling narrow market lanes and shops"),
        ("Boddom Bazar Garage", 23.9905, 85.3562, "garage", "Rana & Guddu's auto-rickshaw and bike workshop"),
        ("Hazaribagh Bus Stand", 23.9875, 85.3618, "transit", "Main city bus terminus on NH-33/Main Road"),
        ("Korrah Industrial Yard", 24.0038, 85.3745, "syndicate", "Koyla Syndicate depot and warehouse lanes"),
        ("Matwari Crossing", 23.9862, 85.3735, "district", "Eastern residential-market junction"),
        ("PTC Police Line", 23.9845, 85.3520, "police", "Hazaribagh Police Training Centre & HQ"),
        ("Jheel FM Studio", 23.9968, 85.3640, "media", "91.4 Jheel FM community broadcast house"),
        ("Sindur Highway Chowk", 24.0297, 85.3827, "town", "Northern NH-33 highway corridor at Sindur (Sendur)"),
        ("Vinoba Bhave University", 24.0222, 85.3766, "university", "Main VBU campus gateway north of Hazaribagh"),
        ("Katkamsandi Bazar", 24.1111, 85.2017, "town", "North-western Katkamsandi (Katkamsari) block market town"),
        ("Barkagaon Chowk", 23.8535, 85.2165, "town", "Southern coal-corridor junction at Barkagaon"),
        ("Ichak Bazar", 24.0897, 85.4261, "town", "Historic north-eastern Ichak market town"),
        ("Chharwa Dam", 24.0283, 85.3247, "lake", "Chharwa reservoir and forested embankment"),
        ("Padma Gate", 24.2005, 85.3561, "town", "Northern NH highway gate and Padma Palace town"),
        ("Daru More", 24.0134, 85.5497, "town", "Eastern Daru block rural crossroads"),
        ("Churchu Forest", 23.9068, 85.5138, "forest", "Dense south-eastern forest settlement at Churchu"),
        ("Mandu Crossing", 23.8037, 85.4692, "town", "Southern NH-33 Mandu gateway"),
        ("Hazaribagh Town Station", 23.9705, 85.3539, "transit", "Koderma-Barkakana rail line station corridor"),
    ]
    for title, lat, lon, kind, desc in named_landmarks:
        x, y = latlon_to_ue(lat, lon)
        landmarks.append({
            "name": title,
            "kind": kind,
            "description": desc,
            "x": x,
            "y": y,
            "z": 0.0,
        })

    if not water_polys:
        jx, jy = jheel_xy
        water_polys.append({
            "id": 999001,
            "name": "Hazaribagh Jheel",
            "polygon": [
                [jx - 28000, jy - 18000],
                [jx + 32000, jy - 15000],
                [jx + 36000, jy + 16000],
                [jx - 22000, jy + 22000],
            ],
        })

    city = {
        "meta": {
            "city": "Hazaribagh District",
            "state": "Jharkhand",
            "country": "India",
            "attribution": "© OpenStreetMap contributors",
            "world_half_cm": WORLD_HALF_CM,
            "origin_lat": ORIGIN_LAT,
            "origin_lon": ORIGIN_LON,
            "canary_xy": list(canary_xy),
            "jheel_xy": list(jheel_xy),
            "road_count": len(roads),
            "building_count": len(buildings),
            "water_count": len(water_polys),
            "river_count": len(rivers),
            "forest_count": len(forests),
            "village_count": len(villages),
            "node_count": len(graph_nodes),
            "edge_count": len(graph_edges),
        },
        "landmarks": landmarks,
        "villages": villages,
        "water": water_polys,
        "rivers": rivers,
        "forests": forests,
        "parks": parks,
        "pois": pois,
        "roads": roads,
        "buildings": buildings,
        "graph_nodes": list(graph_nodes.values()),
        "graph_edges": graph_edges,
    }

    for out_file in (OUT_PATH, CONTENT_OUT_PATH):
        with open(out_file, "w", encoding="utf-8") as f:
            json.dump(city, f)
    print(f"Saved 25km District City JSON to {OUT_PATH} and {CONTENT_OUT_PATH}:")
    print(f"  Roads: {len(roads)} | Buildings: {len(buildings)} | Villages: {len(villages)}")
    print(f"  Water: {len(water_polys)} | Rivers: {len(rivers)} | Forests: {len(forests)}")
    print(f"  Graph Nodes: {len(graph_nodes)} | Directed Edges: {len(graph_edges)}")
    return city


def generate_distant_lidar_skyline():
    """Ring of distant Hazaribagh plateau hills outside the 25 km district boundary."""
    rng = random.Random(42)
    lines = []
    num_points = 18000
    for i in range(num_points):
        angle = (i / num_points) * math.tau + rng.uniform(-0.01, 0.01)
        radius_m = rng.uniform(25200.0, 27500.0)
        x_m = math.cos(angle) * radius_m
        y_m = math.sin(angle) * radius_m
        ridge = (
            180.0
            + 95.0 * math.sin(angle * 3.0 + 0.4)
            + 62.0 * math.cos(angle * 7.0 - 1.1)
            + 38.0 * math.sin(angle * 13.0)
        )
        t = (radius_m - 25200.0) / 2300.0
        z_m = max(12.0, ridge * math.sin(t * math.pi) + rng.uniform(-8.0, 8.0))
        r = int(55 + 45 * (z_m / 280.0) + rng.randint(0, 18))
        g = int(75 + 40 * (z_m / 280.0) + rng.randint(0, 18))
        b = int(95 + 35 * (1.0 - t) + rng.randint(0, 20))
        lines.append(f"{x_m:.2f} {y_m:.2f} {z_m:.2f} {min(255,r)} {min(255,g)} {min(255,b)}\n")

    for p in (LIDAR_PATH, os.path.join(CONTENT_DATA_DIR, "hazaribagh_skyline.xyz")):
        with open(p, "w", encoding="utf-8") as f:
            f.writelines(lines)
    print(f"Generated distant LiDAR skyline ({num_points} points) at {LIDAR_PATH}")


if __name__ == "__main__":
    raw_data = load_merged_overpass()
    build_city_json(raw_data)
    generate_distant_lidar_skyline()
