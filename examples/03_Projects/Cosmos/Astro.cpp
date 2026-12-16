// Astro.cpp - see Astro.h.
// Planets: JPL's "Keplerian Elements for Approximate Positions of the Major
// Planets" (E. M. Standish): table 1 for 1800-2050, table 2 (with the extra
// terms for Jupiter..Pluto) outside it. Sun: Meeus, Astronomical Algorithms
// ch. 25. Moon: Meeus ch. 47, the larger terms. Precession: Meeus ch. 21.
#include "Astro.h"

#include <math.h>

static const double DEG = 0.017453292519943295, AU_KM = 149597870.7;
static const double DELTA_T = 69.2;      // TT - UTC, seconds (2020s; small elsewhere for this use)

double julianDay(double unix) { return unix / 86400.0 + 2440587.5; }
double centuries(double unix) { return (julianDay(unix + DELTA_T) - 2451545.0) / 36525.0; }
double rev(double d) { return d - 360.0 * floor(d / 360.0); }

// ── Planets ─────────────────────────────────────────────────────────────────
struct Elements {
  double a, e, I, L, peri, node;          // AU, -, degrees
  double da, de, dI, dL, dperi, dnode;    // per century
};
// Table 1: 1800 - 2050. Mercury, Venus, EM barycentre, Mars, Jupiter, Saturn, Uranus, Neptune, Pluto
static const Elements T1[9] = {
    {0.38709927, 0.20563593, 7.00497902, 252.25032350, 77.45779628, 48.33076593, 0.00000037, 0.00001906, -0.00594749,
     149472.67411175, 0.16047689, -0.12534081},
    {0.72333566, 0.00677672, 3.39467605, 181.97909950, 131.60246718, 76.67984255, 0.00000390, -0.00004107, -0.00078890,
     58517.81538729, 0.00268329, -0.27769418},
    {1.00000261, 0.01671123, -0.00001531, 100.46457166, 102.93768193, 0.0, 0.00000562, -0.00004392, -0.01294668,
     35999.37244981, 0.32327364, 0.0},
    {1.52371034, 0.09339410, 1.84969142, -4.55343205, -23.94362959, 49.55953891, 0.00001847, 0.00007882, -0.00813131,
     19140.30268499, 0.44441088, -0.29257343},
    {5.20288700, 0.04838624, 1.30439695, 34.39644051, 14.72847983, 100.47390909, -0.00011607, -0.00013253, -0.00183714,
     3034.74612775, 0.21252668, 0.20469106},
    {9.53667594, 0.05386179, 2.48599187, 49.95424423, 92.59887831, 113.66242448, -0.00125060, -0.00050991, 0.00193609,
     1222.49362201, -0.41897216, -0.28867794},
    {19.18916464, 0.04725744, 0.77263783, 313.23810451, 170.95427630, 74.01692503, -0.00196176, -0.00004397,
     -0.00242939, 428.48202785, 0.40805281, 0.04240589},
    {30.06992276, 0.00859048, 1.77004347, -55.12002969, 44.96476227, 131.78422574, 0.00026291, 0.00005105, 0.00035372,
     218.45945325, -0.32241464, -0.00508664},
    {39.48211675, 0.24882730, 17.14001206, 238.92903833, 224.06891629, 110.30393684, -0.00031596, 0.00005170,
     0.00004818, 145.20780515, -0.04062942, -0.01183482},
};
// Table 2a: 3000 BC - AD 3000
static const Elements T2[9] = {
    {0.38709843, 0.20563661, 7.00559432, 252.25166724, 77.45771895, 48.33961819, 0.00000000, 0.00002123, -0.00590158,
     149472.67486623, 0.15940013, -0.12214182},
    {0.72332102, 0.00676399, 3.39777545, 181.97970850, 131.76755713, 76.67261496, -0.00000026, -0.00005107,
     0.00043494, 58517.81560260, 0.05679648, -0.27274174},
    {1.00000018, 0.01673163, -0.00054346, 100.46691572, 102.93005885, -5.11260389, -0.00000003, -0.00003661,
     -0.01337178, 35999.37306329, 0.31795260, -0.24123856},
    {1.52371243, 0.09336511, 1.85181869, -4.56813164, -23.91744784, 49.71320984, 0.00000097, 0.00009149, -0.00724757,
     19140.29934243, 0.45223625, -0.26852431},
    {5.20248019, 0.04853590, 1.29861416, 34.33479152, 14.27495244, 100.29282654, -0.00002864, 0.00018026, -0.00322699,
     3034.90371757, 0.18199196, 0.13024619},
    {9.54149883, 0.05550825, 2.49424102, 50.07571329, 92.86136063, 113.63998702, -0.00003065, -0.00032044, 0.00451969,
     1222.11494724, 0.54179478, -0.25015002},
    {19.18797948, 0.04685740, 0.77298127, 314.20276625, 172.43404441, 73.96250215, -0.00020455, -0.00001550,
     -0.00180155, 428.49512595, 0.09266985, 0.05739699},
    {30.06952752, 0.00895439, 1.77005520, 304.22289287, 46.68158724, 131.78635853, 0.00006447, 0.00000818, 0.00022400,
     218.46515314, 0.01009938, -0.00606302},
    {39.48686035, 0.24885238, 17.14104260, 238.96535011, 224.09702598, 110.30167986, 0.00449751, 0.00006016,
     0.00000501, 145.18042903, -0.00968827, -0.00809981},
};
// Table 2b: extra terms of the mean anomaly, b T^2 + c cos(f T) + s sin(f T), Jupiter..Pluto
static const double T2B[5][4] = {
    {-0.00012452, 0.06064060, -0.35635438, 38.35125000},
    {0.00025899, -0.13434469, 0.87320147, 38.35125000},
    {0.00058331, -0.97731848, 0.17689245, 7.67025000},
    {-0.00041348, 0.68346318, -0.10162547, 7.67025000},
    {-0.01262724, 0, 0, 0},
};

static int planetIndex(BodyId b) {
  switch (b) {
    case MERCURY: return 0;
    case VENUS: return 1;
    case EARTH: return 2;
    case MARS: return 3;
    case JUPITER: return 4;
    case SATURN: return 5;
    case URANUS: return 6;
    case NEPTUNE: return 7;
    case PLUTO: return 8;
    default: return -1;
  }
}

static Vec3 kepler(int i, double T) {
  bool modern = T >= -2.0 && T <= 0.5;      // 1800 .. 2050
  const Elements &k = modern ? T1[i] : T2[i];
  double a = k.a + k.da * T, e = k.e + k.de * T, I = (k.I + k.dI * T) * DEG;
  double L = k.L + k.dL * T, peri = k.peri + k.dperi * T, node = k.node + k.dnode * T;
  double M = L - peri;
  if (!modern && i >= 4) {
    const double *x = T2B[i - 4];
    M += x[0] * T * T + x[1] * cos(x[3] * T * DEG) + x[2] * sin(x[3] * T * DEG);
  }
  M = rev(M);
  if (M > 180) M -= 360;
  M *= DEG;
  double w = (peri - node) * DEG, O = node * DEG;
  double E = M + e * sin(M);
  for (int n = 0; n < 12; n++) {
    double dE = (E - e * sin(E) - M) / (1 - e * cos(E));
    E -= dE;
    if (fabs(dE) < 1e-12) break;
  }
  double xp = a * (cos(E) - e), yp = a * sqrt(1 - e * e) * sin(E);
  double cw = cos(w), sw = sin(w), cO = cos(O), sO = sin(O), cI = cos(I), sI = sin(I);
  return {(cw * cO - sw * sO * cI) * xp + (-sw * cO - cw * sO * cI) * yp,
          (cw * sO + sw * cO * cI) * xp + (-sw * sO + cw * cO * cI) * yp, (sw * sI) * xp + (cw * sI) * yp};
}

Vec3 helio(BodyId b, double unix) {
  int i = planetIndex(b);
  if (i < 0) return {0, 0, 0};
  return kepler(i, centuries(unix));
}
double helioLon(BodyId b, double unix) {
  Vec3 p = helio(b, unix);
  return rev(atan2(p.y, p.x) / DEG);
}
double helioDist(BodyId b, double unix) {
  Vec3 p = helio(b, unix);
  return sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
}

// ── Frames ──────────────────────────────────────────────────────────────────
static double obliquity(double T) { return 23.4392911 - 0.0130042 * T - 1.64e-7 * T * T + 5.04e-7 * T * T * T; }

// Precession J2000 -> date as a matrix (equatorial)
static void precessionMatrix(double T, double P[3][3]) {
  double z1 = (2306.2181 * T + 0.30188 * T * T + 0.017998 * T * T * T) / 3600 * DEG;
  double z2 = (2306.2181 * T + 1.09468 * T * T + 0.018203 * T * T * T) / 3600 * DEG;
  double th = (2004.3109 * T - 0.42665 * T * T - 0.041833 * T * T * T) / 3600 * DEG;
  double cz1 = cos(z1), sz1 = sin(z1), cz2 = cos(z2), sz2 = sin(z2), ct = cos(th), st = sin(th);
  P[0][0] = cz1 * ct * cz2 - sz1 * sz2;
  P[0][1] = -sz1 * ct * cz2 - cz1 * sz2;
  P[0][2] = -st * cz2;
  P[1][0] = cz1 * ct * sz2 + sz1 * cz2;
  P[1][1] = -sz1 * ct * sz2 + cz1 * cz2;
  P[1][2] = -st * sz2;
  P[2][0] = cz1 * st;
  P[2][1] = -sz1 * st;
  P[2][2] = ct;
}

void precess(double ra2000, double dec2000, double unix, double &ra, double &dec) {
  double P[3][3];
  precessionMatrix(centuries(unix), P);
  double r = ra2000 * DEG, d = dec2000 * DEG;
  double v[3] = {cos(d) * cos(r), cos(d) * sin(r), sin(d)}, w[3];
  for (int i = 0; i < 3; i++) w[i] = P[i][0] * v[0] + P[i][1] * v[1] + P[i][2] * v[2];
  ra = rev(atan2(w[1], w[0]) / DEG);
  dec = asin(w[2]) / DEG;
}

// ── The Sun (Meeus ch. 25) ──────────────────────────────────────────────────
static void sunEcl(double T, double &lam, double &r) {
  double L0 = 280.46646 + 36000.76983 * T + 0.0003032 * T * T;
  double M = (357.52911 + 35999.05029 * T - 0.0001537 * T * T) * DEG;
  double e = 0.016708634 - 0.000042037 * T;
  double C = (1.914602 - 0.004817 * T - 0.000014 * T * T) * sin(M) + (0.019993 - 0.000101 * T) * sin(2 * M) +
             0.000289 * sin(3 * M);
  double v = M + C * DEG;
  r = 1.000001018 * (1 - e * e) / (1 + e * cos(v));
  double om = (125.04 - 1934.136 * T) * DEG;
  lam = rev(L0 + C - 0.00569 - 0.00478 * sin(om));   // apparent (aberration and nutation)
}
double sunLon(double unix) {
  double l, r;
  sunEcl(centuries(unix), l, r);
  return l;
}

// ── The Moon (Meeus ch. 47, the larger terms) ───────────────────────────────
struct MoonTerm { int8_t D, M, Mp, F; int32_t l, r; };
static const MoonTerm ML[] = {
    {0, 0, 1, 0, 6288774, -20905355}, {2, 0, -1, 0, 1274027, -3699111}, {2, 0, 0, 0, 658314, -2955968},
    {0, 0, 2, 0, 213618, -569925},    {0, 1, 0, 0, -185116, 48888},      {0, 0, 0, 2, -114332, -3149},
    {2, 0, -2, 0, 58793, 246158},     {2, -1, -1, 0, 57066, -152138},    {2, 0, 1, 0, 53322, -170733},
    {2, -1, 0, 0, 45758, -204586},    {0, 1, -1, 0, -40923, -129620},    {1, 0, 0, 0, -34720, 108743},
    {0, 1, 1, 0, -30383, 104755},     {2, 0, 0, -2, 15327, 10321},       {0, 0, 1, 2, -12528, 0},
    {0, 0, 1, -2, 10980, 79661},      {4, 0, -1, 0, 10675, -34782},      {0, 0, 3, 0, 10034, -23210},
    {4, 0, -2, 0, 8548, -21636},      {2, 1, -1, 0, -7888, 24208},       {2, 1, 0, 0, -6766, 30824},
    {1, 0, -1, 0, -5163, -8379},      {1, 1, 0, 0, 4987, -16675},        {2, -1, 1, 0, 4036, -12831},
    {2, 0, 2, 0, 3994, -10445},       {4, 0, 0, 0, 3861, -11650},        {2, 0, -3, 0, 3665, 14403},
    {0, 1, -2, 0, -2689, -7003},      {2, 0, -1, 2, -2602, 0},           {2, -1, -2, 0, 2390, 10056},
    {1, 0, 1, 0, -2348, 6322},        {2, -2, 0, 0, 2236, -9884},        {0, 1, 2, 0, -2120, 5751},
    {0, 2, 0, 0, -2069, 0},           {2, -2, -1, 0, 2048, -4950},       {2, 0, 1, -2, -1773, 4130},
    {2, 0, 0, 2, -1595, 0},           {4, -1, -1, 0, 1215, -3958},       {0, 0, 2, 2, -1110, 0},
    {3, 0, -1, 0, -892, 3258},        {2, 1, 1, 0, -810, 2616},          {4, -1, -2, 0, 759, -1897},
    {0, 2, -1, 0, -713, -2117},       {2, 2, -1, 0, -700, 2354},         {2, 1, -2, 0, 691, 0},
    {2, -1, 0, -2, 596, 0},           {4, 0, 1, 0, 549, -1423},          {0, 0, 4, 0, 537, -1117},
    {4, -1, 0, 0, 520, -1571},        {1, 0, -2, 0, -487, -1739},
};
struct MoonB { int8_t D, M, Mp, F; int32_t b; };
static const MoonB MB[] = {
    {0, 0, 0, 1, 5128122}, {0, 0, 1, 1, 280602},  {0, 0, 1, -1, 277693}, {2, 0, 0, -1, 173237},
    {2, 0, -1, 1, 55413},  {2, 0, -1, -1, 46271}, {2, 0, 0, 1, 32573},   {0, 0, 2, 1, 17198},
    {2, 0, 1, -1, 9266},   {0, 0, 2, -1, 8822},   {2, -1, 0, -1, 8216},  {2, 0, -2, -1, 4324},
    {2, 0, 1, 1, 4200},    {2, 1, 0, -1, -3359},  {2, -1, -1, 1, 2463},  {2, -1, 0, 1, 2211},
    {2, -1, -1, -1, 2065}, {0, 1, -1, -1, -1870}, {4, 0, -1, -1, 1828},  {0, 1, 0, 1, -1794},
    {0, 0, 0, 3, -1749},   {0, 1, -1, 1, -1565},  {1, 0, 0, 1, -1491},   {0, 1, 1, 1, -1475},
    {0, 1, 1, -1, -1410},  {0, 1, 0, -1, -1344}, {1, 0, 0, -1, -1335},  {0, 0, 3, 1, 1107},
};

static void moonEcl(double T, double &lam, double &bet, double &distKm) {
  double Lp = 218.3164477 + 481267.88123421 * T - 0.0015786 * T * T;
  double D = 297.8501921 + 445267.1114034 * T - 0.0018819 * T * T;
  double M = 357.5291092 + 35999.0502909 * T - 0.0001536 * T * T;
  double Mp = 134.9633964 + 477198.8675055 * T + 0.0087414 * T * T;
  double F = 93.2720950 + 483202.0175233 * T - 0.0036539 * T * T;
  double A1 = 119.75 + 131.849 * T, A2 = 53.09 + 479264.290 * T, A3 = 313.45 + 481266.484 * T;
  double E = 1 - 0.002516 * T - 0.0000074 * T * T;
  double sl = 0, sr = 0, sb = 0;
  for (const MoonTerm &t : ML) {
    double arg = (t.D * D + t.M * M + t.Mp * Mp + t.F * F) * DEG;
    double e = t.M == 0 ? 1 : (t.M == 1 || t.M == -1) ? E : E * E;
    sl += t.l * e * sin(arg);
    sr += t.r * e * cos(arg);
  }
  for (const MoonB &t : MB) {
    double arg = (t.D * D + t.M * M + t.Mp * Mp + t.F * F) * DEG;
    double e = t.M == 0 ? 1 : (t.M == 1 || t.M == -1) ? E : E * E;
    sb += t.b * e * sin(arg);
  }
  sl += 3958 * sin(A1 * DEG) + 1962 * sin((Lp - F) * DEG) + 318 * sin(A2 * DEG);
  sb += -2235 * sin(Lp * DEG) + 382 * sin(A3 * DEG) + 175 * sin((A1 - F) * DEG) + 175 * sin((A1 + F) * DEG) +
        127 * sin((Lp - Mp) * DEG) - 115 * sin((Lp + Mp) * DEG);
  double om = (125.04452 - 1934.136261 * T) * DEG;
  lam = rev(Lp + sl / 1e6 - 0.00478 * sin(om));     // with nutation in longitude
  bet = sb / 1e6;
  distKm = 385000.56 + sr / 1000;
}
double moonLon(double unix) {
  double l, b, r;
  moonEcl(centuries(unix), l, b, r);
  return l;
}

static void eclToEq(double lam, double bet, double eps, double &ra, double &dec) {
  double l = lam * DEG, b = bet * DEG, e = eps * DEG;
  double x = cos(b) * cos(l), y = cos(b) * sin(l), z = sin(b);
  double ye = y * cos(e) - z * sin(e), ze = y * sin(e) + z * cos(e);
  ra = rev(atan2(ye, x) / DEG);
  dec = asin(ze) / DEG;
}

RaDec geocentric(BodyId b, double unix) {
  double T = centuries(unix);
  RaDec r;
  if (b == SUN) {
    double lam, dist;
    sunEcl(T, lam, dist);
    eclToEq(lam, 0, obliquity(T) + 0.00256 * cos((125.04 - 1934.136 * T) * DEG), r.ra, r.dec);
    r.distKm = dist * AU_KM;
    return r;
  }
  if (b == MOON) {
    double lam, bet, d;
    moonEcl(T, lam, bet, d);
    eclToEq(lam, bet, obliquity(T), r.ra, r.dec);
    r.distKm = d;
    return r;
  }
  if (b == EARTH) { r.ra = r.dec = r.distKm = 0; return r; }
  // A planet: its position minus the Earth's (J2000 ecliptic), light time once,
  // then to the J2000 equator and precessed to the equator of date
  int i = planetIndex(b);
  Vec3 e = kepler(2, T), p = kepler(i, T);
  double dx = p.x - e.x, dy = p.y - e.y, dz = p.z - e.z;
  double dist = sqrt(dx * dx + dy * dy + dz * dz);
  p = kepler(i, T - dist * 0.0057755183 / 36525.0);   // AU -> days of light time
  dx = p.x - e.x;
  dy = p.y - e.y;
  dz = p.z - e.z;
  double eps = 23.4392911 * DEG;
  double v[3] = {dx, dy * cos(eps) - dz * sin(eps), dy * sin(eps) + dz * cos(eps)}, w[3];
  double P[3][3];
  precessionMatrix(T, P);
  for (int k = 0; k < 3; k++) w[k] = P[k][0] * v[0] + P[k][1] * v[1] + P[k][2] * v[2];
  double n = sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
  r.ra = rev(atan2(w[1], w[0]) / DEG);
  r.dec = asin(w[2] / n) / DEG;
  r.distKm = n * AU_KM;
  return r;
}

// ── Sidereal time and the horizon ───────────────────────────────────────────
double gmst(double unix) {
  double d = julianDay(unix) - 2451545.0, T = d / 36525.0;
  return rev(280.46061837 + 360.98564736629 * d + 0.000387933 * T * T - T * T * T / 38710000.0);
}

AltAz toHorizon(double ra, double dec, double unix, double lat, double lon) {
  double H = (gmst(unix) + lon - ra) * DEG, la = lat * DEG, d = dec * DEG;
  double s = sin(la) * sin(d) + cos(la) * cos(d) * cos(H);
  AltAz r;
  r.alt = asin(s > 1 ? 1 : s < -1 ? -1 : s) / DEG;
  r.az = rev(atan2(sin(H), cos(H) * sin(la) - tan(d) * cos(la)) / DEG + 180.0);
  return r;
}

AltAz bodyAltAz(BodyId b, double unix, double lat, double lon) {
  RaDec p = geocentric(b, unix);
  AltAz a = toHorizon(p.ra, p.dec, unix, lat, lon);
  if (b == MOON) a.alt -= asin(6378.14 / p.distKm * cos(a.alt * DEG)) / DEG;   // parallax: seen from the surface
  return a;
}

Mat3 horizonMatrix(double unix, double lat, double lon) {
  double P[3][3];
  precessionMatrix(centuries(unix), P);
  double lst = (gmst(unix) + lon) * DEG, la = lat * DEG;
  // equator of date -> horizon (x north, y east, z up)
  double sl = sin(la), cl = cos(la), st = sin(lst), ct = cos(lst);
  double H[3][3] = {{-sl * ct, -sl * st, cl}, {-st, ct, 0}, {cl * ct, cl * st, sl}};
  Mat3 M;
  for (int i = 0; i < 3; i++)
    for (int j = 0; j < 3; j++) M.m[i][j] = H[i][0] * P[0][j] + H[i][1] * P[1][j] + H[i][2] * P[2][j];
  return M;
}

// ── Phases ──────────────────────────────────────────────────────────────────
MoonPhase moonPhase(double unix) {
  double T = centuries(unix), ls, r, lm, bm, dm;
  sunEcl(T, ls, r);
  moonEcl(T, lm, bm, dm);
  double D = rev(lm - ls);
  double c = cos(bm * DEG) * cos(D * DEG);
  MoonPhase p;
  p.lit = (1 - c) / 2;
  p.waxing = D < 180;
  p.age = D / 360.0 * 29.530589;
  return p;
}

static double elong(double unix) { return rev(moonLon(unix) - sunLon(unix)); }

double nextPhase(double from, int q) {
  double target = q * 90.0;
  // how far the Moon still has to go, at about 12.19 degrees a day
  double ahead = rev(target - elong(from));
  if (ahead < 0.5) ahead += 360;
  double t = from + ahead / 12.19 * 86400.0;
  for (int i = 0; i < 8; i++) {              // Newton steps on the elongation
    double d = rev(elong(t) - target + 180) - 180;
    t -= d / 12.19 * 86400.0;
    if (fabs(d) < 1e-5) break;
  }
  return t;
}

double nextCrossing(BodyId b, double from, double hours, double lat, double lon, double alt, bool rising) {
  const double step = 600;
  double t0 = from, a0 = bodyAltAz(b, t0, lat, lon).alt - alt;
  for (double t1 = from + step; t1 <= from + hours * 3600 + 1; t1 += step) {
    double a1 = bodyAltAz(b, t1, lat, lon).alt - alt;
    if (rising ? (a0 < 0 && a1 >= 0) : (a0 >= 0 && a1 < 0)) {
      double lo = t0, hi = t1;
      for (int i = 0; i < 10; i++) {
        double m = (lo + hi) / 2, am = bodyAltAz(b, m, lat, lon).alt - alt;
        if ((am >= 0) == rising) hi = m; else lo = m;
      }
      return (lo + hi) / 2;
    }
    t0 = t1;
    a0 = a1;
  }
  return 0;
}

double separation(double ra1, double dec1, double ra2, double dec2) {
  double c = sin(dec1 * DEG) * sin(dec2 * DEG) + cos(dec1 * DEG) * cos(dec2 * DEG) * cos((ra1 - ra2) * DEG);
  return acos(c > 1 ? 1 : c < -1 ? -1 : c) / DEG;
}

double elongation(BodyId b, double unix) {
  RaDec s = geocentric(SUN, unix), p = geocentric(b, unix);
  return separation(s.ra, s.dec, p.ra, p.dec);
}

double whenSunAt(double lon, double from) {
  double ahead = rev(lon - sunLon(from));
  double t = from + ahead / 0.98564736 * 86400.0;
  for (int i = 0; i < 6; i++) {
    double d = rev(sunLon(t) - lon + 180) - 180;
    t -= d / 0.98564736 * 86400.0;
    if (fabs(d) < 1e-6) break;
  }
  return t;
}
