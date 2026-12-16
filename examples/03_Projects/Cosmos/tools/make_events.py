# Make Eclipses.h for Cosmos: every solar and lunar eclipse from 2026 to 2046.
#
# Worked out here from JPL's DE421 ephemeris with Skyfield (pip install skyfield;
# de421.bsp is public domain, from NASA JPL), and checked against NASA's eclipse
# catalogue (Espenak & Meeus, eclipse.gsfc.nasa.gov, public domain): same dates,
# same kinds. Place names: Natural Earth (public domain), through SpaceNow's
# Places.h (1-degree grid).
#
# For a solar eclipse JogDeck keeps the Sun's and the Moon's geocentric places as
# short polynomials around the greatest eclipse, so it can work out how much of
# the Sun is covered from any place, and when. For a lunar eclipse it keeps the
# contact times; whether the Moon is up is worked out on JogDeck.
#
# Usage: python3 make_events.py de421.bsp ../../SpaceNow/Places.h > ../Eclipses.h
import math, re, sys
import numpy as np
from skyfield.api import load, wgs84
from skyfield import almanac, eclipselib
from skyfield.positionlib import Geocentric


def fl(x):   # a C float literal
    t = "%.9g" % x
    return t + ("f" if ("." in t or "e" in t) else ".0f")

eph = load(sys.argv[1])
ts = load.timescale()
earth, sun, moon = eph["earth"], eph["sun"], eph["moon"]
RE, RS, RM = 6378.137, 696000.0, 1737.4
AU = 149597870.7
T0, T1 = ts.utc(2026, 12, 1), ts.utc(2047, 1, 1)

# ── Places (SpaceNow's grid) ────────────────────────────────────────────────
src = open(sys.argv[2]).read()
names = re.findall(r'"([^"]*)"', src.split("PLACE_NAMES")[1].split("};")[0])
rows = [int(x) for x in re.findall(r"-?\d+", src.split("PLACE_ROW[181] = {")[1].split("};")[0])]
rle = [int(x) for x in re.findall(r"-?\d+", src.split("PLACE_RLE[")[1].split("= {")[1].split("};")[0])]
FIRST_LAND = names.index("ANTARCTICA")


def place(lat, lon):
    r = min(179, max(0, int(math.floor(90 - lat))))
    c = int(math.floor(lon + 180)) % 360
    col = 0
    for i in range(rows[r], rows[r + 1], 2):
        col += rle[i]
        if c < col:
            return rle[i + 1]
    return 0


def nice(i):
    n = names[i]
    return n


# ── Solar eclipses ──────────────────────────────────────────────────────────
def geo(t):
    e = earth.at(t)
    s = e.observe(sun).apparent().position.km
    m = e.observe(moon).apparent().position.km
    return np.array(s), np.array(m)


def shadow(t):
    """axis distance from the Earth's centre, penumbra and umbra radii on the fundamental plane, axis u, moon m"""
    s, m = geo(t)
    sm = m - s
    dsm = np.linalg.norm(sm)
    u = sm / dsm
    p = m - np.dot(m, u) * u          # the axis' closest point to the Earth's centre
    d = np.linalg.norm(p)
    D = -np.dot(m, u)                  # Moon to the fundamental plane, along the axis
    f1 = math.asin((RS + RM) / dsm)
    f2 = math.asin((RS - RM) / dsm)
    L1 = RM / math.cos(f1) + D * math.tan(f1)
    L2 = RM / math.cos(f2) - D * math.tan(f2)
    return d, L1, L2, u, m, p, f2


def surface_point(t, u, m):
    b = np.dot(m, u)
    disc = b * b - np.dot(m, m) + RE * RE
    if disc < 0:
        return None
    lam = -b - math.sqrt(disc)
    v = m + lam * u
    return wgs84.latlon_of(Geocentric(v / AU, t=t))


def radec(v):
    x, y, z = v
    return math.degrees(math.atan2(y, x)) % 360, math.degrees(math.asin(z / np.linalg.norm(v))), np.linalg.norm(v)


def of_date(t, v):
    """GCRS vector -> equator and equinox of date (Skyfield's precession-nutation matrix)"""
    return t.M @ v


solar = []
tt, yy = almanac.find_discrete(T0, T1, almanac.moon_phases(eph))
for t, y in zip(tt, yy):
    if y != 0:
        continue
    # minimise the axis distance within +-6 h of the new moon (1 minute, then 1 second)
    best = None
    for k in range(-360, 361, 2):
        tk = ts.tt_jd(t.tt + k / 1440)
        d = shadow(tk)[0]
        if best is None or d < best[0]:
            best = (d, tk)
    lo, hi = best[1].tt - 3 / 1440, best[1].tt + 3 / 1440
    for _ in range(40):
        a, b = lo + (hi - lo) / 3, hi - (hi - lo) / 3
        if shadow(ts.tt_jd(a))[0] < shadow(ts.tt_jd(b))[0]:
            hi = b
        else:
            lo = a
    tg = ts.tt_jd((lo + hi) / 2)
    d, L1, L2, u, m, p, f2 = shadow(tg)
    if d > RE + L1:
        continue
    gamma = d / RE * (1 if p[2] >= 0 else -1)
    if d < RE:
        L2s = L2 + math.sqrt(RE * RE - d * d) * math.tan(f2)   # umbra radius where the axis meets the surface
        if L2s > 0 and L2 < 0:
            kind = "H"            # hybrid: total in the middle, annular at the ends
        else:
            kind = "T" if L2s > 0 else "A"
        lat, lon = surface_point(tg, u, m)
        where = place(lat.degrees, lon.degrees)
        path = []
        for k in range(-240, 241, 2):
            tk = ts.tt_jd(tg.tt + k / 1440)
            dk, L1k, L2k, uk, mk, pk, _ = shadow(tk)
            sp = surface_point(tk, uk, mk)
            if sp is None:
                continue
            i = place(sp[0].degrees, sp[1].degrees)
            if names[i] == "FRANCE" and sp[0].degrees < 20:       # French Guiana
                continue
            if i >= FIRST_LAND and i != where and i not in path:
                path.append(i)
        mag = 0
    else:
        # non-central: the umbra (or antumbra) only grazes the Earth near a pole
        kind = ("T" if L2 > 0 else "A") if d < RE + abs(L2) else "P"
        # the point on the Earth nearest the axis
        q = p / d * RE
        lat, lon = wgs84.latlon_of(Geocentric(q / AU, t=tg))
        where = place(lat.degrees, lon.degrees)
        path = []
        mag = (L1 - (d - RE)) / (L1 + L2)
    # polynomials (hours from greatest) of the Sun's and the Moon's RA/Dec of date and distance
    hs = np.linspace(-4, 4, 33)
    rows_ = []
    for h in hs:
        th = ts.tt_jd(tg.tt + h / 24)
        s, mm = geo(th)
        rows_.append(radec(of_date(th, s)) + radec(of_date(th, mm)))
    rows_ = np.array(rows_)
    for col in (0, 3):                                   # unwrap RA
        rows_[:, col] = np.degrees(np.unwrap(np.radians(rows_[:, col])))
    coef = []
    worst = 0
    for col in range(6):
        c = np.polyfit(hs, rows_[:, col], 3)
        fit = np.polyval(c, hs)
        err = np.max(np.abs(fit - rows_[:, col]))
        if col in (0, 1, 3, 4):
            worst = max(worst, err)
        coef.append(list(reversed(c)))                   # a0 + a1 h + a2 h^2 + a3 h^3
    tg_unix = round((tg.utc_datetime().timestamp()))
    solar.append(dict(t=tg_unix, kind=kind, gamma=gamma, where=where, path=path[:3], coef=coef, fit=worst, mag=mag))
    print(f"// solar {tg.utc_strftime('%Y-%m-%d %H:%M')} {kind} gamma {gamma:+.4f} {names[where]} "
          f"{', '.join(names[i] for i in path[:3])} fit {worst * 3600:.1f}\"", file=sys.stderr)

# ── Lunar eclipses ──────────────────────────────────────────────────────────
lunar = []
tl, yl, det = eclipselib.lunar_eclipses(T0, T1, eph)


def lunar_geom(t):
    e = earth.at(t)
    s = e.observe(sun).apparent()
    m = e.observe(moon).apparent()
    sep = 180 - s.separation_from(m).degrees           # Moon from the anti-Sun point
    ds, dm = s.distance().km, m.distance().km
    pm = math.degrees(math.asin(RE / dm))
    ss = math.degrees(math.asin(RS / ds))
    ps = math.degrees(math.asin(RE / ds))
    rm = math.degrees(math.asin(RM / dm))
    pen = 1.02 * (pm + ss + ps)
    umb = 1.02 * (pm - ss + ps)
    return sep, pen, umb, rm


def contact(tg, sign, which):
    """time when the Moon's edge touches the shadow: which 'P' (penumbra) 'U' (umbra outer) 'T' (totality)"""
    def f(jd):
        sep, pen, umb, rm = lunar_geom(ts.tt_jd(jd))
        if which == "P":
            return sep - (pen + rm)
        if which == "U":
            return sep - (umb + rm)
        return sep - (umb - rm)
    a = tg.tt
    if f(a) > 0:
        return None
    b = a + sign * 5 / 24
    for _ in range(50):
        mid = (a + b) / 2
        if f(mid) > 0:
            b = mid
        else:
            a = mid
    return ts.tt_jd((a + b) / 2)


def unix(t):
    return round(t.utc_datetime().timestamp()) if t is not None else 0


for i, t in enumerate(tl):
    kind = "NPT"[yl[i]]                                  # penumbral, partial, total
    umag = float(det["umbral_magnitude"][i])
    times = [contact(t, -1, "P"), contact(t, -1, "U"), contact(t, -1, "T"), contact(t, 1, "T"), contact(t, 1, "U"),
             contact(t, 1, "P")]
    sub = wgs84.latlon_of(earth.at(t).observe(moon))     # the Moon overhead here at the greatest eclipse
    lunar.append(dict(t=unix(t), kind=kind, umag=umag, times=[unix(x) for x in times],
                      where=place(sub[0].degrees, sub[1].degrees)))
    print(f"// lunar {t.utc_strftime('%Y-%m-%d %H:%M')} {kind} umag {umag:.3f}", file=sys.stderr)

# ── Write ───────────────────────────────────────────────────────────────────
used = sorted({e["where"] for e in solar} | {i for e in solar for i in e["path"]} | {e["where"] for e in lunar})
idx = {n: k for k, n in enumerate(used)}
out = []
P = out.append
P("// Made by tools/make_events.py - do not edit by hand.")
P("// Eclipses 2026-2046, worked out from JPL DE421 (Skyfield) and checked against")
P("// NASA's eclipse catalogue (Espenak & Meeus). Place names: Natural Earth.")
P("#pragma once")
P("#include <stdint.h>")
P("")
P("// kind: 'T' total, 'A' annular, 'H' hybrid, 'P' partial. where/also: ECL_PLACES.")
P("// sun/moon: RA, Dec (degrees, equator of date), distance (km) = c0 + c1 h + c2 h^2 + c3 h^3, h = hours from t.")
P("struct SolarEclipse { uint32_t t; char kind; float gamma; uint8_t where, also[3]; float c[6][4]; };")
P("// kind: 'T' total, 'P' partial, 'N' penumbral. times: penumbra in, umbra in, total in, total out,")
P("// umbra out, penumbra out (0: that phase does not happen)")
P("struct LunarEclipse { uint32_t t; char kind; float umag; uint32_t times[6]; uint8_t where; };")
P("")
P(f"static const char *const ECL_PLACES[{len(used)}] = {{")
P("  " + ", ".join('"%s"' % names[n] for n in used))
P("};")
P(f"#define SOLAR_COUNT {len(solar)}")
P("static const SolarEclipse SOLAR[SOLAR_COUNT] = {")
for e in solar:
    also = [idx[i] for i in e["path"]] + [255] * (3 - len(e["path"]))
    cs = ",".join("{" + ",".join(fl(x) for x in c) + "}" for c in e["coef"])
    P("  {%d,'%s',%.5ff,%d,{%d,%d,%d},{%s}}," % (e["t"], e["kind"], e["gamma"], idx[e["where"]], *also, cs))
P("};")
P(f"#define LUNAR_COUNT {len(lunar)}")
P("static const LunarEclipse LUNAR[LUNAR_COUNT] = {")
for e in lunar:
    P("  {%d,'%s',%.4ff,{%s},%d}," % (e["t"], e["kind"], e["umag"], ",".join(str(x) for x in e["times"]), idx[e["where"]]))
P("};")
print("\n".join(out))
