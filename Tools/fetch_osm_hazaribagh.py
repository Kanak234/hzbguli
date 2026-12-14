#!/usr/bin/env python3
"""
Hazaribagh Galiz — OpenStreetMap Data Fetcher & City Graph Builder
Queries Overpass API for Hazaribagh city (Jharkhand, India), transforms coordinates
into Unreal Engine centimeters, builds a connected road graph, extracts buildings,
waterbodies (Hazaribagh Jheel), Canary Hill elevation, Bara Bazar galiyaan, and
generates a distant LiDAR point cloud skyline (.xyz).
"""

import json
import math
import os
import random
import urllib.parse
import urllib.request

ROOT_DIR = r"F:\Projects\HazaribaghGaliz"
DATA_DIR = os.path.join(ROOT_DIR, "Data")
RAW_V2_PATH = os.path.join(DATA_DIR, "hazaribagh_osm_raw_v2.json")
RAW_PATH = os.path.join(DATA_DIR, "hazaribagh_osm_raw.json")
OUT_PATH = os.path.join(DATA_DIR, "hazaribagh_osm.json")
LIDAR_PATH = os.path.join(DATA_DIR, "hazaribagh_skyline.xyz")

# Hazaribagh city core bounding box (covers Bus Stand, Jhanda Chowk, Bara Bazar,
# Hazaribagh Lake/Jheel, Canary Hill, Korrah, Matwari, PTC Police Line)
SOUTH, WEST, NORTH, EAST = 23.970, 85.335, 24.018, 85.392
ORIGIN_LAT = 23.9935
ORIGIN_LON = 85.3635

# Canary Hill peak approximate coordinates in local UE units (cm)
# Will be refined if OSM has Canary Hill peak node
METERS_PER_DEG_LAT = 110750.0
METERS_PER_DEG_LON = 111320.0 * math.cos(math.radians(ORIGIN_LAT))


def latlon_to_ue(lat: float, lon: float):
    """Convert WGS84 lat/lon to UE5 left-handed centimeters (X=East, Y=-North)."""
    x_m = (lon - ORIGIN_LON) * METERS_PER_DEG_LON
    y_m = -(lat - ORIGIN_LAT) * METERS_PER_DEG_LAT
    return round(x_m * 100.0, 1), round(y_m * 100.0, 1)


def fetch_overpass():
    os.makedirs(DATA_DIR, exist_ok=True)
    for cand in (RAW_V2_PATH, RAW_PATH):
        if os.path.exists(cand) and os.path.getsize(cand) > 50000:
            print(f"Using cached OSM raw file: {cand}")
            with open(cand, "r", encoding="utf-8") as f:
                return json.load(f)

    query = f"""[out:json][timeout:45];
(
  way["highway"]({SOUTH},{WEST},{NORTH},{EAST});
  way["building"]({SOUTH},{WEST},{NORTH},{EAST});
  way["natural"="water"]({SOUTH},{WEST},{NORTH},{EAST});
  way["leisure"]({SOUTH},{WEST},{NORTH},{EAST});
  way["amenity"]({SOUTH},{WEST},{NORTH},{EAST});
  way["landuse"]({SOUTH},{WEST},{NORTH},{EAST});
  node["name"]({SOUTH},{WEST},{NORTH},{EAST});
);
(._;>;);
out body;"""
    endpoints = [
        "https://overpass-api.de/api/interpreter",
        "https://maps.mail.ru/osm/tools/overpass/api/interpreter",
        "https://overpass.private.coffee/api/interpreter",
        "https://overpass.kumi.systems/api/interpreter",
    ]
    data = urllib.parse.urlencode({"data": query}).encode("utf-8")
    parsed = None
    last_err = None
    for url in endpoints:
        try:
            print(f"Querying Overpass API ({url}) for Hazaribagh city...")
            req = urllib.request.Request(url, data=data, headers={"User-Agent": "HazaribaghGaliz-OSMBuilder/1.0"})
            with urllib.request.urlopen(req, timeout=90) as resp:
                raw_bytes = resp.read()
            text = raw_bytes.decode("utf-8", errors="replace").strip()
            if not text.startswith("{"):
                raise ValueError(f"Non-JSON response: {text[:120]}")
            parsed = json.loads(text)
            break
        except Exception as exc:
            print(f"  Mirror failed ({exc}), trying next...")
            last_err = exc
    if parsed is None:
        raise RuntimeError(f"All Overpass mirrors failed: {last_err}")
    with open(RAW_PATH, "w", encoding="utf-8") as f:
        json.dump(parsed, f)
    print(f"Downloaded {len(parsed.get('elements', []))} OSM elements.")
    return parsed


def road_spec(highway_tag: str):
    """Return (road_class, width_cm, speed_kmh, lanes) for an OSM highway tag."""
    mapping = {
        "trunk": ("trunk", 1200.0, 65.0, 2),
        "primary": ("primary", 1050.0, 55.0, 2),
        "secondary": ("secondary", 900.0, 45.0, 2),
        "tertiary": ("tertiary", 780.0, 40.0, 2),
        "unclassified": ("local", 640.0, 35.0, 1),
        "residential": ("residential", 580.0, 30.0, 1),
        "service": ("gali", 420.0, 20.0, 1),
        "living_street": ("gali", 440.0, 20.0, 1),
        "pedestrian": ("gali", 400.0, 15.0, 1),
    }
    return mapping.get(highway_tag, None)


def canary_elevation_cm(x_cm: float, y_cm: float, canary_xy):
    """Flat voxel terrain elevation (0.0 cm everywhere; Canary Hill is a flat voxel park)."""
    return 0.0


def build_city_json(raw):
    elements = raw.get("elements", [])
    osm_nodes = {}
    ways = []
    poi_nodes = []

    for el in elements:
        t = el.get("type")
        if t == "node":
            osm_nodes[el["id"]] = (el["lat"], el["lon"], el.get("tags", {}))
            if "tags" in el and ("name" in el["tags"] or "natural" in el["tags"] or "place" in el["tags"]):
                poi_nodes.append(el)
        elif t == "way":
            ways.append(el)

    # Identify Canary Hill & Jheel reference centers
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
    parks = []
    pois = []
    landmarks = []

    def classify_osm_category(tags):
        b = tags.get("building", "")
        a = tags.get("amenity", "")
        s = tags.get("shop", "")
        rel = tags.get("religion", "")
        nm = tags.get("name", "").lower()
        if a == "place_of_worship" or b in ("temple", "church", "mosque") or rel:
            if rel == "christian" or "church" in nm: return "church"
            if rel == "muslim" or "masjid" in nm or "mosque" in nm: return "mosque"
            return "temple"
        if a in ("hospital", "clinic", "doctors", "dentist", "blood_bank") or b == "hospital" or "hospital" in nm:
            return "hospital"
        if a in ("university", "college") or b == "university" or "college" in nm:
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

    # Extract rich named/tagged OSM POIs (shops, hospitals, temples, schools, bus stands, parks)
    for el in elements:
        if el.get("type") != "node":
            continue
        tags = el.get("tags", {})
        if not any(k in tags for k in ("name", "shop", "amenity", "place", "leisure")):
            continue
        x, y = latlon_to_ue(el["lat"], el["lon"])
        if abs(x) < 230000 and abs(y) < 230000:
            pois.append({
                "id": el["id"],
                "name": tags.get("name", ""),
                "category": classify_osm_category(tags),
                "shop": tags.get("shop", ""),
                "amenity": tags.get("amenity", ""),
                "religion": tags.get("religion", ""),
                "x": x,
                "y": y
            })

    # Track road node usage to build connected graph
    road_node_degree = {}
    raw_road_ways = []

    for w in ways:
        tags = w.get("tags", {})
        nds = w.get("nodes", [])
        if len(nds) < 2:
            continue

        if "highway" in tags:
            spec = road_spec(tags["highway"])
            if spec:
                raw_road_ways.append((w, spec))
                for nid in nds:
                    if nid in osm_nodes:
                        road_node_degree[nid] = road_node_degree.get(nid, 0) + 1
        elif "building" in tags and len(nds) >= 3:
            pts = []
            for nid in nds:
                if nid in osm_nodes:
                    x, y = latlon_to_ue(osm_nodes[nid][0], osm_nodes[nid][1])
                    pts.append([x, y])
            if len(pts) >= 3:
                cx = sum(p[0] for p in pts) / len(pts)
                cy = sum(p[1] for p in pts) / len(pts)
                # Keep buildings within playable 4.4km x 4.4km box
                if abs(cx) < 230000 and abs(cy) < 230000:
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
                    z_base = 0.0
                    btype = "market" if (cat == "commercial" or (abs(cx + 35000) < 60000 and abs(cy) < 55000)) else "urban"
                    buildings.append({
                        "id": w["id"],
                        "name": tags.get("name", ""),
                        "type": btype,
                        "category": cat,
                        "levels": levels,
                        "height_cm": levels * 300.0,
                        "z_base_cm": z_base,
                        "polygon": pts[:-1] if pts[0] == pts[-1] else pts
                    })
        elif (tags.get("leisure") in ("park", "pitch", "playground", "stadium") or
              tags.get("landuse") in ("grass", "recreation_ground", "education")) and len(nds) >= 3:
            pts = []
            for nid in nds:
                if nid in osm_nodes:
                    x, y = latlon_to_ue(osm_nodes[nid][0], osm_nodes[nid][1])
                    pts.append([x, y])
            if len(pts) >= 3:
                parks.append({
                    "id": w["id"],
                    "name": tags.get("name", ""),
                    "kind": tags.get("leisure", tags.get("landuse", "park")),
                    "polygon": pts[:-1] if pts[0] == pts[-1] else pts
                })
        elif tags.get("natural") == "water" or tags.get("waterway") == "riverbank":
            pts = []
            for nid in nds:
                if nid in osm_nodes:
                    x, y = latlon_to_ue(osm_nodes[nid][0], osm_nodes[nid][1])
                    pts.append([x, y])
            if len(pts) >= 3:
                water_polys.append({
                    "id": w["id"],
                    "name": tags.get("name", "Hazaribagh Jheel"),
                    "polygon": pts[:-1] if pts[0] == pts[-1] else pts
                })

    # Build road graph nodes & edges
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
                "is_intersection": road_node_degree.get(nid, 0) > 1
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
            "points": poly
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
                "name": name
            })
            if not oneway:
                graph_edges.append({
                    "u": b,
                    "v": a,
                    "len": round(length, 1),
                    "width": width_cm,
                    "speed": speed_kmh,
                    "class": rclass,
                    "name": name
                })

    # Key named Hazaribagh landmarks (real geographic coords projected to UE)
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
    ]
    for title, lat, lon, kind, desc in named_landmarks:
        x, y = latlon_to_ue(lat, lon)
        z = canary_elevation_cm(x, y, canary_xy)
        landmarks.append({
            "name": title,
            "kind": kind,
            "description": desc,
            "x": x,
            "y": y,
            "z": z
        })

    # Ensure fallback Jheel water polygon if Overpass returned tiny/no water ways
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
            ]
        })

    city = {
        "meta": {
            "city": "Hazaribagh",
            "state": "Jharkhand",
            "country": "India",
            "attribution": "© OpenStreetMap contributors",
            "origin_lat": ORIGIN_LAT,
            "origin_lon": ORIGIN_LON,
            "canary_xy": list(canary_xy),
            "jheel_xy": list(jheel_xy),
            "road_count": len(roads),
            "building_count": len(buildings),
            "water_count": len(water_polys),
            "node_count": len(graph_nodes),
            "edge_count": len(graph_edges),
        },
        "landmarks": landmarks,
        "water": water_polys,
        "parks": parks,
        "pois": pois,
        "roads": roads,
        "buildings": buildings,
        "graph_nodes": list(graph_nodes.values()),
        "graph_edges": graph_edges,
    }

    with open(OUT_PATH, "w", encoding="utf-8") as f:
        json.dump(city, f)
    print(f"Saved normalized city JSON to {OUT_PATH}:")
    print(f"  Roads: {len(roads)} | Buildings: {len(buildings)} | Water: {len(water_polys)}")
    print(f"  Graph Nodes: {len(graph_nodes)} | Directed Edges: {len(graph_edges)}")
    return city


def generate_distant_lidar_skyline():
    """
    Generate a distant non-colliding LiDAR point cloud (.xyz: X Y Z R G B)
    forming the distant Hazaribagh plateau hills & silhouette ring (3.0 km - 4.8 km out)
    as a lightweight background skyline for UE's LidarPointCloud plugin.
    """
    rng = random.Random(42)
    lines = []
    # Ring of distant hills around Hazaribagh (meters, LidarPointCloud imports m -> cm)
    num_points = 18000
    for i in range(num_points):
        angle = (i / num_points) * math.tau + rng.uniform(-0.01, 0.01)
        radius_m = rng.uniform(2700.0, 4600.0)
        x_m = math.cos(angle) * radius_m
        y_m = math.sin(angle) * radius_m
        # Multi-harmonic ridge silhouette (40m to 240m tall hills)
        ridge = (
            90.0
            + 65.0 * math.sin(angle * 3.0 + 0.4)
            + 42.0 * math.cos(angle * 7.0 - 1.1)
            + 25.0 * math.sin(angle * 13.0)
        )
        t = (radius_m - 2700.0) / 1900.0
        z_m = max(5.0, ridge * math.sin(t * math.pi) + rng.uniform(-6.0, 6.0))
        # Atmospheric dusk-blue / warm sandstone / forest tint
        r = int(55 + 45 * (z_m / 220.0) + rng.randint(0, 18))
        g = int(75 + 40 * (z_m / 220.0) + rng.randint(0, 18))
        b = int(95 + 35 * (1.0 - t) + rng.randint(0, 20))
        lines.append(f"{x_m:.2f} {y_m:.2f} {z_m:.2f} {min(255,r)} {min(255,g)} {min(255,b)}\n")

    with open(LIDAR_PATH, "w", encoding="utf-8") as f:
        f.writelines(lines)
    print(f"Generated distant LiDAR skyline ({num_points} points) at {LIDAR_PATH}")


if __name__ == "__main__":
    raw_data = fetch_overpass()
    build_city_json(raw_data)
    generate_distant_lidar_skyline()
