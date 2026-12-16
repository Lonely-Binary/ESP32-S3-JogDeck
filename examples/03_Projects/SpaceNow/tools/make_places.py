# Make Places.h for SpaceNow: what is under the station (a country, an ocean or a
# sea) on a 1-degree grid, and the land dots of the world map.
#
# Data: Natural Earth (public domain), from
#   https://github.com/nvkelso/natural-earth-vector/tree/master/geojson
#   ne_50m_admin_0_countries.geojson, ne_50m_geography_marine_polys.geojson, ne_50m_land.geojson
#
# Usage (needs `pip install pillow`):
#   python3 make_places.py <folder with the three .geojson files> > ../Places.h
import json, os, sys, unicodedata
from PIL import Image, ImageDraw

src = sys.argv[1]
S = 4                      # raster: S pixels per degree
W, H = 360 * S, 180 * S

# Shorter names, so "ISS OVER <name>" fits the screen (16 letters at most)
SHORT = {
    "United States of America": "USA", "United Kingdom": "UK", "United Arab Emirates": "UAE",
    "Dem. Rep. Congo": "DR CONGO", "Central African Rep.": "CENTRAL AFRICA", "Bosnia and Herz.": "BOSNIA",
    "Papua New Guinea": "PAPUA NEW GUINEA", "Dominican Rep.": "DOMINICAN REP", "Trinidad and Tobago": "TRINIDAD",
    "North Macedonia": "N MACEDONIA", "Fr. S. Antarctic Lands": "KERGUELEN", "S. Geo. and the Is.": "SOUTH GEORGIA",
    "Heard I. and McDonald Is.": "HEARD ISLAND", "Antigua and Barb.": "ANTIGUA", "St. Kitts and Nevis": "ST KITTS",
    "St. Vin. and Gren.": "ST VINCENT", "São Tomé and Principe": "SAO TOME", "Turks and Caicos Is.": "TURKS AND CAICOS",
    "Wallis and Futuna Is.": "WALLIS AND FUTUNA", "St. Pierre and Miquelon": "ST PIERRE",
    "Br. Indian Ocean Ter.": "CHAGOS", "Indian Ocean Ter.": "CHRISTMAS ISLAND", "Ashmore and Cartier Is.": "ASHMORE",
    "N. Mariana Is.": "MARIANA ISLANDS", "British Virgin Is.": "VIRGIN ISLANDS", "U.S. Virgin Is.": "VIRGIN ISLANDS",
    "Siachen Glacier": "KASHMIR", "Côte d'Ivoire": "IVORY COAST", "Eq. Guinea": "EQ GUINEA", "S. Sudan": "SOUTH SUDAN",
    "Solomon Is.": "SOLOMON ISLANDS", "Marshall Is.": "MARSHALL ISLANDS", "Falkland Is.": "FALKLANDS",
    "Faeroe Is.": "FAROE ISLANDS", "Cayman Is.": "CAYMAN ISLANDS", "Cook Is.": "COOK ISLANDS", "Fr. Polynesia": "POLYNESIA",
    "W. Sahara": "WESTERN SAHARA", "N. Cyprus": "CYPRUS", "Pitcairn Is.": "PITCAIRN", "Åland": "ALAND",
    "Curaçao": "CURACAO", "St-Barthélemy": "ST BARTHELEMY", "St-Martin": "ST MARTIN", "Sint Maarten": "ST MARTIN",
    "Czechia": "CZECHIA", "eSwatini": "ESWATINI", "Micronesia": "MICRONESIA", "Vatican": "VATICAN",
    "Antarctica": "ANTARCTICA",
}
SEA_SHORT = {
    "North Pacific Ocean": "NORTH PACIFIC", "South Pacific Ocean": "SOUTH PACIFIC", "North Atlantic Ocean": "NORTH ATLANTIC",
    "South Atlantic Ocean": "SOUTH ATLANTIC", "INDIAN OCEAN": "INDIAN OCEAN", "SOUTHERN OCEAN": "SOUTHERN OCEAN",
    "Arctic Ocean": "ARCTIC OCEAN", "Bahía de Campeche": "GULF OF MEXICO", "Golfo de California": "GULF OF CALIFORNIA",
    "Gulf of Saint Lawrence": "ST LAWRENCE GULF", "Great Australian Bight": "AUSTRALIAN BIGHT",
    "Mozambique Channel": "MOZAMBIQUE CHAN", "The North Western Passages": "ARCTIC CANADA",
    "Viscount Melville Sound": "ARCTIC CANADA", "Bellingshausen Sea": "BELLINGSHAUSEN",
}
SKIP_SEA = {"river", "reef"}


def ascii_upper(s):
    s = unicodedata.normalize("NFKD", s).encode("ascii", "ignore").decode()
    return s.upper().replace(".", "")


def polys(geom):
    if geom["type"] == "Polygon":
        return [geom["coordinates"]]
    if geom["type"] == "MultiPolygon":
        return geom["coordinates"]
    return []


def draw(img, geom, value):
    d = ImageDraw.Draw(img)
    for p in polys(geom):
        for k, ring in enumerate(p):
            pts = [((x + 180) * S, (90 - y) * S) for x, y in ring]
            if len(pts) > 2:
                d.polygon(pts, fill=value if k == 0 else 0)   # holes: back to nothing


names = []            # index 0 = unknown water


def name_id(n):
    if n not in names:
        names.append(n)
    return names.index(n)


name_id("OPEN OCEAN")

# Seas first (big ones first, so smaller seas lie on top), then countries
seas = json.load(open(os.path.join(src, "ne_50m_geography_marine_polys.geojson")))["features"]
seas = [f for f in seas if f["properties"].get("featurecla") not in SKIP_SEA]
sea_img = Image.new("I", (W, H), 0)
def area(f):
    a = 0
    for p in polys(f["geometry"]):
        ring = p[0]
        a += abs(sum(x0 * y1 - x1 * y0 for (x0, y0), (x1, y1) in zip(ring, ring[1:] + ring[:1]))) / 2
    return a
seas.sort(key=area, reverse=True)
for f in seas:
    n = f["properties"]["name"]
    nm = SEA_SHORT.get(n, ascii_upper(n))
    if len(nm) > 16:
        nm = nm[:16].rstrip()
    draw(sea_img, f["geometry"], name_id(nm))

land_img = Image.new("I", (W, H), 0)
countries = json.load(open(os.path.join(src, "ne_50m_admin_0_countries.geojson")))["features"]
countries.sort(key=area, reverse=True)
for f in countries:
    n = f["properties"]["NAME"]
    nm = SHORT.get(n, ascii_upper(n))
    assert len(nm) <= 17, nm
    draw(land_img, f["geometry"], name_id(nm))

sea_px, land_px = sea_img.load(), land_img.load()

# 1-degree cells: any country in the cell wins (most pixels), else the sea with most pixels
grid = []
for row in range(180):
    line = []
    for col in range(360):
        cl, cs = {}, {}
        for j in range(S):
            for i in range(S):
                x, y = col * S + i, row * S + j
                v = land_px[x, y]
                if v:
                    cl[v] = cl.get(v, 0) + 1
                v = sea_px[x, y]
                if v:
                    cs[v] = cs.get(v, 0) + 1
        if cl and sum(cl.values()) * 2 >= S * S:
            line.append(max(cl, key=cl.get))
        elif cs:
            line.append(max(cs, key=cs.get))
        elif cl:
            line.append(max(cl, key=cl.get))
        else:
            line.append(0)
    grid.append(line)

# Water that no sea covers: the nearest sea in the same row
sea_ids = set(sea_px[x, y] for x in range(0, W, 7) for y in range(0, H, 7)) - {0}
for row in range(180):
    line = grid[row][:]
    for col in range(360):
        if line[col] == 0:
            for d in range(1, 181):
                a, b = line[(col - d) % 360], line[(col + d) % 360]
                if a in sea_ids or b in sea_ids:
                    grid[row][col] = a if a in sea_ids else b
                    break

# Keep only the names that are in the grid (index 0 stays "OPEN OCEAN")
used = sorted(set(v for line in grid for v in line) | {0})
remap = {v: i for i, v in enumerate(used)}
names = [names[v] for v in used]
grid = [[remap[v] for v in line] for line in grid]
assert len(names) < 65536

# Run-length rows: (count, id) pairs
rle, starts = [], []
for line in grid:
    starts.append(len(rle))
    col = 0
    while col < 360:
        v, n = line[col], 1
        while col + n < 360 and line[col + n] == v:
            n += 1
        rle += [n, v]
        col += n
starts.append(len(rle))

# Map dots: 48 x 11 dots, 2x2 pixels on a 4-pixel grid; the map is 190 x 76, x = (lon + 180) / 360 * 190,
# y = MAP_Y0 - lat * MAP_KY (see Ui.cpp)
MAP_W, MAP_Y0, MAP_KY = 190.0, 38.0, 21.0 / 55.0
land = Image.new("L", (W, H), 0)
for f in json.load(open(os.path.join(src, "ne_50m_land.geojson")))["features"]:
    draw(land, f["geometry"], 255)
lp = land.load()
dots = []
for j in range(11):
    y = 17 + 4 * j
    bits = 0
    for i in range(48):
        x = 1 + 4 * i
        on = 0
        tot = 0
        for yy in (y - 1.0, y, y + 1.0, y + 2.0):         # the dot's 4 x 4 cell
            for xx in (x - 1.0, x, x + 1.0, x + 2.0):
                lon = (xx + 0.5) / MAP_W * 360 - 180
                lat = (MAP_Y0 - (yy + 0.5)) / MAP_KY
                px = int((lon + 180) * S) % W
                py = min(H - 1, max(0, int((90 - lat) * S)))
                tot += 1
                on += lp[px, py] > 0
        if on * 10 >= tot * 3:
            bits |= 1 << i
    dots.append(bits)

print("// Made by tools/make_places.py - do not edit by hand.")
print("// Natural Earth data (public domain): countries and named seas on a 1-degree grid,")
print("// and the land dots of the world map (48 x 11, bit i = dot column i).")
print("#pragma once")
print("#include <stdint.h>")
print()
print(f"static const char *const PLACE_NAMES[{len(names)}] = {{")
for i in range(0, len(names), 6):
    print("  " + ", ".join('"%s"' % n for n in names[i:i + 6]) + ",")
print("};")
print(f"// Row r (latitude 89.5 - r) runs from PLACE_ROW[r] to PLACE_ROW[r + 1] in PLACE_RLE: count, name")
print(f"static const uint16_t PLACE_ROW[181] = {{")
for i in range(0, 181, 16):
    print("  " + ",".join(str(v) for v in starts[i:i + 16]) + ",")
print("};")
print(f"static const uint16_t PLACE_RLE[{len(rle)}] = {{")
for i in range(0, len(rle), 32):
    print("  " + ",".join(str(v) for v in rle[i:i + 32]) + ",")
print("};")
print("static const uint64_t MAP_DOTS[11] = {")
for b in dots:
    print("  0x%012XULL," % b)
print("};")
# a check picture of the grid
if os.environ.get("CHECK"):
    im = Image.new("RGB", (360, 180))
    import random
    random.seed(1)
    col = [(random.randint(40, 255), random.randint(40, 255), random.randint(40, 255)) for _ in names]
    for r in range(180):
        for c in range(360):
            im.putpixel((c, r), col[grid[r][c]] if grid[r][c] else (0, 0, 0))
    im.resize((720, 360), Image.NEAREST).save(os.environ["CHECK"])
    sys.stderr.write(f"{len(names)} names, {len(rle)} rle bytes\n")
