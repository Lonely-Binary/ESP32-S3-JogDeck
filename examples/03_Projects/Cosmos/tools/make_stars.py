# Make Stars.h for Cosmos: the stars to magnitude 5.0, the constellations, the
# named bright stars and the dots of the Milky Way.
#
#   Stars: the Yale Bright Star Catalogue, 5th revised edition (Hoffleit & Warren),
#   public domain, as NASA HEASARC's heasarc_bsc5p table:
#   https://heasarc.gsfc.nasa.gov/FTP/heasarc/dbase/tdat_files/heasarc_bsc5p.tdat.gz
#   Figures, names and notes: constellations.txt and star_names.txt (written for Cosmos).
#
# Usage: python3 make_stars.py heasarc_bsc5p.tdat > ../Stars.h
import math, os, random, sys

MAG_LIMIT = 5.0
here = os.path.dirname(os.path.abspath(__file__))

GREEK = {"Alp", "Bet", "Gam", "Del", "Eps", "Zet", "Eta", "The", "Iot", "Kap", "Lam", "Mu ", "Nu ", "Xi ", "Omi",
         "Pi ", "Rho", "Sig", "Tau", "Ups", "Phi", "Chi", "Psi", "Ome"}

stars = []
data = False
for line in open(sys.argv[1], encoding="latin-1"):
    if line.startswith("<DATA>"):
        data = True
        continue
    if not data or line.startswith("<END>"):
        continue
    f = line.rstrip("\n").split("|")
    if len(f) < 52 or not f[50].strip():
        continue
    mag = float(f[50])
    if mag > MAG_LIMIT:
        continue
    name = f[2]
    con, bayer, flam = "", "", ""
    if len(name) >= 3 and name[-3:].strip() and name[-3:][0].isupper():
        con = name[-3:]
        rest = name[:-3]
        i = 0
        while i < len(rest) and rest[i].isdigit():
            i += 1
        flam = rest[:i]
        g = rest[i:]
        if len(g) >= 3 and g[:3] in GREEK:
            bayer = g[:3].strip() + (g[3:].strip() if len(g) > 3 else "")
    bv = float(f[4]) if f[4].strip() else 0.6
    stars.append(dict(hr=int(f[20]), ra=float(f[34]), dec=float(f[11]), mag=mag, bv=bv, con=con, bayer=bayer,
                      flam=flam, glat=float(f[3])))

stars.sort(key=lambda s: s["mag"])           # brightest first
for i, s in enumerate(stars):
    s["i"] = i


def find(token, con):
    """'Alp', 'Zet1', '41', 'Alp@And' -> star index (the brightest match)"""
    token = token.strip().rstrip("?")
    if "@" in token:
        token, con = token.split("@")
    best = None
    for s in stars:
        if s["con"] != con:
            continue
        if token.isdigit():
            ok = s["flam"] == token
        else:
            ok = s["bayer"] == token or (len(token) == 3 and s["bayer"][:3] == token and s["bayer"][3:] in ("", "1"))
        if ok and (best is None or s["mag"] < best["mag"]):
            best = s
    return best


cons = []
for line in open(f"{here}/constellations.txt", encoding="utf-8"):
    if line.startswith("#") or not line.strip():
        continue
    p = [x.strip() for x in line.split("|")]
    abbr, name, meaning, note, fig = p[0], p[1], p[2], p[3], p[4] if len(p) > 4 else ""
    edges = []
    for chain in fig.split(";"):
        toks = [t for t in chain.strip().split("-") if t.strip()]
        prev = None
        for t in toks:
            s = find(t, abbr)
            if s is None:
                if not t.endswith("?"):
                    print(f"// note: {abbr} {t} not found (fainter than {MAG_LIMIT}?)", file=sys.stderr)
                prev = None
                continue
            if prev is not None and prev["i"] != s["i"]:
                edges.append((prev["i"], s["i"]))
            prev = s
    cons.append(dict(abbr=abbr, name=name, meaning=meaning, note=note, edges=edges))


def unit(ra, dec):
    r, d = math.radians(ra), math.radians(dec)
    return (math.cos(d) * math.cos(r), math.cos(d) * math.sin(r), math.sin(d))


def radec(v):
    x, y, z = v
    n = math.sqrt(x * x + y * y + z * z)
    return math.degrees(math.atan2(y, x)) % 360, math.degrees(math.asin(z / n))


# where each constellation's name goes: the middle of its figure, else of its stars
for c in cons:
    idx = {i for e in c["edges"] for i in e} or {s["i"] for s in stars if s["con"] == c["abbr"]}
    if not idx:
        c["label"] = None
        continue
    v = [0, 0, 0]
    for i in idx:
        u = unit(stars[i]["ra"], stars[i]["dec"])
        w = 1.0
        v = [v[k] + u[k] * w for k in range(3)]
    c["label"] = radec(v)
for s in stars:
    s["ci"] = next((k for k, c in enumerate(cons) if c["abbr"] == s["con"]), 255)

named = []
for line in open(f"{here}/star_names.txt", encoding="utf-8"):
    if line.startswith("#") or not line.strip():
        continue
    key, nm, ly, note = [x.strip() for x in line.split("|")]
    con = key[-3:]
    g = key[:-3].strip()
    s = find(g, con)
    if s is None:
        print(f"// note: named star {key} not found", file=sys.stderr)
        continue
    named.append((s["i"], nm, float(ly), note))
named.sort()

# ── The Milky Way: dots along the galactic plane, denser towards the centre ──
# Galactic (l, b) -> J2000 equatorial (the IAU definition of the galactic pole and centre)
NGP_RA, NGP_DEC, L_NCP = 192.85948, 27.12825, 122.93192


def gal2eq(l, b):
    l, b = math.radians(l), math.radians(b)
    ra0, d0, l0 = math.radians(NGP_RA), math.radians(NGP_DEC), math.radians(L_NCP)
    sd = math.sin(b) * math.sin(d0) + math.cos(b) * math.cos(d0) * math.cos(l0 - l)
    dec = math.asin(sd)
    y = math.cos(b) * math.sin(l0 - l)
    x = math.sin(b) * math.cos(d0) - math.cos(b) * math.sin(d0) * math.cos(l0 - l)
    return (math.degrees(ra0 + math.atan2(y, x)) % 360, math.degrees(dec))


random.seed(7)
mw = []
while len(mw) < 2600:
    l = random.uniform(0, 360)
    dl = min(l, 360 - l)                          # 0 at the centre (Sagittarius), 180 opposite
    density = 0.25 + 0.75 * math.exp(-(dl / 70) ** 2) + 0.25 * math.exp(-((l - 75) / 20) ** 2)
    if random.random() > density:
        continue
    width = 4 + 7 * math.exp(-(dl / 50) ** 2)
    b = random.gauss(0, width)
    if 0 < dl < 50 and abs(b) < 1.5 and random.random() < 0.6:   # the dark lane down the middle
        continue
    glow = max(0.15, min(1.0, density * math.exp(-(b / (width * 1.6)) ** 2) * random.uniform(0.4, 1.0)))
    ra, dec = gal2eq(l, b)
    mw.append((ra, dec, int(glow * 255)))

out = []
P = out.append
P("// Made by tools/make_stars.py - do not edit by hand.")
P("// Stars: Yale Bright Star Catalogue, 5th revised ed. (Hoffleit & Warren, public domain),")
P(f"// the {len(stars)} stars to magnitude {MAG_LIMIT}, brightest first. Positions J2000.")
P("// Constellation figures, names and notes: tools/constellations.txt, tools/star_names.txt.")
P("#pragma once")
P("#include <stdint.h>")
P("")
P("struct StarRec { uint16_t ra; int16_t dec; int8_t mag10; int8_t bv50; uint8_t con; };   // ra*65536/360, dec*32767/90")
P("struct ConRec { const char *abbr, *name, *meaning, *note; uint16_t ra; int16_t dec; uint16_t firstEdge, edges; };")
P("struct NamedStar { uint16_t star; const char *name; float ly; const char *note; };")
P("struct GlowDot { uint16_t ra; int16_t dec; uint8_t glow; };")
P("")


def enc(ra, dec):
    return round(ra / 360 * 65536) % 65536, max(-32767, min(32767, round(dec / 90 * 32767)))


P(f"#define STAR_COUNT {len(stars)}")
P("static const StarRec STARS[STAR_COUNT] = {")
row = []
for s in stars:
    r, d = enc(s["ra"], s["dec"])
    row.append("{%d,%d,%d,%d,%d}" % (r, d, round(s["mag"] * 10), max(-127, min(127, round(s["bv"] * 50))), s["ci"]))
    if len(row) == 8:
        P(",".join(row) + ",")
        row = []
if row:
    P(",".join(row) + ",")
P("};")
P("")
edges = []
P(f"#define CON_COUNT {len(cons)}")
P("static const ConRec CONS[CON_COUNT] = {")
for c in cons:
    ra, dec = c["label"] if c["label"] else (0, -90)
    r, d = enc(ra, dec)
    P('  {"%s", "%s", "%s", "%s", %d, %d, %d, %d},' % (c["abbr"], c["name"], c["meaning"], c["note"], r, d, len(edges),
                                                     len(c["edges"])))
    edges += c["edges"]
P("};")
P(f"#define EDGE_COUNT {len(edges)}")
P("static const uint16_t EDGES[EDGE_COUNT][2] = {")
for i in range(0, len(edges), 12):
    P(",".join("{%d,%d}" % e for e in edges[i:i + 12]) + ",")
P("};")
P("")
P(f"#define NAMED_COUNT {len(named)}")
P("static const NamedStar NAMED[NAMED_COUNT] = {")
for i, nm, ly, note in named:
    P('  {%d, "%s", %.1ff, "%s"},' % (i, nm, ly, note))
P("};")
P("")
P(f"#define GLOW_COUNT {len(mw)}")
P("static const GlowDot GLOW[GLOW_COUNT] = {")
row = []
for ra, dec, g in mw:
    r, d = enc(ra, dec)
    row.append("{%d,%d,%d}" % (r, d, g))
    if len(row) == 10:
        P(",".join(row) + ",")
        row = []
if row:
    P(",".join(row) + ",")
P("};")
print("\n".join(out))
print(f"// {len(stars)} stars, {len(cons)} constellations, {len(edges)} lines, {len(named)} names, {len(mw)} glow dots",
      file=sys.stderr)
