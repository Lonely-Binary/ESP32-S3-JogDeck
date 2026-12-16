# Compare tools/astro_test.cpp's output with JPL DE421 through Skyfield.
#   pip install skyfield ; python3 validate.py astro.txt de421.bsp
import sys, math, collections
from skyfield.api import load, wgs84, Star
from skyfield.framelib import ecliptic_J2000_frame
from skyfield import almanac

ts = load.timescale()
eph = load(sys.argv[2])
earth, sun = eph['earth'], eph['sun']
NAMES = {0: 'sun', 1: 'mercury', 2: 'venus', 3: 'earth', 4: 'mars barycenter', 5: 'jupiter barycenter',
         6: 'saturn barycenter', 7: 'uranus barycenter', 8: 'neptune barycenter', 9: 'pluto barycenter', 10: 'moon'}
LABEL = ['Sun', 'Mercury', 'Venus', 'Earth', 'Mars', 'Jupiter', 'Saturn', 'Uranus', 'Neptune', 'Pluto', 'Moon']
place = earth + wgs84.latlon(-33.87, 151.21)
worst = collections.defaultdict(lambda: [0, 0, 0])   # body -> [radec sep, alt/az sep, helio lon]


def sep(ra1, d1, ra2, d2):
    r = math.radians
    c = math.sin(r(d1)) * math.sin(r(d2)) + math.cos(r(d1)) * math.cos(r(d2)) * math.cos(r(ra1 - ra2))
    return math.degrees(math.acos(max(-1, min(1, c))))


def dang(a, b):
    return abs((a - b + 180) % 360 - 180)


lines = open(sys.argv[1]).read().split('\n')
phases, stars, lons = [], [], []
for ln in lines:
    p = ln.split()
    if not p:
        continue
    if p[0] == 'B':
        t = ts.from_datetime(__import__('datetime').datetime.fromtimestamp(float(p[1]), __import__('datetime').timezone.utc))
        b = int(p[2])
        body = eph[NAMES[b]]
        if b != 3:
            ap = earth.at(t).observe(body).apparent()
            ra, dec, _ = ap.radec(epoch='date')
            s = sep(float(p[3]), float(p[4]), ra._degrees, dec.degrees)
            worst[b][0] = max(worst[b][0], s)
            alt, az, _ = place.at(t).observe(body).apparent().altaz()
            s2 = sep(float(p[7]), float(p[6]), az.degrees, alt.degrees)
            worst[b][1] = max(worst[b][1], s2)
        if b not in (0, 10):
            lat, lon, _ = (body - sun).at(t).frame_latlon(ecliptic_J2000_frame)
            worst[b][2] = max(worst[b][2], dang(float(p[8]), lon.degrees))
    elif p[0] == 'P':
        phases.append((float(p[1]), int(p[2])))
    elif p[0] == 'S':
        stars.append(p)
    elif p[0] == 'L':
        lons.append(p)

print('worst error, degrees: geocentric RA/Dec | alt/az from Sydney | heliocentric longitude')
for b in sorted(worst):
    w = worst[b]
    print(f'  {LABEL[b]:8s} {w[0]:7.3f} {w[1]:7.3f} {w[2]:7.3f}')

# phases
import datetime
t0 = ts.from_datetime(datetime.datetime.fromtimestamp(phases[0][0] - 86400 * 2, datetime.timezone.utc))
t1 = ts.from_datetime(datetime.datetime.fromtimestamp(phases[-1][0] + 86400 * 2, datetime.timezone.utc))
tt, yy = almanac.find_discrete(t0, t1, almanac.moon_phases(eph))
ref = [(x.utc_datetime().timestamp(), int(y)) for x, y in zip(tt, yy)]
dmax = 0
for t, q in phases:
    m = min((abs(t - r[0]) for r in ref if r[1] == q), default=1e9)
    dmax = max(dmax, m)
print(f'moon phases: {len(phases)}, worst {dmax / 60:.1f} min')

SPOS = [(101.28716, -16.71612), (88.79294, 7.40706), (37.95456, 89.26411), (186.64956, -63.09909), (279.23474, 38.78369)]
ws = 0
for p in stars:
    t = ts.from_datetime(datetime.datetime.fromtimestamp(float(p[1]), datetime.timezone.utc))
    ra, dec = SPOS[int(p[2])]
    st = Star(ra_hours=ra / 15, dec_degrees=dec)
    alt, az, _ = place.at(t).observe(st).apparent().altaz()
    ws = max(ws, sep(float(p[4]), float(p[3]), az.degrees, alt.degrees))
print(f'stars alt/az: worst {ws:.3f} deg')
for p in lons:
    t = ts.from_datetime(datetime.datetime.fromtimestamp(float(p[1]), datetime.timezone.utc))
    from skyfield.framelib import ecliptic_frame
    lat, lon, _ = earth.at(t).observe(sun).apparent().frame_latlon(ecliptic_frame)
    print(f'sun at {p[2]}: skyfield says {lon.degrees:.4f}')
