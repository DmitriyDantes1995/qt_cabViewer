
#include <math.h>
#include "TransMercator.h"

#define EPS10 1.e-10
#define FC1 1.
#define FC2 .5
#define FC3 .16666666666666666666
#define FC4 .08333333333333333333
#define FC5 .05
#define FC6 .03333333333333333333
#define FC7 .02380952380952380952
#define FC8 .01785714285714285714

#define PI      3.14159265358979323846
#define SPI     3.14159265359
#define HALFPI  1.5707963267948966
#define TWOPI   6.2831853071795864769

/* meridinal distance for ellipsoid and inverse
**  8th degree - accurate to < 1e-5 meters when used in conjuction
**    with typical major axis values.
**  Inverse determines phi to EPS (1e-11) radians, about 1e-6 seconds.
*/
#define C00 1.
#define C02 .25
#define C04 .046875
#define C06 .01953125
#define C08 .01068115234375
#define C22 .75
#define C44 .46875
#define C46 .01302083333333333333
#define C48 .00712076822916666666
#define C66 .36458333333333333333
#define C68 .00569661458333333333
#define C88 .3076171875
#define EPS 1e-11
#define MAX_ITER 10

struct Cartesian { double x, y; };
struct Geodesic { double phi, lam; };

double mlfn(double phi, double sphi, double cphi, double *en) {
  cphi *= sphi;
  sphi *= sphi;
  return(en[0] * phi - cphi * (en[1] + sphi*(en[2]
    + sphi*(en[3] + sphi*en[4]))));
}

double inv_mlfn(double arg, double es, double *en) {
  double s, t, phi, k = 1./(1.-es);
  int i;

  phi = arg;
  for (i = MAX_ITER; i ; --i) {
    s = sin(phi);
    t = 1. - es * s * s;
    phi -= t = (mlfn(phi, s, cos(phi), en) - arg) * (t * sqrt(t)) * k;
    if (fabs(t) < EPS)
      return phi;
  }
  return phi;
}

double adjlon (double lon) {
  if (fabs(lon) <= SPI) return( lon );
  lon += PI;  /* adjust to 0..2pi rad */
  lon -= TWOPI * floor(lon / TWOPI); /* remove integral # of 'revolutions'*/
  lon -= PI;  /* adjust back to -pi..pi rad */
  return lon;
}

TransMercator::TransMercator(): mInitialized(false) {
  a = 0.;
  es = e = 0.;
  esp = 0;
  for (int i = 0; i < EN_SIZE; ++i) en[i] = 0.;
  ml0 = 0;
  ra = 0;
  one_es = 0;
  to_meter = fr_meter = 1;
  lam0 = phi0 = 0;
  k0 = 1;
  x0 = y0 = 0;
}

bool TransMercator::init(const CoordSys cs, int zone, double lam) {
  mInitialized = false;
  if (cs != SK42 && cs != UTM)
    return mInitialized;

  // параметры эллипсоида
  double rf;
  if (cs == UTM) {
    a  = 6378137.0;
    rf = 298.257223563;
    k0 = 0.9996;
  } else if (cs == SK42) {
    a  = 6378245.0;
    rf = 298.3;
    k0 = 1;
  }
  es = 1. / rf;
  es = es * (2. - es);
  ra = 1/a;

  double t;
  en[0] = C00 - es * (C02 + es * (C04 + es * (C06 + es * C08)));
  en[1] = es * (C22 - es * (C04 + es * (C06 + es * C08)));
  en[2] = (t = es * es) * (C44 - es * (C46 + es * C48));
  en[3] = (t *= es) * (C66 - es * C68);
  en[4] = t * es * C88;

  // вычисление номера зоны, если он не задан
  if (zone <= 0 || zone > 60) {
    lam = adjlon(lam);
    if (cs == UTM) lam += PI;
    zone = floor(lam * 30. / PI) + 1;
    if (zone < 1)
      zone = 1;
    else if (zone > 60)
      zone = 60;
  }
  mZone = zone;

  fr_meter = 1;  to_meter = 1;
  x0 = 500000;
  if (cs == SK42) x0 += zone * 1e6;
  y0 = 0;

  lam0 = (zone - 0.5) * PI / 30.;
  if (cs == UTM) lam0 -= PI;
  //  const int zoneRef = (cs == SK42) ? 0 : 30;
  //  lam0 = ((zone - zoneRef - 1) * 6 + 3) * PI / 180.;

  phi0 = 0.;
  ml0 = mlfn(phi0, sin(phi0), cos(phi0), en);
  esp = es / (1. - es);
  mInitialized = true;
  return mInitialized;
}

bool TransMercator::bl2xy(const double& phi, const double& lam, double& x, double& y) {
  Geodesic lp = { phi, lam };

  if ((!mInitialized) || (fabs(lp.phi) > HALFPI) || (fabs(lp.lam) > PI)) {
    x = HUGE_VAL;
    y = HUGE_VAL;
    return false;
  } else {
    Cartesian xy;
    double al, als, n, cosphi, sinphi, t;
    lp.lam -= lam0; /* compute del lp.lam */

    sinphi = sin(lp.phi); cosphi = cos(lp.phi);
    t = fabs(cosphi) > 1e-10 ? sinphi/cosphi : 0.;
    t *= t;
    al = cosphi * lp.lam;
    als = al * al;
    al /= sqrt(1. - es * sinphi * sinphi);
    n = esp * cosphi * cosphi;
    xy.x = k0 * al * (FC1 +
      FC3 * als * (1. - t + n +
      FC5 * als * (5. + t * (t - 18.) + n * (14. - 58. * t)
      + FC7 * als * (61. + t * ( t * (179. - t) - 479. ) )
      )));
    xy.y = k0 * (mlfn(lp.phi, sinphi, cosphi, en) - ml0 +
      sinphi * al * lp.lam * FC2 * ( 1. +
      FC4 * als * (5. - t + n * (9. + 4. * n) +
      FC6 * als * (61. + t * (t - 58.) + n * (270. - 330 * t)
      + FC8 * als * (1385. + t * ( t * (543. - t) - 3111.) )
      ))));

    // adjust for major axis and easting/northings
    xy.x = fr_meter * (a * xy.x + x0);
    xy.y = fr_meter * (a * xy.y + y0);
    x = xy.y;  y = xy.x;  // swap
    return true;
  }
}

bool TransMercator::xy2bl(const double& x, const double& y, double& phi, double& lam) {
  if (mInitialized) {
    Cartesian xy = { y, x };  //swap
    Geodesic lp;
    double n, con, cosphi, d, ds, sinphi, t;
    xy.x = (xy.x * to_meter - x0) * ra; /* descale and de-offset */
    xy.y = (xy.y * to_meter - y0) * ra;

    lp.phi = inv_mlfn(ml0 + xy.y / k0, es, en);
    if (fabs(lp.phi) >= HALFPI) {
      lp.phi = xy.y < 0. ? -HALFPI : HALFPI;
      lp.lam = 0.;
    } else {
      sinphi = sin(lp.phi);
      cosphi = cos(lp.phi);
      t = fabs(cosphi) > 1e-10 ? sinphi/cosphi : 0.;
      n = esp * cosphi * cosphi;
      con = 1. - es * sinphi * sinphi;
      d = xy.x * sqrt(con) / k0;
      con *= t;
      t *= t;
      ds = d * d;
      lp.phi -= (con * ds / (1.-es)) * FC2 * (1. -
        ds * FC4 * (5. + t * (3. - 9. *  n) + n * (1. - 4 * n) -
        ds * FC6 * (61. + t * (90. - 252. * n +
          45. * t) + 46. * n
         - ds * FC8 * (1385. + t * (3633. + t * (4095. + 1574. * t)) )
        )));
      lp.lam = d*(FC1 -
        ds*FC3*(1. + 2.*t + n -
        ds*FC5*(5. + t*(28. + 24.*t + 8.*n) + 6.*n
         - ds * FC7 * (61. + t * (662. + t * (1320. + 720. * t)) )
      ))) / cosphi;
    }
    lp.lam += lam0;
    phi = lp.phi;
    lam = adjlon(lp.lam);
    return true;
  } else return false;
}

