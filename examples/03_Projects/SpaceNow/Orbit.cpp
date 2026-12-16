// Orbit.cpp - SGP4 (near-Earth part), look angles, the Sun and visible passes.
// See Orbit.h. Constants are WGS-72, the ones the TLEs are made with.
#include "Orbit.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const double PI2 = 6.283185307179586, DEG = 0.017453292519943295;
static const double RE = 6378.135, XKE = 0.07436691613317342;   // WGS-72: km, sqrt(mu)/RE^1.5 per minute
static const double J2 = 0.001082616, J3 = -0.00000253881, J4 = -0.00000165597, J3OJ2 = J3 / J2;
static const double X2O3 = 2.0 / 3.0;

double julian(double unix) { return unix / 86400.0 + 2440587.5; }

// Greenwich sidereal angle, radians (IAU 1982, as SGP4 uses)
static double gmst(double unix) {
  double tut1 = (julian(unix) - 2451545.0) / 36525.0;
  double t = -6.2e-6 * tut1 * tut1 * tut1 + 0.093104 * tut1 * tut1 + (876600.0 * 3600 + 8640184.812866) * tut1 +
             67310.54841;
  t = fmod(t * DEG / 240.0, PI2);
  return t < 0 ? t + PI2 : t;
}

// ── TLE ─────────────────────────────────────────────────────────────────────
static double field(const char *line, int from, int len) {   // columns, 1-based like the format
  char b[24];
  if (len > 23) len = 23;
  memcpy(b, line + from - 1, len);
  b[len] = 0;
  return atof(b);
}
// "-11606-4" -> -0.11606e-4 (the TLE's implied decimal point)
static double expField(const char *line, int from) {
  char b[16];
  memcpy(b, line + from - 1, 8);
  b[8] = 0;
  char m[12];
  int k = 0;
  const char *p = b;
  while (*p == ' ') p++;
  if (*p == '-' || *p == '+') m[k++] = *p++;
  m[k++] = '0';
  m[k++] = '.';
  while (*p >= '0' && *p <= '9' && k < 10) m[k++] = *p++;
  m[k] = 0;
  double v = atof(m);
  int e = atoi(p);
  return v * pow(10.0, e);
}
static bool checksum(const char *l) {
  int sum = 0;
  for (int i = 0; i < 68; i++) {
    if (l[i] >= '0' && l[i] <= '9') sum += l[i] - '0';
    else if (l[i] == '-') sum++;
  }
  return l[68] - '0' == sum % 10;
}

bool tleParse(Tle &t, const char *name, const char *l1, const char *l2) {
  t.ok = false;
  if (strlen(l1) < 69 || strlen(l2) < 69 || l1[0] != '1' || l2[0] != '2') return false;
  if (!checksum(l1) || !checksum(l2)) return false;
  snprintf(t.name, sizeof t.name, "%s", name ? name : "");
  for (int i = (int)strlen(t.name) - 1; i >= 0 && t.name[i] == ' '; i--) t.name[i] = 0;

  int yy = (int)field(l1, 19, 2);
  double day = field(l1, 21, 12);
  int year = yy < 57 ? 2000 + yy : 1900 + yy;
  // Unix time of 1 January of that year, 00:00 UTC
  long days = 0;
  for (int y = 1970; y < year; y++) days += (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0)) ? 366 : 365;
  t.epoch = (days + day - 1.0) * 86400.0;

  t.bstar = expField(l1, 54);
  t.inclo = field(l2, 9, 8) * DEG;
  t.nodeo = field(l2, 18, 8) * DEG;
  char e[12] = "0.";
  memcpy(e + 2, l2 + 26, 7);
  e[9] = 0;
  t.ecco = atof(e);
  t.argpo = field(l2, 35, 8) * DEG;
  t.mo = field(l2, 44, 8) * DEG;
  t.noKozai = field(l2, 53, 11) * PI2 / 1440.0;   // rad per minute

  // ── initl ──
  double eccsq = t.ecco * t.ecco, omeosq = 1 - eccsq, rteosq = sqrt(omeosq);
  double cosio = cos(t.inclo), cosio2 = cosio * cosio;
  double ak = pow(XKE / t.noKozai, X2O3);
  double d1 = 0.75 * J2 * (3 * cosio2 - 1) / (rteosq * omeosq);
  double del = d1 / (ak * ak);
  double adel = ak * (1 - del * del - del * (1.0 / 3 + 134 * del * del / 81));
  del = d1 / (adel * adel);
  t.noUnkozai = t.noKozai / (1 + del);
  t.ao = pow(XKE / t.noUnkozai, X2O3);
  double sinio = sin(t.inclo), po = t.ao * omeosq;
  t.con42 = 1 - 5 * cosio2;
  t.con41 = -t.con42 - cosio2 - cosio2;
  double posq = po * po, rp = t.ao * (1 - t.ecco);
  if (PI2 / t.noUnkozai >= 225) return false;   // deep space: not handled here

  // ── sgp4init, near Earth ──
  double ss = 78 / RE + 1, qzms2t = pow((120 - 78) / RE, 4);
  t.isimp = rp < 220 / RE + 1;
  double sfour = ss, qzms24 = qzms2t, perige = (rp - 1) * RE;
  if (perige < 156) {
    sfour = perige < 98 ? 20 : perige - 78;
    qzms24 = pow((120 - sfour) / RE, 4);
    sfour = sfour / RE + 1;
  }
  double pinvsq = 1 / posq, tsi = 1 / (t.ao - sfour);
  t.eta = t.ao * t.ecco * tsi;
  double etasq = t.eta * t.eta, eeta = t.ecco * t.eta, psisq = fabs(1 - etasq);
  double coef = qzms24 * pow(tsi, 4), coef1 = coef / pow(psisq, 3.5);
  double cc2 = coef1 * t.noUnkozai *
               (t.ao * (1 + 1.5 * etasq + eeta * (4 + etasq)) +
                0.375 * J2 * tsi / psisq * t.con41 * (8 + 3 * etasq * (8 + etasq)));
  t.cc1 = t.bstar * cc2;
  double cc3 = t.ecco > 1e-4 ? -2 * coef * tsi * J3OJ2 * t.noUnkozai * sinio / t.ecco : 0;
  t.x1mth2 = 1 - cosio2;
  t.cc4 = 2 * t.noUnkozai * coef1 * t.ao * omeosq *
          (t.eta * (2 + 0.5 * etasq) + t.ecco * (0.5 + 2 * etasq) -
           J2 * tsi / (t.ao * psisq) *
               (-3 * t.con41 * (1 - 2 * eeta + etasq * (1.5 - 0.5 * eeta)) +
                0.75 * t.x1mth2 * (2 * etasq - eeta * (1 + etasq)) * cos(2 * t.argpo)));
  t.cc5 = 2 * coef1 * t.ao * omeosq * (1 + 2.75 * (etasq + eeta) + eeta * etasq);
  double cosio4 = cosio2 * cosio2;
  double temp1 = 1.5 * J2 * pinvsq * t.noUnkozai, temp2 = 0.5 * temp1 * J2 * pinvsq,
         temp3 = -0.46875 * J4 * pinvsq * pinvsq * t.noUnkozai;
  t.mdot = t.noUnkozai + 0.5 * temp1 * rteosq * t.con41 + 0.0625 * temp2 * rteosq * (13 - 78 * cosio2 + 137 * cosio4);
  t.argpdot = -0.5 * temp1 * t.con42 + 0.0625 * temp2 * (7 - 114 * cosio2 + 395 * cosio4) +
              temp3 * (3 - 36 * cosio2 + 49 * cosio4);
  double xhdot1 = -temp1 * cosio;
  t.nodedot = xhdot1 + (0.5 * temp2 * (4 - 19 * cosio2) + 2 * temp3 * (3 - 7 * cosio2)) * cosio;
  t.omgcof = t.bstar * cc3 * cos(t.argpo);
  t.xmcof = t.ecco > 1e-4 ? -X2O3 * coef * t.bstar / eeta : 0;
  t.nodecf = 3.5 * omeosq * xhdot1 * t.cc1;
  t.t2cof = 1.5 * t.cc1;
  t.xlcof = fabs(cosio + 1) > 1.5e-12 ? -0.25 * J3OJ2 * sinio * (3 + 5 * cosio) / (1 + cosio)
                                      : -0.25 * J3OJ2 * sinio * (3 + 5 * cosio) / 1.5e-12;
  t.aycof = -0.5 * J3OJ2 * sinio;
  t.delmo = pow(1 + t.eta * cos(t.mo), 3);
  t.sinmao = sin(t.mo);
  t.x7thm1 = 7 * cosio2 - 1;
  t.d2 = t.d3 = t.d4 = t.t3cof = t.t4cof = t.t5cof = 0;
  if (!t.isimp) {
    double cc1sq = t.cc1 * t.cc1;
    t.d2 = 4 * t.ao * tsi * cc1sq;
    double temp = t.d2 * tsi * t.cc1 / 3;
    t.d3 = (17 * t.ao + sfour) * temp;
    t.d4 = 0.5 * temp * t.ao * tsi * (221 * t.ao + 31 * sfour) * t.cc1;
    t.t3cof = t.d2 + 2 * cc1sq;
    t.t4cof = 0.25 * (3 * t.d3 + t.cc1 * (12 * t.d2 + 10 * cc1sq));
    t.t5cof = 0.2 * (3 * t.d4 + 12 * t.cc1 * t.d3 + 6 * t.d2 * t.d2 + 15 * cc1sq * (2 * t.d2 + cc1sq));
  }
  t.ok = true;
  return true;
}

bool tleParseText(Tle &t, const char *text) {
  // up to three lines; the element lines start with "1 " and "2 "
  char lines[3][80];
  int n = 0;
  const char *p = text;
  while (*p && n < 3) {
    const char *e = p;
    while (*e && *e != '\n' && *e != '\r') e++;
    int len = (int)(e - p);
    if (len > 0) {
      if (len > 79) len = 79;
      memcpy(lines[n], p, len);
      lines[n][len] = 0;
      n++;
    }
    p = e;
    while (*p == '\n' || *p == '\r') p++;
  }
  if (n == 3) return tleParse(t, lines[0], lines[1], lines[2]);
  if (n == 2) return tleParse(t, "", lines[0], lines[1]);
  return false;
}

// ── SGP4 ────────────────────────────────────────────────────────────────────
// Position and velocity (TEME, km and km/s) at minutes since the epoch
static bool sgp4(const Tle &t, double tsince, double r[3], double v[3]) {
  double xmdf = t.mo + t.mdot * tsince;
  double argpdf = t.argpo + t.argpdot * tsince;
  double nodedf = t.nodeo + t.nodedot * tsince;
  double argpm = argpdf, mm = xmdf, t2 = tsince * tsince;
  double nodem = nodedf + t.nodecf * t2;
  double tempa = 1 - t.cc1 * tsince, tempe = t.bstar * t.cc4 * tsince, templ = t.t2cof * t2;
  if (!t.isimp) {
    double delomg = t.omgcof * tsince;
    double delmtemp = 1 + t.eta * cos(xmdf);
    double delm = t.xmcof * (delmtemp * delmtemp * delmtemp - t.delmo);
    double temp = delomg + delm;
    mm = xmdf + temp;
    argpm = argpdf - temp;
    double t3 = t2 * tsince, t4 = t3 * tsince;
    tempa = tempa - t.d2 * t2 - t.d3 * t3 - t.d4 * t4;
    tempe = tempe + t.bstar * t.cc5 * (sin(mm) - t.sinmao);
    templ = templ + t.t3cof * t3 + t4 * (t.t4cof + tsince * t.t5cof);
  }
  double nm = t.noUnkozai, em = t.ecco;
  double am = pow(XKE / nm, X2O3) * tempa * tempa;
  nm = XKE / pow(am, 1.5);
  em = em - tempe;
  if (em >= 1 || em < -0.001 || am < 0.95) return false;   // decayed or bad elements
  if (em < 1e-6) em = 1e-6;
  mm = mm + t.noUnkozai * templ;
  double xlm = mm + argpm + nodem;
  nodem = fmod(nodem, PI2);
  argpm = fmod(argpm, PI2);
  xlm = fmod(xlm, PI2);
  mm = fmod(xlm - argpm - nodem, PI2);

  double sinip = sin(t.inclo), cosip = cos(t.inclo);
  double axnl = em * cos(argpm);
  double temp = 1 / (am * (1 - em * em));
  double aynl = em * sin(argpm) + temp * t.aycof;
  double xl = mm + argpm + nodem + temp * t.xlcof * axnl;
  double u = fmod(xl - nodem, PI2);
  double eo1 = u, tem5 = 9999.9, sineo1 = 0, coseo1 = 0;
  for (int k = 0; fabs(tem5) >= 1e-12 && k < 10; k++) {   // Kepler's equation
    sineo1 = sin(eo1);
    coseo1 = cos(eo1);
    tem5 = 1 - coseo1 * axnl - sineo1 * aynl;
    tem5 = (u - aynl * coseo1 + axnl * sineo1 - eo1) / tem5;
    if (fabs(tem5) >= 0.95) tem5 = tem5 > 0 ? 0.95 : -0.95;
    eo1 += tem5;
  }
  double ecose = axnl * coseo1 + aynl * sineo1, esine = axnl * sineo1 - aynl * coseo1;
  double el2 = axnl * axnl + aynl * aynl, pl = am * (1 - el2);
  if (pl < 0) return false;
  double rl = am * (1 - ecose), rdotl = sqrt(am) * esine / rl, rvdotl = sqrt(pl) / rl;
  double betal = sqrt(1 - el2);
  temp = esine / (1 + betal);
  double sinu = am / rl * (sineo1 - aynl - axnl * temp);
  double cosu = am / rl * (coseo1 - axnl + aynl * temp);
  double su = atan2(sinu, cosu);
  double sin2u = (cosu + cosu) * sinu, cos2u = 1 - 2 * sinu * sinu;
  temp = 1 / pl;
  double temp1 = 0.5 * J2 * temp, temp2 = temp1 * temp;
  double mrt = rl * (1 - 1.5 * temp2 * betal * t.con41) + 0.5 * temp1 * t.x1mth2 * cos2u;
  su = su - 0.25 * temp2 * t.x7thm1 * sin2u;
  double xnode = nodem + 1.5 * temp2 * cosip * sin2u;
  double xinc = t.inclo + 1.5 * temp2 * cosip * sinip * cos2u;
  double mvt = rdotl - nm * temp1 * t.x1mth2 * sin2u / XKE;
  double rvdot = rvdotl + nm * temp1 * (t.x1mth2 * cos2u + 1.5 * t.con41) / XKE;
  double sinsu = sin(su), cossu = cos(su), snod = sin(xnode), cnod = cos(xnode), sini = sin(xinc), cosi = cos(xinc);
  double xmx = -snod * cosi, xmy = cnod * cosi;
  double ux = xmx * sinsu + cnod * cossu, uy = xmy * sinsu + snod * cossu, uz = sini * sinsu;
  double vx = xmx * cossu - cnod * sinsu, vy = xmy * cossu - snod * sinsu, vz = sini * cossu;
  const double vkms = RE * XKE / 60.0;
  r[0] = mrt * ux * RE;
  r[1] = mrt * uy * RE;
  r[2] = mrt * uz * RE;
  v[0] = (mvt * ux + rvdot * vx) * vkms;
  v[1] = (mvt * uy + rvdot * vy) * vkms;
  v[2] = (mvt * uz + rvdot * vz) * vkms;
  return mrt >= 1;
}

// ── Earth shape (WGS-84 for places) ─────────────────────────────────────────
static const double A84 = 6378.137, E2 = 0.00669437999014;

static void geodeticOf(double x, double y, double z, double &lat, double &lon, double &alt) {
  lon = atan2(y, x);
  double p = sqrt(x * x + y * y);
  double la = atan2(z, p * (1 - E2)), n = A84, h = 0;
  for (int i = 0; i < 6; i++) {
    double s = sin(la);
    n = A84 / sqrt(1 - E2 * s * s);
    h = p / cos(la) - n;
    la = atan2(z, p * (1 - E2 * n / (n + h)));
  }
  lat = la / DEG;
  lon = lon / DEG;
  alt = h;
}
static void ecefOf(double lat, double lon, double alt, double out[3]) {
  double la = lat * DEG, lo = lon * DEG, s = sin(la);
  double n = A84 / sqrt(1 - E2 * s * s);
  out[0] = (n + alt) * cos(la) * cos(lo);
  out[1] = (n + alt) * cos(la) * sin(lo);
  out[2] = (n * (1 - E2) + alt) * s;
}

bool satAt(const Tle &t, double unix, SatState &s) {
  if (!t.ok) return false;
  double r[3], v[3];
  if (!sgp4(t, (unix - t.epoch) / 60.0, r, v)) return false;
  double g = gmst(unix), c = cos(g), sn = sin(g);
  s.eci[0] = r[0];
  s.eci[1] = r[1];
  s.eci[2] = r[2];
  s.x = c * r[0] + sn * r[1];
  s.y = -sn * r[0] + c * r[1];
  s.z = r[2];
  geodeticOf(s.x, s.y, s.z, s.lat, s.lon, s.altKm);
  s.speedKmh = sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]) * 3600.0;
  return true;
}

Look lookAt(const Observer &o, const SatState &s) {
  double ob[3];
  ecefOf(o.lat, o.lon, o.altKm, ob);
  double rx = s.x - ob[0], ry = s.y - ob[1], rz = s.z - ob[2];
  double la = o.lat * DEG, lo = o.lon * DEG;
  double sla = sin(la), cla = cos(la), slo = sin(lo), clo = cos(lo);
  double south = sla * clo * rx + sla * slo * ry - cla * rz;
  double east = -slo * rx + clo * ry;
  double up = cla * clo * rx + cla * slo * ry + sla * rz;
  Look l;
  l.rangeKm = sqrt(rx * rx + ry * ry + rz * rz);
  l.el = asin(up / l.rangeKm) / DEG;
  l.az = atan2(east, -south) / DEG;
  if (l.az < 0) l.az += 360;
  return l;
}

double rangeKm(const Observer &o, const SatState &s) { return lookAt(o, s).rangeKm; }

double groundKm(double lat1, double lon1, double lat2, double lon2) {
  double a = sin((lat2 - lat1) * DEG / 2), b = sin((lon2 - lon1) * DEG / 2);
  double h = a * a + cos(lat1 * DEG) * cos(lat2 * DEG) * b * b;
  return 2 * 6371.0 * asin(sqrt(h > 1 ? 1 : h));
}

// ── The Sun (low precision, about 0.01 degree) ──────────────────────────────
static void sunRaDec(double unix, double &ra, double &dec) {
  double n = julian(unix) - 2451545.0;
  double L = fmod(280.460 + 0.9856474 * n, 360) * DEG, g = fmod(357.528 + 0.9856003 * n, 360) * DEG;
  double lam = L + (1.915 * sin(g) + 0.020 * sin(2 * g)) * DEG;
  double eps = (23.439 - 0.0000004 * n) * DEG;
  ra = atan2(cos(eps) * sin(lam), cos(lam));
  dec = asin(sin(eps) * sin(lam));
}
void sunVectorEci(double unix, double v[3]) {
  double ra, dec;
  sunRaDec(unix, ra, dec);
  v[0] = cos(dec) * cos(ra);
  v[1] = cos(dec) * sin(ra);
  v[2] = sin(dec);
}
void sunSubPoint(double unix, double &lat, double &lon) {
  double ra, dec;
  sunRaDec(unix, ra, dec);
  lat = dec / DEG;
  lon = fmod((ra - gmst(unix)) / DEG + 540.0, 360.0) - 180.0;
}
double sunElevation(double unix, double lat, double lon) {
  double sl, so;
  sunSubPoint(unix, sl, so);
  double c = sin(lat * DEG) * sin(sl * DEG) + cos(lat * DEG) * cos(sl * DEG) * cos((lon - so) * DEG);
  return asin(c > 1 ? 1 : c < -1 ? -1 : c) / DEG;
}
bool satSunlit(const SatState &s, double unix) {
  double u[3];
  sunVectorEci(unix, u);
  double proj = s.eci[0] * u[0] + s.eci[1] * u[1] + s.eci[2] * u[2];
  if (proj > 0) return true;
  double px = s.eci[0] - proj * u[0], py = s.eci[1] - proj * u[1], pz = s.eci[2] - proj * u[2];
  return sqrt(px * px + py * py + pz * pz) > RE;   // Earth's shadow as a cylinder
}

// ── Visible passes ──────────────────────────────────────────────────────────
int findPasses(const Tle &t, const Observer &o, double from, double to, Pass *out, int max, double minEl,
               void (*yield)()) {
  int n = 0;
  double tt = from;
  SatState s;
  int calls = 0;
  while (tt < to && n < max) {
    if (yield && ++calls % 64 == 0) yield();
    if (!satAt(t, tt, s)) return n;
    double el = lookAt(o, s).el;
    if (el < 0) {   // below the horizon: jump ahead, further the deeper it is
      double step = -el * 8;
      tt += step < 20 ? 20 : step > 300 ? 300 : step;
      continue;
    }
    // Above the horizon: walk back to where it rose, then through the pass in 5 s steps
    double rise = tt;
    for (int i = 0; i < 24; i++) {
      if (!satAt(t, rise - 5, s) || lookAt(o, s).el < 0) break;
      rise -= 5;
    }
    Pass p;
    bool in = false;
    double x = rise;
    for (; x < rise + 3600; x += 5) {
      if (yield && ++calls % 64 == 0) yield();
      if (!satAt(t, x, s)) break;
      Look l = lookAt(o, s);
      if (l.el < 0) break;
      bool vis = l.el >= minEl && satSunlit(s, x) && sunElevation(x, o.lat, o.lon) < -6;
      if (vis) {
        if (!in && !p.visible) {
          p.visible = true;
          p.start = x;
          p.startAz = (float)l.az;
        }
        in = true;
        p.end = x;
        p.endAz = (float)l.az;
        if (l.el > p.maxEl) {
          p.maxEl = l.el;
          p.maxAt = x;
          p.maxAz = (float)l.az;
        }
      } else {
        in = false;
      }
    }
    if (p.visible && p.end - p.start >= 30 && p.start >= from) out[n++] = p;
    tt = x + 600;   // the next pass is at least an orbit away; 10 minutes is safe
  }
  return n;
}

const char *compass16(double az) {
  static const char *N[16] = {"N", "NNE", "NE", "ENE", "E", "ESE", "SE", "SSE",
                              "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW"};
  int i = (int)floor(fmod(az + 11.25 + 360, 360) / 22.5) & 15;
  return N[i];
}
const char *compass8(double az) {
  static const char *N[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  int i = (int)floor(fmod(az + 22.5 + 360, 360) / 45) & 7;
  return N[i];
}
