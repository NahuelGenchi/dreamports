/*
 * The pictures of the label rows behind the launcher, drawn here as dreamports.net draws them, byte
 * for byte, with no website asked. This is src/scripts/label-scenes/ (kit.mjs, sprites.mjs,
 * parts.mjs, nature.mjs, world.mjs, index.mjs, invite.mjs, steady.mjs) and
 * src/scripts/label-rows.mjs written again in C, a function for a function and in the same order,
 * so a change there is made here the same way. tools/test/launcher-label-scenes.test.mjs draws
 * every kind both ways and fails on one byte of difference.
 *
 * What keeps the two the same:
 *
 * - Every number is a double, as every number is in JavaScript, and each sum is written in the
 *   order JavaScript works it out. Math.round, the remainder, the whole-number operators and the
 *   clamped bytes of a picture each have a function below that does what JavaScript does.
 * - JavaScript works out a call's arguments from left to right, and C leaves the order to the
 *   compiler. So wherever two draws from the random numbers stand in one call there, each is
 *   named here on a line of its own, first to last.
 * - The browser's sine, cosine, arcsine, exponential and power are its own, not the computer's:
 *   V8 carries fdlibm. A computer's own library may round the last place differently, which can
 *   move a pixel, so those five are carried here too (see the notice below), and Math.hypot is
 *   written as V8 writes it. Only the square root, floor, ceil, fabs, fmod and ldexp come from the
 *   C library, and those are exact everywhere.
 * - Nothing here may be worked out with fused multiply-adds, which round once where JavaScript
 *   rounds twice: the launcher is built with -ffp-contract=off, and the line below says the same
 *   to a compiler that would fuse them without being asked.
 *
 * Pure C11, zero SDL3 headers.
 *
 * SPDX-License-Identifier: MIT
 */

#include "label_scenes.h"

#include <math.h>
#include <setjmp.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#endif

typedef double num;

#define PI 3.141592653589793
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

/* ---------- JavaScript's numbers ---------- */

/* Math.round: the nearest whole number, a half going up */
static num jround(num x) {
  num r = floor(x);
  return x - r >= 0.5 ? r + 1 : r;
}

/* the % operator, whose result takes the sign of what is divided */
static num mod(num a, num b) {
  return fmod(a, b);
}

static num mx(num a, num b) {
  return a > b ? a : b;
}

static num mn(num a, num b) {
  return a < b ? a : b;
}

/* what the whole-number operators (&, |, >>) and an array's index make of a number: its whole part,
   toward zero, and nothing for what isn't a number */
static int to_int(num v) {
  if (!(v == v) || v >= 2147483648.0 || v <= -2147483649.0) return 0;
  return (int)v;
}

/*
 * The five functions below are fdlibm's, as V8 carries them in src/base/ieee754.cc, which is what
 * Math.sin, Math.cos, Math.asin, Math.exp and the ** operator run in Chrome and in Node.
 *
 * ====================================================
 * Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.
 *
 * Developed at SunSoft, a Sun Microsystems, Inc. business.
 * Permission to use, copy, modify, and distribute this
 * software is freely granted, provided that this notice
 * is preserved.
 * ====================================================
 */

static int32_t fd_hi(double x) {
  uint64_t u;
  memcpy(&u, &x, 8);
  return (int32_t)(uint32_t)(u >> 32);
}

static uint32_t fd_lo(double x) {
  uint64_t u;
  memcpy(&u, &x, 8);
  return (uint32_t)u;
}

static double fd_make(int32_t hi, uint32_t lo) {
  uint64_t u = ((uint64_t)(uint32_t)hi << 32) | lo;
  double x;
  memcpy(&x, &u, 8);
  return x;
}

static double fd_set_hi(double x, int32_t hi) {
  return fd_make(hi, fd_lo(x));
}

static double fd_set_lo(double x, uint32_t lo) {
  return fd_make(fd_hi(x), lo);
}

/* __kernel_sin */
static double fd_kernel_sin(double x, double y, int iy) {
  static const double S1 = -1.66666666666666324348e-01, S2 = 8.33333333332248946124e-03, S3 = -1.98412698298579493134e-04,
                      S4 = 2.75573137070700676789e-06, S5 = -2.50507602534068634195e-08, S6 = 1.58969099521155010221e-10;
  double z, r, v;
  int32_t ix = fd_hi(x) & 0x7fffffff;
  if (ix < 0x3e400000) {
    if ((int)x == 0) return x;
  }
  z = x * x;
  v = z * x;
  r = S2 + z * (S3 + z * (S4 + z * (S5 + z * S6)));
  if (iy == 0) return x + v * (S1 + z * r);
  return x - ((z * (0.5 * y - v * r) - y) - v * S1);
}

/* __kernel_cos */
static double fd_kernel_cos(double x, double y) {
  static const double C1 = 4.16666666666666019037e-02, C2 = -1.38888888888741095749e-03, C3 = 2.48015872894767294178e-05,
                      C4 = -2.75573143513906633035e-07, C5 = 2.08757232129817482790e-09, C6 = -1.13596475577881948265e-11;
  double a, iz, z, r, qx;
  int32_t ix = fd_hi(x) & 0x7fffffff;
  if (ix < 0x3e400000) {
    if ((int)x == 0) return 1.0;
  }
  z = x * x;
  r = z * (C1 + z * (C2 + z * (C3 + z * (C4 + z * (C5 + z * C6)))));
  if (ix < 0x3FD33333) return 1.0 - (0.5 * z - (z * r - x * y));
  if (ix > 0x3fe90000) qx = 0.28125;
  else qx = fd_make(ix - 0x00200000, 0);
  iz = 0.5 * z - qx;
  a = 1.0 - qx;
  return a - (iz - (z * r - x * y));
}

/*
 * __ieee754_rem_pio2, for angles up to 2^19 quarter turns. The scenes' angles are a few hundred at
 * most. Past that fdlibm goes on to a table of the digits of pi, which is left out here, and such
 * an angle is given no sine.
 */
static int fd_rem_pio2(double x, double *y) {
  static const int32_t npio2_hw[] = {
    0x3FF921FB, 0x400921FB, 0x4012D97C, 0x401921FB, 0x401F6A7A, 0x4022D97C, 0x4025FDBB, 0x402921FB,
    0x402C463A, 0x402F6A7A, 0x4031475C, 0x4032D97C, 0x40346B9C, 0x4035FDBB, 0x40378FDB, 0x403921FB,
    0x403AB41B, 0x403C463A, 0x403DD85A, 0x403F6A7A, 0x40407E4C, 0x4041475C, 0x4042106C, 0x4042D97C,
    0x4043A28C, 0x40446B9C, 0x404534AC, 0x4045FDBB, 0x4046C6CB, 0x40478FDB, 0x404858EB, 0x404921FB,
  };
  static const double invpio2 = 6.36619772367581382433e-01, pio2_1 = 1.57079632673412561417e+00, pio2_1t = 6.07710050650619224932e-11,
                      pio2_2 = 6.07710050630396597660e-11, pio2_2t = 2.02226624879595063154e-21, pio2_3 = 2.02226624871116645580e-21,
                      pio2_3t = 8.47842766036889956997e-32;
  double z, w, t, r, fn;
  int32_t i, j, n, ix, hx = fd_hi(x);
  ix = hx & 0x7fffffff;
  if (ix <= 0x3fe921fb) {
    y[0] = x;
    y[1] = 0;
    return 0;
  }
  if (ix < 0x4002d97c) {
    if (hx > 0) {
      z = x - pio2_1;
      if (ix != 0x3ff921fb) {
        y[0] = z - pio2_1t;
        y[1] = (z - y[0]) - pio2_1t;
      } else {
        z -= pio2_2;
        y[0] = z - pio2_2t;
        y[1] = (z - y[0]) - pio2_2t;
      }
      return 1;
    }
    z = x + pio2_1;
    if (ix != 0x3ff921fb) {
      y[0] = z + pio2_1t;
      y[1] = (z - y[0]) + pio2_1t;
    } else {
      z += pio2_2;
      y[0] = z + pio2_2t;
      y[1] = (z - y[0]) + pio2_2t;
    }
    return -1;
  }
  if (ix <= 0x413921fb) {
    t = fabs(x);
    n = (int32_t)(t * invpio2 + 0.5);
    fn = (double)n;
    r = t - fn * pio2_1;
    w = fn * pio2_1t;
    if (n < 32 && ix != npio2_hw[n - 1]) {
      y[0] = r - w;
    } else {
      j = ix >> 20;
      y[0] = r - w;
      i = j - ((fd_hi(y[0]) >> 20) & 0x7ff);
      if (i > 16) {
        t = r;
        w = fn * pio2_2;
        r = t - w;
        w = fn * pio2_2t - ((t - r) - w);
        y[0] = r - w;
        i = j - ((fd_hi(y[0]) >> 20) & 0x7ff);
        if (i > 49) {
          t = r;
          w = fn * pio2_3;
          r = t - w;
          w = fn * pio2_3t - ((t - r) - w);
          y[0] = r - w;
        }
      }
    }
    y[1] = (r - y[0]) - w;
    if (hx < 0) {
      y[0] = -y[0];
      y[1] = -y[1];
      return -n;
    }
    return n;
  }
  y[0] = y[1] = x - x;
  y[0] = y[0] / y[0];
  return 0;
}

/* Math.sin */
static double fd_sin(double x) {
  double y[2];
  int32_t n, ix = fd_hi(x) & 0x7fffffff;
  if (ix <= 0x3fe921fb) return fd_kernel_sin(x, 0.0, 0);
  if (ix >= 0x7ff00000) return x - x;
  n = fd_rem_pio2(x, y);
  switch (n & 3) {
    case 0: return fd_kernel_sin(y[0], y[1], 1);
    case 1: return fd_kernel_cos(y[0], y[1]);
    case 2: return -fd_kernel_sin(y[0], y[1], 1);
    default: return -fd_kernel_cos(y[0], y[1]);
  }
}

/* Math.cos */
static double fd_cos(double x) {
  double y[2];
  int32_t n, ix = fd_hi(x) & 0x7fffffff;
  if (ix <= 0x3fe921fb) return fd_kernel_cos(x, 0.0);
  if (ix >= 0x7ff00000) return x - x;
  n = fd_rem_pio2(x, y);
  switch (n & 3) {
    case 0: return fd_kernel_cos(y[0], y[1]);
    case 1: return -fd_kernel_sin(y[0], y[1], 1);
    case 2: return -fd_kernel_cos(y[0], y[1]);
    default: return fd_kernel_sin(y[0], y[1], 1);
  }
}

/* Math.exp */
static double fd_exp(double x) {
  static const double halF[2] = { 0.5, -0.5 }, huge = 1.0e+300, twom1000 = 9.33263618503218878990e-302,
                      o_threshold = 7.09782712893383973096e+02, u_threshold = -7.45133219101941108420e+02,
                      ln2HI[2] = { 6.93147180369123816490e-01, -6.93147180369123816490e-01 },
                      ln2LO[2] = { 1.90821492927058770002e-10, -1.90821492927058770002e-10 }, invln2 = 1.44269504088896338700e+00,
                      P1 = 1.66666666666666019037e-01, P2 = -2.77777777770155933842e-03, P3 = 6.61375632143793436117e-05,
                      P4 = -1.65339022054652515390e-06, P5 = 4.13813679705723846039e-08;
  double y, hi = 0, lo = 0, c, t;
  int32_t k = 0, xsb;
  uint32_t hx = (uint32_t)fd_hi(x);
  xsb = (int32_t)((hx >> 31) & 1);
  hx &= 0x7fffffff;
  if (hx >= 0x40862E42) {
    if (hx >= 0x7ff00000) {
      if (((hx & 0xfffff) | fd_lo(x)) != 0) return x + x;
      return xsb == 0 ? x : 0.0;
    }
    if (x > o_threshold) return huge * huge;
    if (x < u_threshold) return twom1000 * twom1000;
  }
  if (hx > 0x3fd62e42) {
    if (hx < 0x3FF0A2B2) {
      hi = x - ln2HI[xsb];
      lo = ln2LO[xsb];
      k = 1 - xsb - xsb;
    } else {
      k = (int32_t)(invln2 * x + halF[xsb]);
      t = k;
      hi = x - t * ln2HI[0];
      lo = t * ln2LO[0];
    }
    x = hi - lo;
  } else if (hx < 0x3e300000) {
    if (huge + x > 1.0) return 1.0 + x;
  } else {
    k = 0;
  }
  t = x * x;
  c = x - t * (P1 + t * (P2 + t * (P3 + t * (P4 + t * P5))));
  if (k == 0) return 1.0 - ((x * c) / (c - 2.0) - x);
  y = 1.0 - ((lo - (x * c) / (2.0 - c)) - hi);
  if (k >= -1021) {
    if (k == 1024) return y * 2.0 * 8.98846567431157953865e+307;
    return fd_set_hi(y, fd_hi(y) + (int32_t)((uint32_t)k << 20));
  }
  y = fd_set_hi(y, fd_hi(y) + (int32_t)((uint32_t)(k + 1000) << 20));
  return y * twom1000;
}

/* Math.asin */
static double fd_asin(double x) {
  static const double huge = 1.0e+300, pio2_hi = 1.57079632679489655800e+00, pio2_lo = 6.12323399573676603587e-17,
                      pio4_hi = 7.85398163397448278999e-01, pS0 = 1.66666666666666657415e-01, pS1 = -3.25565818622400915405e-01,
                      pS2 = 2.01212532134862925881e-01, pS3 = -4.00555345006794114027e-02, pS4 = 7.91534994289814532176e-04,
                      pS5 = 3.47933107596021167570e-05, qS1 = -2.40339491173441421878e+00, qS2 = 2.02094576023350569471e+00,
                      qS3 = -6.88283971605453293030e-01, qS4 = 7.70381505559019352791e-02;
  double t = 0, w, p, q, c, r, s;
  int32_t hx = fd_hi(x), ix = hx & 0x7fffffff;
  if (ix >= 0x3ff00000) {
    if (((uint32_t)(ix - 0x3ff00000) | fd_lo(x)) == 0) return x * pio2_hi + x * pio2_lo;
    return (x - x) / (x - x);
  } else if (ix < 0x3fe00000) {
    if (ix < 0x3e400000) {
      if (huge + x > 1.0) return x;
    } else {
      t = x * x;
    }
    p = t * (pS0 + t * (pS1 + t * (pS2 + t * (pS3 + t * (pS4 + t * pS5)))));
    q = 1.0 + t * (qS1 + t * (qS2 + t * (qS3 + t * qS4)));
    w = p / q;
    return x + x * w;
  }
  w = 1.0 - fabs(x);
  t = w * 0.5;
  p = t * (pS0 + t * (pS1 + t * (pS2 + t * (pS3 + t * (pS4 + t * pS5)))));
  q = 1.0 + t * (qS1 + t * (qS2 + t * (qS3 + t * qS4)));
  s = sqrt(t);
  if (ix >= 0x3FEF3333) {
    w = p / q;
    t = pio2_hi - (2.0 * (s + s * w) - pio2_lo);
  } else {
    w = fd_set_lo(s, 0);
    c = (t - w * w) / (s + w);
    r = p / q;
    p = 2.0 * s * r - (pio2_lo - 2.0 * c);
    q = pio4_hi - 2.0 * w;
    t = pio4_hi - (p - q);
  }
  return hx > 0 ? t : -t;
}

/*
 * The ** operator. This is V8's pow, which is fdlibm's but for one line near the end: where
 * fdlibm divides by (t1 - two) and then takes (w + z * w) away, V8 takes it away from what it
 * divides by. The two differ in the last place about one time in twenty, and the browser is the
 * one to match.
 */
static double fd_pow(double x, double y) {
  static const double bp[] = { 1.0, 1.5 }, dp_h[] = { 0.0, 5.84962487220764160156e-01 }, dp_l[] = { 0.0, 1.35003920212974897128e-08 },
                      two53 = 9007199254740992.0, huge = 1.0e300, tiny = 1.0e-300, L1 = 5.99999999999994648725e-01,
                      L2 = 4.28571428578550184252e-01, L3 = 3.33333329818377432918e-01, L4 = 2.72728123808534006489e-01,
                      L5 = 2.30660745775561754067e-01, L6 = 2.06975017800338417784e-01, P1 = 1.66666666666666019037e-01,
                      P2 = -2.77777777770155933842e-03, P3 = 6.61375632143793436117e-05, P4 = -1.65339022054652515390e-06,
                      P5 = 4.13813679705723846039e-08, lg2 = 6.93147180559945286227e-01, lg2_h = 6.93147182464599609375e-01,
                      lg2_l = -1.90465429995776804525e-09, ovt = 8.0085662595372944372e-0017, cp = 9.61796693925975554329e-01,
                      cp_h = 9.61796700954437255859e-01, cp_l = -7.02846165095275826516e-09, ivln2 = 1.44269504088896338700e+00,
                      ivln2_h = 1.44269502162933349609e+00, ivln2_l = 1.92596299112661746887e-08;
  double z, ax, z_h, z_l, p_h, p_l, y1v, t1, t2, r, s, t, u, v, w;
  int32_t i, j, k, yisint, n, hx, hy, ix, iy;
  uint32_t lx, ly;
  hx = fd_hi(x);
  lx = fd_lo(x);
  hy = fd_hi(y);
  ly = fd_lo(y);
  ix = hx & 0x7fffffff;
  iy = hy & 0x7fffffff;
  if (((uint32_t)iy | ly) == 0) return 1.0;
  if (ix > 0x7ff00000 || ((ix == 0x7ff00000) && (lx != 0)) || iy > 0x7ff00000 || ((iy == 0x7ff00000) && (ly != 0))) return x + y;
  yisint = 0;
  if (hx < 0) {
    if (iy >= 0x43400000) {
      yisint = 2;
    } else if (iy >= 0x3ff00000) {
      k = (iy >> 20) - 0x3ff;
      if (k > 20) {
        uint32_t ju = ly >> (52 - k);
        if ((ju << (52 - k)) == ly) yisint = 2 - (int32_t)(ju & 1);
      } else if (ly == 0) {
        j = iy >> (20 - k);
        if ((j << (20 - k)) == iy) yisint = 2 - (j & 1);
      }
    }
  }
  if (ly == 0) {
    if (iy == 0x7ff00000) {
      if (((uint32_t)(ix - 0x3ff00000) | lx) == 0) return y - y;
      if (ix >= 0x3ff00000) return hy >= 0 ? y : 0.0;
      return hy < 0 ? -y : 0.0;
    }
    if (iy == 0x3ff00000) return hy < 0 ? 1.0 / x : x;
    if (hy == 0x40000000) return x * x;
    if (hy == 0x3fe00000) {
      if (hx >= 0) return sqrt(x);
    }
  }
  ax = fabs(x);
  if (lx == 0) {
    if (ix == 0x7ff00000 || ix == 0 || ix == 0x3ff00000) {
      z = ax;
      if (hy < 0) z = 1.0 / z;
      if (hx < 0) {
        if (((ix - 0x3ff00000) | yisint) == 0) z = (z - z) / (z - z);
        else if (yisint == 1) z = -z;
      }
      return z;
    }
  }
  n = hx < 0 ? 0 : 1;
  if ((n | yisint) == 0) return (x - x) / (x - x);
  s = 1.0;
  if ((n | (yisint - 1)) == 0) s = -1.0;
  if (iy > 0x41e00000) {
    if (iy > 0x43f00000) {
      if (ix <= 0x3fefffff) return hy < 0 ? huge * huge : tiny * tiny;
      if (ix >= 0x3ff00000) return hy > 0 ? huge * huge : tiny * tiny;
    }
    if (ix < 0x3fefffff) return hy < 0 ? s * huge * huge : s * tiny * tiny;
    if (ix > 0x3ff00000) return hy > 0 ? s * huge * huge : s * tiny * tiny;
    t = ax - 1.0;
    w = (t * t) * (0.5 - t * (0.3333333333333333333333 - t * 0.25));
    u = ivln2_h * t;
    v = t * ivln2_l - w * ivln2;
    t1 = fd_set_lo(u + v, 0);
    t2 = v - (t1 - u);
  } else {
    double ss, s2, s_h, s_l, t_h, t_l;
    n = 0;
    if (ix < 0x00100000) {
      ax *= two53;
      n -= 53;
      ix = fd_hi(ax);
    }
    n += (ix >> 20) - 0x3ff;
    j = ix & 0x000fffff;
    ix = j | 0x3ff00000;
    if (j <= 0x3988E) {
      k = 0;
    } else if (j < 0xBB67A) {
      k = 1;
    } else {
      k = 0;
      n += 1;
      ix -= 0x00100000;
    }
    ax = fd_set_hi(ax, ix);
    u = ax - bp[k];
    v = 1.0 / (ax + bp[k]);
    ss = u * v;
    s_h = fd_set_lo(ss, 0);
    t_h = fd_make(((ix >> 1) | 0x20000000) + 0x00080000 + (k << 18), 0);
    t_l = ax - (t_h - bp[k]);
    s_l = v * ((u - s_h * t_h) - s_h * t_l);
    s2 = ss * ss;
    r = s2 * s2 * (L1 + s2 * (L2 + s2 * (L3 + s2 * (L4 + s2 * (L5 + s2 * L6)))));
    r += s_l * (s_h + ss);
    s2 = s_h * s_h;
    t_h = fd_set_lo(3.0 + s2 + r, 0);
    t_l = r - ((t_h - 3.0) - s2);
    u = s_h * t_h;
    v = s_l * t_h + t_l * ss;
    p_h = fd_set_lo(u + v, 0);
    p_l = v - (p_h - u);
    z_h = cp_h * p_h;
    z_l = cp_l * p_h + p_l * cp + dp_l[k];
    t = (double)n;
    t1 = fd_set_lo(((z_h + z_l) + dp_h[k]) + t, 0);
    t2 = z_l - (((t1 - t) - dp_h[k]) - z_h);
  }
  y1v = fd_set_lo(y, 0);
  p_l = (y - y1v) * t1 + y * t2;
  p_h = y1v * t1;
  z = p_l + p_h;
  j = fd_hi(z);
  i = (int32_t)fd_lo(z);
  if (j >= 0x40900000) {
    if (((j - 0x40900000) | i) != 0) return s * huge * huge;
    if (p_l + ovt > z - p_h) return s * huge * huge;
  } else if ((j & 0x7fffffff) >= 0x4090cc00) {
    if (((int32_t)((uint32_t)j - 0xc090cc00u) | i) != 0) return s * tiny * tiny;
    if (p_l <= z - p_h) return s * tiny * tiny;
  }
  i = j & 0x7fffffff;
  k = (i >> 20) - 0x3ff;
  n = 0;
  if (i > 0x3fe00000) {
    n = j + (0x00100000 >> (k + 1));
    k = ((n & 0x7fffffff) >> 20) - 0x3ff;
    t = fd_make(n & ~(0x000fffff >> k), 0);
    n = ((n & 0x000fffff) | 0x00100000) >> (20 - k);
    if (j < 0) n = -n;
    p_h -= t;
  }
  t = fd_set_lo(p_l + p_h, 0);
  u = t * lg2_h;
  v = (p_l - (t - p_h)) * lg2 + t * lg2_l;
  z = u + v;
  w = v - (z - u);
  t = z * z;
  t1 = z - t * (P1 + t * (P2 + t * (P3 + t * (P4 + t * P5))));
  r = (z * t1) / ((t1 - 2.0) - (w + z * w));
  z = 1.0 - (r - z);
  j = fd_hi(z);
  j += (int32_t)((uint32_t)n << 20);
  if ((j >> 20) <= 0) z = ldexp(z, n);
  else z = fd_set_hi(z, fd_hi(z) + (int32_t)((uint32_t)n << 20));
  return s * z;
}

/*
 * Math.hypot of two numbers, as V8 writes it (src/builtins/math.tq): both over the larger, their
 * squares added with the rounding carried, then the root times the larger. It isn't the C
 * library's hypot, which rounds differently about one time in three.
 */
static num hypot2(num a, num b) {
  num max, sum = 0, compensation = 0, n, summand, preliminary;
  if (a != a || b != b) return (fabs(a) > 1.7e308 || fabs(b) > 1.7e308) ? HUGE_VAL : a + b;
  a = fabs(a);
  b = fabs(b);
  max = a > b ? a : b;
  if (max > 1.7976931348623157e308) return max;
  if (max == 0) return 0;
  n = a / max;
  summand = n * n - compensation;
  preliminary = sum + summand;
  compensation = (preliminary - sum) - summand;
  sum = preliminary;
  n = b / max;
  summand = n * n - compensation;
  preliminary = sum + summand;
  compensation = (preliminary - sum) - summand;
  sum = preliminary;
  return sqrt(sum) * max;
}

/* x ** 2, which the browser works out as x * x */
static num sq(num x) {
  return x * x;
}

/* ---------- kit.mjs: the drawing kit ---------- */

#define H DP_LABEL_SCENE_H

/* rng(seed): the random numbers every scene is drawn from */
typedef struct rng {
  uint32_t a;
} rng;

static num rnd(rng *R) {
  uint32_t t;
  R->a += 0x6d2b79f5u;
  t = R->a;
  t = (t ^ (t >> 15)) * (t | 1u);
  t ^= t + (t ^ (t >> 7)) * (t | 61u);
  return (num)(t ^ (t >> 14)) / 4294967296.0;
}

/* next.range, next.int, next.pick (the place in the list) and next.chance */
static num rr(rng *R, num a, num b) {
  return a + rnd(R) * (b - a);
}

static num ri(rng *R, num a, num b) {
  return floor(a + rnd(R) * (b - a + 1));
}

static int rpick(rng *R, int count) {
  return to_int(floor(rnd(R) * count));
}

static int rc(rng *R, num p) {
  return rnd(R) < p;
}

/* a colour, as hex() gives one: three whole numbers */
typedef struct col {
  int r, g, b;
} col;

/* hex('#rrggbb'), the colour written as one number */
static col HEX(uint32_t v) {
  col c;
  c.r = (int)((v >> 16) & 255);
  c.g = (int)((v >> 8) & 255);
  c.b = (int)(v & 255);
  return c;
}

#define RGB(r, g, b) ((col){ (r), (g), (b) })

static const col WHITE = { 255, 255, 255 };
static const col BLACK = { 0, 0, 0 };

static int col_same(col a, col b) {
  return a.r == b.r && a.g == b.g && a.b == b.b;
}

static col mix(col a, col b, num t) {
  col c;
  c.r = to_int(jround(a.r + (b.r - a.r) * t));
  c.g = to_int(jround(a.g + (b.g - a.g) * t));
  c.b = to_int(jround(a.b + (b.b - a.b) * t));
  return c;
}

static col lighter(col c, num t) {
  return mix(c, WHITE, t);
}

/* a darker, more saturated shade, for outlines and shadows the way handheld artists pick them */
static col deep(col c, num t) {
  num m = mx(mx(c.r, c.g), c.b);
  col o;
  o.r = to_int(jround(mx(0, (c.r - (m - c.r) * 0.35) * (1 - t))));
  o.g = to_int(jround(mx(0, (c.g - (m - c.g) * 0.35) * (1 - t))));
  o.b = to_int(jround(mx(0, (c.b - (m - c.b) * 0.35) * (1 - t))));
  return o;
}

#define DEEP 0.45

static num dither(num x, num y) {
  static const num BAYER[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
  return (BAYER[((to_int(y) & 3) << 2) | (to_int(x) & 3)] + 0.5) / 16;
}

/* A picture, and the memory its scene borrows while it is drawn, which goes back when it is done. */
typedef union block {
  union block *next;
  max_align_t align;
} block;

typedef struct pic {
  num w, h;
  int iw, ih;
  uint8_t *d;
  block *blocks;
  jmp_buf no_memory;
} pic;

static void *take(pic *p, size_t size) {
  block *b = (block *)malloc(sizeof(block) + (size ? size : 1));
  if (!b) longjmp(p->no_memory, 1);
  b->next = p->blocks;
  p->blocks = b;
  return (void *)(b + 1);
}

static void give_back(pic *p) {
  while (p->blocks) {
    block *b = p->blocks;
    p->blocks = b->next;
    free(b);
  }
}

/* a smooth line of noise across a width, between -1 and 1, that meets itself at both ends */
typedef struct noise1 {
  int n;
  num w;
  num *knots;
} noise1;

static noise1 noise(pic *p, rng *R, num w, num step) {
  noise1 N;
  N.n = to_int(mx(2, jround(w / step)));
  N.w = w;
  N.knots = (num *)take(p, sizeof(num) * (size_t)N.n);
  for (int i = 0; i < N.n; i++) N.knots[i] = rnd(R) * 2 - 1;
  return N;
}

static num nz(const noise1 *N, num x) {
  num n = N->n;
  num f = mod(mod((x / N->w) * n, n) + n, n);
  num i = floor(f);
  num t = (1 - fd_cos((f - i) * PI)) / 2;
  int at = to_int(i);
  return N->knots[at] * (1 - t) + N->knots[(at + 1) % N->n] * t;
}

/* The times of day: the sky from top to horizon, the light, the sun or moon, clouds and water. */
enum { MORNING, DAY, GOLDEN, SUNSET, DUSK, NIGHT };

typedef struct time_colours {
  int sky_count;
  uint32_t sky[6], sun, glow, cloud[3], haze, water[5], shine, ambient;
  num dark, stars;
  int moon;
} time_colours;

static const time_colours TIMES[6] = {
  { 5, { 0x4a86e0, 0x69a2ec, 0x93c3f6, 0xc3e2fc, 0xeef8ff }, 0xfffdf0, 0xfff4c4, { 0xffffff, 0xeaf3fd, 0xc4d6f0 }, 0xc2dcf5,
    { 0xbfe6ff, 0x6fbdf1, 0x3f95dc, 0x2b72bf, 0x1d5296 }, 0xffffff, 0xffffff, 0, 0, 0 },
  { 5, { 0x2f6fd6, 0x4a8be6, 0x78b0f3, 0xaddaff, 0xe0f4ff }, 0xfffbe6, 0xfff0b0, { 0xffffff, 0xe6f0fc, 0xb9ceec }, 0xb4d4f3,
    { 0xc8ecff, 0x6cc0f2, 0x3a92da, 0x2a6dbc, 0x1c4d92 }, 0xffffff, 0xffffff, 0, 0, 0 },
  { 5, { 0x4b66c0, 0x7e8cd6, 0xcfa0c2, 0xffc99b, 0xfff0cf }, 0xfff6cf, 0xffd890, { 0xfff1dc, 0xffc6a2, 0xc98896 }, 0xe5b4ae,
    { 0xffe2b3, 0xd9a2a6, 0x8b82b8, 0x5a61a2, 0x394383 }, 0xfff4d6, 0xff8a4a, 0.14, 0, 0 },
  { 6, { 0x2a1d5c, 0x5a2a78, 0xa3407c, 0xe2665d, 0xffa75b, 0xffdf8e }, 0xfff3bd, 0xffc874, { 0xffd197, 0xf0846d, 0xa44873 }, 0xc55e7e,
    { 0xffc47a, 0xde7068, 0x98487b, 0x5b336e, 0x32234e }, 0xffe2a2, 0x4a1f66, 0.34, 0, 0 },
  { 5, { 0x0f143e, 0x24296a, 0x4b3e8d, 0x8a589e, 0xd685a1 }, 0xffe6c4, 0xe8a0b4, { 0xb97fae, 0x7c5a99, 0x4a3c78 }, 0x6e5590,
    { 0xc98aae, 0x7a5a9c, 0x45407e, 0x2a2b5e, 0x1a1c44 }, 0xf3c1d6, 0x1e1c5a, 0.5, 0.35, 0 },
  { 5, { 0x03061b, 0x081133, 0x0f1f4c, 0x192f64, 0x24437d }, 0xf6f2d6, 0x7d93d6, { 0x4a5d96, 0x34457a, 0x232f5c }, 0x2c3f74,
    { 0x2f4a8a, 0x1f3470, 0x152657, 0x0e1a40, 0x08112c }, 0xa9c1ff, 0x0b1747, 0.62, 1, 1 },
};

/*
 * A time of day as a scene holds it. The scenes also hand the pieces a time of their own making,
 * whose `tone` is another: each such way of toning is one of the kinds below, set by the small
 * functions after time_of, so a piece asks T for a tone or a far colour as it does on the site.
 */
enum {
  TONE_AMBIENT, /* (c, k) => mix(c, ambient, dark * k), a time of day's own */
  TONE_SAME,    /* (c) => c */
  TONE_FIXED,   /* (c) => mix(c, ambient, mixed), whatever k */
  TONE_FAR,     /* (c) => T.far(c, k_is) */
};

typedef struct tod {
  int name;
  col sky[6];
  int sky_count;
  col sun, glow, cloud[3], haze, water[5], shine;
  num stars;
  int moon;
  num dark;
  int night;
  /* tone: which kind, what it mixes toward and how far for k = 1, and what it makes of k */
  int tone_kind;
  col tone_to;
  num tone_dark;
  int k_fixed; /* k is always k_is */
  int k_scaled; /* k is k_is * k */
  num k_is;
  num mixed;
  int then; /* and then mix(.., then_to, then_by) */
  col then_to;
  num then_by;
  /* far: (c, k) => mix(mix(c, far_to, far_dark), far_haze, k), with no first mix when far_plain, or c when far_same */
  int far_same, far_plain;
  col far_to, far_haze;
  num far_dark;
} tod;

static tod time_of(int name) {
  const time_colours *t = &TIMES[name];
  tod T;
  memset(&T, 0, sizeof(T));
  T.name = name;
  T.sky_count = t->sky_count;
  for (int i = 0; i < t->sky_count; i++) T.sky[i] = HEX(t->sky[i]);
  T.sun = HEX(t->sun);
  T.glow = HEX(t->glow);
  for (int i = 0; i < 3; i++) T.cloud[i] = HEX(t->cloud[i]);
  T.haze = HEX(t->haze);
  for (int i = 0; i < 5; i++) T.water[i] = HEX(t->water[i]);
  T.shine = HEX(t->shine);
  T.stars = t->stars;
  T.moon = t->moon;
  T.dark = t->dark;
  T.night = t->dark > 0.45;
  T.tone_kind = TONE_AMBIENT;
  T.tone_to = HEX(t->ambient);
  T.tone_dark = t->dark;
  T.far_to = HEX(t->ambient);
  T.far_dark = t->dark;
  T.far_haze = HEX(t->haze);
  return T;
}

/* a colour half lost in the distance, for far hills and mountains */
#define FAR 0.55

static col far_of(const tod *T, col c, num k) {
  if (T->far_same) return c;
  if (T->far_plain) return mix(c, T->far_haze, k);
  return mix(mix(c, T->far_to, T->far_dark), T->far_haze, k);
}

static col tone(const tod *T, col c, num k) {
  col out;
  if (T->tone_kind == TONE_SAME) return c;
  if (T->tone_kind == TONE_FAR) return far_of(T, c, T->k_is);
  if (T->tone_kind == TONE_FIXED) out = mix(c, T->tone_to, T->mixed);
  else out = mix(c, T->tone_to, T->tone_dark * (T->k_fixed ? T->k_is : T->k_scaled ? T->k_is * k : k));
  if (T->then) out = mix(out, T->then_to, T->then_by);
  return out;
}

/* { ...T, tone: (c) => T.tone(c, k) } */
static tod tone_always(const tod *T, num k) {
  tod N = *T;
  N.k_fixed = 1;
  N.k_is = k;
  return N;
}

/* { ...T, tone: (c, k = 1) => T.tone(c, by * k) } */
static tod tone_times(const tod *T, num by) {
  tod N = *T;
  N.k_scaled = 1;
  N.k_is = by;
  return N;
}

/* { tone: (c) => c, far: (c) => c } */
static tod tone_same(void) {
  tod N;
  memset(&N, 0, sizeof(N));
  N.tone_kind = TONE_SAME;
  N.far_same = 1;
  return N;
}

/* { tone: (c) => mix(c, to, by), dark: 0 } */
static tod tone_fixed(col to, num by) {
  tod N;
  memset(&N, 0, sizeof(N));
  N.tone_kind = TONE_FIXED;
  N.tone_to = to;
  N.mixed = by;
  N.far_same = 1;
  return N;
}

/* { tone: (c) => T.far(c, k) } */
static tod tone_far(const tod *T, num k) {
  tod N = *T;
  N.tone_kind = TONE_FAR;
  N.k_is = k;
  return N;
}

static void put(pic *p, num x, num y, col c) {
  uint8_t *d;
  x = floor(x);
  y = floor(y);
  if (!(x >= 0 && y >= 0 && x < p->w && y < p->h)) return;
  d = p->d + ((size_t)y * (size_t)p->iw + (size_t)x) * 4;
  d[0] = (uint8_t)(c.r < 0 ? 0 : c.r > 255 ? 255 : c.r);
  d[1] = (uint8_t)(c.g < 0 ? 0 : c.g > 255 ? 255 : c.g);
  d[2] = (uint8_t)(c.b < 0 ? 0 : c.b > 255 ? 255 : c.b);
  d[3] = 255;
}

static col get(const pic *p, num x, num y) {
  const uint8_t *d;
  x = mx(0, mn(p->w - 1, floor(x)));
  y = mx(0, mn(p->h - 1, floor(y)));
  d = p->d + ((size_t)y * (size_t)p->iw + (size_t)x) * 4;
  return RGB(d[0], d[1], d[2]);
}

/* mixes a colour over what's there */
static void tint(pic *p, num x, num y, col c, num a) {
  x = floor(x);
  y = floor(y);
  if (!(a > 0) || !(x >= 0 && y >= 0 && x < p->w && y < p->h)) return;
  put(p, x, y, mix(get(p, x, y), c, mx(0, mn(1, a))));
}

/* The loops below start where JavaScript's do and skip only what lies off the picture, which put drops anyway. */
static num on_from(num start) {
  return start < 0 ? 0 : start;
}

static void rect(pic *p, num x, num y, num w, num h, col c) {
  for (num yy = on_from(floor(y)); yy < y + h && yy < p->h; yy++)
    for (num xx = on_from(floor(x)); xx < x + w && xx < p->w; xx++) put(p, xx, yy, c);
}

/* rows y0 to y1 through a list of colours, dithered between each pair */
static void grad(pic *p, num ya, num yb, const col *cols, int count, num xa, num xb) {
  for (num y = floor(ya); y < yb; y++) {
    num f = mx(0, mn(0.999, (y - ya) / mx(1, yb - ya - 1))) * (count - 1);
    num i = floor(f);
    int at = to_int(i);
    if (y < 0 || y >= p->h) continue;
    for (num x = on_from(floor(xa)); x < xb && x < p->w; x++) put(p, x, y, f - i > dither(x, y) ? cols[at + 1 < count - 1 ? at + 1 : count - 1] : cols[at]);
  }
}

static void disc(pic *p, num cx, num cy, num r, col c) {
  for (num y = floor(cy - r); y <= cy + r; y++)
    for (num x = floor(cx - r); x <= cx + r; x++)
      if (sq(x - cx + 0.5) + sq(y - cy + 0.5) <= r * r) put(p, x, y, c);
}

static void ellipse(pic *p, num cx, num cy, num rx, num ry, col c) {
  for (num y = floor(cy - ry); y <= cy + ry; y++)
    for (num x = floor(cx - rx); x <= cx + rx; x++)
      if (sq((x - cx + 0.5) / rx) + sq((y - cy + 0.5) / ry) <= 1) put(p, x, y, c);
}

/* a softer light that mixes rather than covers (Pic.halo, which covers, is used by no scene and is left out) */
static void glow(pic *p, num cx, num cy, num r, col c, num strength) {
  for (num y = floor(cy - r); y <= cy + r; y++)
    for (num x = floor(cx - r); x <= cx + r; x++) {
      num d = hypot2(x - cx + 0.5, y - cy + 0.5) / r;
      if (d < 1) tint(p, x, y, c, fd_pow(1 - d, 1.6) * strength);
    }
}

static void line(pic *p, num xa, num ya, num xb, num yb, col c) {
  num n = mx(mx(fabs(xb - xa), fabs(yb - ya)), 1);
  for (num i = 0; i <= n; i++) put(p, jround(xa + ((xb - xa) * i) / n), jround(ya + ((yb - ya) * i) / n), c);
}

/* A picture drawn as text, a letter per colour, and the colours its letters take. */
typedef struct art {
  int h;
  const char *rows[18];
} art;

/* the letters in `key` take the colours in `c`, in order; with `every`, each letter takes the first */
typedef struct pal {
  int every;
  const char *key;
  col c[10];
} pal;

static int pal_get(const pal *q, char ch, col *out) {
  if (q->every) {
    *out = q->c[0];
    return 1;
  }
  for (int i = 0; q->key[i]; i++)
    if (q->key[i] == ch) {
      *out = q->c[i];
      return 1;
    }
  return 0;
}

static int art_width(const art *a) {
  int w = 0;
  for (int i = 0; i < a->h; i++) {
    int len = (int)strlen(a->rows[i]);
    if (len > w) w = len;
  }
  return w;
}

static int art_at(const art *a, const pal *q, int w, int flip, int dx, int dy, col *out) {
  const char *row;
  int at, len;
  char ch;
  if (dy < 0 || dy >= a->h || dx < 0 || dx >= w) return 0;
  row = a->rows[dy];
  len = (int)strlen(row);
  at = flip ? w - 1 - dx : dx;
  if (at >= len) return 0;
  ch = row[at];
  if (ch == '.' || ch == ' ') return 0;
  return pal_get(q, ch, out);
}

/*
 * Pic.sprite: each letter a colour from `q`, a dot left clear. With `outline`, every clear pixel
 * touching the picture takes that colour, the way handheld sprites are drawn.
 */
static void sprite(pic *p, num x, num y, const art *a, const pal *q, int flip, const col *outline) {
  int w = art_width(a), h = a->h;
  col c;
  x = jround(x);
  y = jround(y);
  if (outline) {
    for (int dy = -1; dy <= h; dy++)
      for (int dx = -1; dx <= w; dx++) {
        if (art_at(a, q, w, flip, dx, dy, &c)) continue;
        if (art_at(a, q, w, flip, dx - 1, dy, &c) || art_at(a, q, w, flip, dx + 1, dy, &c) || art_at(a, q, w, flip, dx, dy - 1, &c) ||
            art_at(a, q, w, flip, dx, dy + 1, &c))
          put(p, x + dx, y + dy, *outline);
      }
  }
  for (int dy = 0; dy < h; dy++)
    for (int dx = 0; dx < w; dx++)
      if (art_at(a, q, w, flip, dx, dy, &c)) put(p, x + dx, y + dy, c);
}

/* ---------- The sky ---------- */

static void sky(pic *p, const tod *T, num horizon, rng *R) {
  grad(p, 0, horizon, T->sky, T->sky_count, 0, p->w);
  rect(p, 0, horizon, p->w, p->h - horizon, T->sky[T->sky_count - 1]);
  if (T->stars != 0) {
    num n = jround((p->w / 240) * 70 * T->stars);
    for (num i = 0; i < n; i++) {
      num x = ri(R, 0, p->w - 1);
      num y = ri(R, 0, mx(1, horizon - 4));
      num bright = rnd(R);
      put(p, x, y, mix(T->sky[0], WHITE, 0.3 + bright * 0.6));
      if (bright > 0.94) {
        tint(p, x - 1, y, WHITE, 0.35);
        tint(p, x + 1, y, WHITE, 0.35);
        tint(p, x, y - 1, WHITE, 0.35);
        tint(p, x, y + 1, WHITE, 0.35);
      }
    }
  }
}

static void sun(pic *p, const tod *T, num x, num y, num r, rng *R) {
  if (T->moon) {
    col shadow = mix(T->sun, HEX(0xb8b49a), 0.6);
    glow(p, x, y, r * 4, T->glow, 0.45);
    disc(p, x, y, r, T->sun);
    for (int i = 0; i < 3; i++) {
      num dx = rr(R, -r * 0.45, r * 0.3);
      num dy = rr(R, -r * 0.45, r * 0.3);
      num dr = rr(R, 0.7, r * 0.3);
      disc(p, x + dx, y + dy, dr, shadow);
    }
    return;
  }
  glow(p, x, y, r * 4.5, T->glow, 0.6);
  disc(p, x, y, r + 1, mix(T->sun, T->glow, 0.5));
  disc(p, x, y, r, T->sun);
}

/* a puffy cloud whose flat bottom sits on y, lit from above */
static void cloud(pic *p, const tod *T, num x, num y, num w, rng *R, const col *cols) {
  typedef struct puff {
    num x, r;
  } puff;
  int n = to_int(mx(2, jround(w / 8)));
  puff *puffs = (puff *)take(p, sizeof(puff) * (size_t)n);
  col light = cols[0], midc = cols[1], low = cols[2];
  (void)T;
  for (int i = 0; i < n; i++) {
    num mid = 1 - fabs((i + 0.5) / n - 0.5) * 1.5;
    puffs[i].x = x + ((i + 0.5) * w) / n + rr(R, -1.5, 1.5);
    puffs[i].r = 2.5 + mid * rr(R, 2.5, 5);
  }
  for (num yy = floor(y - 13); yy <= y; yy++)
    for (num xx = floor(x - 7); xx <= x + w + 7; xx++) {
      int inside = 0;
      num up = 0, from_bottom;
      col c = light;
      for (int i = 0; i < n; i++) {
        num cy = y - puffs[i].r * 0.5;
        num d = hypot2(xx - puffs[i].x, yy - cy);
        if (d <= puffs[i].r) {
          inside = 1;
          up = mx(up, (cy - yy) / puffs[i].r);
        }
      }
      if (!inside) continue;
      from_bottom = y - yy;
      if (from_bottom < 1.5) c = low;
      else if (from_bottom < 3.5) c = dither(xx, yy) < 0.6 ? midc : light;
      else if (up < 0.1) c = dither(xx, yy) < 0.35 ? midc : light;
      put(p, xx, yy, c);
    }
}

static const art BIRD_UP = { 2, { "o...o", ".o.o." } };
static const art BIRD_DOWN = { 2, { ".o.o.", "o...o" } };

/* birdFlock, with the colour the scene gives or T.tone('#2a2f45') */
static void bird_flock(pic *p, rng *R, num n, num xa, num xb, num ya, num yb, col c) {
  pal q = { 0, "o", { c } };
  for (num i = 0; i < n; i++) {
    num x = ri(R, xa, xb);
    num y = ri(R, ya, yb);
    sprite(p, x, y, rc(R, 0.5) ? &BIRD_UP : &BIRD_DOWN, &q, 0, NULL);
  }
}

static void birds(pic *p, const tod *T, rng *R, num n, num xa, num xb, num ya, num yb) {
  bird_flock(p, R, n, xa, xb, ya, yb, tone(T, HEX(0x2a2f45), 1));
}

/* ---------- The land ---------- */

/*
 * land(p, top, colour, bottom): land under a line, `top` its height at each column. What follows
 * LAND is the body of its inner loop, which puts the colour of the pixel at x, y, `d` rows under
 * the line. LAND_FLAT is the same for a colour that takes no d.
 */
#define LAND(p, x, y, d, top, bottom)       \
  for (num x = 0; x < (p)->w; x++)          \
    for (num land_top = jround(top), y = mx(0, land_top), d = y - land_top; y < (bottom); y++, d = y - land_top)

#define LAND_FLAT(p, x, y, top, bottom) \
  for (num x = 0; x < (p)->w; x++)      \
    for (num y = mx(0, jround(top)); y < (bottom); y++)

/* a line the land lies under: hills' own, or a flat height with one line of noise on it */
typedef struct ridge {
  int hill;
  num base, amp;
  noise1 n, n2;
} ridge;

static num ridge_at(const ridge *g, num x) {
  if (g->hill) return g->base - g->amp * (nz(&g->n, x) * 0.8 + nz(&g->n2, x) * 0.2);
  return g->base + nz(&g->n, x) * g->amp;
}

/* (x) => base + n(x) * amp */
static ridge flat_ridge(pic *p, rng *R, num base, num amp, num step) {
  ridge g;
  memset(&g, 0, sizeof(g));
  g.base = base;
  g.amp = amp;
  g.n = noise(p, R, p->w, step);
  return g;
}

/* grassy hills: a bright edge, then the grass, darker further down */
static ridge hills(pic *p, const tod *T, rng *R, num base, num amp, const col *cols, num step, num far) {
  ridge g;
  col edge, body, low;
  g.hill = 1;
  g.base = base;
  g.amp = amp;
  g.n = noise(p, R, p->w, step);
  g.n2 = noise(p, R, p->w, step / 3);
  edge = far != 0 ? far_of(T, cols[0], far) : tone(T, cols[0], 1);
  body = far != 0 ? far_of(T, cols[1], far) : tone(T, cols[1], 1);
  low = far != 0 ? far_of(T, cols[2], far) : tone(T, cols[2], 1);
  LAND(p, x, y, d, ridge_at(&g, x), p->h)
    put(p, x, y, d < 1 ? edge : d < 3 && dither(x, y) < 0.5 ? edge : d > 5 && dither(x, y) < mn(0.85, (d - 5) / 9) ? low : body);
  return g;
}

/*
 * Mountains the way pixel artists draw them: peaks with a sunlit left face and a shaded right one, gullies running
 * down both, and snow on the high ones.
 */
typedef struct peaks_top {
  float *tops;
  num w;
} peaks_top;

static peaks_top mountains(pic *p, const tod *T, rng *R, num base, num height, const col *cols, num far, num snow, num step) {
  typedef struct peak {
    num x, h, sl, sr, k;
  } peak;
  int n = to_int(mx(2, jround(p->w / (step * 1.8))));
  peak *peaks = (peak *)take(p, sizeof(peak) * (size_t)(n + 2));
  int count = 0;
  noise1 jag;
  int *owner = (int *)take(p, sizeof(int) * (size_t)p->iw);
  peaks_top m;
  col lit, shade, snow_lit, snow_shade, gully, gully_s;
  for (int i = -1; i <= n; i++) {
    peak *pk = &peaks[count++];
    pk->x = ((i + rr(R, 0.15, 0.85)) / n) * p->w;
    pk->h = height * rr(R, 0.5, 1);
    pk->sl = rr(R, 0.55, 1.05);
    pk->sr = rr(R, 0.55, 1.05);
    pk->k = ri(R, 0, 8);
  }
  jag = noise(p, R, p->w, 5);
  m.tops = (float *)take(p, sizeof(float) * (size_t)p->iw);
  m.w = p->w;
  for (int x = 0; x < p->iw; x++) {
    num best = -1e9;
    owner[x] = 0;
    for (int i = 0; i < count; i++) {
      num dx = x - peaks[i].x;
      num v = peaks[i].h - fabs(dx) * (dx < 0 ? peaks[i].sl : peaks[i].sr);
      if (v > best) {
        best = v;
        owner[x] = i;
      }
    }
    m.tops[x] = (float)(base - mx(1, best + nz(&jag, x) * 1.2));
  }
  lit = far != 0 ? far_of(T, cols[0], far) : tone(T, cols[0], 1);
  shade = far != 0 ? far_of(T, cols[1], far) : tone(T, cols[1], 1);
  snow_lit = far != 0 ? far_of(T, cols[2], far) : tone(T, cols[2], 1);
  snow_shade = far != 0 ? far_of(T, cols[3], far) : tone(T, cols[3], 1);
  gully = mix(lit, shade, 0.55);
  gully_s = mix(shade, BLACK, 0.12);
  LAND(p, x, y, d, m.tops[to_int(x)], base + 1) {
    const peak *pk = &peaks[owner[to_int(x)]];
    int sunny = x < pk->x || (x - pk->x < 1 && dither(x, y) < 0.5);
    num peak_y = base - pk->h;
    num from_peak = y - peak_y;
    int g;
    if (snow != 0 && pk->h > height * 0.62 && from_peak < snow * (pk->h / height) + nz(&jag, x * 3) * 2.5 + 1) {
      put(p, x, y, sunny ? snow_lit : snow_shade);
      continue;
    }
    g = mod(x + jround(y * (sunny ? -0.75 : 0.75)) + pk->k, 7) == 0 && d > 2;
    put(p, x, y, sunny ? (g ? gully : lit) : g ? gully_s : shade);
  }
  return m;
}

/* a row of round treetops or bushes, lit from the top left, solid below */
static void blob_row(pic *p, const tod *T, rng *R, num base, num rmin, num rmax, const col *cols, num far, int fill) {
  col lit = far != 0 ? far_of(T, cols[0], far) : tone(T, cols[0], 1);
  col body = far != 0 ? far_of(T, cols[1], far) : tone(T, cols[1], 1);
  col dark = far != 0 ? far_of(T, cols[2], far) : tone(T, cols[2], 1);
  if (fill) rect(p, 0, base, p->w, p->h - base, dark);
  for (num x = ri(R, -rmax, 0); x < p->w + rmax;) {
    num r = rr(R, rmin, rmax);
    num cy = base - r * 0.55 + rr(R, -1, 1);
    for (num y = floor(cy - r); y <= base; y++)
      for (num xx = floor(x - r); xx <= x + r; xx++) {
        num dx = (xx - x + 0.5) / r;
        num dy = (y - cy + 0.5) / r;
        num light;
        if (dx * dx + dy * dy > 1 && y < cy) continue;
        if (fabs(dx) > 1) continue;
        light = -dx * 0.5 - dy * 0.9;
        put(p, xx, y, light > 0.45 + dither(xx, y) * 0.3 ? lit : light < -0.35 + dither(xx, y) * 0.3 ? dark : body);
      }
    x += r * rr(R, 1.1, 1.6);
  }
}

/* still water between y and the bottom, with the light dancing on it: `cols` is T.water unless the scene has its own */
static void water(pic *p, const tod *T, rng *R, num y, num sun_x, num sun_r, const col *cols, int count) {
  num xa = 0, xb = p->w, sparkle = 1;
  grad(p, y, p->h, cols, count, xa, xb);
  for (num yy = y; yy < p->h; yy++) {
    num depth = (yy - y) / (p->h - y);
    for (num k = 0; k < ((6 - depth * 4) * (xb - xa) * sparkle) / 240; k++) {
      num x = ri(R, xa, xb);
      num len = ri(R, 2, 7 - floor(depth * 3));
      for (num i = 0; i < len && x + i < xb; i++) tint(p, x + i, yy, T->shine, 0.5 - depth * 0.3);
    }
    if (sun_r != 0) {
      num half = sun_r * (1.2 + depth * 0.8) + rr(R, -1, 1);
      if (mod(yy, 2) == 0 || rc(R, 0.35))
        for (num x = jround(sun_x - half); x < sun_x + half; x++)
          if (rc(R, 0.7)) tint(p, x, yy, T->sun, 0.75 - depth * 0.3);
    }
  }
}

/* water with nothing asked of it: no sun on it, the time of day's own colours */
static void still_water(pic *p, const tod *T, rng *R, num y) {
  water(p, T, R, y, -99, 0, T->water, 5);
}

/* ---------- Trees ---------- */

static void pine(pic *p, const tod *T, num x, num base, num h, const col *cols, int snow) {
  col lit = tone(T, cols[0], 1), body = tone(T, cols[1], 1), dark = tone(T, cols[2], 1);
  col white = tone(T, HEX(0xf4f8ff), 1);
  num tiers;
  rect(p, x, base - 2, 1, 2, dark);
  tiers = mx(2, jround(h / 4));
  for (num i = 0; i < h - 1; i++) {
    num tier = floor((i / (h - 1)) * tiers);
    num in_tier = (i / (h - 1)) * tiers - tier;
    num half = jround((tier + 1) * 0.9 + in_tier * 1.6 + tier * 0.25);
    num y = base - h + i;
    for (num dx = -half; dx <= half; dx++) {
      col c = dx < -half / 3 ? lit : dx > half / 3 ? dark : body;
      if (in_tier > 0.8 && fabs(dx) == half) c = dark;
      if (snow && in_tier < 0.3 && fabs(dx) < half) c = white;
      put(p, x + dx, y, c);
    }
  }
  put(p, x, base - h, lit);
}

#define TRUNK HEX(0x6b4527)

static void round_tree(pic *p, const tod *T, num x, num base, num r, const col *cols, col trunk) {
  col lit = tone(T, cols[0], 1), body = tone(T, cols[1], 1), dark = tone(T, cols[2], 1);
  num cy = base - r * 1.6;
  num blobs[4][3];
  blobs[0][0] = 0, blobs[0][1] = 0, blobs[0][2] = r;
  blobs[1][0] = -r * 0.62, blobs[1][1] = r * 0.3, blobs[1][2] = r * 0.68;
  blobs[2][0] = r * 0.62, blobs[2][1] = r * 0.25, blobs[2][2] = r * 0.7;
  blobs[3][0] = 0, blobs[3][1] = -r * 0.45, blobs[3][2] = r * 0.7;
  rect(p, x - 1, cy, 2, base - cy, tone(T, trunk, 1));
  put(p, x, base - 1, tone(T, deep(trunk, DEEP), 1));
  for (num y = floor(cy - r * 1.3); y <= cy + r; y++)
    for (num xx = floor(x - r * 1.5); xx <= x + r * 1.5; xx++) {
      int inside = 0;
      num lx, ly, light;
      for (int i = 0; i < 4; i++)
        if (sq(xx - x - blobs[i][0]) + sq(y - cy - blobs[i][1]) <= blobs[i][2] * blobs[i][2]) inside = 1;
      if (!inside) continue;
      lx = (xx - x) / r;
      ly = (y - cy) / r;
      light = -lx * 0.55 - ly * 0.85;
      put(p, xx, y, light > 0.3 + dither(xx, y) * 0.35 ? lit : light < -0.5 + dither(xx, y) * 0.35 ? dark : body);
    }
}

static void palm(pic *p, const tod *T, num x, num base, num h, num lean, const col *cols) {
  static const num FRONDS[6][3] = { { -1, 0.15, 10 }, { 1, 0.2, 10 }, { -0.75, -0.55, 6 }, { 0.8, -0.5, 6 }, { -0.95, 0.55, 8 }, { 0.95, 0.6, 8 } };
  col trunk = tone(T, HEX(0x9a6d3c), 1);
  col ring = tone(T, HEX(0x6a4628), 1);
  col lit, body;
  num tx = x, top;
  for (num i = 0; i < h; i++) {
    tx = x + lean * fd_pow(i / h, 1.6);
    put(p, tx, base - i, mod(i, 3) == 0 ? ring : trunk);
    put(p, tx + 1, base - i, ring);
  }
  lit = tone(T, cols[0], 1);
  body = tone(T, cols[1], 1);
  top = base - h;
  for (int f = 0; f < 6; f++) {
    num dx = FRONDS[f][0], dy = FRONDS[f][1], len = FRONDS[f][2];
    for (num i = 0; i < len; i++) {
      num fx = tx + dx * i;
      num fy = top + dy * i + (i * i) / (len * 1.3);
      put(p, fx, fy, i < len / 2 ? lit : body);
      put(p, fx, fy + 1, body);
    }
  }
  disc(p, tx + 0.5, top + 1.5, 1.5, tone(T, HEX(0x5a3a1e), 1));
}

/* a patch of grass blades and flowers along a line */
static void grass_tufts(pic *p, const tod *T, rng *R, const ridge *top, col lit_c, col dark_c, const col *flowers, int flower_count) {
  col lit = tone(T, lit_c, 1), dark = tone(T, dark_c, 1);
  for (num x = 0; x < p->w; x++) {
    num y = jround(ridge_at(top, x));
    if (rc(R, 0.35)) put(p, x, y - 1, rc(R, 0.5) ? lit : dark);
    if (rc(R, 0.08)) put(p, x, y - 2, lit);
    if (flower_count && rc(R, 0.07)) {
      col c = tone(T, flowers[rpick(R, flower_count)], 1);
      put(p, x, y - 2, c);
      put(p, x, y - 1, dark);
    }
  }
}

/* ---------- sprites.mjs: the little characters, drawn as text, a letter per colour ---------- */
/* The dolphin and the robot, which no scene draws, are left out. */

static const art ART_PERSON = { 13, { "..hhh..", ".hhhhh.", ".hsssh.", ".seses.", "..sss..", ".ccccc.", "ccccccc", "s.ccc.s", "..ccc..", "..lll..", "..l.l..", "..l.l..", ".ff.ff." } };
static const art ART_DRESS = { 13, { "..hhh..", ".hhhhh.", "hhsssh.", "hseses.", "h.sss..", ".ccccc.", "ccccccc", "s.ccc.s", ".ccccc.", "ccccccc", "..s.s..", "..s.s..", ".ff.ff." } };
static const art ART_BACK = { 13, { "..hhh..", ".hhhhh.", ".hhhhh.", ".hhhhh.", "..sss..", ".ccccc.", "ccccccc", "s.ccc.s", "..ccc..", "..lll..", "..l.l..", "..l.l..", ".ff.ff." } };
static const art ART_CHEER = { 13, { "s.....s", "c.hhh.c", "chhhhhc", ".hhhhh.", ".hhhhh.", "..sss..", ".ccccc.", ".ccccc.", "..ccc..", "..lll..", "..l.l..", "..l.l..", ".ff.ff." } };
static const art ART_WALK = { 13, { ".hhh.", "hhhhs", "hhses", ".hss.", "..s..", ".ccc.", "ccccc", "cccs.", ".ccc.", ".lll.", ".l.l.", "l...l", "f...f" } };
static const art ART_KID = { 9, { ".hhh.", "hhhhh", "seses", ".sss.", "ccccc", "s.c.s", ".ccc.", ".l.l.", ".f.f." } };
static const art ART_GUITAR = { 6, { "......n", ".....n.", ".bbbn..", "bbobb..", "bbbb...", ".bb...." } };
static const art ART_TRUMPET = { 3, { "....Y", "yyyyY", ".y..Y" } };
static const art ART_DRUM = { 5, { "rrrrrrr", "wwwwwww", "wrwwwrw", "wwrwrww", "rrrrrrr" } };
static const art ART_VIOLIN = { 5, { ".....n", "....n.", ".bbn..", "bbbb..", ".bb..." } };
static const art ART_NOTE = { 5, { "..x.", "..xx", "..x.", "xxx.", "xx.." } };
static const art ART_NOTES = { 5, { "..xxxx", "..x..x", "..x..x", "xxx.xx", "xx.xxx" } };
static const art ART_GULL_UP = { 3, { "ww.....ww", "..ww.ww..", "....w...." } };
static const art ART_GULL_FLAT = { 2, { "..w...w..", "ww.wgw.ww" } };
static const art ART_EAGLE = { 6, { "dd...............dd", ".ddd...........ddd.", "..ddddd..w..ddddd..", "....ddddwwwdddd....", ".......ddddd.......", "........d.d........" } };
static const art ART_GOOSE = { 5, { "...........", "gg.......hb", ".gggwwwwhh.", "...ggwww...", "....gg....." } };
static const art ART_FLUKE = { 11, { "dd................dd", "ddd..............ddd", ".dddl..........lddd.", "..ddddll....llddddd.", "...dddddddddddddddd.", ".....dddddddddddd...", ".......dddddddd.....", ".........dddd.......", ".........dddd.......", ".........dddd.......", "........dddddd......" } };
static const art ART_FISH = { 4, { "t..lll.", "ttbbbeb", "ttbbbbb", "t..ddd." } };
static const art ART_TINY_FISH = { 3, { "t.bb.", "tbbbe", "t.bb." } };
static const art ART_TURTLE = { 6, { "..f.........", "...gGgGg....", "..gGgGgGg.hh", ".gGgGgGgGghe", "..ggggggg.hh", "...f....f..." } };
static const art ART_JELLY = { 7, { ".ppp.", "pplpp", "ppppp", "p.p.p", ".p.p.", "p.p..", "..p.." } };
static const art ART_STARFISH = { 5, { "..o..", ".ooo.", "ooooo", ".o.o.", "o...o" } };
static const art ART_HORSE = { 13, { ".............e...", "............hhh..", "...........hhhhh.", "..........hhh.hhh", ".........hhh.....", "m.hhhhhhhhhh.....", "mhhhhhhhhhhh.....", "mhhhhhhhhhhh.....", ".hhhhhhhhhh......", ".hh.hh...hh.hh...", ".h...h...h...h...", ".h...h...h...h...", ".k...k...k...k..." } };
static const art ART_RIDER = { 9, { "..p...", ".pp...", ".aaa..", ".aAa..", ".aaa..", "aaaaa.", "accca.", ".ccc..", ".ccc.." } };
static const art ART_SOLDIER = { 12, { "..aaa..", ".aaaaa.", ".aAAAa.", "..sss..", ".ccccc.", "ccccccc", "s.cCc.s", "..ccc..", "..lll..", "..l.l..", "..l.l..", ".ff.ff." } };
static const art ART_COW = { 8, { "...........hh.", "twwwbbwwwwwhhh", "twbbbwwwwwwhen", ".wwwwwbbwwwhhn", ".wwwwwbbwww...", ".wu.......w...", ".ww.......ww..", ".kk.......kk.." } };
static const art ART_SHEEP = { 6, { ".wwwww...", "wwwwwwwff", "wwwwwwwfe", "wwwwwwwff", ".wwwwww..", ".k..k.k.." } };
static const art ART_CHICKEN = { 5, { "..r.", ".wwY", "www.", ".ww.", ".y.." } };
static const art ART_DEER = { 11, { "........a.a", ".........a.", "........hh.", "........hhe", ".........hn", ".bbbbbbbbh.", "bbbbbbbbbh.", ".bbbbbbbb..", ".b.b...b.b.", ".b.b...b.b.", ".k.k...k.k." } };
static const art ART_FOX = { 7, { "........o.o.", "........ooo.", "Wt.....oooen", "ttoooooooW..", ".ooooooow...", "..o.o..o.o..", "..k.k..k.k.." } };
static const art ART_RABBIT = { 6, { "...b.b", "...b.b", "..bbbb", ".bbbbe", "bbbbb.", "wbb.b." } };
static const art ART_GIRAFFE = { 18, { "......oo..", "......yyy.", "......yyye", "......yy..", "......yo..", "......oy..", ".....yy...", ".....oy...", ".....yo...", "....yy....", "..oyyoyy..", "yyyoyyyoy.", "yoyyyoyyy.", ".yyoyyyo..", ".y.y..y.y.", ".y.y..y.y.", ".y.y..y.y.", ".k.k..k.k." } };
static const art ART_ELEPHANT = { 11, { ".........ggg....", "...gggggggggg...", "..ggggggggGggg..", ".gggggggggGggeg.", "tggggggggggGgggg", ".ggggggggggggg.g", ".gggggggggggg..g", ".ggggggggggg...g", ".gg.gg..gg.gg..w", ".gg.gg..gg.gg...", ".gg.gg..gg.gg..." } };
static const art ART_CAMEL = { 11, { "..........cc.", ".........cccn", ".....cc...c..", "....cccc..c..", "..cccccccccc.", ".cccccccccc..", "t.cccccccc...", "..c.c...c.c..", "..c.c...c.c..", "..c.c...c.c..", "..k.k...k.k.." } };
static const art ART_PARROT = { 10, { "..rr.", ".rreY", ".rrr.", ".rrb.", ".rbb.", ".ryb.", "..rb.", "..r..", "..b..", "..b.." } };
static const art ART_PENGUIN = { 9, { "..kkk.", ".kkkeY", ".kkkk.", "kkkww.", "kkwww.", "kkwww.", "kkww..", ".kww..", ".YY..." } };
static const art ART_DUCK = { 7, { ".....gg..", "....ggeYY", "....gg...", ".....w...", "bbbbbbb..", ".bbbbbbb.", "..bbbbb.." } };
static const art ART_BUTTERFLY = { 3, { "ww.ww", "wwkww", ".w.w." } };
static const art ART_SATELLITE = { 5, { "ppppp...ppppp", "PpPpP.b.PpPpP", "pppppsbbspppp", "PpPpP.b.PpPpP", "ppppp...ppppp" } };
static const art ART_TELESCOPE = { 8, { ".......w", ".....ww.", "....ww..", "...ww...", "...k....", "..k.k...", ".k...k..", "k.....k." } };

static const uint32_t SKIN[] = { 0xffe3cc, 0xffdcbc, 0xf7d0b0, 0xf3c39c };
static const uint32_t HAIR[] = { 0x2b1e1a, 0x5a3a22, 0x8a5a2a, 0xe8b850, 0xc4482a, 0x1c1c2c, 0xe8e4dc, 0x3a2a4a };
static const uint32_t SHIRT[] = { 0xe84a4a, 0x4a8ae8, 0xf2c23e, 0x46c27a, 0xa25ad8, 0xff8a3a, 0xf272aa, 0xf4f4f4, 0x3ac2ca, 0x2f5fb8 };
static const uint32_t PANTS[] = { 0x36467a, 0x2a2a3a, 0x6a4a2a, 0x4a6a8a, 0x7a3a3a, 0x3a5a3a };

/* personColours(R, T, over): a colour that is NULL is picked, and one given is `over`'s */
static pal person_colours(rng *R, const tod *T, const col *hair, const col *skin, const col *shirt, const col *pants) {
  pal q = { 0, "hseclf", { { 0, 0, 0 } } };
  q.c[0] = tone(T, hair ? *hair : HEX(HAIR[rpick(R, COUNT(HAIR))]), 0.9);
  q.c[1] = tone(T, skin ? *skin : HEX(SKIN[rpick(R, COUNT(SKIN))]), 0.9);
  q.c[2] = tone(T, HEX(0x1a1420), 0.9);
  q.c[3] = tone(T, shirt ? *shirt : HEX(SHIRT[rpick(R, COUNT(SHIRT))]), 0.9);
  q.c[4] = tone(T, pants ? *pants : HEX(PANTS[rpick(R, COUNT(PANTS))]), 0.9);
  q.c[5] = tone(T, HEX(0x3a2620), 0.9);
  return q;
}

/* A person standing on `base` at x, in the colours given or their own; the outline follows the time of day. */
static void person(pic *p, const tod *T, rng *R, num x, num base, const art *pose, int flip, const pal *colours) {
  pal own;
  col outline;
  if (!colours) {
    own = person_colours(R, T, NULL, NULL, NULL, NULL);
    colours = &own;
  }
  outline = tone(T, HEX(0x24182a), 0.4);
  sprite(p, x, base - pose->h, pose, colours, flip, &outline);
}

/* how draw outlines a sprite: not at all, in a deep shade of its first colour, or in the colour given */
enum { LINE_NONE, LINE_OWN, LINE_IN };

/* any sprite with its own palette, outlined in a deep shade of its first colour unless told otherwise */
static void draw(pic *p, const tod *T, const art *a, num x, num y, const pal *q, int flip, int line_kind, col line_in, num k) {
  pal toned = *q;
  col outline = BLACK;
  for (int i = 0; q->key[i]; i++) toned.c[i] = tone(T, q->c[i], k);
  if (line_kind == LINE_OWN) outline = tone(T, deep(q->c[0], 0.55), k * 0.5);
  else if (line_kind == LINE_IN) outline = tone(T, line_in, k * 0.5);
  sprite(p, x, y, a, &toned, flip, line_kind == LINE_NONE ? NULL : &outline);
}

/* ---------- parts.mjs: bigger pieces the scenes share ---------- */

static void silhouette(pic *p, const art *a, num x, num y, col c, int flip) {
  pal q = { 1, "", { c } };
  sprite(p, x, y, a, &q, flip, NULL);
}

/* the picture above y0 mirrored below it, rippling, mixed toward the water's colour */
static void reflect(pic *p, num ya, num yb, col toward, num k, rng *R, num wobble) {
  size_t size = (size_t)p->iw * (size_t)p->ih * 4;
  uint8_t *src = (uint8_t *)take(p, size);
  memcpy(src, p->d, size);
  for (num y = ya; y < yb; y++) {
    num dy = y - ya;
    num sy = ya - 1 - floor(dy * 1.15);
    num shift;
    if (sy < 0) break;
    shift = jround(fd_sin(y * 1.9 + rnd(R) * 0.6) * wobble * (0.6 + dy / 8));
    for (num x = 0; x < p->w; x++) {
      num sx = mn(p->w - 1, mx(0, x + shift));
      const uint8_t *s = src + ((size_t)sy * (size_t)p->iw + (size_t)sx) * 4;
      put(p, x, y, mix(RGB(s[0], s[1], s[2]), toward, mn(0.9, k + dy * 0.012)));
    }
  }
}

/* rolling waves: crests catch the light, troughs fall into shade, whitecaps up close */
static void waves(pic *p, const tod *T, rng *R, num ya, num yb, num calm) {
  col foam = WHITE;
  num xa = 0, xb = p->w;
  col shade = deep(T->water[2], 0.35);
  for (num y = ya + 1; y < yb;) {
    num depth = (y - ya) / mx(1, yb - ya);
    num len = 8 + depth * 26;
    num phase = rnd(R) * 10;
    num amp = 0.4 + depth * 1.6;
    for (num x = xa; x < xb; x++) {
      num s = fd_sin((x / len) * PI * 2 + phase + fd_sin(x / 37 + phase) * 1.3);
      num yy = y + jround(-s * amp * 0.5);
      if (s > 0.45) tint(p, x, yy, T->shine, 0.35 + depth * 0.25);
      if (s > 0.8 + calm * 0.15 && depth > 0.25) put(p, x, yy - 1, tone(T, foam, 0.5));
      if (s < -0.35) tint(p, x, yy + 1, shade, 0.2 + depth * 0.2);
    }
    y += 2 + jround(depth * 4);
  }
}

static const col SMOKE[3] = { { 0xf2, 0xf2, 0xf2 }, { 0xcf, 0xcf, 0xd6 }, { 0x9a, 0x9a, 0xa8 } };

/* a puff of smoke or steam, darker underneath */
static void smoke(pic *p, const tod *T, num x, num y, num w, rng *R, const col *cols) {
  col toned[3];
  for (int i = 0; i < 3; i++) toned[i] = tone(T, cols[i], 0.7);
  cloud(p, T, x, y, w, R, toned);
}

/* a little spray of drops, white ones and pale blue */
static void splash(pic *p, const tod *T, rng *R, num x, num y, num w, num h) {
  for (num i = 0; i < w * h * 0.5; i++) {
    num dx = rr(R, -w / 2, w / 2);
    num up = (1 - fabs(dx) / (w / 2)) * h;
    num rise = rr(R, 0, up);
    col c = rc(R, 0.7) ? WHITE : HEX(0xbfe6ff);
    put(p, x + dx, y - rise, tone(T, c, 0.4));
  }
}

static void window4(pic *p, num x, num y, col lit, col frame) {
  rect(p, x, y, 3, 3, lit);
  put(p, x + 1, y, frame);
  put(p, x + 1, y + 2, frame);
  put(p, x, y + 1, frame);
  put(p, x + 2, y + 1, frame);
  put(p, x + 1, y + 1, frame);
}

#define HOUSE_WALL HEX(0xf2e2c4)
#define HOUSE_ROOF HEX(0xc84a3a)
#define LIT_BY_DARK (-1)

/*
 * a cottage: lit side and shaded side, a pitched roof, windows that glow after dark. `lit` is 0, 1
 * or LIT_BY_DARK for a house the scene doesn't say it of. Every house has its chimney.
 */
static void house(pic *p, const tod *T, rng *R, num x, num base, num w, num h, col wall, col roof, int snow, int lit) {
  col wall_c, wall_s, glass, frame;
  num rh, cx, chx, rows, cols, door;
  if (lit == LIT_BY_DARK) lit = T->dark > 0.3;
  x = jround(x);
  wall_c = tone(T, wall, 1);
  wall_s = tone(T, deep(wall, 0.2), 1);
  rect(p, x, base - h, w, h, wall_c);
  rect(p, x + w - 2, base - h, 2, h, wall_s);
  rh = mx(3, jround(w * 0.42));
  cx = x + (w - 1) / 2;
  chx = x + jround(w * 0.7);
  rect(p, chx, base - h - rh + 1, 2, rh - 1, tone(T, HEX(0x8a4a3a), 1));
  if (snow) rect(p, chx, base - h - rh + 1, 2, 1, tone(T, WHITE, 1));
  if (lit || rc(R, 0.6))
    for (num i = 0; i < 6; i++) tint(p, chx + jround(fd_sin(i * 1.3) * 1.5 + i * 0.4), base - h - rh - 1 - i * 1.6, tone(T, HEX(0xe8e8f0), 0.5), 0.55 - i * 0.07);
  for (num i = 0; i <= rh; i++) {
    num half = (i / rh) * (w / 2 + 1);
    num y = base - h - rh + i;
    for (num dx = jround(-half); dx <= jround(half); dx++) {
      num xx = jround(cx + dx);
      col c = dx <= 0 ? tone(T, roof, 1) : tone(T, deep(roof, 0.3), 1);
      if (snow) c = dx <= 0 ? tone(T, WHITE, 0.7) : tone(T, HEX(0xc4d4ee), 0.7);
      if (!snow && mod(y + (to_int(dx) & 1), 3) == 0) c = mix(c, deep(roof, 0.5), 0.35);
      put(p, xx, y, c);
    }
  }
  rect(p, x - 1, base - h, w + 2, 1, snow ? tone(T, HEX(0xeaf2ff), 0.7) : tone(T, deep(roof, 0.45), 1));
  glass = lit ? (rc(R, 0.85) ? HEX(0xffd26a) : HEX(0xffb84a)) : tone(T, HEX(0x8ccaf2), 1);
  frame = tone(T, deep(wall, 0.45), 1);
  rows = h >= 14 ? 2 : 1;
  cols = mx(1, floor((w - 4) / 6));
  for (num r = 0; r < rows; r++)
    for (num c = 0; c < cols; c++) {
      num wx = x + 2 + c * 6 + jround(((w - 4) - cols * 6) / 2) + 1;
      num wy = base - h + 2 + r * 6;
      int on;
      if (r == rows - 1 && c == floor(cols / 2) && cols > 1) continue;
      on = !lit || rc(R, 0.75);
      window4(p, wx, wy, on ? glass : tone(T, HEX(0x3a3a5a), 1), frame);
      if (lit && on) glow(p, wx + 1.5, wy + 1.5, 5, HEX(0xffcf70), 0.25);
    }
  door = x + jround(w / 2) - 1;
  rect(p, door, base - 5, 3, 5, tone(T, HEX(0x7a4a2a), 1));
  put(p, door + 2, base - 3, tone(T, HEX(0xe8c060), 1));
}

/* castle's block: a wall of stone with its battlements */
static void castle_block(pic *p, col lit, col sh, col dk, num bx, num by, num bw, num bh) {
  for (num yy = by; yy < by + bh; yy++)
    for (num xx = bx; xx < bx + bw; xx++) {
      int edge = xx >= bx + bw - mx(2, jround(bw * 0.3));
      col c = edge ? sh : lit;
      if (mod(yy - by, 3) == 2 && dither(xx, yy) < 0.5) c = mix(c, dk, 0.35);
      if (mod(yy - by, 3) != 2 && mod(xx + floor((yy - by) / 3) * 2, 5) == 0) c = mix(c, dk, 0.25);
      put(p, xx, yy, c);
    }
  for (num xx = bx; xx < bx + bw; xx += 2)
    if (mod(xx - bx, 4) == 0) put(p, xx, by - 1, lit);
}

/* castle's towerRoof: a pointed roof and its flag */
static void castle_tower_roof(pic *p, const tod *T, col roof, col banner, num tx, num ty, num tw) {
  num rh = jround(tw * 1.3);
  num fy;
  col flag_c;
  for (num i = 0; i < rh; i++) {
    num half = ((i + 1) / rh) * (tw / 2 + 1);
    for (num dx = -jround(half); dx <= jround(half); dx++) put(p, tx + tw / 2 + dx - 0.5, ty - rh + i, dx < 0 ? tone(T, roof, 1) : tone(T, deep(roof, 0.35), 1));
  }
  fy = ty - rh - 6;
  line(p, tx + tw / 2, fy, tx + tw / 2, ty - rh, tone(T, HEX(0x5a4a3a), 1));
  flag_c = tone(T, banner, 1);
  for (num i = 0; i < 5; i++)
    for (num j = 0; j < 3 - (i > 3 ? 1 : 0); j++) put(p, tx + tw / 2 + 1 + i, fy + j + (i > 2 ? 1 : 0) * mod(i, 2), flag_c);
}

/* a stone castle: towers with pointed roofs, battlements, banners */
static void castle(pic *p, const tod *T, num x, num base, num w, num h, col roof, col banner) {
  col stone = HEX(0xc8c0b4);
  col lit, sh, dk, glass;
  num wall_h, kw, kx, tw, gx, towers[2];
  x = jround(x);
  lit = tone(T, stone, 1);
  sh = tone(T, deep(stone, 0.25), 1);
  dk = tone(T, deep(stone, 0.5), 1);
  /* the wall */
  wall_h = jround(h * 0.5);
  castle_block(p, lit, sh, dk, x, base - wall_h, w, wall_h);
  /* the keep */
  kw = jround(w * 0.34);
  kx = x + jround(w * 0.33);
  castle_block(p, lit, sh, dk, kx, base - jround(h * 0.8), kw, jround(h * 0.8));
  castle_tower_roof(p, T, roof, banner, kx + 2, base - jround(h * 0.8), kw - 4);
  /* towers at the ends */
  tw = mx(7, jround(w * 0.16));
  towers[0] = x - 2;
  towers[1] = x + w - tw + 2;
  for (int i = 0; i < 2; i++) {
    castle_block(p, lit, sh, dk, towers[i], base - jround(h * 0.68), tw, jround(h * 0.68));
    castle_tower_roof(p, T, roof, banner, towers[i], base - jround(h * 0.68), tw);
  }
  /* gate and windows */
  gx = x + jround(w / 2) - 3;
  rect(p, gx, base - 8, 7, 8, tone(T, HEX(0x3a2a22), 1));
  rect(p, gx + 1, base - 9, 5, 1, tone(T, HEX(0x3a2a22), 1));
  for (num i = 0; i < 7; i += 2) line(p, gx + i, base - 8, gx + i, base - 1, tone(T, HEX(0x6a5a4a), 1));
  glass = T->dark > 0.3 ? HEX(0xffd06a) : tone(T, HEX(0x2a2a40), 1);
  for (num i = 0; i < 3; i++) rect(p, kx + 3 + i * jround((kw - 6) / 2.5), base - jround(h * 0.65), 2, 3, glass);
  /* long banners hanging from the wall */
  for (num i = 0; i < 2; i++) {
    num bx = x + jround(w * (0.18 + i * 0.6));
    rect(p, bx, base - wall_h + 1, 4, 9, tone(T, banner, 1));
    rect(p, bx + 1, base - wall_h + 3, 2, 4, tone(T, HEX(0xf2d050), 1));
    put(p, bx, base - wall_h + 10, tone(T, banner, 1));
    put(p, bx + 3, base - wall_h + 10, tone(T, banner, 1));
  }
}

/* galleon's X: a place along the ship, from the way it faces */
static num ship_x(num x, num dir, num dx) {
  return jround(x + dx * dir);
}

/* a tall ship with full sails, facing right unless flipped */
static void galleon(pic *p, const tod *T, num x, num water_y, num s, int flip, col flag, col stripe) {
  static const num MASTS[3] = { 0.3, 0.55, 0.8 };
  col sail = HEX(0xf4ecd8), hull = HEX(0x7a4a28);
  num dir = flip ? -1 : 1;
  num len = jround(34 * s);
  num hull_h = jround(7 * s);
  col hull_c = tone(T, hull, 1);
  col hull_s = tone(T, deep(hull, 0.35), 1);
  /* hull: a curved bottom, high at the back */
  for (num dx = 0; dx < len; dx++) {
    num t = dx / (len - 1);
    num top = water_y - hull_h - (t < 0.25 ? jround((0.25 - t) * 12 * s) : 0) - (t > 0.9 ? jround((t - 0.9) * 10 * s) : 0);
    num bottom = water_y + jround(2 * s) - jround(sq(fabs(t - 0.5)) * 6 * s);
    for (num y = top; y <= bottom; y++) {
      col c = y > water_y - hull_h * 0.35 ? hull_s : hull_c;
      if (y == top + jround(2 * s)) c = tone(T, stripe, 1);
      put(p, ship_x(x, dir, dx), y, c);
    }
    if (mod(dx, mx(3, jround(4 * s))) == 2 && dx > 4 && dx < len - 4 && s > 0.6) put(p, ship_x(x, dir, dx), top + jround(3.5 * s), tone(T, HEX(0x2a1a12), 1));
  }
  /* bowsprit */
  line(p, ship_x(x, dir, len - 1), water_y - hull_h, ship_x(x, dir, len + 7 * s), water_y - hull_h - 5 * s, tone(T, HEX(0x5a3a20), 1));
  /* masts and sails */
  for (int i = 0; i < 3; i++) {
    num mast = jround(len * MASTS[i]);
    num mh = jround((i == 1 ? 34 : 28) * s);
    num fy;
    line(p, ship_x(x, dir, mast), water_y - hull_h, ship_x(x, dir, mast), water_y - hull_h - mh, tone(T, HEX(0x5a3a20), 1));
    for (num k = 0; k < 2; k++) {
      num sw = jround((10 - k * 2.5) * s);
      num shh = jround((9 - k * 2) * s);
      num sy = water_y - hull_h - jround(5 * s) - k * jround(11 * s) - shh;
      for (num yy = 0; yy < shh; yy++)
        for (num dx = -sw / 2; dx <= sw / 2; dx++) {
          num belly = jround(fd_sin((yy / shh) * PI) * 1.5 * s);
          int lit = dx < sw / 6;
          put(p, ship_x(x, dir, mast + dx + belly), sy + yy, tone(T, lit ? sail : deep(sail, 0.18), 0.8));
        }
      line(p, ship_x(x, dir, mast - sw / 2 - 1), sy, ship_x(x, dir, mast + sw / 2 + 1), sy, tone(T, HEX(0x5a3a20), 1));
    }
    fy = water_y - hull_h - mh;
    for (num j = 0; j < 4; j++) put(p, ship_x(x, dir, mast + 1 + j), fy + mod(j, 2), tone(T, flag, 1));
    put(p, ship_x(x, dir, mast + 1), fy + 1, tone(T, flag, 1));
  }
}

/* a cannon's flash and its cloud */
static void cannon_fire(pic *p, const tod *T, rng *R, num x, num y, num dir) {
  glow(p, x + dir * 3, y, 10, HEX(0xffd070), 0.5);
  disc(p, x + dir * 2, y, 2, HEX(0xfff6c0));
  for (num i = 0; i < 3; i++) smoke(p, T, x + dir * (4 + i * 5) - 5, y + 2 - i, 10 + i * 3, R, SMOKE);
}

/* a hot air balloon: stripes around a lit side, a basket below */
static void balloon(pic *p, const tod *T, num cx, num cy, num r, col first, col second) {
  col a = tone(T, first, 0.8), b = tone(T, second, 0.8);
  num by;
  for (num y = floor(cy - r); y <= cy + r * 1.15; y++)
    for (num x = floor(cx - r); x <= cx + r; x++) {
      num dy = (y - cy) / r;
      num narrow = dy > 0 ? 1 - dy * 0.5 : 1;
      num dx = (x - cx + 0.5) / (r * narrow);
      num stripe, light;
      col c;
      if (dx * dx + sq(mn(dy, 0)) + sq(mx(dy, 0)) * 0.55 > 1) continue;
      stripe = mod(floor((fd_asin(mx(-1, mn(1, dx))) / PI + 0.5) * 6), 2);
      c = stripe != 0 ? a : b;
      light = -dx * 0.6 - dy * 0.5;
      if (light > 0.45) c = lighter(c, 0.3);
      else if (light < -0.35 + dither(x, y) * 0.2) c = deep(c, 0.3);
      put(p, x, y, c);
    }
  by = jround(cy + r * 1.15 + 3);
  line(p, cx - r * 0.45, cy + r * 1.05, cx - 1, by, tone(T, HEX(0x5a4030), 1));
  line(p, cx + r * 0.45, cy + r * 1.05, cx + 1, by, tone(T, HEX(0x5a4030), 1));
  rect(p, cx - 2, by, 4, mx(2, jround(r / 3)), tone(T, HEX(0x9a6a3a), 1));
}

/* a wind turbine, its blades at an angle */
static void turbine(pic *p, const tod *T, num x, num base, num h, num angle) {
  col white = tone(T, HEX(0xf4f6fa), 1);
  col grey = tone(T, HEX(0xc2c8d4), 1);
  num hy;
  for (num y = base - h; y < base; y++) {
    num half = ((y - (base - h)) / h) * 1.2;
    put(p, x, y, white);
    if (half > 0.6) put(p, x + 1, y, grey);
  }
  hy = base - h;
  for (num k = 0; k < 3; k++) {
    num a = angle + (k * PI * 2) / 3;
    num L = h * 0.55;
    for (num i = 0; i < L; i++) put(p, jround(x + fd_cos(a) * i), jround(hy + fd_sin(a) * i), i < L * 0.7 ? white : grey);
  }
  rect(p, x - 1, hy - 1, 3, 2, grey);
}

/* a dish for listening to the sky */
static void dish(pic *p, const tod *T, num x, num base, num r, num tilt) {
  col white = tone(T, HEX(0xeef2f8), 0.8);
  col shade = tone(T, HEX(0x9aa6bc), 0.8);
  col leg = tone(T, HEX(0x6a7488), 0.8);
  num cy, fx, fy;
  line(p, x - r * 0.5, base, x, base - r * 0.9, leg);
  line(p, x + r * 0.5, base, x, base - r * 0.9, leg);
  rect(p, x - 1, base - r * 0.9, 2, r * 0.9, leg);
  cy = base - r * 1.4;
  for (num y = -r; y <= r; y++)
    for (num xx = -r; xx <= r; xx++) {
      num u = xx * fd_cos(tilt) + y * fd_sin(tilt);
      num v = -xx * fd_sin(tilt) + y * fd_cos(tilt);
      num e = sq(u / r) + sq(v / (r * 0.45));
      if (e <= 1) put(p, x + xx, cy + y, e > 0.55 ? white : v > 0 ? shade : mix(white, shade, 0.5));
    }
  fx = x + jround(fd_sin(tilt) * r * 0.9);
  fy = cy - jround(fd_cos(tilt) * r * 0.9);
  line(p, x, cy, fx, fy, leg);
  put(p, fx, fy, tone(T, HEX(0xff5a4a), 0.3));
}

/* a firework burst with its trail of sparks */
static void firework(pic *p, rng *R, num cx, num cy, num r, col c) {
  num n;
  glow(p, cx, cy, r * 1.9, c, 0.3);
  n = 12 + jround(r);
  for (num k = 0; k < n; k++) {
    num a = (k / n) * PI * 2 + rr(R, -0.08, 0.08);
    num reach = r * rr(R, 0.85, 1.05);
    num ex, ey;
    /* a trail that fades toward the middle, and a bright spark at its end */
    for (num i = reach * 0.45; i < reach; i += 1) {
      num t = i / reach;
      num fall = t * t * 2.2;
      tint(p, cx + fd_cos(a) * i, cy + fd_sin(a) * i + fall, c, 0.25 + t * 0.6);
    }
    ex = cx + fd_cos(a) * reach;
    ey = cy + fd_sin(a) * reach + 2.2;
    put(p, ex, ey, lighter(c, 0.7));
    if (rc(R, 0.5)) put(p, ex, ey + 2, c);
  }
  glow(p, cx, cy, 2.5, WHITE, 0.5);
}

/* a rocket, its flame and the smoke rolling away */
static void rocket(pic *p, const tod *T, rng *R, num x, num base, num h, num lift) {
  col body = tone(T, HEX(0xf2f4f8), 0.6);
  col shade = tone(T, HEX(0xb8c0d0), 0.6);
  col red = tone(T, HEX(0xe8403a), 0.6);
  num w = mx(5, jround(h / 5.5));
  num top = base - h - lift;
  num fy;
  for (num y = top; y < base - lift; y++) {
    num t = (y - top) / h;
    num half = t < 0.18 ? mx(1, jround((t / 0.18) * (w / 2))) : w / 2;
    for (num dx = -floor(half); dx < ceil(half); dx++) put(p, x + dx, y, dx >= half / 3 ? shade : t > 0.18 && t < 0.24 ? red : body);
  }
  rect(p, x - 1, top + jround(h * 0.3), 2, 2, tone(T, HEX(0x3a6ad0), 0.6));
  for (num s = -1; s <= 1; s += 2)
    for (num i = 0; i < 4; i++) line(p, x + s * (w / 2 + i * 0.5), base - lift - 5 + i, x + s * (w / 2 + i * 0.5), base - lift, red);
  fy = base - lift;
  for (num y = 0; y < 10 + lift * 0.3; y++) {
    num half = mx(0, (w / 2) * (1 - y / (12 + lift * 0.3)) + rr(R, -0.5, 0.5));
    for (num dx = -half; dx <= half; dx++) put(p, x + dx, fy + y, y < 3 ? WHITE : fabs(dx) < half / 2 ? HEX(0xfff2a0) : HEX(0xff9a3a));
  }
  glow(p, x, fy + 4, 16, HEX(0xffb060), 0.45);
}

/* a steam engine and its carriages, facing right: where its smokestack is comes back in stack_x and stack_y */
static void train(pic *p, const tod *T, num x, num rail, num cars, col car, num *stack_x, num *stack_y) {
  col dark = tone(T, HEX(0x2a2a36), 0.7);
  col red = tone(T, HEX(0xd8403a), 0.7);
  col gold = tone(T, HEX(0xe8c050), 0.7);
  col pane = T->dark > 0.3 ? HEX(0xffd26a) : tone(T, HEX(0xbfe4ff), 0.7);
  num cx = x;
  for (num i = 0; i < cars; i++) {
    col c = tone(T, car, 0.7);
    rect(p, cx, rail - 9, 16, 7, c);
    rect(p, cx, rail - 10, 16, 1, tone(T, deep(car, 0.4), 0.7));
    rect(p, cx, rail - 4, 16, 1, tone(T, deep(car, 0.4), 0.7));
    for (num k = 0; k < 3; k++) rect(p, cx + 2 + k * 5, rail - 8, 3, 3, pane);
    disc(p, cx + 3, rail - 1, 1.6, dark);
    disc(p, cx + 13, rail - 1, 1.6, dark);
    cx += 17;
  }
  /* engine */
  rect(p, cx, rail - 7, 16, 5, dark);
  rect(p, cx, rail - 12, 5, 10, dark);
  rect(p, cx - 1, rail - 13, 7, 1, red);
  rect(p, cx + 1, rail - 11, 3, 3, pane);
  rect(p, cx + 11, rail - 11, 2, 4, dark);
  rect(p, cx + 10, rail - 12, 4, 1, red);
  rect(p, cx + 5, rail - 5, 11, 1, gold);
  rect(p, cx - 1, rail - 3, 18, 1, red);
  disc(p, cx + 3, rail - 1, 2, red);
  disc(p, cx + 8, rail - 1, 2, red);
  disc(p, cx + 13, rail - 1, 2, red);
  line(p, cx + 16, rail - 2, cx + 18, rail, red);
  if (T->dark > 0.3) glow(p, cx + 18, rail - 5, 10, HEX(0xfff0a0), 0.5);
  *stack_x = cx + 11;
  *stack_y = rail - 13;
}

/* ---------- nature.mjs: scenes of the sea, the land and its animals ---------- */

/* a colour written as the site writes it, '#rrggbb', and a palette: its letters, then their colours in order */
#define C(v) HEX(0x##v)
#define PAL(keys, ...) (&(pal){ 0, keys, { __VA_ARGS__ } })
/* T.tone('#rrggbb') and T.tone('#rrggbb', k) in a scene, whose time of day is T */
#define TONE(v) tone(&T, C(v), 1)
#define TONEK(v, k) tone(&T, C(v), k)

static const col GRASS[3] = { { 0xa4, 0xe4, 0x5c }, { 0x62, 0xbc, 0x48 }, { 0x3c, 0x8c, 0x3e } };
static const col GRASS_FAR[3] = { { 0xb0, 0xdc, 0x94 }, { 0x80, 0xbc, 0x7c }, { 0x60, 0xa0, 0x6c } };
static const col PINE[3] = { { 0x4c, 0x9c, 0x5c }, { 0x2e, 0x70, 0x46 }, { 0x1c, 0x4a, 0x36 } };
static const col LEAF[3] = { { 0x94, 0xd4, 0x52 }, { 0x4c, 0xa2, 0x42 }, { 0x2a, 0x6a, 0x34 } };
static const col FLOWERS[5] = { { 0xff, 0x5a, 0x7a }, { 0xff, 0xd8, 0x4a }, { 0xff, 0xff, 0xff }, { 0xb0, 0x7a, 0xf0 }, { 0xff, 0x8a, 0x3a } };

static int pick_time(rng *R, const int *names, int count) {
  return names[rpick(R, count)];
}

#define TIME_FROM(R, ...) time_of(pick_time(R, (const int[]){ __VA_ARGS__ }, COUNT(((const int[]){ __VA_ARGS__ }))))

/* skyWith: the sky, its sun where `sun_at` says or where the numbers put it, and clouds. Returns the sun's x. */
static num sky_with(pic *p, const tod *T, rng *R, num horizon, num clouds_from, num clouds_to, const num *sun_at) {
  num sx, sy, r, n;
  sky(p, T, horizon, R);
  sx = sun_at ? sun_at[0] : ri(R, 20, p->w - 20);
  sy = sun_at ? sun_at[1] : ri(R, 6, mx(7, horizon - 12));
  r = T->moon ? ri(R, 3, 4) : ri(R, 4, 6);
  sun(p, T, sx, sy, r, R);
  n = ri(R, clouds_from, clouds_to);
  for (num i = 0; i < n; i++) {
    num x = ri(R, -10, p->w - 10);
    num y = ri(R, 9, mx(10, horizon - 5));
    num w = ri(R, 16, 44);
    cloud(p, T, x, y, w, R, T->cloud);
  }
  return sx;
}

static void pine_row(pic *p, const tod *T, rng *R, num base, num hmin, num hmax, const col *cols, num gap, num far, int snow, num wobble, int fill) {
  col toned[3];
  tod same = tone_same();
  const tod *flat = far != 0 ? &same : T;
  for (int i = 0; i < 3; i++) toned[i] = far != 0 ? far_of(T, cols[i], far) : cols[i];
  if (fill) rect(p, 0, base - 1, p->w, p->h - base + 1, far != 0 ? toned[2] : tone(T, cols[2], 1));
  for (num x = ri(R, -4, gap); x < p->w + 4; x += ri(R, mx(2, gap - 2), gap + 2)) {
    num at = base + ri(R, 0, wobble);
    num h = ri(R, hmin, hmax);
    pine(p, flat, x, at, h, toned, snow);
  }
}

static const pal GULL = { 0, "wg", { { 0xff, 0xff, 0xff }, { 0x8a, 0x96, 0xa8 } } };

/* ---------- The sea ---------- */

static void seaside(pic *p, rng *R) {
  tod T = TIME_FROM(R, MORNING, DAY, GOLDEN, SUNSET);
  num hz = ri(R, 27, 32);
  num sx = sky_with(p, &T, R, hz, 1, 3, NULL);
  int left;
  num cw, top0, cracks[9], lx, lbase, lh, ly;
  noise1 edge, strata;
  col rock[4], grass[3], red, white, shade;
  water(p, &T, R, hz, sx, 3, T.water, 5);
  waves(p, &T, R, hz + 2, p->h, 0.3);
  if (rc(R, 0.8)) {
    num bx = ri(R, 70, p->w - 70);
    col c = far_of(&T, C(fbf6ea), 0.15);
    for (num i = 0; i < 7; i++) rect(p, bx - floor(i / 2), hz - 8 + i, 1 + floor(i / 2), 1, c);
    rect(p, bx - 4, hz - 1, 8, 1, far_of(&T, C(8a4a3a), 0.25));
  }
  /* a cliff with a lighthouse on one side */
  left = rc(R, 0.5);
  cw = ri(R, 56, 84);
  top0 = ri(R, 17, 22);
  edge = noise(p, R, p->w, 10);
#define X(i) (left ? (i) : p->w - 1 - (i))
#define CRACKED(i) (cracks[0] == (i) || cracks[1] == (i) || cracks[2] == (i) || cracks[3] == (i) || cracks[4] == (i) || cracks[5] == (i) || cracks[6] == (i) || cracks[7] == (i) || cracks[8] == (i))
  rock[0] = TONE(e2c49e);
  rock[1] = TONE(b8926e);
  rock[2] = TONE(86644e);
  rock[3] = TONE(5a4038);
  for (int i = 0; i < 3; i++) grass[i] = tone(&T, GRASS[i], 1);
  strata = noise(p, R, p->w, 14);
  for (int i = 0; i < 9; i++) cracks[i] = ri(R, 2, cw - 2);
  for (num i = 0; i < cw + 10; i++) {
    num fall = i > cw ? fd_pow((i - cw) / 10, 1.4) * (p->h - top0) : 0;
    num top = jround(top0 + nz(&edge, i) * 1.5 + fall);
    for (num y = top; y < p->h; y++) {
      num d = y - top;
      num band = mod(y + jround(nz(&strata, i) * 4), 7);
      num face;
      col c = band == 0 ? rock[2] : band == 1 && dither(i, y) < 0.5 ? rock[1] : band > 4 ? rock[1] : rock[0];
      if (CRACKED(i) && mod(y * 3 + i, 11) < 6) c = rock[3];
      if (CRACKED(i - 1) && mod(y * 3 + i - 1, 11) < 6) c = rock[1];
      face = cw - i;
      if (face < 4) c = face < 1 ? rock[3] : dither(i, y) < 0.6 ? rock[2] : c;
      if (i > cw) c = mod(y + i, 5) == 0 ? rock[2] : rock[3];
      if (d < 2 && i <= cw) c = d == 0 ? grass[0] : grass[1];
      if (d == 2 && i <= cw && dither(i, y) < 0.5) c = grass[2];
      if (d > 2 && d < 5 && i <= cw && mod(i * 5, 7) == 0) c = grass[2];
      put(p, X(i), y, c);
    }
  }
  /* foam where the sea meets the rock */
  for (num y = hz + 4; y < p->h; y++) {
    num i = cw + jround(fd_pow((y - top0) / (p->h - top0), 1 / 1.4) * 10);
    for (num k = 0; k < 4; k++)
      if (rc(R, 0.6)) put(p, X(i + k), y, TONEK(ffffff, 0.4));
  }
  splash(p, &T, R, X(cw + 8), p->h - 2, 10, 8);
  /* the lighthouse */
  lx = X(jround(cw * rr(R, 0.35, 0.6)));
  lbase = top0 + 1;
  lh = 22;
  red = TONE(e0463c);
  white = TONE(f6f2ea);
  shade = TONE(c6bcb4);
  for (num y = 0; y < lh; y++) {
    num half = 3 - floor((y / lh) * 1.5);
    int band = mod(floor(y / 4), 2) == 0;
    for (num dx = -half; dx < half; dx++) put(p, lx + dx, lbase - y, band ? (dx >= half - 2 ? deep(red, 0.25) : red) : dx >= half - 2 ? shade : white);
  }
  ly = lbase - lh;
  rect(p, lx - 3, ly - 1, 6, 1, TONE(3a3a4a));
  rect(p, lx - 2, ly - 5, 4, 4, T.dark > 0.2 ? C(fff2a0) : TONE(ffe680));
  rect(p, lx - 2, ly - 5, 1, 4, TONE(3a3a4a));
  rect(p, lx + 1, ly - 5, 1, 4, TONE(3a3a4a));
  for (num i = 0; i < 4; i++) rect(p, lx - 3 + i, ly - 6 - i, 6 - i * 2, 1, red);
  if (T.dark > 0.1) {
    num dir = left ? 1 : -1;
    glow(p, lx, ly - 3, 12, C(fff0a0), 0.6);
    for (num k = 4; k < 70; k++)
      for (num w = -floor(k / 9); w <= floor(k / 9); w++) tint(p, lx + dir * k, ly - 3 + w - jround(k * 0.08), C(fff6c0), 0.28 * (1 - k / 70));
  }
  rect(p, lx + (left ? 4 : -9), lbase - 5, 5, 5, white);
  rect(p, lx + (left ? 4 : -9), lbase - 6, 5, 1, red);
  /* gulls */
  for (num i = 0; i < ri(R, 2, 4); i++) {
    const art *a = rc(R, 0.5) ? &ART_GULL_UP : &ART_GULL_FLAT;
    num x = ri(R, 20, p->w - 30);
    num y = ri(R, 4, hz - 8);
    draw(p, &T, a, x, y, &GULL, 0, LINE_IN, C(4a5468), 1);
  }
#undef X
#undef CRACKED
}

static void whales(pic *p, rng *R) {
  tod T = TIME_FROM(R, MORNING, DAY, GOLDEN, SUNSET);
  num hz = ri(R, 22, 28);
  num sx = sky_with(p, &T, R, hz, 2, 4, NULL);
  num tx, ty, wx, wy;
  water(p, &T, R, hz, sx, 3, T.water, 5);
  waves(p, &T, R, hz + 1, p->h, 0.5);
  tx = ri(R, 40, p->w - 60);
  ty = ri(R, hz + 6, p->h - 17);
  draw(p, &T, &ART_FLUKE, tx, ty, PAL("dl", C(34465e), C(8496b2)), 0, LINE_IN, C(172030), 0.7);
  for (int i = 0; i < 26; i++) {
    int side = rc(R, 0.5);
    num a = side ? ri(R, -1, 2) : ri(R, 16, 19);
    num b = ri(R, -1, 1);
    num y = ri(R, 2, 12);
    col c = rc(R, 0.6) ? C(ffffff) : C(bfe6ff);
    put(p, tx + a + b, ty + y, tone(&T, c, 0.3));
  }
  for (num dx = -8; dx < 28; dx++) {
    num y = ty + 11 + jround(fabs(dx - 9.5) / 9);
    if (rc(R, 0.8)) put(p, tx + dx, y, TONEK(ffffff, 0.4));
    if (fabs(dx - 9.5) < 10 && rc(R, 0.5)) put(p, tx + dx, y - 1, TONEK(e6f6ff, 0.4));
  }
  /* a second whale's back, blowing */
  wx = tx + (tx > p->w / 2 ? -ri(R, 70, 110) : ri(R, 70, 110));
  wy = ri(R, hz + 7, hz + 12);
  for (num y = wy - 4; y < wy; y++)
    for (num x = wx - 13; x <= wx + 13; x++) {
      num e = sq((x - wx) / 13) + sq((y - wy) / 4);
      if (e <= 1) put(p, x, y, tone(&T, e < 0.35 && y < wy - 2 ? C(62789a) : C(3a4c66), 0.7));
    }
  rect(p, wx + 5, wy - 6, 2, 2, TONEK(3a4c66, 0.7));
  put(p, wx + 6, wy - 7, TONEK(3a4c66, 0.7));
  for (num x = wx - 15; x <= wx + 15; x++)
    if (rc(R, 0.8)) put(p, x, wy, TONEK(ffffff, 0.4));
  for (int i = 0; i < 40; i++) {
    num h = rr(R, 0, 13);
    num spread = (h / 13) * 6;
    num dx = rr(R, -spread, spread);
    col c = rc(R, 0.7) ? C(ffffff) : C(cfeaff);
    put(p, wx + 5 + dx, wy - 2 - h, tone(&T, c, 0.3));
  }
  /* a ship far away */
  if (rc(R, 0.6)) {
    num bx = ri(R, 20, p->w - 20);
    rect(p, bx - 5, hz - 2, 11, 2, far_of(&T, C(4a3a3a), 0.35));
    rect(p, bx - 1, hz - 7, 1, 5, far_of(&T, C(4a3a3a), 0.35));
    rect(p, bx - 3, hz - 6, 2, 3, far_of(&T, C(fffaf0), 0.2));
    rect(p, bx, hz - 6, 3, 3, far_of(&T, C(fffaf0), 0.2));
  }
  for (num i = 0; i < ri(R, 2, 4); i++) {
    const art *a = rc(R, 0.5) ? &ART_GULL_UP : &ART_GULL_FLAT;
    num x = ri(R, 10, p->w - 20);
    num y = ri(R, 3, hz - 8);
    draw(p, &T, a, x, y, &GULL, 0, LINE_IN, C(4a5468), 1);
  }
}

/* underwater's branch: a coral's arm and the two it splits into */
static void coral_branch(pic *p, const tod *U, rng *R, col c, num bx, num by, num len, num ang, num depth) {
  num xa = bx, ya = by;
  for (num k = 0; k < len; k++) {
    xa += fd_cos(ang);
    ya -= fd_sin(ang);
    put(p, xa, ya, tone(U, c, 1));
    if (depth > 1) put(p, xa + 1, ya, tone(U, deep(c, 0.25), 1));
  }
  put(p, xa, ya - 1, tone(U, lighter(c, 0.45), 1));
  if (depth > 0) {
    num turn = rr(R, 0.3, 0.6);
    coral_branch(p, U, R, c, xa, ya, len * 0.7, ang + turn, depth - 1);
    turn = rr(R, 0.3, 0.6);
    coral_branch(p, U, R, c, xa, ya, len * 0.7, ang - turn, depth - 1);
  }
}

static void underwater(pic *p, rng *R) {
  static const col DEEPS[2][5] = {
    { { 0xa6, 0xee, 0xf8 }, { 0x56, 0xc6, 0xe8 }, { 0x2a, 0x98, 0xd4 }, { 0x1a, 0x6c, 0xb2 }, { 0x12, 0x4a, 0x88 } },
    { { 0xb8, 0xf2, 0xe8 }, { 0x5a, 0xd0, 0xd0 }, { 0x2a, 0xa0, 0xbe }, { 0x1a, 0x74, 0xa6 }, { 0x13, 0x50, 0x7e } },
  };
  static const uint32_t CORALS[5] = { 0xff7a8a, 0xff9a4a, 0xc87ae8, 0xffd24a, 0xff5ab4 };
  static const pal SCHOOLS[2] = {
    { 0, "bte", { { 0xbf, 0xe8, 0xff }, { 0x8a, 0xc4, 0xee }, { 0x1a, 0x2a, 0x4a } } },
    { 0, "bte", { { 0xff, 0xe2, 0x5a }, { 0xff, 0xa8, 0x3a }, { 0x2a, 0x1a, 0x1a } } },
  };
  static const pal BRIGHT[4] = {
    { 0, "lbted", { { 0xff, 0xf2, 0xa0 }, { 0xff, 0xd0, 0x30 }, { 0xff, 0x8a, 0x20 }, { 0x1a, 0x1a, 0x2a }, { 0xe8, 0xa0, 0x20 } } },
    { 0, "lbted", { { 0x9a, 0xc8, 0xff }, { 0x3a, 0x72, 0xe8 }, { 0xff, 0xd0, 0x40 }, { 0x1a, 0x1a, 0x2a }, { 0x2a, 0x4a, 0xb0 } } },
    { 0, "lbted", { { 0xff, 0xff, 0xff }, { 0xff, 0x7a, 0x2a }, { 0xff, 0x5a, 0x1a }, { 0x1a, 0x1a, 0x2a }, { 0xff, 0xff, 0xff } } },
    { 0, "lbted", { { 0xff, 0xc8, 0xe8 }, { 0xff, 0x6a, 0xb4 }, { 0xc8, 0x4a, 0x9a }, { 0x1a, 0x1a, 0x2a }, { 0xe0, 0x4a, 0x8a } } },
  };
  const col *deep_c = DEEPS[rpick(R, 2)];
  tod U;
  noise1 n;
  ridge sand_top;
  const pal *school;
  num scx, scy;
  int flip_s;
  grad(p, 0, p->h, deep_c, 5, 0, p->w);
  /* U: { tone: (c, k = 1) => mix(c, '#2a78b4', 0.18 * k), far: (c, k = 0.5) => mix(c, '#4aa6d4', k), dark: 0, night: false } */
  memset(&U, 0, sizeof(U));
  U.tone_kind = TONE_AMBIENT;
  U.tone_to = C(2a78b4);
  U.tone_dark = 0.18;
  U.far_plain = 1;
  U.far_haze = C(4aa6d4);
  /* the surface shimmering at the top */
  for (num x = 0; x < p->w; x++) {
    num y = jround(1 + fd_sin(x / 5) * 0.8);
    put(p, x, y, RGB(230, 252, 255));
    if (mod(x, 7) < 3) put(p, x, y + 1, RGB(190, 240, 255));
  }
  /* light coming down */
  for (num k = 0; k < ri(R, 4, 7); k++) {
    num xa = ri(R, -30, p->w);
    num w = ri(R, 3, 9);
    for (num y = 2; y < p->h; y++)
      for (num i = 0; i < w; i++) tint(p, xa + i + jround(y * 0.45), y, WHITE, 0.2 * (1 - y / p->h));
  }
  /* far rocks */
  n = noise(p, R, p->w, 30);
  LAND(p, x, y, d, 40 + nz(&n, x) * 6, p->h)
    put(p, x, y, d < 1 ? far_of(&U, C(7ab8d4), 0.4) : far_of(&U, C(3a7aa8), 0.45));
  /* the sand */
  sand_top = flat_ridge(p, R, 51, 3, 40);
  LAND(p, x, y, d, ridge_at(&sand_top, x), p->h) {
    col c = d < 1 ? C(fff0c0) : mod(x + y * 3, 9) == 0 ? C(c8a874) : C(ecd49a);
    if (d > 4 && dither(x, y) < 0.4) c = C(d2b480);
    put(p, x, y, tone(&U, c, 1));
  }
  /* seaweed */
  for (num i = 0; i < ri(R, 5, 9); i++) {
    num x = ri(R, 0, p->w);
    num h = ri(R, 10, 26);
    num ph = rnd(R) * 6;
    for (num y = 0; y < h; y++) {
      num xx = x + jround(fd_sin(y * 0.35 + ph) * 1.6);
      put(p, xx, ridge_at(&sand_top, x) - y, tone(&U, mod(y, 4) == 0 ? C(7ad25a) : C(3c9a46), 1));
      put(p, xx + 1, ridge_at(&sand_top, x) - y, tone(&U, C(2a7438), 1));
    }
  }
  /* corals */
  for (num i = 0; i < ri(R, 5, 8); i++) {
    num x = ri(R, 4, p->w - 4);
    num base = jround(ridge_at(&sand_top, x)) + 1;
    col c = HEX(CORALS[rpick(R, 5)]);
    num kind = ri(R, 0, 2);
    if (kind == 0) {
      num len = ri(R, 4, 7);
      num ang = PI / 2 + rr(R, -0.2, 0.2);
      coral_branch(p, &U, R, c, x, base, len, ang, 3);
    } else if (kind == 1) {
      num r = ri(R, 4, 7);
      for (num y = -r; y <= 0; y++)
        for (num dx = -r * 1.3; dx <= r * 1.3; dx++)
          if (sq(dx / (r * 1.3)) + sq(y / r) <= 1) {
            int groove = fd_sin(dx * 1.4 + fd_sin(y * 1.1) * 2) > 0.5;
            put(p, x + dx, base + y, tone(&U, groove ? deep(c, 0.3) : y < -r * 0.5 ? lighter(c, 0.25) : c, 1));
          }
    } else {
      num h = ri(R, 9, 15);
      for (num k = -4; k <= 4; k++) {
        num a = PI / 2 + k * 0.18;
        for (num t = 0; t < h; t++)
          if (mod(t + k, 2) == 0 || t > h * 0.6) put(p, x + fd_cos(a) * t, base - fd_sin(a) * t, tone(&U, t > h * 0.7 ? lighter(c, 0.3) : c, 1));
      }
    }
  }
  if (rc(R, 0.7)) draw(p, &U, &ART_STARFISH, ri(R, 10, p->w - 10), 53, PAL("o", C(ff7a3a)), 0, LINE_IN, C(9a3a1a), 1);
  /* fish: a school and a few bright ones */
  school = &SCHOOLS[rpick(R, 2)];
  scx = ri(R, 30, p->w - 30);
  scy = ri(R, 14, 34);
  flip_s = rc(R, 0.5);
  for (num i = 0; i < ri(R, 9, 16); i++) {
    num dx = ri(R, -22, 22);
    num dy = ri(R, -7, 7);
    draw(p, &U, &ART_TINY_FISH, scx + dx, scy + dy, school, flip_s, LINE_NONE, BLACK, 1);
  }
  for (num i = 0; i < ri(R, 3, 6); i++) {
    num x = ri(R, 5, p->w - 12);
    num y = ri(R, 8, 44);
    const pal *q = &BRIGHT[rpick(R, 4)];
    int flip = rc(R, 0.5);
    draw(p, &U, &ART_FISH, x, y, q, flip, LINE_OWN, BLACK, 1);
  }
  if (rc(R, 0.6)) {
    num x = ri(R, 20, p->w - 30);
    num y = ri(R, 12, 34);
    int flip = rc(R, 0.5);
    draw(p, &U, &ART_TURTLE, x, y, PAL("gGhef", C(7ab84a), C(4a7a2a), C(a8d07a), C(1a2a1a), C(8ac05a)), flip, LINE_OWN, BLACK, 1);
  }
  if (rc(R, 0.5))
    for (num i = 0; i < ri(R, 1, 3); i++) {
      num x = ri(R, 10, p->w - 10);
      num y = ri(R, 6, 30);
      draw(p, &U, &ART_JELLY, x, y, PAL("pl", C(f2b4ff), C(ffffff)), 0, LINE_IN, C(b46ad4), 1);
    }
  /* bubbles */
  for (num i = 0; i < ri(R, 8, 16); i++) {
    num x = ri(R, 0, p->w);
    num y = ri(R, 4, 48);
    if (rc(R, 0.6)) {
      put(p, x, y, RGB(230, 250, 255));
    } else {
      put(p, x, y - 1, RGB(220, 248, 255));
      put(p, x - 1, y, RGB(220, 248, 255));
      put(p, x + 1, y, RGB(190, 236, 255));
      put(p, x, y + 1, RGB(190, 236, 255));
    }
  }
}

/* arctic's floe: a slab of ice, its peak toward one end */
static void floe(pic *p, const tod *T, const col *ice, num x, num y, num w, num h, num peak) {
  for (num dx = 0; dx < w; dx++) {
    num t = dx / (w - 1);
    num top = y - jround(peak * fd_pow(fd_sin(PI * mn(1, t * 1.2)), 0.8)) - (mod(dx, 7) == 3 ? 1 : 0);
    for (num yy = top; yy < y + h; yy++) {
      col c = yy >= y ? ice[2] : t < 0.55 ? ice[0] : ice[1];
      if (yy == y + h - 1) c = ice[3];
      put(p, x + dx, yy, c);
    }
  }
  for (num dx = 1; dx < w - 1; dx++) put(p, x + dx, y + h, tone(T, C(2a6aa6), 1));
}

static void arctic(pic *p, rng *R) {
  static const col SNOWY[4] = { { 0xff, 0xff, 0xff }, { 0xc4, 0xd6, 0xf0 }, { 0xff, 0xff, 0xff }, { 0xc4, 0xd6, 0xf0 } };
  static const col SEA[5] = { { 0x9a, 0xdc, 0xf6 }, { 0x4a, 0xb2, 0xe6 }, { 0x2a, 0x86, 0xcc }, { 0x1c, 0x62, 0xa8 }, { 0x14, 0x4a, 0x86 } };
  tod T = TIME_FROM(R, MORNING, DAY, GOLDEN);
  num hz = ri(R, 26, 30);
  num n, height;
  num spots[4][3];
  col ice[4];
  sky_with(p, &T, R, hz, 1, 3, NULL);
  height = ri(R, 8, 12);
  mountains(p, &T, R, hz, height, SNOWY, 0.35, 0, 26);
  water(p, &T, R, hz, -99, 0, SEA, 5);
  waves(p, &T, R, hz + 1, p->h, 0.8);
  /* icebergs and floes */
  ice[0] = TONE(ffffff);
  ice[1] = TONE(d6ecfa);
  ice[2] = TONE(9ccbef);
  ice[3] = TONE(6aa6d8);
  n = ri(R, 2, 4);
  for (int i = 0; i < n; i++) {
    num w = ri(R, 26, 54);
    num x = jround(((i + rr(R, 0.1, 0.5)) / n) * p->w) - w / 2;
    num y = ri(R, hz + 12, p->h - 8);
    num peak = ri(R, 2, i == 0 ? 14 : 6);
    floe(p, &T, ice, x, y, w, 3, peak);
    spots[i][0] = x;
    spots[i][1] = y;
    spots[i][2] = w;
  }
  /* penguins on the ice */
  for (int s = 0; s < n; s++)
    for (num k = 0; k < ri(R, 1, 4); k++) {
      num x = spots[s][0] + ri(R, 4, spots[s][2] - 8);
      int flip = rc(R, 0.5);
      draw(p, &T, &ART_PENGUIN, x, spots[s][1] - 9, PAL("kweY", C(22263a), C(ffffff), C(ffffff), C(ffb02a)), flip, LINE_IN, C(0c0e1a), 1);
    }
  if (rc(R, 0.6)) {
    num fx = ri(R, 30, p->w - 30);
    num fy = ri(R, hz + 6, hz + 10);
    for (num i = 0; i < 6; i++) rect(p, fx - floor(i / 3), fy - 6 + i, 1 + floor(i / 2), 1, TONE(1a1e2e));
    rect(p, fx - 5, fy, 12, 1, TONEK(ffffff, 0.4));
  }
  for (num i = 0; i < ri(R, 1, 3); i++) {
    num x = ri(R, 10, p->w - 20);
    num y = ri(R, 3, hz - 10);
    draw(p, &T, &ART_GULL_FLAT, x, y, &GULL, 0, LINE_IN, C(4a5468), 1);
  }
}

/* ---------- The land ---------- */

static void meadow(pic *p, rng *R) {
  static const col MID[3] = { { 0xbc, 0xea, 0x70 }, { 0x7c, 0xca, 0x52 }, { 0x5a, 0xaa, 0x4a } };
  static const uint32_t KITES[3][2] = { { 0xff4a5a, 0xffd84a }, { 0x4a8aff, 0xffffff }, { 0xa25ad8, 0xffd84a } };
  static const uint32_t RABBITS[3] = { 0xe8d4bc, 0xf4f4f4, 0xa8805a };
  static const uint32_t WINGS[4] = { 0xffd84a, 0xff8ac8, 0x8ad0ff, 0xffffff };
  tod T = TIME_FROM(R, MORNING, DAY, DAY, GOLDEN);
  num hz = ri(R, 30, 34);
  ridge mid, near;
  num tx, r, kx, kid_x, kid_base, ky, flock;
  int kite;
  col kc[2];
  sky_with(p, &T, R, hz, 2, 4, NULL);
  hills(p, &T, R, hz + 2, 6, GRASS_FAR, 70, 0.45);
  mid = hills(p, &T, R, hz + 10, 5, MID, 50, 0);
  for (int i = 0; i < 160; i++) {
    num x = ri(R, 0, p->w);
    num y = jround(ridge_at(&mid, x)) + ri(R, 2, p->h);
    if (y < p->h - 6) put(p, x, y, tone(&T, FLOWERS[rpick(R, 5)], 1));
  }
  tx = rc(R, 0.5) ? ri(R, 14, 50) : ri(R, p->w - 50, p->w - 14);
  r = ri(R, 8, 11);
  round_tree(p, &T, tx, jround(ridge_at(&mid, tx)) + 4, r, LEAF, TRUNK);
  near = hills(p, &T, R, p->h - 6, 2, GRASS, 80, 0);
  grass_tufts(p, &T, R, &near, C(c4f47a), C(3a8a3e), FLOWERS, 5);
  /* a kite and the child holding it */
  kx = ri(R, 70, p->w - 70);
  kid_x = kx + ri(R, -40, 40);
  kid_base = jround(ridge_at(&near, kid_x)) + 1;
  person(p, &T, R, kid_x, kid_base, &ART_KID, 0, NULL);
  ky = ri(R, 6, 14);
  kite = rpick(R, 3);
  kc[0] = tone(&T, HEX(KITES[kite][0]), 1);
  kc[1] = tone(&T, HEX(KITES[kite][1]), 1);
  for (num y = -5; y <= 5; y++)
    for (num x = -4; x <= 4; x++)
      if (fabs(x) / 4 + fabs(y) / 5 <= 1) put(p, kx + x, ky + y, x * y >= 0 ? kc[0] : kc[1]);
  line(p, kx, ky - 5, kx, ky + 5, TONE(5a3a2a));
  line(p, kx - 4, ky, kx + 4, ky, TONE(5a3a2a));
  for (num i = 0; i < 18; i++) {
    num tail = kx + jround(fd_sin(i * 0.6) * 2) - jround(i * 0.3);
    put(p, tail, ky + 6 + i, TONE(5a3a2a));
    if (mod(i, 5) == 3) {
      put(p, tail - 1, ky + 6 + i, kc[0]);
      put(p, tail + 1, ky + 6 + i, kc[1]);
    }
  }
  line(p, kx, ky + 5, kid_x + 6, kid_base - 6, TONEK(f4f4f4, 0.5));
  /* a family nearby, rabbits and butterflies */
  if (rc(R, 0.7)) {
    num fx = kid_x + (kid_x > p->w / 2 ? -ri(R, 25, 45) : ri(R, 25, 45));
    num fb = jround(ridge_at(&near, fx)) + 1;
    const art *pose = rc(R, 0.5) ? &ART_PERSON : &ART_DRESS;
    person(p, &T, R, fx, fb, pose, 0, NULL);
    pose = rc(R, 0.5) ? &ART_PERSON : &ART_DRESS;
    person(p, &T, R, fx + 8, fb, pose, 0, NULL);
  }
  for (num i = 0; i < ri(R, 1, 3); i++) {
    num rx = ri(R, 10, p->w - 10);
    col fur = HEX(RABBITS[rpick(R, 3)]);
    int flip = rc(R, 0.5);
    draw(p, &T, &ART_RABBIT, rx, jround(ridge_at(&near, rx)) - 5, PAL("bew", fur, C(2a1a1a), C(ffffff)), flip, LINE_OWN, BLACK, 1);
  }
  for (num i = 0; i < ri(R, 3, 6); i++) {
    num x = ri(R, 5, p->w - 5);
    num y = ri(R, hz - 4, p->h - 12);
    col wing = HEX(WINGS[rpick(R, 4)]);
    draw(p, &T, &ART_BUTTERFLY, x, y, PAL("wk", wing, C(3a2a2a)), 0, LINE_NONE, BLACK, 1);
  }
  flock = ri(R, 0, 3);
  birds(p, &T, R, flock, 0, p->w, 3, hz - 14);
}

static void campfire(pic *p, rng *R) {
  static const uint32_t TENTS[4] = { 0xe8a03a, 0x4a8ae8, 0xe85a4a, 0x5ac07a };
  static const num SEATS[4] = { -16, -9, 9, 15 };
  static const art *const POSES[3] = { &ART_PERSON, &ART_DRESS, &ART_PERSON };
  tod T = TIME_FROM(R, DUSK, NIGHT, NIGHT);
  num hz = 46;
  ridge top;
  num fx, fb, tent_x, tb;
  col tc;
  tod lit;
  sky_with(p, &T, R, hz, 0, 2, NULL);
  pine_row(p, &T, R, 40, 14, 24, PINE, 7, 0.7, 0, 3, 1);
  pine_row(p, &T, R, 46, 12, 22, PINE, 9, 0.45, 0, 3, 1);
  top = flat_ridge(p, R, 50, 2, 60);
  LAND(p, x, y, d, ridge_at(&top, x), p->h)
    put(p, x, y, tone(&T, d < 1 ? C(5aa04a) : d < 3 && dither(x, y) < 0.5 ? C(4a8a40) : C(386e36), 1));
  fx = ri(R, 70, p->w - 70);
  fb = jround(ridge_at(&top, fx)) + 2;
  /* the fire lights everything around it */
  glow(p, fx, fb - 4, 46, C(ff9a3a), 0.42);
  /* a tent */
  tent_x = fx + (rc(R, 0.5) ? -ri(R, 36, 50) : ri(R, 26, 40));
  tb = jround(ridge_at(&top, tent_x)) + 2;
  tc = HEX(TENTS[rpick(R, 4)]);
  for (num i = 0; i < 12; i++)
    for (num dx = -i; dx <= i; dx++) put(p, tent_x + dx, tb - 12 + i, dx < 0 ? tone(&T, tc, 0.5) : tone(&T, deep(tc, 0.3), 0.5));
  for (num i = 4; i < 12; i++) rect(p, tent_x - floor((i - 4) / 3), tb - 12 + i, 1 + floor((i - 4) / 1.5), 1, C(ffd77a));
  /* people around the fire, lit from it */
  lit = tone_fixed(C(3a1a3a), 0.25);
  for (int i = 0; i < 4; i++)
    if (rc(R, 0.8)) {
      const art *pose = POSES[rpick(R, 3)];
      person(p, &lit, R, fx + SEATS[i] - 3, fb, pose, SEATS[i] > 0, NULL);
    }
  if (rc(R, 0.6)) {
    num gx = fx + (rpick(R, 2) == 0 ? -24 : 22);
    person(p, &lit, R, gx, fb, &ART_PERSON, 0, NULL);
    draw(p, &lit, &ART_GUITAR, gx - 1, fb - 8, PAL("bon", C(d8943a), C(3a2010), C(6a3a1a)), 0, LINE_IN, C(2a1408), 1);
  }
  /* logs and flames */
  line(p, fx - 5, fb, fx + 5, fb - 2, C(6a3a1a));
  line(p, fx - 5, fb - 2, fx + 5, fb, C(7a4a22));
  for (int i = 0; i < 26; i++) {
    num h = rr(R, 0, 9);
    num x = fx + rr(R, -3.5, 3.5) * (1 - h / 11);
    put(p, x, fb - 2 - h, h < 3 ? C(fff4b0) : h < 6 ? C(ffb03a) : C(ff5a2a));
  }
  rect(p, fx - 1, fb - 4, 3, 2, WHITE);
  for (int i = 0; i < 8; i++) {
    num dx = ri(R, -6, 6);
    num up = ri(R, 12, 24);
    put(p, fx + dx, fb - up, rc(R, 0.5) ? C(ffcf6a) : C(ff8a3a));
  }
  /* fireflies */
  for (num i = 0; i < ri(R, 8, 16); i++) {
    num x = ri(R, 0, p->w);
    num y = ri(R, 20, 48);
    glow(p, x, y, 3, C(d8ff7a), 0.6);
    put(p, x, y, C(f4ffb0));
  }
}

static void deer_wood(pic *p, rng *R) {
  static const uint32_t WINGS[3] = { 0xffd84a, 0xffffff, 0x8ad0ff };
  tod T = TIME_FROM(R, MORNING, GOLDEN, DAY);
  num hz = 40;
  ridge top;
  num near[2], dx;
  int flip;
  sky_with(p, &T, R, hz, 1, 2, NULL);
  pine_row(p, &T, R, 36, 14, 26, PINE, 6, 0.65, 0, 3, 1);
  pine_row(p, &T, R, 44, 16, 28, PINE, 8, 0.35, 0, 3, 1);
  top = flat_ridge(p, R, 50, 2, 50);
  LAND(p, x, y, d, ridge_at(&top, x), p->h)
    put(p, x, y, tone(&T, d < 1 ? C(b4e46a) : d < 3 && dither(x, y) < 0.5 ? C(8acc5a) : C(5aa448), 1));
  /* light through the trees */
  for (num k = 0; k < ri(R, 3, 5); k++) {
    num xa = ri(R, 0, p->w);
    for (num y = 0; y < 52; y++)
      for (num i = 0; i < 4; i++) tint(p, xa + i - jround(y * 0.4), y, T.sun, 0.12);
  }
  near[0] = ri(R, 0, 30);
  near[1] = ri(R, p->w - 30, p->w);
  for (int i = 0; i < 2; i++) {
    num h = ri(R, 36, 44);
    pine(p, &T, near[i], 58, h, PINE, 0);
  }
  dx = ri(R, 40, p->w - 60);
  flip = rc(R, 0.5);
  draw(p, &T, &ART_DEER, dx, jround(ridge_at(&top, dx)) - 10, PAL("bhenak", C(c4844a), C(c4844a), C(1a1010), C(2a1a1a), C(e8d4b4), C(3a2010)), flip, LINE_OWN, BLACK, 1);
  if (rc(R, 0.7)) {
    num x = dx + ri(R, 14, 24);
    flip = rc(R, 0.5);
    draw(p, &T, &ART_DEER, x, jround(ridge_at(&top, dx + 18)) - 9, PAL("bhenak", C(c4844a), C(c4844a), C(1a1010), C(2a1a1a), C(c4844a), C(3a2010)), flip, LINE_OWN, BLACK, 1);
  }
  if (rc(R, 0.6)) {
    num x = ri(R, 10, p->w - 20);
    flip = rc(R, 0.5);
    draw(p, &T, &ART_FOX, x, jround(ridge_at(&top, 40)) - 6, PAL("otWwenk", C(ff8a3a), C(ff8a3a), C(ffffff), C(ffffff), C(1a1010), C(1a1010), C(2a1a1a)), flip, LINE_OWN, BLACK, 1);
  }
  for (num i = 0; i < ri(R, 1, 3); i++) {
    num rx = ri(R, 10, p->w - 10);
    flip = rc(R, 0.5);
    draw(p, &T, &ART_RABBIT, rx, jround(ridge_at(&top, rx)) - 5, PAL("bew", C(a8805a), C(2a1a1a), C(ffffff)), flip, LINE_OWN, BLACK, 1);
  }
  grass_tufts(p, &T, R, &top, C(c4f47a), C(4a9a3e), FLOWERS, 5);
  for (num i = 0; i < ri(R, 2, 4); i++) {
    num x = ri(R, 5, p->w - 5);
    num y = ri(R, 28, 48);
    col wing = HEX(WINGS[rpick(R, 3)]);
    draw(p, &T, &ART_BUTTERFLY, x, y, PAL("wk", wing, C(3a2a2a)), 0, LINE_NONE, BLACK, 1);
  }
}

static void farm(pic *p, rng *R) {
  static const uint32_t CROPS[5] = { 0xe4cc5a, 0x9ad25a, 0xc4e078, 0xd8a85a, 0x7ac04a };
  tod T = TIME_FROM(R, MORNING, DAY, GOLDEN);
  num hz = ri(R, 22, 26);
  noise1 n;
  num widths[12], bx, bb, mill_x, mb, a0, fy, flock;
  col red, red_s;
  sky_with(p, &T, R, hz, 2, 3, NULL);
  hills(p, &T, R, hz + 2, 4, GRASS_FAR, 70, 0.4);
  /* patchwork fields */
  n = noise(p, R, p->w, 60);
#define TOP(x) (hz + 6 + nz(&n, x) * 3)
  for (int i = 0; i < 12; i++) widths[i] = ri(R, 24, 50);
  LAND(p, x, y, d, TOP(x), p->h) {
    /* fieldAt(x, y) */
    num f = 0, edge = 0, slant = (y - hz) * 0.8;
    col c;
    for (int i = 0; i < 12; i++) {
      edge += widths[i];
      if (x + slant < edge) {
        f = i;
        break;
      }
    }
    c = HEX(CROPS[to_int(mod(f * 3 + floor((y - hz) / 9), 5))]);
    if (d < 1) put(p, x, y, tone(&T, lighter(c, 0.3), 1));
    else if (mod(x + floor(y * 1.5), 4) == 0) put(p, x, y, tone(&T, deep(c, 0.15), 1));
    else put(p, x, y, tone(&T, c, 1));
  }
  /* hedgerows between fields */
  for (num k = 0; k < 4; k++) {
    num y = hz + 12 + k * 9;
    for (num x = 0; x < p->w; x++)
      if (y > TOP(x) + 2 && mod(x + k, 3) != 0) put(p, x, y, TONE(3e8a3e));
  }
#undef TOP
  /* the barn */
  bx = ri(R, 20, p->w - 80);
  bb = ri(R, 44, 50);
  red = TONE(d8463a);
  red_s = TONE(a8302c);
  rect(p, bx, bb - 14, 22, 14, red);
  rect(p, bx + 16, bb - 14, 6, 14, red_s);
  for (num i = 0; i < 7; i++) rect(p, bx - 1 + floor(i * 0.6), bb - 15 - i, 24 - floor(i * 1.2), 1, i < 3 ? TONE(5a5a6a) : TONE(6a6a7a));
  rect(p, bx + 7, bb - 9, 8, 9, TONE(f4ece0));
  line(p, bx + 7, bb - 9, bx + 14, bb - 1, red);
  line(p, bx + 14, bb - 9, bx + 7, bb - 1, red);
  rect(p, bx + 9, bb - 18, 4, 3, TONE(f4ece0));
  /* a silo and a windmill */
  rect(p, bx + 24, bb - 20, 7, 20, TONE(c8ccd8));
  rect(p, bx + 29, bb - 20, 2, 20, TONE(9aa0b0));
  disc(p, bx + 27.5, bb - 20, 3.5, TONE(a8aebe));
  mill_x = bx + ri(R, 48, 64);
  mb = bb - ri(R, 0, 3);
  for (num y = 0; y < 18; y++) {
    num half = 4 - floor(y / 6);
    rect(p, mill_x - half, mb - y, half * 2, 1, mod(y, 6) == 5 ? TONE(c8b89a) : TONE(f2e8d4));
  }
  rect(p, mill_x - 2, mb - 5, 3, 5, TONE(6a4a2a));
  a0 = rnd(R) * PI;
  for (num k = 0; k < 4; k++) {
    num a = a0 + (k * PI) / 2;
    for (num i = 2; i < 13; i++) {
      put(p, mill_x + fd_cos(a) * i, mb - 19 + fd_sin(a) * i, TONE(6a4a2a));
      if (i > 4) put(p, mill_x + fd_cos(a) * i - fd_sin(a) * 1.5, mb - 19 + fd_sin(a) * i + fd_cos(a) * 1.5, mod(i, 2) != 0 ? TONE(f4f0e8) : TONE(d8d0c0));
    }
  }
  disc(p, mill_x, mb - 19, 1.5, TONE(3a2a1a));
  /* a fence and the animals */
  fy = p->h - 6;
  for (num x = 0; x < p->w; x++) {
    if (mod(x, 6) == 0) rect(p, x, fy - 5, 1, 6, TONE(8a6a4a));
    put(p, x, fy - 4, TONE(a8865a));
    put(p, x, fy - 1, TONE(a8865a));
  }
  LAND_FLAT(p, x, y, p->h - 3, p->h)
    put(p, x, y, dither(x, y) < 0.5 ? TONE(6ab84a) : TONE(5aa444));
  for (num i = 0; i < ri(R, 2, 4); i++) {
    num cx = ri(R, 0, p->w - 14);
    num cy = ri(R, 36, 46);
    if (rc(R, 0.5)) {
      int flip = rc(R, 0.5);
      draw(p, &T, &ART_COW, cx, cy, PAL("wbhenutk", C(ffffff), C(2a2a2a), C(ffffff), C(1a1a1a), C(ffb0a8), C(ffb0a8), C(2a2a2a), C(3a3a3a)), flip, LINE_IN, C(3a3a4a), 1);
    } else {
      int flip = rc(R, 0.5);
      draw(p, &T, &ART_SHEEP, cx, cy + 2, PAL("wfek", C(ffffff), C(2a2a2a), C(ffffff), C(2a2a2a)), flip, LINE_IN, C(6a6a7a), 1);
    }
  }
  for (num i = 0; i < ri(R, 1, 3); i++) {
    num x = ri(R, 0, p->w);
    int flip = rc(R, 0.5);
    draw(p, &T, &ART_CHICKEN, x, p->h - 8, PAL("wrYy", C(ffffff), C(e83a3a), C(ffb02a), C(ffb02a)), flip, LINE_IN, C(5a5a6a), 1);
  }
  if (rc(R, 0.7)) {
    num x = ri(R, 10, p->w - 10);
    col shirt = C(4a7ad8), pants = C(3a4a7a);
    pal q = person_colours(R, &T, NULL, NULL, &shirt, &pants);
    person(p, &T, R, x, p->h - 2, &ART_PERSON, 0, &q);
  }
  flock = ri(R, 1, 3);
  birds(p, &T, R, flock, 0, p->w, 3, hz - 10);
}

static const col ROCKY[4] = { { 0xa8, 0xb4, 0xd4 }, { 0x7a, 0x86, 0xb0 }, { 0xff, 0xff, 0xff }, { 0xc8, 0xd4, 0xee } };

static void lake(pic *p, rng *R) {
  static const col WOODED[4] = { { 0x7a, 0xa8, 0x6a }, { 0x4a, 0x7a, 0x52 }, { 0xff, 0xff, 0xff }, { 0xc8, 0xd4, 0xee } };
  tod T = TIME_FROM(R, MORNING, DAY, GOLDEN, SUNSET);
  num lake_y = ri(R, 38, 42);
  num height, cx, ex, ey;
  sky_with(p, &T, R, lake_y, 1, 3, NULL);
  height = ri(R, 26, 32);
  mountains(p, &T, R, lake_y - 4, height, ROCKY, 0.45, 9, 30);
  height = ri(R, 14, 20);
  mountains(p, &T, R, lake_y, height, WOODED, 0.15, 4, 20);
  pine_row(p, &T, R, lake_y + 1, 6, 12, PINE, 5, 0.05, 0, 0, 1);
  cx = ri(R, 30, p->w - 40);
  house(p, &T, R, cx, lake_y + 1, 12, 8, C(a8784a), C(c84a3a), 0, LIT_BY_DARK);
  reflect(p, lake_y + 2, p->h, T.water[2], 0.35, R, 1);
  for (num x = 0; x < p->w; x++) put(p, x, lake_y + 1, mod(x, 3) != 0 ? TONE(6aa45a) : TONE(8ac46a));
  for (int i = 0; i < 40; i++) {
    num x = ri(R, 0, p->w);
    num y = ri(R, lake_y + 3, p->h);
    for (num k = 0; k < ri(R, 2, 6); k++) tint(p, x + k, y, T.shine, 0.45);
  }
  ex = ri(R, 20, p->w - 40);
  ey = ri(R, 4, 14);
  draw(p, &T, &ART_EAGLE, ex, ey, PAL("dw", C(5a3a22), C(ffffff)), 0, LINE_IN, C(2a1a10), 1);
  if (rc(R, 0.6)) {
    num bx = ri(R, 20, p->w - 20);
    num by = ri(R, lake_y + 6, p->h - 4);
    rect(p, bx - 5, by, 11, 2, TONE(a8643a));
    rect(p, bx - 4, by + 2, 9, 1, TONE(7a4422));
    person(p, &T, R, bx - 3, by, &ART_PERSON, 0, NULL);
  }
}

/* savanna's acacia: a flat-topped tree against the light */
static void acacia(pic *p, col c, num x, num base, num s) {
  line(p, x, base, x, base - 10 * s, c);
  line(p, x, base - 6 * s, x - 6 * s, base - 13 * s, c);
  line(p, x, base - 7 * s, x + 7 * s, base - 14 * s, c);
  for (num dx = -14 * s; dx <= 14 * s; dx++) {
    num th = jround((1 - sq(dx / (14 * s))) * 3 * s) + 1;
    for (num k = 0; k < th; k++)
      if (dither(x + dx, base - 14 * s - k) < 0.92) put(p, x + dx, base - 14 * s - k + (fabs(dx) > 10 * s ? 1 : 0), c);
  }
}

static void savanna(pic *p, rng *R) {
  tod T = TIME_FROM(R, SUNSET, SUNSET, GOLDEN);
  tod same = tone_same();
  num hz = ri(R, 42, 46);
  num sx, r, ax, as, gx, ex, flock;
  col ground, shadow, cols[3];
  int flip;
  sky(p, &T, hz, R);
  sx = ri(R, 50, p->w - 50);
  r = ri(R, 11, 15);
  glow(p, sx, hz - 2, r * 4, T.glow, 0.7);
  disc(p, sx, hz - 2, r + 1, mix(T.sun, T.glow, 0.5));
  disc(p, sx, hz - 2, r, T.sun);
  for (num i = 0; i < ri(R, 1, 3); i++) {
    num x = ri(R, -10, p->w - 10);
    num y = ri(R, 10, hz - 16);
    num w = ri(R, 20, 50);
    cloud(p, &T, x, y, w, R, T.cloud);
  }
  ground = T.night ? C(2a1a2a) : T.name == SUNSET ? C(3a1e30) : C(6a3a2a);
  shadow = T.name == SUNSET ? C(2a1428) : C(4a2420);
  cols[0] = mix(ground, T.sky[4], 0.35);
  /*
   * The site hands the ground's middle colour to the picture as its text, '#3a1e30', not as three numbers, and the
   * picture reads the text's first three letters as red, green and blue: '#' and 'a' are no number, so they give 0,
   * and the digit between them gives itself. So the ground there is 0, 3, 0 at sunset and 0, 6, 0 in the golden
   * hour, and it is the same here.
   */
  cols[1] = T.night ? RGB(0, 2, 0) : T.name == SUNSET ? RGB(0, 3, 0) : RGB(0, 6, 0);
  cols[2] = mix(ground, BLACK, 0.3);
  hills(p, &same, R, hz, 1.5, cols, 60, 0);
  /* acacias */
  ax = ri(R, 10, 60);
  as = rr(R, 1, 1.3);
  acacia(p, shadow, ax, hz + 3, as);
  ax = ri(R, p->w - 60, p->w - 10);
  as = rr(R, 0.6, 1);
  acacia(p, shadow, ax, hz + 2, as);
  /* the animals */
  gx = ri(R, 60, p->w - 80);
  flip = rc(R, 0.5);
  silhouette(p, &ART_GIRAFFE, gx, hz - 15, shadow, flip);
  if (rc(R, 0.6)) {
    num x = gx + ri(R, 12, 18);
    flip = rc(R, 0.5);
    silhouette(p, &ART_GIRAFFE, x, hz - 14, shadow, flip);
  }
  ex = gx + (gx > p->w / 2 ? -ri(R, 40, 60) : ri(R, 40, 60));
  flip = rc(R, 0.5);
  silhouette(p, &ART_ELEPHANT, ex, hz - 9, shadow, flip);
  if (rc(R, 0.6)) {
    flip = rc(R, 0.5);
    silhouette(p, &ART_ELEPHANT, ex + 14, hz - 8, shadow, flip);
  }
  flock = ri(R, 3, 7);
  bird_flock(p, R, flock, 0, p->w, 6, hz - 20, shadow);
  /* grass blades against the light */
  for (num x = 0; x < p->w; x++)
    if (rc(R, 0.4)) {
      num lean = ri(R, -1, 1);
      num h = ri(R, 3, 8);
      line(p, x, p->h - 1, x + lean, p->h - h, shadow);
    }
}

static void desert(pic *p, rng *R) {
  static const num PYRAMIDS[3][2] = { { 0, 14 }, { 20, 10 }, { 33, 7 } };
  static const col SAND[3][3] = {
    { { 0xff, 0xe4, 0xa6 }, { 0xe0, 0xb0, 0x70 }, { 0xff, 0xf4, 0xcc } },
    { { 0xf8, 0xd0, 0x8a }, { 0xd2, 0x9a, 0x58 }, { 0xff, 0xea, 0xb8 } },
    { { 0xf2, 0xc0, 0x70 }, { 0xc0, 0x84, 0x46 }, { 0xff, 0xe2, 0xa0 } },
  };
  static const uint32_t ROBES[5] = { 0xf4f0e8, 0x3a6ad0, 0xe8463a, 0x2a9a8a, 0xf2c23e };
  static const col FRONDS[2] = { { 0x7a, 0xc0, 0x4a }, { 0x3a, 0x8a, 0x3a } };
  tod T = TIME_FROM(R, NIGHT, GOLDEN, DUSK);
  tod rider;
  num hz = ri(R, 32, 36);
  num near, cx, cy;
  int dir;
  sky_with(p, &T, R, hz, 0, T.night ? 0 : 2, NULL);
  /* pyramids far */
  if (rc(R, 0.7)) {
    num px = ri(R, 30, p->w - 60);
    for (int k = 0; k < 3; k++) {
      num ox = PYRAMIDS[k][0], s = PYRAMIDS[k][1];
      for (num i = 0; i < s; i++)
        for (num dx = -i; dx <= i; dx++) put(p, px + ox + dx, hz - s + i, far_of(&T, dx < 0 ? C(f2cc84) : C(b88850), 0.35));
    }
  }
  /* dunes, far to near: a long gentle side in the light, a steep side in shade, a bright crest between */
  near = T.night ? 0.55 : 1;
  for (int k = 0; k < 3; k++) {
    num base = hz + 5 + k * 8;
    num len = 90 - k * 18;
    num off = rnd(R) * len;
    num amp = 5 + k * 2.5;
    noise1 wob = noise(p, R, p->w, 30);
    for (num x = 0; x < p->w; x++) {
      /* h(x) and lee(x) */
      num u = mod(mod(x + off + nz(&wob, x) * 8, len) + len, len) / len;
      num v = u < 0.72 ? u / 0.72 : (1 - u) / 0.28;
      num t = jround(base - fd_sin((v * PI) / 2) * amp);
      int lee = u >= 0.72;
      for (num y = mx(0, t); y < p->h; y++) {
        num d = y - t;
        col c = d < 1 && !lee ? SAND[k][2] : SAND[k][lee ? 1 : 0];
        col shaded = mod(x + y * 2, 11) == 0 && d > 2 ? mix(c, SAND[k][1], 0.4) : c;
        put(p, x, y, k == 0 ? far_of(&T, shaded, 0.2) : tone(&T, shaded, near));
      }
    }
  }
  /* a caravan */
  dir = rc(R, 0.5);
  cx = ri(R, 30, p->w - 90);
  cy = hz + ri(R, 9, 13);
  rider = tone_always(&T, near * 0.8);
  for (num i = 0; i < ri(R, 3, 5); i++) {
    num x = cx + i * 17;
    if (mod(i, 2) == 0 || i == 1) {
      col hair = HEX(ROBES[rpick(R, 5)]);
      col shirt = HEX(ROBES[rpick(R, 5)]);
      pal q = person_colours(R, &rider, &hair, NULL, &shirt, NULL);
      person(p, &rider, R, x + (dir ? 5 : 3), cy + 5, &ART_KID, 0, &q);
    }
    draw(p, &T, &ART_CAMEL, x, cy, PAL("cntk", C(d4a064), C(3a2a1a), C(8a5a32), C(5a3a22)), dir, LINE_IN, C(4a2a18), near * 0.8);
  }
  if (rc(R, 0.6)) {
    num ox = rc(R, 0.5) ? ri(R, 6, 30) : ri(R, p->w - 30, p->w - 6);
    num h = ri(R, 16, 22);
    num lean = ri(R, -4, 4);
    palm(p, &T, ox, p->h - 6, h, lean, FRONDS);
    h = ri(R, 12, 18);
    lean = ri(R, -4, 4);
    palm(p, &T, ox + 9, p->h - 5, h, lean, FRONDS);
  }
}

/* a big leaf from (x, y) at an angle, lit on one half */
static void leaf(pic *p, const tod *T, num x, num y, num len, num ang, num w) {
  col lit = tone(T, C(7ad84a), 1), body = tone(T, C(3a9a3a), 1), dark = tone(T, C(22702e), 1);
  for (num i = 0; i < len; i++) {
    num half = fd_sin((i / len) * PI) * w;
    for (num j = -half; j <= half; j += 0.5) {
      num xx = x + fd_cos(ang) * i - fd_sin(ang) * j;
      num yy = y + fd_sin(ang) * i + fd_cos(ang) * j;
      put(p, xx, yy, fabs(j) < 0.5 ? dark : j < 0 ? lit : body);
    }
  }
}

static void jungle(pic *p, rng *R) {
  static const col MIST[3] = { { 0xc8, 0xf2, 0xe8 }, { 0xe8, 0xfb, 0xf0 }, { 0xf8, 0xff, 0xf0 } };
  static const col CANOPY_FAR[3] = { { 0xc8, 0xec, 0xc0 }, { 0xa8, 0xdc, 0xae }, { 0x8a, 0xca, 0xa0 } };
  static const col CANOPY[3] = { { 0x9a, 0xd8, 0x90 }, { 0x6a, 0xb8, 0x7a }, { 0x4a, 0x9a, 0x6a } };
  static const col POOL[4] = { { 0xc8, 0xf6, 0xff }, { 0x6a, 0xd4, 0xe4 }, { 0x3a, 0xa8, 0xc8 }, { 0x2a, 0x86, 0xae } };
  static const col TREE[3] = { { 0x8a, 0xd8, 0x4a }, { 0x3c, 0x9a, 0x3c }, { 0x22, 0x6a, 0x30 } };
  static const col FRONDS[2] = { { 0x8a, 0xd8, 0x4a }, { 0x2e, 0x8a, 0x3a } };
  static const uint32_t BLOOMS[3] = { 0xff3a5a, 0xff8a2a, 0xff5ac8 };
  static const uint32_t PARROTS[3][3] = { { 0xe8303a, 0x3a6ae8, 0xffd02a }, { 0x3ac0e8, 0x2a5ad8, 0xffd02a }, { 0x5ac83a, 0xe8303a, 0xffd02a } };
  static const uint32_t WINGS[3] = { 0x3ad0ff, 0xffd84a, 0xff8ac8 };
  tod T = TIME_FROM(R, MORNING, DAY);
  num wx, ww;
  noise1 cl;
  grad(p, 0, 30, MIST, 3, 0, p->w);
  /* canopy layers, misty far to clear near */
  blob_row(p, &T, R, 18, 5, 9, CANOPY_FAR, 0.1, 1);
  blob_row(p, &T, R, 26, 6, 11, CANOPY, 0.05, 1);
  /* a mossy cliff and the waterfall */
  wx = ri(R, 80, p->w - 80);
  ww = ri(R, 10, 16);
  cl = noise(p, R, p->w, 12);
  for (num x = wx - 40; x < wx + 40; x++) {
    num top = 14 + fabs(x - wx) * 0.35 + nz(&cl, x) * 2;
    for (num y = jround(top); y < 50; y++) {
      int lit = x < wx;
      col c = mod(floor(y / 4) + floor(x / 6), 3) == 0 ? C(7a8a78) : lit ? C(a8b49a) : C(86967e);
      if (mod(y + jround(nz(&cl, x * 4) * 3), 6) == 0) c = C(5a6a5a);
      if (y - top < 2 || (mod(x * 7 + y, 9) == 0 && y < 30)) c = C(5ab84a);
      put(p, x, y, tone(&T, c, 1));
    }
  }
  for (num y = 12; y < 50; y++)
    for (num x = wx - ww / 2; x < wx + ww / 2; x++) {
      num streak = mod(floor(x) * 5 + floor(y * 0.7 + floor(x) * 3.3), 7);
      put(p, x, y, streak < 2 ? C(ffffff) : streak < 5 ? C(d8f6ff) : C(9cdcf4));
    }
  for (num x = wx - ww / 2; x < wx + ww / 2; x++) put(p, x, 12, WHITE);
  /* the pool and the mist */
  water(p, &T, R, 49, -99, 0, POOL, 4);
  glow(p, wx, 48, ww * 2.2, WHITE, 0.75);
  for (int i = 0; i < 90; i++) {
    num dx = rr(R, -ww, ww);
    num dy = rr(R, -4, 3);
    put(p, wx + dx, 48 + dy, WHITE);
  }
  /* trees and palms at the sides */
  for (int side = 0; side < 2; side++) {
    num sx = side ? p->w - ri(R, 16, 40) : ri(R, 16, 40);
    num r = ri(R, 10, 13);
    num px, h;
    round_tree(p, &T, sx, 52, r, TREE, C(7a5a3a));
    px = side ? p->w - ri(R, 4, 12) : ri(R, 4, 12);
    h = ri(R, 34, 42);
    palm(p, &T, px, p->h, h, side ? -7 : 7, FRONDS);
  }
  /* vines from the top */
  for (num i = 0; i < ri(R, 7, 11); i++) {
    num x = ri(R, 0, p->w);
    num len = ri(R, 8, 26);
    for (num y = 0; y < len; y++) {
      num xx = x + jround(fd_sin(y * 0.3) * 1);
      put(p, xx, y, TONE(2e7a34));
      if (mod(y, 3) == 1) put(p, xx + (mod(y, 6) == 1 ? 1 : -1), y, TONE(7ad04a));
    }
  }
  /* ferns and big leaves in front, with flowers */
  for (int k = 0; k < 9; k++) {
    num bx = rc(R, 0.5) ? ri(R, 0, 70) : ri(R, p->w - 70, p->w);
    num y = p->h - ri(R, 0, 4);
    num len = ri(R, 10, 18);
    num ang = -PI / 2 + rr(R, -1.1, 1.1);
    num w = rr(R, 2, 3.5);
    leaf(p, &T, bx, y, len, ang, w);
  }
  for (num i = 0; i < ri(R, 4, 7); i++) {
    num fx = ri(R, 0, p->w);
    num fy = ri(R, 44, 58);
    col c = HEX(BLOOMS[rpick(R, 3)]);
    put(p, fx, fy - 1, tone(&T, c, 1));
    put(p, fx - 1, fy, tone(&T, c, 1));
    put(p, fx + 1, fy, tone(&T, c, 1));
    put(p, fx, fy + 1, tone(&T, c, 1));
    put(p, fx, fy, TONE(fff27a));
  }
  /* parrots */
  for (num i = 0; i < ri(R, 2, 4); i++) {
    const uint32_t *c = PARROTS[rpick(R, 3)];
    num x = ri(R, 10, p->w - 10);
    num y = ri(R, 10, 36);
    int flip = rc(R, 0.5);
    draw(p, &T, &ART_PARROT, x, y, PAL("rbyeY", HEX(c[0]), HEX(c[1]), HEX(c[2]), C(1a1a1a), C(3a3a3a)), flip, LINE_IN, C(1a1a2a), 1);
  }
  for (int i = 0; i < 4; i++) {
    num x = ri(R, 20, p->w - 20);
    num y = ri(R, 20, 46);
    col wing = HEX(WINGS[rpick(R, 3)]);
    draw(p, &T, &ART_BUTTERFLY, x, y, PAL("wk", wing, C(1a1a2a)), 0, LINE_NONE, BLACK, 1);
  }
}

static void pond(pic *p, rng *R) {
  static const col BUSHES[3] = { { 0xa4, 0xe4, 0x5c }, { 0x5c, 0xb8, 0x48 }, { 0x3a, 0x8a, 0x3e } };
  tod T = TIME_FROM(R, MORNING, DAY, GOLDEN);
  num wy = ri(R, 30, 34);
  num tx, sides[2];
  sky_with(p, &T, R, wy - 6, 1, 3, NULL);
  hills(p, &T, R, wy - 2, 4, GRASS_FAR, 60, 0.4);
  blob_row(p, &T, R, wy - 2, 4, 8, LEAF, 0.3, 1);
  blob_row(p, &T, R, wy + 1, 3, 6, BUSHES, 0.1, 1);
  /* a willow */
  tx = rc(R, 0.5) ? ri(R, 16, 50) : ri(R, p->w - 50, p->w - 16);
  rect(p, tx - 1, wy - 18, 3, 20, TONE(6a4a2a));
  for (int k = 0; k < 40; k++) {
    num sx = tx + rr(R, -16, 16);
    num sy = wy - 22 + fabs(sx - tx) * 0.3 + rr(R, -3, 2);
    num len = ri(R, 6, 16);
    for (num i = 0; i < len; i++) put(p, sx + jround(fd_sin(i * 0.2) * 0.5), sy + i, i < 2 ? TONE(c4ec6a) : mod(i, 3) != 0 ? TONE(8ac850) : TONE(5aa040));
  }
  still_water(p, &T, R, wy + 1);
  reflect(p, wy + 1, p->h, T.water[2], 0.3, R, 1);
  /* lily pads with flowers */
  for (num i = 0; i < ri(R, 5, 9); i++) {
    num x = ri(R, 5, p->w - 5);
    num y = ri(R, wy + 6, p->h - 3);
    num r = ri(R, 3, 5);
    ellipse(p, x, y, r, r * 0.45, TONE(5ab84a));
    ellipse(p, x - 1, y - 0.5, r * 0.6, r * 0.25, TONE(8ad85a));
    put(p, x + r - 1, y, TONE(2a7a3a));
    if (rc(R, 0.5)) {
      put(p, x, y - 2, TONE(ff8ac8));
      put(p, x - 1, y - 1, TONE(ffb8e0));
      put(p, x + 1, y - 1, TONE(ffb8e0));
      put(p, x, y - 1, TONE(fff2a0));
    }
  }
  /* reeds */
  sides[0] = ri(R, 0, 40);
  sides[1] = ri(R, p->w - 40, p->w);
  for (int s = 0; s < 2; s++)
    for (int k = 0; k < 12; k++) {
      num x = sides[s] + ri(R, -8, 8);
      num h = ri(R, 8, 18);
      num lean = ri(R, -1, 1);
      line(p, x, p->h, x + lean, p->h - h, TONE(5a9a3a));
      if (rc(R, 0.5)) rect(p, x, p->h - h - 3, 2, 4, TONE(8a5a32));
    }
  /* ducks */
  for (num i = 0; i < ri(R, 2, 4); i++) {
    num x = ri(R, 20, p->w - 30);
    num y = ri(R, wy + 5, p->h - 8);
    int mother = i == 0;
    int flip = rc(R, 0.5);
    draw(p, &T, &ART_DUCK, x, y,
         mother ? PAL("geYwb", C(2e8a4a), C(1a1a1a), C(ffb02a), C(ffffff), C(a8805a)) : PAL("geYwb", C(a8805a), C(1a1a1a), C(ffb02a), C(a8805a), C(c8a07a)), flip,
         LINE_IN, C(3a2a1a), 1);
    rect(p, x, y + 7, 9, 1, TONEK(ffffff, 0.4));
  }
  for (num i = 0; i < ri(R, 2, 4); i++) {
    num x = ri(R, 10, p->w - 10);
    num y = ri(R, wy - 6, wy + 10);
    rect(p, x, y, 4, 1, TONE(3ab0e8));
    put(p, x + 1, y - 1, TONE(d4f4ff));
    put(p, x + 2, y - 1, TONE(d4f4ff));
  }
}

static void migration(pic *p, rng *R) {
  static const col FIELDS[3] = { { 0xd8, 0xb8, 0x60 }, { 0xb8, 0x90, 0x3a }, { 0x8a, 0x6a, 0x2a } };
  static const uint32_t WHEAT[4] = { 0xfff0a8, 0xffd86a, 0xe8b448, 0xb8822e };
  tod T = TIME_FROM(R, SUNSET, GOLDEN);
  num hz = ri(R, 40, 44);
  num sun_at[2], vx, vy, dir;
  noise1 wind;
  int flip;
  sun_at[0] = ri(R, 30, p->w - 30);
  sun_at[1] = hz - ri(R, 4, 10);
  sky_with(p, &T, R, hz, 2, 4, sun_at);
  hills(p, &T, R, hz, 3, FIELDS, 70, 0.4);
  if (rc(R, 0.7)) {
    num hx = ri(R, 20, p->w - 40);
    house(p, &T, R, hx, hz + 1, 12, 7, C(f2e2c4), C(8a3a3a), 0, LIT_BY_DARK);
    round_tree(p, &T, hx + 20, hz + 2, 5, LEAF, TRUNK);
  }
  /* wheat: fine and hazy far away, tall ears up close, waves of wind across it */
  wind = noise(p, R, p->w, 50);
  for (num y = hz + 2; y < p->h; y++) {
    num t = (y - hz) / (p->h - hz);
    for (num x = 0; x < p->w; x++) {
      int gust = fd_sin(x * 0.06 + y * 0.5 + nz(&wind, x) * 3) > 0.55;
      int stalk = mod(x + jround(y * 0.4), mx(2, jround(2 + t * 3))) == 0;
      col c = HEX(gust ? WHEAT[0] : stalk ? WHEAT[2] : WHEAT[1]);
      if (t > 0.5 && mod(x * 3 + y, 7) == 0) c = HEX(WHEAT[3]);
      put(p, x, y, t < 0.25 ? far_of(&T, c, 0.3 - t) : tone(&T, c, 0.7));
    }
  }
  for (num x = 0; x < p->w; x += ri(R, 2, 3)) {
    num h = ri(R, 9, 15);
    num lean = ri(R, -1, 1);
    line(p, x, p->h, x + lean, p->h - h, TONEK(c8922e, 0.6));
    for (num k = 0; k < 4; k++) {
      put(p, x + lean, p->h - h - k, mod(k, 2) != 0 ? TONEK(ffe89a, 0.6) : TONEK(f2c25a, 0.6));
      put(p, x + lean + (mod(k, 2) != 0 ? 1 : -1), p->h - h - k + 1, TONEK(e8b448, 0.6));
    }
  }
  /* the geese in a V */
  vx = ri(R, 40, p->w - 40);
  vy = ri(R, 8, 18);
  flip = rc(R, 0.5);
  dir = flip ? -1 : 1;
  for (num k = 0; k < ri(R, 4, 6); k++)
    for (num side = k == 0 ? 0 : -1; side <= (k == 0 ? 0 : 1); side += 2) {
      num gx = vx - dir * k * 10;
      num gy = vy + side * k * 4 + (side < 0 ? -1 : 0);
      draw(p, &T, &ART_GOOSE, gx, gy, PAL("gwhb", C(4a4a5a), C(d8d0c8), C(1a1a2a), C(1a1a2a)), flip, LINE_NONE, BLACK, 1);
    }
}

/* ---------- world.mjs: scenes of the sky and the stars, of music and people, of old battles and of machines ---------- */

/* noise2: a field of noise over the picture, smooth between the corners of its cells */
typedef struct noise2d {
  int gw, gh;
  num cell;
  num *g;
} noise2d;

static noise2d noise2(pic *p, rng *R, num w, num h, num cell) {
  noise2d N;
  int count;
  N.gw = to_int(ceil(w / cell) + 2);
  N.gh = to_int(ceil(h / cell) + 2);
  N.cell = cell;
  count = N.gw * N.gh;
  N.g = (num *)take(p, sizeof(num) * (size_t)count);
  for (int i = 0; i < count; i++) N.g[i] = rnd(R);
  return N;
}

static num n2_at(const noise2d *N, int i, int j) {
  return N->g[(j % N->gh) * N->gw + (i % N->gw)];
}

static num nz2(const noise2d *N, num x, num y) {
  num fx = mx(0, x) / N->cell;
  num fy = mx(0, y) / N->cell;
  num i = floor(fx);
  num j = floor(fy);
  num tx = fx - i;
  num ty = fy - j;
  num sx = tx * tx * (3 - 2 * tx);
  num sy = ty * ty * (3 - 2 * ty);
  int ii = to_int(i), jj = to_int(j);
  return (n2_at(N, ii, jj) * (1 - sx) + n2_at(N, ii + 1, jj) * sx) * (1 - sy) + (n2_at(N, ii, jj + 1) * (1 - sx) + n2_at(N, ii + 1, jj + 1) * sx) * sy;
}

static void milky_way(pic *p, rng *R, num yb) {
  static const uint32_t HUES[3][2] = { { 0x7a6ad8, 0xe09ad8 }, { 0x5a8ae8, 0xc8a0f0 }, { 0x8a5ac8, 0xf0a8a0 } };
  num slope = rr(R, -0.18, 0.18);
  num c = ri(R, 10, 26);
  noise2d n = noise2(p, R, p->w, p->h, 12);
  noise2d n2 = noise2(p, R, p->w, p->h, 4);
  const uint32_t *hue = HUES[rpick(R, 3)];
  for (num y = 0; y < yb; y++)
    for (num x = 0; x < p->w; x++) {
      num d = (y - (c + slope * (x - p->w / 2))) / 10;
      num band = fd_exp(-d * d);
      num cl = band * (0.35 + nz2(&n, x, y) * 0.9);
      tint(p, x, y, HEX(hue[0]), cl * 0.32);
      if (nz2(&n2, x, y) > 0.5) tint(p, x, y, HEX(hue[1]), cl * 0.22);
      if (fabs(d) < 0.3 && nz2(&n2, x + 50, y) > 0.6) tint(p, x, y, RGB(6, 6, 20), 0.35);
      if (rnd(R) < band * band * 0.05) {
        num by = 0.4 + rnd(R) * 0.6;
        put(p, x, y, mix(get(p, x, y), WHITE, by));
      }
    }
}

static void shooting_star(pic *p, rng *R, num yb) {
  num x = ri(R, 30, p->w - 30);
  num y = ri(R, 3, yb);
  num len = ri(R, 10, 18);
  num dir = rc(R, 0.5) ? 1 : -1;
  for (num i = 0; i < len; i++) tint(p, x + dir * i, y + jround(i * 0.45), WHITE, 1 - i / len);
  glow(p, x, y, 3, WHITE, 0.6);
}

/* ---------- The sky and the stars ---------- */

static void observatory(pic *p, rng *R) {
  tod T = time_of(NIGHT);
  tod lit;
  noise1 n;
  int left;
  num ox, ob, r, ax, ab;
  col wall, wall_s;
  sky(p, &T, 60, R);
  milky_way(p, R, 50);
  if (rc(R, 0.7)) shooting_star(p, R, 20);
  n = noise(p, R, p->w, 70);
  left = rc(R, 0.5);
#define HILL_TOP(x) (46 - (left ? mx(0, 1 - (x) / 120) : mx(0, ((x) - 120) / 120)) * 14 + nz(&n, x) * 2)
  LAND(p, x, y, d, HILL_TOP(x), p->h)
    put(p, x, y, tone(&T, d < 1 ? C(4a7a6a) : dither(x, y) < 0.3 ? C(2e5a4e) : C(36604e), 0.75));
  /* the observatory on the hill */
  ox = left ? ri(R, 26, 50) : ri(R, p->w - 50, p->w - 26);
  ob = jround(HILL_TOP(ox)) + 2;
  wall = TONEK(e8e4dc, 0.5);
  wall_s = TONEK(a8a4a8, 0.5);
  rect(p, ox - 10, ob - 10, 20, 10, wall);
  rect(p, ox + 5, ob - 10, 5, 10, wall_s);
  r = 9;
  for (num y = -r; y <= 0; y++)
    for (num x = -r; x <= r; x++)
      if (x * x + y * y <= r * r) put(p, ox + x, ob - 10 + y, x < -2 ? TONEK(f4f2ec, 0.45) : x < 4 ? wall : wall_s);
  for (num y = -r; y <= 0; y++) rect(p, ox - 1, ob - 10 + y, 3, 1, C(1a1a2e));
  line(p, ox, ob - 14, ox + 9, ob - 26, TONEK(c8ccd8, 0.4));
  line(p, ox + 1, ob - 14, ox + 10, ob - 26, TONEK(9aa0b0, 0.4));
  rect(p, ox - 6, ob - 6, 3, 3, C(ffd26a));
  glow(p, ox - 5, ob - 5, 8, C(ffcf70), 0.35);
  rect(p, ox + 1, ob - 5, 3, 5, TONEK(5a4a3a, 0.5));
  /* an astronomer with a small telescope, and someone with them */
  ax = left ? ri(R, 110, 200) : ri(R, 30, 120);
  ab = jround(HILL_TOP(ax)) + 1;
  lit = tone_times(&T, 0.55);
  lit.dark = 0.3;
  draw(p, &lit, &ART_TELESCOPE, ax + 8, ab - 8, PAL("wk", C(e8ecf4), C(5a5a6a)), left, LINE_IN, C(1a1a2a), 1);
  person(p, &lit, R, ax, ab, &ART_PERSON, 0, NULL);
  if (rc(R, 0.7)) person(p, &lit, R, ax - 9, ab, &ART_KID, 0, NULL);
  for (int i = 0; i < 3; i++) {
    num fx = ri(R, 0, p->w);
    num fy = jround(HILL_TOP(fx)) + ri(R, 3, 8);
    glow(p, fx, fy, 3, C(d8ff7a), 0.5);
  }
#undef HILL_TOP
}

/* space's ring: the half of the planet's ring behind it, or the half in front */
static void planet_ring(pic *p, const col *bands, num px, num py, num pr, num tilt, int front) {
  for (num y = -pr * 2; y <= pr * 2; y++)
    for (num x = -pr * 2.4; x <= pr * 2.4; x++) {
      num u = x * fd_cos(tilt) + y * fd_sin(tilt);
      num v = -x * fd_sin(tilt) + y * fd_cos(tilt);
      num e = sq(u / (pr * 2.1)) + sq(v / (pr * 0.55));
      num e2 = sq(u / (pr * 1.45)) + sq(v / (pr * 0.36));
      if (e <= 1 && e2 >= 1 && (v > 0) == front) {
        int gap = fabs(e - 0.72) < 0.05;
        if (!gap) put(p, px + x, py + y, mix(bands[2], bands[1], e > 0.85 ? 0.5 : 0.1));
      }
    }
}

static void space(pic *p, rng *R) {
  static const col DARK[4] = { { 0x04, 0x05, 0x1a }, { 0x0a, 0x0a, 0x2c }, { 0x12, 0x0c, 0x36 }, { 0x0a, 0x08, 0x20 } };
  static const uint32_t NEBULAS[4][2] = { { 0xd84ab4, 0x5a4ae8 }, { 0x3ac8d8, 0x4a5ae8 }, { 0xff8a4a, 0xc83a7a }, { 0x8a5ae8, 0x3ab8e8 } };
  static const col BANDS[3][4] = {
    { { 0xf2, 0xd0, 0x8a }, { 0xd8, 0x9a, 0x5a }, { 0xe8, 0xb8, 0x78 }, { 0xb8, 0x7a, 0x4a } },
    { { 0x8a, 0xd0, 0xf0 }, { 0x5a, 0x9a, 0xd8 }, { 0xa8, 0xe0, 0xf8 }, { 0x4a, 0x7a, 0xc0 } },
    { { 0xf0, 0xa8, 0xc8 }, { 0xc8, 0x7a, 0xb0 }, { 0xf8, 0xc8, 0xd8 }, { 0xa8, 0x5a, 0x98 } },
  };
  tod same = tone_same();
  noise2d n, n2;
  noise1 sw;
  const uint32_t *neb;
  const col *bands;
  num px, py, pr, tilt, light_x, moon_x, my, mr, sat_x, sat_y;
  grad(p, 0, p->h, DARK, 4, 0, p->w);
  n = noise2(p, R, p->w, p->h, 22);
  n2 = noise2(p, R, p->w, p->h, 7);
  neb = NEBULAS[rpick(R, 4)];
  for (num y = 0; y < p->h; y++)
    for (num x = 0; x < p->w; x++) {
      num v = nz2(&n, x, y) * 0.75 + nz2(&n2, x, y) * 0.35;
      if (v > 0.55) tint(p, x, y, v > 0.78 ? HEX(neb[0]) : HEX(neb[1]), (v - 0.55) * 1.4 * (dither(x, y) < 0.8 ? 1 : 0.6));
    }
  for (int i = 0; i < 160; i++) {
    num x = ri(R, 0, p->w - 1);
    num y = ri(R, 0, p->h - 1);
    num b = rnd(R);
    put(p, x, y, mix(RGB(120, 130, 200), WHITE, b));
    if (b > 0.96) {
      tint(p, x - 1, y, WHITE, 0.5);
      tint(p, x + 1, y, WHITE, 0.5);
      tint(p, x, y - 1, WHITE, 0.5);
      tint(p, x, y + 1, WHITE, 0.5);
      glow(p, x, y, 4, RGB(200, 220, 255), 0.3);
    }
  }
  /* a ringed planet */
  px = ri(R, 40, p->w - 40);
  py = ri(R, 18, 42);
  pr = ri(R, 12, 17);
  bands = BANDS[rpick(R, 3)];
  tilt = rr(R, -0.35, 0.35);
  light_x = rc(R, 0.5) ? -1 : 1;
  planet_ring(p, bands, px, py, pr, tilt, 0);
  sw = noise(p, R, 60, 8);
  for (num y = -pr; y <= pr; y++)
    for (num x = -pr; x <= pr; x++) {
      num lat, shade;
      col c;
      if (x * x + y * y > pr * pr) continue;
      lat = y + nz(&sw, x + pr) * 2.5;
      c = bands[to_int(mod(mod(floor((lat / pr + 1) * 3.2), 4) + 4, 4))];
      shade = (x * light_x + y * 0.4) / pr;
      if (shade > 0.35 + dither(px + x, py + y) * 0.3) c = mix(c, RGB(10, 10, 40), 0.55);
      else if (shade < -0.55) c = lighter(c, 0.25);
      put(p, px + x, py + y, c);
    }
  planet_ring(p, bands, px, py, pr, tilt, 1);
  /* a moon */
  moon_x = px + (px > p->w / 2 ? -ri(R, 50, 80) : ri(R, 50, 80));
  my = ri(R, 10, 44);
  mr = ri(R, 4, 6);
  disc(p, moon_x, my, mr, C(c8ccd8));
  disc(p, moon_x + light_x * 1.5, my + 1, mr - 1, C(8a90a8));
  disc(p, moon_x - light_x, my - 1, 1, C(e8ecf4));
  /* a satellite and a comet */
  sat_x = ri(R, 10, p->w - 24);
  sat_y = ri(R, 4, 50);
  draw(p, &same, &ART_SATELLITE, sat_x, sat_y, PAL("pPbs", C(3a6ae8), C(8ab4ff), C(f2c23e), C(c8ccd8)), 0, LINE_IN, C(0a0a1a), 1);
  if (rc(R, 0.7)) {
    num cx = ri(R, 20, p->w - 20);
    num cy = ri(R, 6, 26);
    num dir = rc(R, 0.5) ? 1 : -1;
    for (num i = 0; i < 28; i++)
      for (num w = -i / 7; w <= i / 7; w++) tint(p, cx + dir * i, cy - jround(i * 0.35) + jround(w), RGB(180, 230, 255), 0.55 * (1 - i / 28));
    glow(p, cx, cy, 5, RGB(200, 240, 255), 0.7);
    put(p, cx, cy, WHITE);
  }
}

static void aurora(pic *p, rng *R) {
  static const uint32_t LOWS[3] = { 0x5affa8, 0x5affd8, 0x8aff6a };
  static const uint32_t HIGHS[3] = { 0xb46aff, 0xff6ad0, 0x6a8aff };
  static const col SNOWY[4] = { { 0xff, 0xff, 0xff }, { 0xb4, 0xc4, 0xe8 }, { 0xff, 0xff, 0xff }, { 0xb4, 0xc4, 0xe8 } };
  tod T = time_of(NIGHT);
  tod dim, home, watcher;
  noise1 n, n3;
  ridge top;
  num curtains, hx;
  sky(p, &T, 60, R);
  n = noise(p, R, p->w, 40);
  n3 = noise(p, R, p->w, 14);
  curtains = ri(R, 1, 2);
  for (num k = 0; k < curtains; k++) {
    num yb = ri(R, 26, 34) - k * 8;
    num hgt = ri(R, 16, 24);
    col low = HEX(LOWS[rpick(R, 3)]);
    col high = HEX(HIGHS[rpick(R, 3)]);
    for (num x = 0; x < p->w; x++) {
      num b = yb + nz(&n, x + k * 60) * 7;
      num I = sq(0.45 + 0.55 * fd_sin(x * 0.3 + nz(&n3, x) * 5));
      for (num y = floor(b - hgt); y <= b; y++) {
        num t = (b - y) / hgt;
        num a = I * fd_pow(1 - t, 0.8) * 0.85;
        tint(p, x, y, mix(low, high, fd_pow(t, 1.3)), a);
      }
      tint(p, x, jround(b), lighter(low, 0.5), I * 0.8);
    }
  }
  mountains(p, &T, R, 44, 10, SNOWY, 0.35, 0, 30);
  top = flat_ridge(p, R, 48, 3, 60);
  LAND(p, x, y, d, ridge_at(&top, x), p->h)
    put(p, x, y, tone(&T, d < 1 ? C(ffffff) : dither(x, y) < 0.2 + d * 0.04 ? C(a8bce8) : C(dce8fa), 0.55));
  /* the lights shine on the snow */
  for (num y = 44; y < p->h; y++)
    for (num x = 0; x < p->w; x++)
      if (dither(x, y) < 0.15) tint(p, x, y, C(7affc0), 0.18);
  dim = tone_always(&T, 0.6);
  for (num i = 0; i < ri(R, 4, 7); i++) {
    num x = ri(R, 0, p->w);
    num h = ri(R, 12, 20);
    pine(p, &dim, x, jround(ridge_at(&top, x)) + 3, h, PINE, 1);
  }
  hx = ri(R, 40, p->w - 60);
  home = tone_always(&T, 0.6);
  home.dark = 0.6;
  house(p, &home, R, hx, jround(ridge_at(&top, hx)) + 2, 14, 8, C(a8744a), C(c84a3a), 1, 1);
  watcher = tone_times(&T, 0.55);
  if (rc(R, 0.6)) person(p, &watcher, R, hx + 20, jround(ridge_at(&top, hx + 20)) + 2, &ART_BACK, 0, NULL);
}

static void sunrise(pic *p, rng *R) {
  static const col MISTY[3] = { { 0xc8, 0xb4, 0xd8 }, { 0xa8, 0x98, 0xc8 }, { 0x8a, 0x7a, 0xb8 } };
  static const col VALLEY[3] = { { 0x8a, 0xb8, 0x7a }, { 0x5a, 0x9a, 0x6a }, { 0x3a, 0x7a, 0x5a } };
  static const uint32_t COLS[5][2] = { { 0xe8403a, 0xffd84a }, { 0x3a7ae8, 0xffffff }, { 0x5ac87a, 0xffd84a }, { 0xa25ad8, 0xff8ac8 }, { 0xff8a3a, 0x3ac0c8 } };
  tod T = TIME_FROM(R, MORNING, GOLDEN);
  tod far_off;
  num hz = ri(R, 34, 40);
  num sx = ri(R, 50, p->w - 50);
  num sun_y, flock, count;
  num list[6][2];
  sky(p, &T, hz, R);
  glow(p, sx, hz, 70, T.glow, 0.55);
  sun_y = hz - ri(R, 2, 6);
  sun(p, &T, sx, sun_y, 7, R);
  for (num k = 0; k < 10; k++) {
    num a = -PI * (0.08 + (k / 9) * 0.84);
    for (num i = 10; i < 80; i++) tint(p, sx + fd_cos(a) * i, hz - 4 + fd_sin(a) * i, T.sun, 0.1 * (1 - i / 80));
  }
  for (num i = 0; i < ri(R, 3, 5); i++) {
    num x = ri(R, -10, p->w - 10);
    num y = ri(R, 10, hz - 6);
    num w = ri(R, 20, 40);
    cloud(p, &T, x, y, w, R, T.cloud);
  }
  /* a valley of mist with hills */
  hills(p, &T, R, hz + 2, 5, MISTY, 60, 0.45);
  for (num y = hz; y < hz + 8; y++)
    for (num x = 0; x < p->w; x++) tint(p, x, y, T.haze, 0.45 * (1 - (y - hz) / 8));
  hills(p, &T, R, hz + 10, 5, VALLEY, 50, 0.2);
  hills(p, &T, R, p->h - 5, 3, GRASS, 70, 0);
  /* balloons drifting, smaller further away */
  flock = ri(R, 2, 4);
  birds(p, &T, R, flock, 0, p->w, 4, hz - 12);
  count = ri(R, 3, 6);
  for (int i = 0; i < count; i++) {
    list[i][0] = ((i + rr(R, 0.2, 0.8)) / count) * p->w;
    list[i][1] = ri(R, 3, 9);
  }
  /* sorted by size, those of one size staying in the order they were made */
  for (int i = 1; i < count; i++) {
    num x = list[i][0], r = list[i][1];
    int j = i;
    for (; j > 0 && list[j - 1][1] > r; j--) {
      list[j][0] = list[j - 1][0];
      list[j][1] = list[j - 1][1];
    }
    list[j][0] = x;
    list[j][1] = r;
  }
  far_off = tone_far(&T, 0.25);
  for (int i = 0; i < count; i++) {
    num x = list[i][0], r = list[i][1];
    num y = ri(R, 8, hz - r);
    const uint32_t *c = COLS[rpick(R, 5)];
    balloon(p, r < 5 ? &far_off : &T, x, y, r, HEX(c[0]), HEX(c[1]));
  }
}

/* ---------- Music and people ---------- */

static void facades(pic *p, const tod *T, rng *R, num base, num min_h, num max_h, int lit) {
  static const uint32_t WALLS[7] = { 0xf2c8a0, 0xf4e2b4, 0xc8e0f0, 0xf0b4b4, 0xd4e8c0, 0xe8d0f0, 0xfff0d8 };
  static const uint32_t ROOFS[4] = { 0xc84a3a, 0x6a5a7a, 0x3a6a9a, 0xa8643a };
  static const uint32_t SHUTTERS[4] = { 0x3a8a5a, 0x3a6ab8, 0xb84a3a, 0x5a4a3a };
  static const uint32_t BOXES[3] = { 0xff5a7a, 0xffd84a, 0xe8403a };
  for (num x = ri(R, -12, 0); x < p->w;) {
    num w = ri(R, 18, 28);
    num h = ri(R, min_h, max_h);
    col wall = HEX(WALLS[rpick(R, 7)]);
    col wc = tone(T, wall, 0.8);
    col ws = tone(T, deep(wall, 0.18), 0.8);
    col roof, glass, shutter;
    num door;
    rect(p, x, base - h, w, h, wc);
    rect(p, x + w - 2, base - h, 2, h, ws);
    roof = HEX(ROOFS[rpick(R, 4)]);
    if (rc(R, 0.5)) {
      for (num i = 0; i < 6; i++) rect(p, x - 1 + i, base - h - 1 - i, w + 2 - i * 2, 1, tone(T, mod(i, 2) != 0 ? roof : deep(roof, 0.2), 0.8));
    } else {
      rect(p, x - 1, base - h - 2, w + 2, 2, tone(T, deep(wall, 0.35), 0.8));
    }
    glass = lit ? C(ffd26a) : tone(T, C(7ab8e0), 0.8);
    shutter = tone(T, HEX(SHUTTERS[rpick(R, 4)]), 0.8);
    for (num wy = base - h + 3; wy < base - 9; wy += 7)
      for (num wx = x + 3; wx < x + w - 5; wx += 6) {
        rect(p, wx, wy, 3, 4, glass);
        rect(p, wx - 1, wy, 1, 4, shutter);
        rect(p, wx + 3, wy, 1, 4, shutter);
        if (rc(R, 0.3))
          for (num k = 0; k < 3; k++) put(p, wx + k, wy + 4, tone(T, HEX(BOXES[rpick(R, 3)]), 0.8));
      }
    door = x + jround(w / 2) - 2;
    rect(p, door, base - 7, 4, 7, tone(T, C(6a4a2a), 0.8));
    rect(p, door, base - 8, 4, 1, tone(T, deep(wall, 0.3), 0.8));
    x += w;
  }
}

static void bunting(pic *p, const tod *T, num y, num sag) {
  static const uint32_t FLAGS[6] = { 0xe8403a, 0xffd84a, 0x3a7ae8, 0x5ac87a, 0xff8ac8, 0xffffff };
  col cols[6];
  for (int i = 0; i < 6; i++) cols[i] = tone(T, HEX(FLAGS[i]), 0.7);
  for (num x = 0; x < p->w; x++) {
    num yy = jround(y + fd_sin((x / p->w) * PI) * sag);
    put(p, x, yy, tone(T, C(4a3a3a), 0.7));
    if (mod(x, 6) == 0) {
      col c = cols[to_int(mod(x / 6, 6))];
      for (num i = 0; i < 4; i++) rect(p, x + 1 + floor(i / 2), yy + 1 + i, 4 - floor(i / 2) * 2, 1, c);
    }
  }
}

static void cobbles(pic *p, const tod *T, num ya) {
  for (num y = ya; y < p->h; y++)
    for (num x = 0; x < p->w; x++) {
      num row = floor((y - ya) / 3);
      int edge = mod(y - ya, 3) == 2 || mod(x + row * 3, 6) == 0;
      put(p, x, y, tone(T, edge ? C(8a8494) : mod(x + y, 5) == 0 ? C(c8c2cc) : C(b4aebc), 0.8));
    }
}

static void plaza(pic *p, rng *R) {
  static const uint32_t NOTES[3] = { 0x3a3a6a, 0x6a3a8a, 0x2a5a8a };
  static const art *const POSES[4] = { &ART_PERSON, &ART_DRESS, &ART_KID, &ART_CHEER };
  tod T = TIME_FROM(R, MORNING, DAY, GOLDEN);
  num mid, base;
  col note_c;
  sky(p, &T, 30, R);
  for (num i = 0; i < ri(R, 1, 3); i++) {
    num x = ri(R, -10, p->w);
    num y = ri(R, 8, 16);
    num w = ri(R, 20, 40);
    cloud(p, &T, x, y, w, R, T.cloud);
  }
  facades(p, &T, R, 48, 18, 34, 0);
  bunting(p, &T, 8, 8);
  cobbles(p, &T, 48);
  /* the band in the middle */
  mid = ri(R, 80, p->w - 80);
  base = ri(R, 54, 57);
  person(p, &T, R, mid - 18, base, &ART_PERSON, 0, NULL);
  draw(p, &T, &ART_GUITAR, mid - 19, base - 8, PAL("bon", C(e8943a), C(3a2010), C(6a3a1a)), 0, LINE_IN, C(2a1408), 1);
  person(p, &T, R, mid - 6, base, &ART_PERSON, 0, NULL);
  draw(p, &T, &ART_DRUM, mid - 6, base - 6, PAL("rw", C(e8403a), C(f4f0e8)), 0, LINE_IN, C(3a1a1a), 1);
  person(p, &T, R, mid + 6, base, &ART_PERSON, 1, NULL);
  draw(p, &T, &ART_TRUMPET, mid + 12, base - 9, PAL("yY", C(ffd040), C(ffe890)), 0, LINE_IN, C(7a5a1a), 1);
  person(p, &T, R, mid + 18, base, &ART_DRESS, 0, NULL);
  draw(p, &T, &ART_VIOLIN, mid + 22, base - 11, PAL("bn", C(c8642a), C(4a2a10)), 0, LINE_IN, C(2a1408), 1);
  /* notes rising */
  note_c = tone(&T, HEX(NOTES[rpick(R, 3)]), 1);
  for (num i = 0; i < ri(R, 4, 7); i++) {
    num dx = ri(R, -30, 30);
    num up = ri(R, 18, 34);
    const art *a = rc(R, 0.6) ? &ART_NOTE : &ART_NOTES;
    sprite(p, mid + dx, base - up, a, PAL("x", note_c), 0, NULL);
  }
  /* dancers and listeners */
  for (num i = 0; i < ri(R, 5, 9); i++) {
    num side = rc(R, 0.5) ? -1 : 1;
    num x = mid + side * ri(R, 34, 110);
    num at;
    const art *pose;
    pal q;
    if (x < -4 || x > p->w) continue;
    at = base + ri(R, -1, 2);
    pose = POSES[rpick(R, 4)];
    q = person_colours(R, &T, NULL, NULL, NULL, NULL);
    person(p, &T, R, x, at, pose, side > 0, &q);
  }
  if (rc(R, 0.6)) {
    num dx = ri(R, 10, p->w - 20);
    rect(p, dx, base - 1, 6, 1, TONE(5a3a2a));
  }
}

static void concert(pic *p, rng *R) {
  static const col HALL[4] = { { 0x07, 0x04, 0x1a }, { 0x14, 0x0a, 0x30 }, { 0x24, 0x10, 0x4a }, { 0x1a, 0x0a, 0x30 } };
  static const uint32_t BEAMS[5] = { 0xff4ab4, 0x4ad8ff, 0xffd84a, 0x8a5aff, 0x5aff9a };
  static const uint32_t CROWD[3] = { 0x1a1030, 0x24163e, 0x2e1c4a };
  static const uint32_t LIGHTS[3] = { 0x5affa8, 0xff6ad0, 0xffd84a };
  tod lit = tone_same();
  num sx, sw, floor_y = 36;
  col cols[3];
  grad(p, 0, p->h, HALL, 4, 0, p->w);
  /* the stage */
  sx = ri(R, 70, p->w - 70);
  sw = ri(R, 80, 110);
  for (int i = 0; i < 3; i++) cols[i] = HEX(BEAMS[rpick(R, 5)]);
  /* light beams fanning down through the haze */
  for (int k = 0; k < 6; k++) {
    num bx = sx - sw / 2 + 8 + (k * (sw - 16)) / 5;
    num ang = PI / 2 + rr(R, -0.7, 0.7);
    col c = cols[k % 3];
    for (num i = 0; i < 60; i++) {
      num w = 1 + i * 0.18;
      for (num j = -w; j <= w; j++) tint(p, bx + fd_cos(ang) * i - fd_sin(ang) * j, 8 + fd_sin(ang) * i, c, 0.22 * (1 - i / 60));
    }
  }
  rect(p, sx - sw / 2, 6, sw, 2, C(3a3a4a));
  for (int k = 0; k < 6; k++) {
    num bx = sx - sw / 2 + 8 + (k * (sw - 16)) / 5;
    glow(p, bx, 8, 6, cols[k % 3], 0.8);
    disc(p, bx, 8, 1.5, WHITE);
  }
  rect(p, sx - sw / 2, 8, 2, floor_y - 8, C(2a2a3a));
  rect(p, sx + sw / 2 - 2, 8, 2, floor_y - 8, C(2a2a3a));
  /* a big screen glowing behind */
  rect(p, sx - 22, 12, 44, 16, mix(cols[0], RGB(20, 10, 40), 0.55));
  for (num y = 12; y < 28; y += 2) rect(p, sx - 22, y, 44, 1, mix(cols[1], RGB(20, 10, 40), 0.65));
  rect(p, sx - sw / 2, floor_y, sw, 4, C(3a2a4a));
  rect(p, sx - sw / 2, floor_y, sw, 1, C(8a7aa8));
  /* the band on stage */
  person(p, &lit, R, sx - 26, floor_y, &ART_PERSON, 0, NULL);
  draw(p, &lit, &ART_GUITAR, sx - 27, floor_y - 8, PAL("bon", C(e8403a), C(1a1010), C(3a2a2a)), 0, LINE_IN, C(1a0a0a), 1);
  person(p, &lit, R, sx - 3, floor_y, &ART_CHEER, 0, NULL);
  person(p, &lit, R, sx + 20, floor_y, &ART_PERSON, 1, NULL);
  draw(p, &lit, &ART_GUITAR, sx + 19, floor_y - 8, PAL("bon", C(3a7ae8), C(1a1010), C(3a2a2a)), 0, LINE_IN, C(0a0a1a), 1);
  rect(p, sx + 8, floor_y - 8, 8, 6, C(c8ccd8));
  rect(p, sx + 9, floor_y - 7, 6, 4, C(e8403a));
  /* haze */
  for (num y = 26; y < 46; y++)
    for (num x = 0; x < p->w; x++)
      if (dither(x, y) < 0.3) tint(p, x, y, cols[1], 0.08);
  /* the crowd, hands up */
  for (int row = 0; row < 3; row++) {
    num base = 50 + row * 5;
    for (num x = ri(R, -6, 0); x < p->w; x += ri(R, 5, 8)) {
      int cheer = rc(R, 0.35);
      num dy = ri(R, -1, 1);
      silhouette(p, cheer ? &ART_CHEER : &ART_BACK, x, base - 13 + dy, HEX(CROWD[row]), 0);
      if (cheer && rc(R, 0.2)) glow(p, x, base - 14, 3, WHITE, 0.6);
    }
  }
  for (int i = 0; i < 10; i++) {
    num x = ri(R, 0, p->w);
    num y = ri(R, 38, 58);
    put(p, x, y, HEX(LIGHTS[rpick(R, 3)]));
  }
}

static void winter(pic *p, rng *R) {
  static const col SNOWY[4] = { { 0xff, 0xff, 0xff }, { 0xb8, 0xc8, 0xe8 }, { 0xff, 0xff, 0xff }, { 0xb8, 0xc8, 0xe8 } };
  static const uint32_t WALLS[4] = { 0xe8b484, 0xc87a5a, 0xf2e2c4, 0xa8c4e0 };
  static const num BALLS[3][2] = { { -4, 4 }, { -10, 3 }, { -14.5, 2 } };
  tod T = TIME_FROM(R, DAY, MORNING, DUSK, NIGHT);
  tod cold, kid_t;
  num hz = ri(R, 28, 32);
  num height, k, count, sx, sb;
  noise1 n;
  int lit;
  col snow0 = C(ffffff), snow1 = C(e4eefc), snow2 = C(b8cce8), white, shade;
  sky_with(p, &T, R, hz, 1, 3, NULL);
  height = ri(R, 14, 20);
  mountains(p, &T, R, hz + 4, height, SNOWY, 0.3, 30, 26);
  k = T.dark > 0.3 ? 0.6 : 1;
  n = noise(p, R, p->w, 70);
#define TOP(x) (hz + 12 + nz(&n, x) * 4)
  LAND(p, x, y, d, TOP(x), p->h)
    put(p, x, y, tone(&T, d < 1 ? snow0 : d < 6 || dither(x, y) > (d - 6) / 12 ? snow1 : snow2, k));
  cold = tone_always(&T, k);
  pine_row(p, &cold, R, hz + 12, 8, 14, PINE, 11, 0, 1, 2, 0);
  lit = T.dark > 0.3;
  count = ri(R, 3, 4);
  for (num i = 0; i < count; i++) {
    num x = jround(((i + rr(R, 0.1, 0.6)) / count) * p->w);
    num w = ri(R, 14, 20);
    num h = ri(R, 9, 13);
    col wall = HEX(WALLS[rpick(R, 4)]);
    house(p, &cold, R, x, jround(TOP(x + w / 2)) + 8, w, h, wall, C(c84a3a), 1, lit);
  }
#undef TOP
  LAND_FLAT(p, x, y, p->h - 3 + nz(&n, x * 2) * 1, p->h)
    put(p, x, y, tone(&T, dither(x, y) < 0.5 ? snow0 : snow1, k));
  /* a snowman and children */
  sx = ri(R, 20, p->w - 20);
  sb = p->h - 2;
  white = TONEK(ffffff, k);
  shade = TONEK(c8d8f0, k);
  for (int i = 0; i < 3; i++) {
    num dy = BALLS[i][0], r = BALLS[i][1];
    disc(p, sx, sb + dy, r, white);
    disc(p, sx + r * 0.4, sb + dy + r * 0.3, r * 0.7, shade);
    disc(p, sx - r * 0.2, sb + dy - r * 0.15, r * 0.75, white);
  }
  put(p, sx - 1, sb - 15, TONEK(1a1a2a, k));
  put(p, sx + 1, sb - 15, TONEK(1a1a2a, k));
  put(p, sx + 2, sb - 14, TONEK(ff8a2a, k));
  rect(p, sx - 2, sb - 13, 5, 1, TONEK(e8403a, k));
  rect(p, sx - 2, sb - 19, 5, 2, TONEK(2a2a3a, k));
  rect(p, sx - 3, sb - 17, 7, 1, TONEK(2a2a3a, k));
  line(p, sx - 3, sb - 10, sx - 7, sb - 13, TONEK(6a4a2a, k));
  line(p, sx + 3, sb - 10, sx + 7, sb - 13, TONEK(6a4a2a, k));
  kid_t = tone_times(&T, k);
  for (num i = 0; i < ri(R, 1, 3); i++) {
    num x = sx + (mod(i, 2) != 0 ? -1 : 1) * ri(R, 10, 30);
    person(p, &kid_t, R, x, sb, &ART_KID, 0, NULL);
  }
  if (rc(R, 0.6)) {
    num lx = ri(R, 10, p->w - 30);
    rect(p, lx, sb - 2, 10, 1, TONEK(c84a3a, k));
    put(p, lx + 10, sb - 3, TONEK(c84a3a, k));
    person(p, &kid_t, R, lx + 2, sb - 2, &ART_KID, 0, NULL);
  }
  for (int i = 0; i < 70; i++) {
    num x = ri(R, 0, p->w);
    num y = ri(R, 0, p->h);
    put(p, x, y, TONEK(ffffff, 0.3));
  }
}

static void rain(pic *p, rng *R) {
  static const col CLOUDED[4] = { { 0x2a, 0x30, 0x50 }, { 0x3a, 0x44, 0x68 }, { 0x4a, 0x5a, 0x7e }, { 0x5a, 0x6a, 0x8a } };
  static const uint32_t AWNINGS[3][2] = { { 0xe8403a, 0xf4f0e8 }, { 0x3a8a5a, 0xf4f0e8 }, { 0x3a6ab8, 0xffd84a } };
  static const uint32_t UMBRELLAS[6] = { 0xe8403a, 0x3a7ae8, 0xffd84a, 0x5ac87a, 0xff8ac8, 0x2a2a3a };
  static const art *const POSES[3] = { &ART_WALK, &ART_PERSON, &ART_DRESS };
  tod T = TIME_FROM(R, DUSK, NIGHT);
  tod lit, walker;
  grad(p, 0, 40, CLOUDED, 4, 0, p->w);
  lit = tone_always(&T, 0.5);
  lit.dark = 0.5;
  facades(p, &lit, R, 42, 20, 36, 1);
  /* shop awnings */
  for (num x = ri(R, 0, 10); x < p->w; x += ri(R, 26, 40)) {
    const uint32_t *c = AWNINGS[rpick(R, 3)];
    for (num i = 0; i < 14; i++) rect(p, x + i, 30, 1, 3, tone(&T, HEX(c[to_int(mod(floor(i / 2), 2))]), 0.5));
    rect(p, x, 33, 14, 1, TONEK(2a2a3a, 0.5));
  }
  /* the wet street */
  rect(p, 0, 42, p->w, p->h - 42, TONEK(4a5068, 0.5));
  reflect(p, 43, p->h, C(2a3050), 0.45, R, 1);
  /* lamps */
  for (num x = ri(R, 10, 30); x < p->w; x += ri(R, 55, 75)) {
    rect(p, x, 22, 1, 20, C(1a1a2a));
    rect(p, x - 1, 21, 3, 2, C(1a1a2a));
    glow(p, x, 23, 14, C(ffd890), 0.55);
    rect(p, x - 1, 23, 3, 2, C(fff2b0));
    for (num y = 46; y < p->h; y += 2) tint(p, x + ri(R, -1, 1), y, C(ffd890), 0.5);
  }
  /* people under umbrellas */
  walker = tone_times(&T, 0.45);
  for (num i = 0; i < ri(R, 3, 5); i++) {
    num x = ri(R, 10, p->w - 20);
    num base = ri(R, 52, 58);
    const art *pose = POSES[rpick(R, 3)];
    int flip = rc(R, 0.5);
    col uc;
    num ux, uy;
    person(p, &walker, R, x, base, pose, flip, NULL);
    uc = tone(&T, HEX(UMBRELLAS[rpick(R, 6)]), 0.35);
    ux = x + 3;
    uy = base - 15;
    for (num y = -4; y <= 0; y++)
      for (num dx = -7; dx <= 7; dx++)
        if (sq(dx / 7) + sq(y / 4) <= 1) put(p, ux + dx, uy + y, mod(dx + 7, 5) == 0 ? deep(uc, 0.25) : uc);
    line(p, ux, uy, ux, uy + 6, C(1a1a2a));
  }
  /* the rain */
  for (int i = 0; i < 260; i++) {
    num x = ri(R, 0, p->w + 20);
    num y = ri(R, -4, p->h);
    num len = ri(R, 3, 6);
    for (num k = 0; k < len; k++) tint(p, x - k * 0.5, y + k, C(c8d8f8), 0.5);
  }
  for (int i = 0; i < 25; i++) {
    num x = ri(R, 0, p->w);
    num y = ri(R, 44, p->h);
    tint(p, x - 1, y, RGB(220, 230, 255), 0.5);
    tint(p, x + 1, y, RGB(220, 230, 255), 0.5);
  }
}

static void harbor(pic *p, rng *R) {
  static const uint32_t FW[6] = { 0xff4a6a, 0xffd84a, 0x5ad8ff, 0x8aff6a, 0xff8ae8, 0xffffff };
  static const uint32_t WALLS[3] = { 0xe8c8a0, 0xc8a0a0, 0xa0b8d8 };
  tod T = time_of(NIGHT);
  tod warm;
  ridge hill;
  num wy = 42, px;
  sky(p, &T, 60, R);
  for (num i = 0; i < ri(R, 3, 5); i++) {
    num x = ri(R, 20, p->w - 20);
    num y = ri(R, 8, 22);
    num r = ri(R, 6, 11);
    col c = HEX(FW[rpick(R, 6)]);
    firework(p, R, x, y, r, c);
  }
  /* the town on the hill */
  hill = flat_ridge(p, R, 30, 5, 60);
  LAND_FLAT(p, x, y, ridge_at(&hill, x), p->h)
    put(p, x, y, TONEK(3a4a6a, 0.7));
  for (num x = ri(R, 0, 6); x < p->w; x += ri(R, 8, 14)) {
    num w = ri(R, 6, 11);
    num h = ri(R, 5, 10);
    num b = jround(ridge_at(&hill, x)) + ri(R, 4, 9);
    rect(p, x, b - h, w, h, tone(&T, HEX(WALLS[rpick(R, 3)]), 0.6));
    for (num k = 0; k < w - 2; k += 2)
      if (rc(R, 0.55)) rect(p, x + 1 + k, b - h + 2, 1, 2, C(ffd26a));
    for (num i = 0; i < 3; i++) rect(p, x - 1 + i, b - h - 1 - i, w + 2 - i * 2, 1, TONEK(a8443a, 0.6));
  }
  rect(p, 0, 40, p->w, 2, TONEK(4a4a5a, 0.6));
  reflect(p, wy, p->h, C(0e1a40), 0.35, R, 1.5);
  /* boats with lanterns */
  for (num i = 0; i < ri(R, 2, 4); i++) {
    num bx = ri(R, 10, p->w - 30);
    num by = ri(R, 46, 54);
    for (num dx = 0; dx < 20; dx++) {
      num depth = jround(3 - fabs(dx - 10) / 5);
      rect(p, bx + dx, by, 1, depth, tone(&T, rc(R, 0.02) ? C(ffffff) : C(c8643a), 0.5));
    }
    rect(p, bx, by, 20, 1, TONEK(f4e0c0, 0.5));
    line(p, bx + 10, by, bx + 10, by - 14, TONEK(8a6a4a, 0.5));
    for (num k = 0; k < 3; k++) {
      num lx = bx + 3 + k * 7;
      num ly = by - 5 - (k == 1 ? 4 : 0);
      glow(p, lx, ly, 5, C(ffb84a), 0.6);
      put(p, lx, ly, C(fff0a0));
    }
    line(p, bx + 3, by - 5, bx + 10, by - 9, TONEK(5a4a3a, 0.5));
    line(p, bx + 10, by - 9, bx + 17, by - 5, TONEK(5a4a3a, 0.5));
  }
  /* people on the pier */
  px = ri(R, 0, p->w - 60);
  rect(p, px, 40, 60, 3, TONEK(6a4a3a, 0.6));
  for (num x = px; x < px + 60; x += 6) rect(p, x, 43, 1, 4, TONEK(4a3a2a, 0.6));
  /* { tone: (c, k = 1) => mix(T.tone(c, 0.7 * k), '#ffb070', 0.12) } */
  warm = tone_times(&T, 0.7);
  warm.then = 1;
  warm.then_to = C(ffb070);
  warm.then_by = 0.12;
  for (num i = 0; i < 4; i++) {
    num x = px + 6 + i * 13 + ri(R, -2, 2);
    const art *pose = rc(R, 0.5) ? &ART_BACK : &ART_CHEER;
    person(p, &warm, R, x, 40, pose, 0, NULL);
  }
}

/* ---------- Old battles ---------- */

static void knight(pic *p, const tod *T, num x, num base, int flip, col coat, col horse_c, col banner) {
  num lx;
  col fc;
  draw(p, T, &ART_HORSE, x, base - 13, PAL("hmek", horse_c, deep(horse_c, 0.4), horse_c, C(2a2a2a)), flip, LINE_IN, C(1a1418), 1);
  draw(p, T, &ART_RIDER, x + (flip ? 8 : 4), base - 16, PAL("aApc", C(c8ccd8), C(3a3a4a), banner, coat), flip, LINE_IN, C(1a1418), 1);
  lx = x + (flip ? 7 : 9);
  line(p, lx, base - 9, lx, base - 30, tone(T, C(6a4a2a), 1));
  fc = tone(T, banner, 1);
  for (num i = 0; i < 7; i++)
    for (num j = 0; j < 4; j++) put(p, lx + (flip ? -1 - i : 1 + i), base - 30 + j + (i > 4 && j == 3 ? -1 : 0), j == 1 && i > 1 && i < 5 ? tone(T, C(ffd84a), 1) : fc);
}

static void siege(pic *p, rng *R) {
  static const uint32_t ROOFS[3] = { 0x3a6ad0, 0xc84a3a, 0x5a4a8a };
  static const uint32_t FLAGS[3] = { 0xe8403a, 0x3a7ae8, 0xffd84a };
  static const uint32_t COATS[4] = { 0xe8403a, 0x3a6ad0, 0x2a9a5a, 0xa25ad8 };
  static const uint32_t HORSES[4] = { 0xf4f0e8, 0x8a5a3a, 0x3a2a22, 0xc8a070 };
  static const col PUFFS[3] = { { 0xe8, 0xe8, 0xec }, { 0xb8, 0xb8, 0xc4 }, { 0x8a, 0x8a, 0x98 } };
  tod T = TIME_FROM(R, DAY, GOLDEN, SUNSET);
  num hz = ri(R, 30, 34);
  num height, cw, cx, castle_h, ax, tx, tb, target_x, sx, sy, steps, t, flock;
  int left, coat_count = 0;
  ridge mid, near;
  col roof, flag, coats[4], coat, wood;
  sky_with(p, &T, R, hz, 2, 4, NULL);
  height = ri(R, 10, 16);
  mountains(p, &T, R, hz, height, ROCKY, 0.45, 4, 30);
  left = rc(R, 0.5);
  mid = hills(p, &T, R, hz + 6, 4, GRASS_FAR, 60, 0.15);
  /* the castle on its hill */
  cw = ri(R, 56, 70);
  cx = left ? ri(R, 4, 16) : p->w - cw - ri(R, 4, 16);
  roof = HEX(ROOFS[rpick(R, 3)]);
  flag = HEX(FLAGS[rpick(R, 3)]);
  castle_h = ri(R, 24, 30);
  castle(p, &T, cx, jround(ridge_at(&mid, cx + cw / 2)) + 6, cw, castle_h, roof, flag);
  near = hills(p, &T, R, p->h - 8, 2, GRASS, 70, 0);
  /* the army marching on it */
  for (int i = 0; i < 4; i++)
    if (!col_same(HEX(COATS[i]), flag)) coats[coat_count++] = HEX(COATS[i]);
  coat = coats[rpick(R, coat_count)];
  ax = left ? cx + cw + ri(R, 20, 34) : ri(R, 10, 30);
  for (num i = 0; i < ri(R, 2, 3); i++) {
    num kx = ax + i * 24;
    col horse = HEX(HORSES[rpick(R, 4)]);
    knight(p, &T, kx, jround(ridge_at(&near, kx + 8)) + 4, left, coat, horse, coat);
  }
  for (num i = 0; i < ri(R, 4, 6); i++) {
    num x = ax + ri(R, -6, 90);
    num base = jround(ridge_at(&near, x)) + ri(R, 5, 8);
    pal own = person_colours(R, &T, NULL, NULL, &coat, NULL);
    pal q = { 0, "hseclfaAC", { { 0, 0, 0 } } };
    col outline = TONE(1a1418);
    for (int k = 0; k < 6; k++) q.c[k] = own.c[k];
    q.c[6] = TONE(c8ccd8);
    q.c[7] = TONE(5a5a6a);
    q.c[8] = TONE(ffd84a);
    sprite(p, x, base - 12, &ART_SOLDIER, &q, left, &outline);
    line(p, x + (left ? 0 : 6), base - 2, x + (left ? 0 : 6), base - 20, TONE(6a4a2a));
    put(p, x + (left ? 0 : 6), base - 21, TONE(e8ecf4));
  }
  /* a catapult and its stone */
  tx = left ? mn(p->w - 30, ax + ri(R, 70, 100)) : mx(10, ax + ri(R, 80, 110));
  tb = jround(ridge_at(&near, tx)) + 4;
  wood = TONE(8a5a32);
  rect(p, tx, tb - 3, 16, 2, wood);
  disc(p, tx + 3, tb - 1, 2, TONE(5a3a22));
  disc(p, tx + 13, tb - 1, 2, TONE(5a3a22));
  line(p, tx + 4, tb - 3, tx + 8, tb - 11, wood);
  line(p, tx + 12, tb - 3, tx + 8, tb - 11, wood);
  line(p, tx + 8, tb - 9, left ? tx + 1 : tx + 15, tb - 20, TONE(a8743a));
  target_x = cx + cw / 2;
  sx = left ? tx + 1 : tx + 15;
  sy = tb - 20;
  steps = 40;
  for (num i = 0; i < steps; i += 3) {
    num at = i / steps;
    num x = sx + (target_x - sx) * at * 0.7;
    num y = sy - fd_sin(at * PI) * 14 + at * 6;
    tint(p, x, y, TONE(ffffff), 0.5);
  }
  t = 0.7;
  disc(p, sx + (target_x - sx) * t * 0.7, sy - fd_sin(t * PI) * 14 + t * 6, 1.6, TONE(6a6a72));
  if (rc(R, 0.7)) {
    num x = cx + ri(R, 10, cw - 20);
    num y = jround(ridge_at(&mid, cx)) - ri(R, 2, 10);
    num w = ri(R, 10, 16);
    smoke(p, &T, x, y, w, R, PUFFS);
  }
  flock = ri(R, 1, 4);
  birds(p, &T, R, flock, 0, p->w, 3, 14);
}

static void sea_battle(pic *p, rng *R) {
  static const uint32_t FIRST[2][2] = { { 0xe8403a, 0xffd84a }, { 0x3a6ad0, 0xffffff } };
  static const uint32_t SECOND[3][2] = { { 0x2a9a5a, 0xffffff }, { 0xa25ad8, 0xffd84a }, { 0x1a1a2a, 0xffffff } };
  tod T = TIME_FROM(R, GOLDEN, SUNSET, DAY);
  num hz = ri(R, 34, 38);
  num sx = sky_with(p, &T, R, hz, 3, 5, NULL);
  num s1, s2, xa, xb, ya, yb, flock;
  const uint32_t *c1, *c2;
  water(p, &T, R, hz, sx, 3, T.water, 5);
  waves(p, &T, R, hz + 1, p->h, 0.4);
  s1 = rr(R, 0.85, 1.05);
  s2 = rr(R, 0.6, 0.8);
  xa = ri(R, 18, 50);
  xb = p->w - ri(R, 18, 50);
  ya = ri(R, 50, 54);
  yb = ri(R, 43, 47);
  c1 = FIRST[rpick(R, 2)];
  c2 = SECOND[rpick(R, 3)];
  galleon(p, &T, xb, yb, s2, 1, HEX(c2[0]), HEX(c2[1]));
  galleon(p, &T, xa, ya, s1, 0, HEX(c1[0]), HEX(c1[1]));
  for (num i = 0; i < ri(R, 2, 3); i++) cannon_fire(p, &T, R, xa + 26 * s1 + i * 6, ya - 5, 1);
  if (rc(R, 0.8)) cannon_fire(p, &T, R, xb - 20 * s2, yb - 4, -1);
  for (num i = 0; i < ri(R, 2, 4); i++) {
    num x = ri(R, xa + 50, xb - 40);
    num y = ri(R, hz + 6, p->h - 4);
    num w = ri(R, 4, 7);
    num h = ri(R, 6, 12);
    splash(p, &T, R, x, y, w, h);
  }
  for (num x = 0; x < p->w; x++)
    if (rc(R, 0.5)) tint(p, x, ya + 2, WHITE, 0.3);
  flock = ri(R, 1, 3);
  birds(p, &T, R, flock, 0, p->w, 3, 14);
}

/* ---------- Machines ---------- */

static void city(pic *p, rng *R) {
  static const uint32_t NEON[5] = { 0xff4ab4, 0x4ad8ff, 0xffd84a, 0x8a5aff, 0x5aff9a };
  static const uint32_t BODIES[4] = { 0x3a4a7a, 0x4a3a6a, 0x2a4a6a, 0x3a3a5a };
  static const uint32_t GLASS[3] = { 0xffd26a, 0x8ae8ff, 0xffb0e0 };
  tod T = TIME_FROM(R, NIGHT, DUSK);
  num ry, tx;
  sky_with(p, &T, R, 50, 0, 1, NULL);
  /* far skyline */
  for (num x = 0; x < p->w;) {
    num w = ri(R, 6, 14);
    num h = ri(R, 12, 30);
    rect(p, x, 50 - h, w, h, far_of(&T, C(5a6a9a), 0.35));
    for (num y = 50 - h + 2; y < 50; y += 3)
      for (num k = 1; k < w - 1; k += 2)
        if (rc(R, 0.25)) put(p, x + k, y, mix(far_of(&T, C(ffd26a), 0.2), RGB(255, 220, 120), 0.5));
    x += w + ri(R, 0, 2);
  }
  /* near towers */
  for (num x = ri(R, -8, 0); x < p->w;) {
    num w = ri(R, 12, 22);
    num h = ri(R, 24, 50);
    num base = 60;
    col body = tone(&T, HEX(BODIES[rpick(R, 4)]), 0.4);
    col glass;
    rect(p, x, base - h, w, h, body);
    rect(p, x + w - 3, base - h, 3, h, deep(body, 0.3));
    rect(p, x, base - h, w, 1, lighter(body, 0.25));
    glass = HEX(GLASS[rpick(R, 3)]);
    for (num y = base - h + 3; y < base - 2; y += 3)
      for (num k = 2; k < w - 3; k += 3)
        if (rc(R, 0.55)) rect(p, x + k, y, 2, 1, glass);
    if (rc(R, 0.6)) {
      rect(p, x + w / 2, base - h - 6, 1, 6, deep(body, 0.2));
      glow(p, x + w / 2, base - h - 6, 3, C(ff4a4a), 0.8);
      put(p, x + w / 2, base - h - 6, C(ff8a8a));
    }
    if (rc(R, 0.5)) {
      col c = HEX(NEON[rpick(R, 5)]);
      num ny = base - h + ri(R, 4, mx(5, h - 10));
      glow(p, x + w / 2, ny + 1, 8, c, 0.5);
      rect(p, x + 2, ny, w - 4, 3, c);
      rect(p, x + 3, ny + 1, w - 6, 1, lighter(c, 0.6));
    }
    x += w + ri(R, 0, 3);
  }
  /* the monorail across */
  ry = ri(R, 30, 38);
  rect(p, 0, ry, p->w, 2, C(4a5a7a));
  for (num x = ri(R, 0, 20); x < p->w; x += 40) rect(p, x, ry + 2, 3, 60 - ry, C(2a3450));
  tx = ri(R, 0, p->w - 60);
  rect(p, tx, ry - 6, 54, 6, C(e8ecf4));
  rect(p, tx, ry - 6, 54, 1, WHITE);
  rect(p, tx + 50, ry - 5, 4, 4, C(c8ccd8));
  for (num k = 3; k < 48; k += 5) rect(p, tx + k, ry - 4, 3, 2, C(8ae8ff));
  rect(p, tx, ry - 2, 54, 1, HEX(NEON[rpick(R, 5)]));
  /* flying cars and their trails */
  for (num i = 0; i < ri(R, 3, 6); i++) {
    num cx = ri(R, 10, p->w - 10);
    num cy = ri(R, 6, 28);
    num dir = rc(R, 0.5) ? 1 : -1;
    col c = HEX(NEON[rpick(R, 5)]);
    for (num k = 1; k < 24; k++) tint(p, cx - dir * k, cy + 1, c, 0.6 * (1 - k / 24));
    rect(p, cx - 3, cy, 7, 2, C(c8ccd8));
    rect(p, cx - 1, cy - 1, 3, 1, C(8ae8ff));
    put(p, cx + dir * 3, cy + 1, WHITE);
    glow(p, cx + dir * 4, cy + 1, 3, WHITE, 0.6);
  }
}

static void launch(pic *p, rng *R) {
  static const art *const POSES[3] = { &ART_BACK, &ART_CHEER, &ART_BACK };
  tod T = TIME_FROM(R, MORNING, DAY, GOLDEN, DUSK);
  num hz = ri(R, 38, 42);
  noise1 n;
  num rx, lift, tx, h, crowd_x, flock;
  col red;
  sky_with(p, &T, R, hz, 1, 3, NULL);
  still_water(p, &T, R, hz);
  n = noise(p, R, p->w, 60);
  LAND(p, x, y, d, hz + 4 + nz(&n, x) * 1.5, p->h)
    put(p, x, y, d < 1 ? TONE(c8d890) : TONE(9ab870));
  rx = ri(R, 70, p->w - 70);
  lift = ri(R, 0, 16);
  /* the tower */
  tx = rx + 9;
  red = TONE(d8503a);
  for (num y = 8; y < hz + 6; y++) {
    put(p, tx, y, red);
    put(p, tx + 5, y, red);
    if (mod(y, 4) == 0) line(p, tx, y, tx + 5, y + 4, red);
  }
  rect(p, tx - 3, 16, 3, 1, red);
  rect(p, tx - 3, 24, 3, 1, red);
  rect(p, tx - 1, 6, 8, 2, red);
  h = ri(R, 28, 34);
  rocket(p, &T, R, rx, hz + 6, h, lift);
  /* the smoke rolling out */
  for (num i = 0; i < 8; i++) {
    num side = mod(i, 2) != 0 ? 1 : -1;
    num dx = side * (4 + i * 5);
    num w = ri(R, 12, 20);
    smoke(p, &T, rx + dx - 8, hz + 7 - jround(i * 0.4), w, R, SMOKE);
  }
  if (lift > 6)
    for (num i = 0; i < 4; i++) {
      num dx = ri(R, -3, 3);
      smoke(p, &T, rx - 6 + dx, hz + 4 - i * 4, 10, R, SMOKE);
    }
  /* people watching on the beach */
  LAND(p, x, y, d, p->h - 5 + nz(&n, x * 3) * 1.5, p->h)
    put(p, x, y, d < 1 ? TONE(fff0c0) : TONE(f0d898));
  crowd_x = rx > p->w / 2 ? ri(R, 6, 60) : ri(R, p->w - 100, p->w - 60);
  for (num i = 0; i < ri(R, 4, 7); i++) {
    num x = crowd_x + i * 8 + ri(R, -1, 1);
    const art *pose = POSES[rpick(R, 3)];
    person(p, &T, R, x, p->h - 3, pose, 0, NULL);
  }
  flock = ri(R, 2, 4);
  birds(p, &T, R, flock, 0, p->w, 4, 20);
}

static void viaduct(pic *p, rng *R) {
  static const uint32_t CARS[3] = { 0x3a7a5a, 0x3a5a9a, 0x8a3a3a };
  tod T = TIME_FROM(R, MORNING, DAY, GOLDEN);
  num height, deck, span, off, cars, len, tx, stack_x, stack_y, flock;
  col stone[3], car;
  sky_with(p, &T, R, 34, 2, 3, NULL);
  height = ri(R, 16, 22);
  mountains(p, &T, R, 34, height, ROCKY, 0.45, 6, 28);
  hills(p, &T, R, 40, 6, GRASS_FAR, 50, 0.2);
  blob_row(p, &T, R, 46, 3, 6, LEAF, 0.1, 1);
  still_water(p, &T, R, 52);
  /* the stone bridge */
  deck = ri(R, 28, 32);
  stone[0] = TONE(e2cfae);
  stone[1] = TONE(b89a74);
  stone[2] = TONE(8a6e52);
  span = ri(R, 20, 26);
  off = ri(R, 0, span);
  for (num x = 0; x < p->w; x++) {
    num u = mod(mod(x + off, span) + span, span);
    int in_arch = fabs(u - span / 2) < span / 2 - 2.5;
    num arch_y = in_arch ? deck + 5 + jround((1 - sqrt(mx(0, 1 - sq((u - span / 2) / (span / 2 - 2.5))))) * 6) : 99;
    for (num y = deck; y < 56; y++) {
      col c;
      if (in_arch && y >= arch_y) continue;
      c = mod(y - deck, 4) == 3 || mod(x + floor((y - deck) / 4) * 3, 7) == 0 ? stone[1] : stone[0];
      if (!in_arch || y < arch_y - 1) c = u > span - 4 ? stone[1] : c;
      if (y == deck) c = stone[2];
      put(p, x, y, c);
    }
  }
  rect(p, 0, deck - 1, p->w, 1, stone[2]);
  /* the train and its steam */
  cars = ri(R, 2, 4);
  len = cars * 17 + 18;
  tx = ri(R, 0, p->w - len);
  car = HEX(CARS[rpick(R, 3)]);
  train(p, &T, tx, deck - 1, cars, car, &stack_x, &stack_y);
  for (num i = 0; i < 7; i++) smoke(p, &T, stack_x - 4 - i * 9, stack_y - 1 - jround(fd_sin(i * 0.8) * 2) - mn(i, 3), 8 + i * 2, R, SMOKE);
  flock = ri(R, 1, 3);
  birds(p, &T, R, flock, 0, p->w, 3, 14);
}

static void windfarm(pic *p, rng *R) {
  tod T = TIME_FROM(R, MORNING, DAY, GOLDEN);
  tod far_off;
  num hz = ri(R, 30, 34);
  ridge far, mid;
  num sx, hx, flock;
  sky_with(p, &T, R, hz, 2, 4, NULL);
  far = hills(p, &T, R, hz + 2, 6, GRASS_FAR, 70, 0.4);
  far_off = tone_far(&T, 0.3);
  for (num i = 0; i < ri(R, 3, 5); i++) {
    num x = ri(R, 10, p->w - 10);
    num h = ri(R, 12, 16);
    num angle = rnd(R) * PI * 2;
    turbine(p, &far_off, x, jround(ridge_at(&far, x)) + 1, h, angle);
  }
  mid = hills(p, &T, R, hz + 14, 7, GRASS, 60, 0);
  for (num i = 0; i < ri(R, 2, 4); i++) {
    num x = ri(R, 20, p->w - 20);
    num h = ri(R, 24, 30);
    num angle = rnd(R) * PI * 2;
    turbine(p, &T, x, jround(ridge_at(&mid, x)) + 1, h, angle);
  }
  /* solar panels in rows */
  sx = ri(R, 10, p->w - 90);
  for (num r = 0; r < 2; r++)
    for (num k = 0; k < 6; k++) {
      num x = sx + k * 13 + r * 4;
      num y = 50 + r * 5;
      for (num i = 0; i < 4; i++) rect(p, x + i, y - i, 10, 1, i == 3 ? TONE(8ab4ff) : mod(k + i, 2) != 0 ? TONE(2a4ab8) : TONE(3a5ad0));
      rect(p, x + 4, y + 1, 1, 2, TONE(6a6a7a));
    }
  hx = sx > p->w / 2 ? ri(R, 14, 60) : ri(R, p->w - 70, p->w - 30);
  house(p, &T, R, hx, jround(ridge_at(&mid, hx)) + 8, 14, 8, C(f2e2c4), C(3a6a9a), 0, LIT_BY_DARK);
  for (num i = 0; i < ri(R, 2, 4); i++) {
    num x = hx + ri(R, -30, 40);
    int flip = rc(R, 0.5);
    draw(p, &T, &ART_SHEEP, x, p->h - 8, PAL("wfek", C(ffffff), C(2a2a2a), C(ffffff), C(2a2a2a)), flip, LINE_IN, C(6a6a7a), 1);
  }
  flock = ri(R, 1, 3);
  birds(p, &T, R, flock, 0, p->w, 4, hz - 10);
}

static void dishes(pic *p, rng *R) {
  tod T = TIME_FROM(R, NIGHT, DUSK);
  tod dim;
  noise1 n;
  num tilt, count, start, bx;
  sky(p, &T, 60, R);
  milky_way(p, R, 44);
  if (rc(R, 0.6)) shooting_star(p, R, 16);
  n = noise(p, R, p->w, 60);
  LAND(p, x, y, d, 46 + nz(&n, x) * 1.5, p->h)
    put(p, x, y, tone(&T, d < 1 ? C(c8a878) : dither(x, y) < 0.3 ? C(8a6a4a) : C(a88a5a), 0.7));
  tilt = rr(R, -0.7, 0.7);
  count = ri(R, 3, 5);
  start = ri(R, 10, 40);
  dim = tone_times(&T, 0.55);
  for (num i = 0; i < count; i++) {
    num s = 1 - i * 0.16;
    num x = start + i * ri(R, 40, 50);
    if (x > p->w + 10) break;
    dish(p, &dim, x, jround(50 + s * 6), jround(9 * s), tilt);
  }
  bx = ri(R, 10, p->w - 30);
  rect(p, bx, 50, 14, 6, TONEK(e8e4dc, 0.6));
  rect(p, bx + 2, 52, 3, 2, C(ffd26a));
  rect(p, bx + 8, 52, 3, 2, C(ffd26a));
  glow(p, bx + 7, 53, 9, C(ffcf70), 0.3);
}

/* ---------- index.mjs: the scenes, sea and land first, then the sky, people, battles and machines ---------- */

typedef void (*scene)(pic *p, rng *R);

static const scene SCENES[DP_LABEL_KINDS] = {
  seaside, whales,  underwater, arctic,  meadow, campfire, deer_wood, farm,   lake,       savanna, desert, jungle,  pond,     migration, observatory,
  space,   aurora,  sunrise,    plaza,   concert, winter,  rain,      harbor, siege,      sea_battle, city, launch, viaduct,  windfarm,  dishes,
};

/* a picture `width` x 60 over `rgba`, cleared, with nothing borrowed yet */
static pic *pic_new(uint8_t *rgba, int width) {
  pic *p = (pic *)malloc(sizeof(pic));
  if (!p) return NULL;
  p->iw = width;
  p->ih = H;
  p->w = width;
  p->h = H;
  p->d = rgba;
  p->blocks = NULL;
  memset(rgba, 0, (size_t)width * H * 4);
  return p;
}

int dp_label_scene(uint8_t *rgba, int width, int kind, uint32_t seed) {
  pic *p;
  rng R;
  if (!rgba || width <= 0) return 0;
  p = pic_new(rgba, width);
  if (!p) return 0;
  /* a scene with no memory left to borrow comes back here */
  if (setjmp(p->no_memory)) {
    give_back(p);
    free(p);
    return 0;
  }
  R.a = seed;
  SCENES[((kind % DP_LABEL_KINDS) + DP_LABEL_KINDS) % DP_LABEL_KINDS](p, &R);
  give_back(p);
  free(p);
  return 1;
}

/* ---------- invite.mjs: the site's own invitation, a little window over a sky of its own ---------- */

/* capitals five pixels wide and seven tall, drawn twice their size */
typedef struct glyph {
  char ch;
  const char *rows[7];
} glyph;

static const glyph FONT[] = {
  { 'A', { ".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#" } },
  { 'B', { "####.", "#...#", "#...#", "####.", "#...#", "#...#", "####." } },
  { 'D', { "####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####." } },
  { 'E', { "#####", "#....", "#....", "####.", "#....", "#....", "#####" } },
  { 'H', { "#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#" } },
  { 'N', { "#...#", "##..#", "#.#.#", "#.#.#", "#..##", "#...#", "#...#" } },
  { 'O', { ".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###." } },
  { 'R', { "####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#" } },
  { 'T', { "#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.." } },
  { 'U', { "#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###." } },
  { 'Y', { "#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.." } },
};
#define SCALE 2
#define GAP 2
#define SPACE 6

static const char *const INVITES[DP_LABEL_INVITES] = { "YOUR ART HERE", "YOUR BRAND HERE" };

/* a painter's palette for art, a gold star for a brand */
static const art ICON_ART = { 11,
                              { "....wwwwww....", "..wwwwwwwwww..", ".wwrrwwwwbbww.", "wwwrrwwwwbbwww", "wwwwwwwwwwwww.", "wwyywwww......",
                                "wwyywww.......", "wwwwwww...ww..", ".wwwwwwwggww..", "..wwwwwwggw...", "....wwwwww...." } };
static const art ICON_BRAND = { 10,
                                { ".....y.....", "....yyy....", "....yyy....", "yyyyyyyyyyy", ".yyyyyyyyy.", "..yyyyyyy..", "..yyyyyyy..",
                                  ".yyyy.yyyy.", ".yyy...yyy.", "yy.......yy" } };

#define NAVY C(16306e)
#define SHADE C(a8c6ee)
#define EDGE C(2f63c4)

static num text_width(const char *words) {
  num w = 0;
  for (const char *ch = words; *ch; ch++) w += (*ch == ' ' ? SPACE : 5 * SCALE) + GAP;
  return w - GAP;
}

static void write_words(pic *p, num x, num y, const char *words, col colour) {
  for (const char *ch = words; *ch; ch++) {
    const glyph *g = NULL;
    if (*ch == ' ') {
      x += SPACE + GAP;
      continue;
    }
    for (int i = 0; i < COUNT(FONT); i++)
      if (FONT[i].ch == *ch) g = &FONT[i];
    if (!g) continue;
    for (int gy = 0; gy < 7; gy++)
      for (int gx = 0; gx < 5; gx++)
        if (g->rows[gy][gx] == '#') rect(p, x + gx * SCALE, y + gy * SCALE, SCALE, SCALE, colour);
    x += 5 * SCALE + GAP;
  }
}

/* a four-pointed glint, the way handhelds draw a sparkle */
static void glint(pic *p, num x, num y, col c, int big) {
  put(p, x, y, c);
  for (num d = 1; d <= (big ? 2 : 1); d++) {
    num k = d == 1 ? 0.8 : 0.45;
    tint(p, x - d, y, c, k);
    tint(p, x + d, y, c, k);
    tint(p, x, y - d, c, k);
    tint(p, x, y + d, c, k);
  }
}

static void invite(pic *p, rng *R, int which) {
  static const col FAR_HILLS[3] = { { 0xa8, 0xdc, 0x78 }, { 0x7c, 0xc3, 0x5c }, { 0x5a, 0xa4, 0x4c } };
  static const col NEAR_HILLS[3] = { { 0x94, 0xd4, 0x52 }, { 0x62, 0xbc, 0x48 }, { 0x3c, 0x8c, 0x3e } };
  const char *words = INVITES[which];
  const art *icon = which ? &ICON_BRAND : &ICON_ART;
  const pal *icon_pal = which ? PAL("y", C(ffcc33)) : PAL("wrbyg", C(f2c98a), C(ff4f6e), C(3a86ff), C(ffd23a), C(3cc46a));
  tod T = TIME_FROM(R, MORNING, DAY, DAY, GOLDEN);
  num clouds, iw, inner, w, h, x, y, ix, iy, tx, ty, glints;
  col shadow, outline = C(6b4a2a);

  /* the world behind the window */
  sky(p, &T, 46, R);
  clouds = ri(R, 2, 4);
  for (num i = 0; i < clouds; i++) {
    num cx = ri(R, -10, 220);
    num cy = ri(R, 12, 30);
    num cw = ri(R, 16, 34);
    cloud(p, &T, cx, cy, cw, R, T.cloud);
  }
  hills(p, &T, R, 50, 5, FAR_HILLS, 50, 0.55);
  hills(p, &T, R, 56, 3, NEAR_HILLS, 34, 0);

  /* the window: a shadow, a frame with its corners cut, a light face and a dashed line inside it */
  iw = art_width(icon);
  inner = iw + 6 + text_width(words);
  w = inner + 20;
  h = 30;
  x = jround((240 - w) / 2);
  y = 14;
#define CUT(xx, yy) (((xx) == x || (xx) == x + w - 1) && ((yy) == y || (yy) == y + h - 1))
  shadow = mix(T.sky[0], C(0a1738), 0.5);
  for (num yy = y + 2; yy < y + h + 2; yy++)
    for (num xx = x + 2; xx < x + w + 2; xx++)
      if (!CUT(xx - 2, yy - 2)) tint(p, xx, yy, shadow, 0.35);
  for (num yy = y; yy < y + h; yy++)
    for (num xx = x; xx < x + w; xx++) {
      int rim;
      num light;
      if (CUT(xx, yy)) continue;
      rim = xx == x || xx == x + w - 1 || yy == y || yy == y + h - 1;
      light = (yy - y) / h;
      put(p, xx, yy, rim ? EDGE : light > 0.55 + dither(xx, yy) * 0.3 ? C(eef4fd) : C(fdfcf6));
    }
#undef CUT
  for (num xx = x + 1; xx < x + w - 1; xx++) put(p, xx, y + 1, WHITE);
  for (num xx = x + 3; xx < x + w - 3; xx++)
    if ((to_int(xx - x) >> 1) % 2 == 0) {
      put(p, xx, y + 3, SHADE);
      put(p, xx, y + h - 4, SHADE);
    }
  for (num yy = y + 3; yy < y + h - 3; yy++)
    if ((to_int(yy - y) >> 1) % 2 == 0) {
      put(p, x + 3, yy, SHADE);
      put(p, x + w - 4, yy, SHADE);
    }

  /* the icon and the words, with a soft shadow under each letter */
  ix = x + 10;
  iy = y + jround((h - icon->h) / 2);
  sprite(p, ix, iy, icon, icon_pal, 0, &outline);
  tx = ix + iw + 6;
  ty = y + 8;
  write_words(p, tx + 1, ty + 1, words, SHADE);
  write_words(p, tx, ty, words, NAVY);

  /* a few glints around the window */
  glints = ri(R, 3, 5);
  for (num i = 0; i < glints; i++) {
    int left = rc(R, 0.5);
    num gx = left ? ri(R, 3, mx(4, x - 5)) : ri(R, mn(236, x + w + 4), 236);
    num gy = ri(R, 5, 40);
    int big = rc(R, 0.4);
    glint(p, gx, gy, WHITE, big);
  }
}

int dp_label_invite(uint8_t *rgba, int words, uint32_t seed) {
  pic *p;
  rng R;
  if (!rgba || words < 0 || words >= DP_LABEL_INVITES) return 0;
  p = pic_new(rgba, DP_LABEL_PLACE);
  if (!p) return 0;
  if (setjmp(p->no_memory)) {
    give_back(p);
    free(p);
    return 0;
  }
  R.a = seed;
  invite(p, &R, words);
  give_back(p);
  free(p);
  return 1;
}

/* ---------- steady.mjs: keeps the rows from flickering as they glide ---------- */

/* how strong a pixel's contrast with both its neighbours may be before it softens, in steps of brightness out of 255 */
#define LIMIT 30
/* how fast it softens past that, and how far at most */
#define RATE 0.005
#define MOST 0.2
/* a long upright edge: the contrast it keeps over this many pixels above and below softens sooner, and further */
#define REACH 3
#define LONG_LIMIT 8
#define LONG_RATE 0.01
#define LONG_MOST 0.25
/* dots soften sooner too, but keep some of their pattern */
#define DOTS_LIMIT 8
#define DOTS_RATE 0.01
#define DOTS_MOST 0.15
/* where two places meet, the edge always softens this far */
#define SEAM 0.25

static uint8_t clamped(num v) {
  return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
}

int dp_label_steady(uint8_t *out, const uint8_t *in, int width, int height, const int *seams, int seam_count) {
  size_t size;
  float *light, *side;
  uint8_t *meet;
  if (!out || !in || width <= 0 || height <= 0) return 0;
  size = (size_t)width * (size_t)height;
  /* brightness as it shows over a light page, so a clear part of a label counts as the page behind it */
  light = (float *)malloc(size * sizeof(float));
  side = (float *)malloc(size * sizeof(float));
  meet = (uint8_t *)calloc((size_t)width, 1);
  if (!light || !side || !meet) {
    free(light);
    free(side);
    free(meet);
    return 0;
  }
  for (size_t i = 0; i < size; i++) {
    num a = in[i * 4 + 3] / 255.0;
    light[i] = (float)(a * (0.2126 * in[i * 4] + 0.7152 * in[i * 4 + 1] + 0.0722 * in[i * 4 + 2]) + (1 - a) * 255);
  }
  /* the rows only move sideways, so only contrast with the pixels either side flickers */
  for (int y = 0; y < height; y++)
    for (int x = 0; x < width; x++) {
      size_t i = (size_t)y * width + x;
      num l = light[(size_t)y * width + ((x + width - 1) % width)];
      num m = light[i];
      num r = light[(size_t)y * width + ((x + 1) % width)];
      side[i] = (float)((l - 2 * m + r) / 4);
    }
  for (int k = 0; k < seam_count; k++) {
    int x = ((seams[k] % width) + width) % width;
    meet[x] = 1;
    meet[(x + width - 1) % width] = 1;
  }
  memcpy(out, in, size * 4);
  for (int y = 0; y < height; y++)
    for (int x = 0; x < width; x++) {
      size_t i = (size_t)y * width + x;
      num here = side[i];
      num sharp = fabs(here);
      num a = sharp > LIMIT ? mn(MOST, (sharp - LIMIT) * RATE) : 0;
      num sign = here > 0 ? 1 : here < 0 ? -1 : 0;
      /* how much of the same contrast runs up and down from here */
      num run = 0;
      size_t l, r;
      num sl, sr, wl, wi, wr, cover;
      for (int dy = -REACH; dy <= REACH; dy++) {
        int yy = y + dy;
        if (yy < 0) yy = 0;
        if (yy > height - 1) yy = height - 1;
        run += mx(0, (num)side[(size_t)yy * width + x] * sign);
      }
      run /= 2 * REACH + 1;
      if (run > LONG_LIMIT) a = mx(a, mn(LONG_MOST, (run - LONG_LIMIT) * LONG_RATE));
      l = (size_t)y * width + ((x + width - 1) % width);
      r = (size_t)y * width + ((x + 1) % width);
      sl = side[l];
      sr = side[r];
      /* dots, where this pixel stands out one way and both its neighbours the other: a moving row smooths them
         flat and back, so the band pulses */
      if (sl * here < 0 && sr * here < 0) {
        num dots = mn(mn(sharp, fabs(sl)), fabs(sr));
        if (dots > DOTS_LIMIT) a = mx(a, mn(DOTS_MOST, (dots - DOTS_LIMIT) * DOTS_RATE));
      }
      if (meet[x]) a = mx(a, SEAM);
      if (a == 0) continue;
      /* blended by how much of each pixel there is, so a clear pixel never darkens its neighbour */
      wl = a * in[l * 4 + 3];
      wi = (1 - 2 * a) * in[i * 4 + 3];
      wr = a * in[r * 4 + 3];
      cover = wl + wi + wr;
      out[i * 4 + 3] = clamped(jround(cover));
      if (cover != 0)
        for (int k = 0; k < 3; k++) out[i * 4 + k] = clamped(jround((wl * in[l * 4 + k] + wi * in[i * 4 + k] + wr * in[r * 4 + k]) / cover));
    }
  free(light);
  free(side);
  free(meet);
  return 1;
}

/* ---------- label-rows.mjs: how the label rows are laid out ---------- */

#define PLACE DP_LABEL_PLACE

uint32_t dp_label_seed_of(int row, int place) {
  return ((uint32_t)(row + 1) * 73856093u) ^ ((uint32_t)(place + 1) * 19349663u);
}

int dp_label_kind_of(int row, int place) {
  return (row * 7 + place * 3) % DP_LABEL_KINDS;
}

/*
 * placesFor: a row's places, in pixels, together exactly a place wider than the screen. Labels need places of 240,
 * so what is left over goes to one or two narrower scenes. A row given more labels than the screen holds is as long
 * as its labels. The caller frees what comes back.
 */
static int *places_for(int width, int labels, int *count) {
  int whole = (width + PLACE) / PLACE;
  int rest = width + PLACE - whole * PLACE;
  int n = whole, full = whole;
  int *places;
  if (rest >= PLACE / 2) n = whole + 1;
  else if (rest > 0) {
    n = whole + 1;
    full = whole - 1;
  }
  if (labels > full) {
    n = labels > whole + 1 ? labels : whole + 1;
    places = (int *)malloc(sizeof(int) * (size_t)n);
    if (!places) return NULL;
    for (int i = 0; i < n; i++) places[i] = PLACE;
    *count = n;
    return places;
  }
  places = (int *)malloc(sizeof(int) * (size_t)n);
  if (!places) return NULL;
  for (int i = 0; i < whole; i++) places[i] = PLACE;
  if (rest >= PLACE / 2) places[whole] = rest;
  else if (rest > 0) {
    /* too little for a scene of its own: the last place and the rest make two narrower ones */
    int split = PLACE + rest;
    places[whole - 1] = split / 2;
    places[whole] = split - split / 2;
  }
  *count = n;
  return places;
}

/* rowOrder's order: rows mostly off the screen last, the rest by how far they stand from the middle */
static int row_before(int a, int b, num height, num tall) {
  int ha = (a + 1) * tall - height > tall / 2 ? 1 : 0;
  int hb = (b + 1) * tall - height > tall / 2 ? 1 : 0;
  num fa = fabs(height - (a + 0.5) * tall - height / 2);
  num fb = fabs(height - (b + 0.5) * tall - height / 2);
  if (ha != hb) return ha < hb;
  if (fa != fb) return fa > fb;
  return a < b;
}

void dp_label_layout_free(dp_label_rows *rows) {
  if (!rows) return;
  if (rows->rows)
    for (int r = 0; r < rows->count; r++) {
      free(rows->rows[r].places);
      free(rows->rows[r].labels);
    }
  free(rows->rows);
  free(rows);
}

dp_label_rows *dp_label_layout(int width, int height, int labels, int tall) {
  dp_label_rows *out;
  int count, invites;
  int *order = NULL, *sized = NULL;
  if (width <= 0 || height <= 0 || tall <= 0 || labels < 0) return NULL;
  count = (height + tall - 1) / tall;
  out = (dp_label_rows *)calloc(1, sizeof(*out));
  if (!out) return NULL;
  out->rows = (dp_label_row *)calloc((size_t)count, sizeof(dp_label_row));
  order = (int *)malloc(sizeof(int) * (size_t)count);
  if (!out->rows || !order) goto fail;
  out->count = count;
  for (int i = 0; i < count; i++) {
    int j = i;
    for (; j > 0 && row_before(i, order[j - 1], height, tall); j--) order[j] = order[j - 1];
    order[j] = i;
  }
  /* the labels fill the rows furthest from the game first */
  for (int i = 0; i < labels; i++) out->rows[order[i % count]].label_count++;
  for (int r = 0; r < count; r++) {
    dp_label_row *row = &out->rows[r];
    int held = row->label_count;
    row->invite_place = -1;
    row->places = places_for(width, held, &row->place_count);
    if (!row->places) goto fail;
    for (int k = 0; k < row->place_count; k++) row->half += row->places[k];
    row->labels = (dp_label_held *)malloc(sizeof(dp_label_held) * (size_t)(held ? held : 1));
    if (!row->labels) goto fail;
    row->label_count = 0;
  }
  for (int i = 0; i < labels; i++) {
    dp_label_row *row = &out->rows[order[i % count]];
    row->labels[row->label_count++].index = i;
  }
  for (int r = 0; r < count; r++) {
    dp_label_row *row = &out->rows[r];
    int n = 0;
    free(sized);
    sized = (int *)malloc(sizeof(int) * (size_t)row->place_count);
    if (!sized) goto fail;
    for (int k = 0; k < row->place_count; k++)
      if (row->places[k] == PLACE) sized[n++] = k;
    /* the labels spread evenly over the places of their size */
    for (int j = 0; j < row->label_count; j++) row->labels[j].place = sized[to_int(floor(((j + 0.5) * n) / row->label_count))];
  }
  /* about one row in five holds an invitation, among the rows furthest from the game */
  invites = to_int(mx(2, jround(count / 5.0)));
  for (int i = 0; i < invites; i++) {
    /* ranks 0, 3, 4, 7, 8 and on, so the invitations stand apart, near the top and the bottom both */
    int rank = i == 0 ? 0 : 2 * i + (i % 2);
    int from = 2 + 3 * i;
    if (rank >= count) break;
    for (int step = 0; step < count; step++) {
      dp_label_row *row = &out->rows[order[(rank + step) % count]];
      int n = 0, found = -1;
      if (row->invite_place >= 0) continue;
      free(sized);
      sized = (int *)malloc(sizeof(int) * (size_t)row->place_count);
      if (!sized) goto fail;
      for (int k = 0; k < row->place_count; k++)
        if (row->places[k] == PLACE) sized[n++] = k;
      /* the first free place at or after the one it starts from, round the row */
      for (int j = 0; j < n && found < 0; j++) {
        int k = sized[(from + j) % n];
        int used = 0;
        for (int l = 0; l < row->label_count; l++)
          if (row->labels[l].place == k) used = 1;
        if (!used) found = k;
      }
      if (found < 0) continue;
      row->invite_place = found;
      row->invite_words = i % DP_LABEL_INVITES;
      break;
    }
  }
  free(sized);
  free(order);
  return out;
fail:
  free(sized);
  free(order);
  dp_label_layout_free(out);
  return NULL;
}

int dp_label_row_picture_with_labels(
  const dp_label_row *row,
  int r,
  const uint8_t *const *label_rgbas,
  int label_count,
  uint8_t *rgba
) {
  uint8_t *drawn, *place;
  int *lefts;
  int left = 0, ok = 1;
  if (!row || !rgba || row->half <= 0 || row->place_count <= 0) return 0;
  drawn = (uint8_t *)malloc((size_t)row->half * H * 4);
  place = (uint8_t *)malloc((size_t)PLACE * H * 4);
  lefts = (int *)malloc(sizeof(int) * (size_t)row->place_count);
  if (!drawn || !place || !lefts) ok = 0;
  /* every place, its community label, invitation or scene, side by side */
  for (int k = 0; ok && k < row->place_count; k++) {
    int w = row->places[k];
    const uint8_t *label_img = NULL;
    lefts[k] = left;
    if (w <= 0 || w > PLACE) {
      ok = 0;
      break;
    }
    if (label_rgbas && label_count > 0 && w == PLACE && row->labels) {
      for (int j = 0; j < row->label_count; j++) {
        if (row->labels[j].place == k) {
          int idx = row->labels[j].index;
          if (idx >= 0 && idx < label_count && label_rgbas[idx]) label_img = label_rgbas[idx];
          break;
        }
      }
    }
    if (label_img) memcpy(place, label_img, (size_t)PLACE * H * 4);
    else if (row->invite_place == k) ok = dp_label_invite(place, row->invite_words, dp_label_seed_of(r, k));
    else ok = dp_label_scene(place, w, dp_label_kind_of(r, k), dp_label_seed_of(r, k));
    for (int y = 0; ok && y < H; y++) memcpy(drawn + ((size_t)y * row->half + left) * 4, place + (size_t)y * w * 4, (size_t)w * 4);
    left += w;
  }
  /* then the whole row softened, with the lines where two places meet */
  if (ok) ok = dp_label_steady(rgba, drawn, row->half, H, lefts, row->place_count);
  free(drawn);
  free(place);
  free(lefts);
  return ok;
}

int dp_label_row_picture(const dp_label_row *row, int r, uint8_t *rgba) {
  return dp_label_row_picture_with_labels(row, r, NULL, 0, rgba);
}
