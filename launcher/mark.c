/*
 * Pure-C11 Dreamports La Plata dolphin mark rasterizer, launch transitions
 * (Pixels, Power, Dive), and subtle menu sound synthesis. Zero SDL3 headers.
 *
 * SPDX-License-Identifier: MIT
 */

#include "mark.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define RGBA(r, g, b) (0xFF000000u | ((uint32_t)(b) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(r))

static int ci_eq_str(const char *a, const char *b) {
  if (!a || !b) return 0;
  while (*a && *b) {
    if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
    a++;
    b++;
  }
  return *a == '\0' && *b == '\0';
}

dp_logo_pose dp_logo_pose_parse(const char *s, int *out_ok) {
  if (out_ok) *out_ok = 0;
  if (!s || !s[0]) return DP_LOGO_POSE_LEAP;
  if (ci_eq_str(s, "leap")) { if (out_ok) *out_ok = 1; return DP_LOGO_POSE_LEAP; }
  if (ci_eq_str(s, "jump")) { if (out_ok) *out_ok = 1; return DP_LOGO_POSE_JUMP; }
  if (ci_eq_str(s, "sleep")) { if (out_ok) *out_ok = 1; return DP_LOGO_POSE_SLEEP; }
  return DP_LOGO_POSE_LEAP;
}

const char *dp_logo_pose_id(dp_logo_pose p) {
  if (p == DP_LOGO_POSE_JUMP) return "jump";
  if (p == DP_LOGO_POSE_SLEEP) return "sleep";
  return "leap";
}

const char *dp_logo_pose_label(dp_logo_pose p) {
  if (p == DP_LOGO_POSE_JUMP) return "Jump";
  if (p == DP_LOGO_POSE_SLEEP) return "Sleep";
  return "Leap";
}

dp_logo_colour dp_logo_colour_parse(const char *s, int *out_ok) {
  if (out_ok) *out_ok = 0;
  if (!s || !s[0]) return DP_LOGO_COLOUR_DEEP;
  if (ci_eq_str(s, "deep")) { if (out_ok) *out_ok = 1; return DP_LOGO_COLOUR_DEEP; }
  if (ci_eq_str(s, "soft")) { if (out_ok) *out_ok = 1; return DP_LOGO_COLOUR_SOFT; }
  if (ci_eq_str(s, "lagoon")) { if (out_ok) *out_ok = 1; return DP_LOGO_COLOUR_LAGOON; }
  return DP_LOGO_COLOUR_DEEP;
}

const char *dp_logo_colour_id(dp_logo_colour c) {
  if (c == DP_LOGO_COLOUR_SOFT) return "soft";
  if (c == DP_LOGO_COLOUR_LAGOON) return "lagoon";
  return "deep";
}

const char *dp_logo_colour_label(dp_logo_colour c) {
  if (c == DP_LOGO_COLOUR_SOFT) return "Soft";
  if (c == DP_LOGO_COLOUR_LAGOON) return "Lagoon";
  return "Deep";
}

dp_transition_kind dp_transition_parse(const char *s, int *out_ok) {
  if (out_ok) *out_ok = 0;
  if (!s || !s[0]) return DP_TRANSITION_PIXELS;
  if (ci_eq_str(s, "pixels")) { if (out_ok) *out_ok = 1; return DP_TRANSITION_PIXELS; }
  if (ci_eq_str(s, "power")) { if (out_ok) *out_ok = 1; return DP_TRANSITION_POWER; }
  if (ci_eq_str(s, "dive")) { if (out_ok) *out_ok = 1; return DP_TRANSITION_DIVE; }
  return DP_TRANSITION_PIXELS;
}

const char *dp_transition_id(dp_transition_kind t) {
  if (t == DP_TRANSITION_POWER) return "power";
  if (t == DP_TRANSITION_DIVE) return "dive";
  return "pixels";
}

const char *dp_transition_label(dp_transition_kind t) {
  if (t == DP_TRANSITION_POWER) return "Power";
  if (t == DP_TRANSITION_DIVE) return "Dive";
  return "Pixels";
}

dp_motion_pref dp_motion_parse(const char *s, int *out_ok) {
  if (out_ok) *out_ok = 0;
  if (!s || !s[0]) return DP_MOTION_FULL;
  if (ci_eq_str(s, "full")) { if (out_ok) *out_ok = 1; return DP_MOTION_FULL; }
  if (ci_eq_str(s, "calm")) { if (out_ok) *out_ok = 1; return DP_MOTION_CALM; }
  return DP_MOTION_FULL;
}

const char *dp_motion_id(dp_motion_pref m) {
  return m == DP_MOTION_CALM ? "calm" : "full";
}

const char *dp_motion_label(dp_motion_pref m) {
  return m == DP_MOTION_CALM ? "Calm" : "Full";
}

/* --- Mark Palette Tokens (Exact Match to src/styles/global.css) ----------------------------- */

typedef struct mark_palette {
  uint32_t b1, b2, b3;
  uint32_t w1, w2;
  uint32_t line, eye;
  uint32_t s1, s2, s3;
} mark_palette;

static void get_mark_palette(dp_logo_colour colour, dp_theme_mode mode, mark_palette *out) {
  if (colour == DP_LOGO_COLOUR_SOFT) {
    *out = (mark_palette){
      RGBA(0x9F, 0xE6, 0xF2), RGBA(0x5A, 0xA5, 0xEC), RGBA(0x42, 0x63, 0xCF),
      RGBA(0xFF, 0xFF, 0xFF), RGBA(0xC4, 0xE0, 0xF7),
      RGBA(0x3C, 0x55, 0xC4), RGBA(0x1F, 0x2C, 0x80),
      RGBA(0xFF, 0xF1, 0xB8), RGBA(0xFF, 0xD2, 0x4D), RGBA(0xF2, 0xAE, 0x2E)
    };
  } else if (colour == DP_LOGO_COLOUR_LAGOON) {
    *out = (mark_palette){
      RGBA(0xA8, 0xF5, 0xE4), RGBA(0x22, 0xBF, 0xD0), RGBA(0x1A, 0x5F, 0xC0),
      RGBA(0xFF, 0xFF, 0xFF), RGBA(0xC9, 0xF3, 0xEE),
      RGBA(0x0E, 0x6F, 0x92), RGBA(0x0B, 0x3A, 0x5C),
      RGBA(0xFF, 0xF1, 0xB8), RGBA(0xFF, 0xD2, 0x4D), RGBA(0xF2, 0xAE, 0x2E)
    };
  } else if (mode == DP_THEME_MODE_DARK) {
    *out = (mark_palette){
      RGBA(0xB5, 0xE2, 0xFF), RGBA(0x4F, 0x8D, 0xF0), RGBA(0x1A, 0x4F, 0xB0),
      RGBA(0xFF, 0xFF, 0xFF), RGBA(0xB9, 0xDC, 0xFF),
      RGBA(0x12, 0x3A, 0x8C), RGBA(0x06, 0x1A, 0x44),
      RGBA(0xFF, 0xFF, 0xFF), RGBA(0xBF, 0xE6, 0xFF), RGBA(0x8F, 0xD1, 0xFF)
    };
  } else {
    *out = (mark_palette){
      RGBA(0x7C, 0xCB, 0xFF), RGBA(0x1F, 0x5F, 0xD0), RGBA(0x0A, 0x2A, 0x66),
      RGBA(0xFF, 0xFF, 0xFF), RGBA(0xB9, 0xDC, 0xFF),
      RGBA(0x0A, 0x2A, 0x66), RGBA(0x06, 0x1A, 0x44),
      RGBA(0xD9, 0xF0, 0xFF), RGBA(0x8F, 0xD1, 0xFF), RGBA(0x4F, 0x9D, 0xF0)
    };
  }
}

static uint32_t lerp_rgba(uint32_t a, uint32_t b, float t) {
  if (t <= 0.0f) return a;
  if (t >= 1.0f) return b;
  float ar = (float)(a & 0xFFu), ag = (float)((a >> 8) & 0xFFu), ab = (float)((a >> 16) & 0xFFu);
  float br = (float)(b & 0xFFu), bg = (float)((b >> 8) & 0xFFu), bb = (float)((b >> 16) & 0xFFu);
  uint32_t r = (uint32_t)(ar + (br - ar) * t + 0.5f);
  uint32_t g = (uint32_t)(ag + (bg - ag) * t + 0.5f);
  uint32_t bl = (uint32_t)(ab + (bb - ab) * t + 0.5f);
  return RGBA(r, g, bl);
}

static uint32_t grad3(uint32_t c0, uint32_t c1, uint32_t c2, float t) {
  if (t < 0.5f) return lerp_rgba(c0, c1, t * 2.0f);
  return lerp_rgba(c1, c2, (t - 0.5f) * 2.0f);
}

static uint32_t blend_pixel(uint32_t bg, uint32_t fg, uint8_t cov) {
  if (cov == 0u) return bg;
  if (cov == 255u) return fg;
  uint32_t inv = 255u - (uint32_t)cov;
  uint32_t r = (((fg & 0xFFu) * cov) + ((bg & 0xFFu) * inv)) / 255u;
  uint32_t g = ((((fg >> 8) & 0xFFu) * cov) + (((bg >> 8) & 0xFFu) * inv)) / 255u;
  uint32_t b = ((((fg >> 16) & 0xFFu) * cov) + (((bg >> 16) & 0xFFu) * inv)) / 255u;
  return RGBA(r, g, b);
}

typedef struct vec2f {
  float x;
  float y;
} vec2f;

static int pt_in_poly(float px, float py, const vec2f *pts, int n) {
  int inside = 0;
  for (int i = 0, j = n - 1; i < n; j = i++) {
    float xi = pts[i].x, yi = pts[i].y;
    float xj = pts[j].x, yj = pts[j].y;
    if (((yi > py) != (yj > py)) &&
        (px < (xj - xi) * (py - yi) / (yj - yi) + xi)) {
      inside = !inside;
    }
  }
  return inside;
}

static void fill_poly_grad(
  uint32_t *dst,
  int dw,
  int dh,
  int ox,
  int oy,
  int size,
  const vec2f *pts,
  int n,
  uint32_t c0,
  uint32_t c1,
  uint32_t c2,
  int three_stop
) {
  int x0 = ox < 0 ? 0 : ox;
  int y0 = oy < 0 ? 0 : oy;
  int x1 = ox + size > dw ? dw : ox + size;
  int y1 = oy + size > dh ? dh : oy + size;
  float fsize = (float)size;
  for (int py = y0; py < y1; py++) {
    uint32_t *row = dst + (size_t)py * (size_t)dw;
    for (int px = x0; px < x1; px++) {
      int hits = 0;
      for (int sy = 0; sy < 4; sy++) {
        float ny = ((float)(py - oy) + ((float)sy + 0.5f) * 0.25f) / fsize;
        for (int sx = 0; sx < 4; sx++) {
          float nx = ((float)(px - ox) + ((float)sx + 0.5f) * 0.25f) / fsize;
          if (pt_in_poly(nx, ny, pts, n)) hits++;
        }
      }
      if (hits > 0) {
        float nx = ((float)(px - ox) + 0.5f) / fsize;
        float ny = ((float)(py - oy) + 0.5f) / fsize;
        float gt = (nx * 0.42f + ny * 0.58f);
        uint32_t col = three_stop ? grad3(c0, c1, c2, gt) : lerp_rgba(c0, c2, gt);
        row[px] = blend_pixel(row[px], col, (uint8_t)((hits * 255) / 16));
      }
    }
  }
}

static void fill_circle_aa(
  uint32_t *dst,
  int dw,
  int dh,
  int ox,
  int oy,
  int size,
  float ncx,
  float ncy,
  float nr,
  uint32_t col
) {
  float cx = (float)ox + ncx * (float)size;
  float cy = (float)oy + ncy * (float)size;
  float r = nr * (float)size;
  if (r < 0.7f) r = 0.7f;
  int x0 = (int)(cx - r - 1.5f); if (x0 < 0) x0 = 0;
  int y0 = (int)(cy - r - 1.5f); if (y0 < 0) y0 = 0;
  int x1 = (int)(cx + r + 1.5f); if (x1 >= dw) x1 = dw - 1;
  int y1 = (int)(cy + r + 1.5f); if (y1 >= dh) y1 = dh - 1;
  for (int y = y0; y <= y1; y++) {
    uint32_t *row = dst + (size_t)y * (size_t)dw;
    for (int x = x0; x <= x1; x++) {
      float dx = ((float)x + 0.5f) - cx;
      float dy = ((float)y + 0.5f) - cy;
      float d = sqrtf(dx * dx + dy * dy);
      if (d <= r - 0.5f) row[x] = col;
      else if (d < r + 0.5f) {
        uint8_t cov = (uint8_t)((r + 0.5f - d) * 255.0f);
        row[x] = blend_pixel(row[x], col, cov);
      }
    }
  }
}

static void draw_capsule(
  uint32_t *dst,
  int dw,
  int dh,
  int ox,
  int oy,
  int size,
  float x0n,
  float y0n,
  float x1n,
  float y1n,
  float radn,
  uint32_t col
) {
  float ax = (float)ox + x0n * (float)size;
  float ay = (float)oy + y0n * (float)size;
  float bx = (float)ox + x1n * (float)size;
  float by = (float)oy + y1n * (float)size;
  float r = radn * (float)size;
  if (r < 0.65f) r = 0.65f;
  int minx = (int)((ax < bx ? ax : bx) - r - 1.5f); if (minx < 0) minx = 0;
  int miny = (int)((ay < by ? ay : by) - r - 1.5f); if (miny < 0) miny = 0;
  int maxx = (int)((ax > bx ? ax : bx) + r + 1.5f); if (maxx >= dw) maxx = dw - 1;
  int maxy = (int)((ay > by ? ay : by) + r + 1.5f); if (maxy >= dh) maxy = dh - 1;
  float abx = bx - ax, aby = by - ay;
  float ab2 = abx * abx + aby * aby;
  for (int y = miny; y <= maxy; y++) {
    uint32_t *row = dst + (size_t)y * (size_t)dw;
    for (int x = minx; x <= maxx; x++) {
      float apx = ((float)x + 0.5f) - ax;
      float apy = ((float)y + 0.5f) - ay;
      float t = ab2 > 1e-6f ? (apx * abx + apy * aby) / ab2 : 0.0f;
      if (t < 0.0f) t = 0.0f;
      if (t > 1.0f) t = 1.0f;
      float dx = apx - abx * t;
      float dy = apy - aby * t;
      float d = sqrtf(dx * dx + dy * dy);
      if (d <= r - 0.5f) row[x] = col;
      else if (d < r + 0.5f) row[x] = blend_pixel(row[x], col, (uint8_t)((r + 0.5f - d) * 255.0f));
    }
  }
}

static void draw_star(
  uint32_t *dst,
  int dw,
  int dh,
  int ox,
  int oy,
  int size,
  float cx,
  float cy,
  float r_out,
  const mark_palette *mp
) {
  float ri = r_out * 0.18f;
  vec2f star[8] = {
    { cx, cy - r_out },
    { cx + ri, cy - ri },
    { cx + r_out, cy },
    { cx + ri, cy + ri },
    { cx, cy + r_out },
    { cx - ri, cy + ri },
    { cx - r_out, cy },
    { cx - ri, cy - ri }
  };
  fill_poly_grad(dst, dw, dh, ox, oy, size, star, 8, mp->s1, mp->s2, mp->s3, 1);
}

void dp_mark_draw(
  uint32_t *dst,
  int dst_w,
  int dst_h,
  int x,
  int y,
  int size,
  dp_logo_pose pose,
  dp_logo_colour colour,
  dp_theme_mode mode,
  int alone
) {
  if (!dst || dst_w <= 0 || dst_h <= 0 || size < 10) return;
  mark_palette mp;
  get_mark_palette(colour, mode, &mp);

  if (pose == DP_LOGO_POSE_LEAP) {
    /* Leaping La Plata dolphin contour derived from src/lib/mark.ts viewBox(-38.2,-8.6,568,568) */
    static const vec2f BODY[] = {
      {0.483f,0.033f},{0.349f,0.058f},{0.262f,0.038f},{0.159f,0.043f},{0.123f,0.068f},
      {0.126f,0.097f},{0.175f,0.140f},{0.172f,0.195f},{0.122f,0.278f},{0.092f,0.378f},
      {0.086f,0.476f},{0.101f,0.560f},{0.137f,0.644f},{0.198f,0.722f},{0.291f,0.790f},
      {0.351f,0.822f},{0.362f,0.878f},{0.404f,0.940f},{0.463f,0.968f},{0.474f,0.892f},
      {0.476f,0.825f},{0.525f,0.795f},{0.594f,0.742f},{0.562f,0.704f},{0.493f,0.700f},
      {0.420f,0.730f},{0.370f,0.704f},{0.333f,0.656f},{0.338f,0.598f},{0.380f,0.524f},
      {0.443f,0.468f},{0.444f,0.515f},{0.472f,0.525f},{0.520f,0.495f},{0.560f,0.422f},
      {0.620f,0.410f},{0.720f,0.428f},{0.840f,0.472f},{0.895f,0.480f},{0.916f,0.450f},
      {0.900f,0.404f},{0.835f,0.356f},{0.781f,0.305f},{0.774f,0.236f},{0.725f,0.138f},
      {0.649f,0.073f},{0.565f,0.041f}
    };
    static const vec2f BELLY[] = {
      {0.549f,0.322f},{0.610f,0.330f},{0.680f,0.366f},{0.802f,0.429f},{0.740f,0.415f},
      {0.630f,0.386f},{0.530f,0.398f},{0.445f,0.435f},{0.370f,0.495f},{0.326f,0.564f},
      {0.308f,0.635f},{0.333f,0.724f},{0.295f,0.708f},{0.264f,0.610f},{0.275f,0.535f},
      {0.345f,0.495f},{0.418f,0.445f},{0.452f,0.360f},{0.504f,0.332f}
    };
    fill_poly_grad(dst, dst_w, dst_h, x, y, size, BODY, (int)(sizeof BODY / sizeof BODY[0]),
                   mp.b1, mp.b2, mp.b3, 1);
    fill_poly_grad(dst, dst_w, dst_h, x, y, size, BELLY, (int)(sizeof BELLY / sizeof BELLY[0]),
                   mp.w1, mp.w1, mp.w2, 0);
    if (!alone) {
      draw_capsule(dst, dst_w, dst_h, x, y, size, 0.321f, 0.356f, 0.260f, 0.484f, 0.009f, mp.line);
      draw_capsule(dst, dst_w, dst_h, x, y, size, 0.604f, 0.305f, 0.803f, 0.432f, 0.007f, mp.line);
      draw_star(dst, dst_w, dst_h, x, y, size, 0.828f, 0.131f, 0.074f, &mp);
      fill_circle_aa(dst, dst_w, dst_h, x, y, size, 0.627f, 0.828f, 0.028f, mp.b2);
      fill_circle_aa(dst, dst_w, dst_h, x, y, size, 0.712f, 0.761f, 0.019f, mp.b2);
      fill_circle_aa(dst, dst_w, dst_h, x, y, size, 0.687f, 0.906f, 0.014f, mp.b2);
    }
    fill_circle_aa(dst, dst_w, dst_h, x, y, size, 0.583f, 0.257f, 0.030f, mp.eye);
    fill_circle_aa(dst, dst_w, dst_h, x, y, size, 0.592f, 0.249f, 0.011f, RGBA(255, 255, 255));
  } else if (pose == DP_LOGO_POSE_JUMP) {
    /* Jumping pose over waves from src/lib/mark-poses.ts */
    static const vec2f BODY[] = {
      {0.577f,0.068f},{0.460f,0.095f},{0.352f,0.088f},{0.302f,0.118f},{0.358f,0.172f},
      {0.312f,0.262f},{0.242f,0.388f},{0.184f,0.542f},{0.145f,0.628f},{0.055f,0.678f},
      {0.036f,0.728f},{0.125f,0.730f},{0.165f,0.790f},{0.214f,0.828f},{0.248f,0.768f},
      {0.232f,0.670f},{0.282f,0.600f},{0.380f,0.526f},{0.520f,0.456f},{0.584f,0.422f},
      {0.595f,0.462f},{0.642f,0.450f},{0.678f,0.382f},{0.742f,0.352f},{0.840f,0.365f},
      {0.940f,0.382f},{0.966f,0.350f},{0.946f,0.312f},{0.865f,0.268f},{0.838f,0.220f},
      {0.818f,0.145f},{0.750f,0.090f},{0.650f,0.064f}
    };
    static const vec2f BELLY[] = {
      {0.661f,0.291f},{0.735f,0.298f},{0.880f,0.350f},{0.770f,0.332f},{0.665f,0.350f},
      {0.545f,0.420f},{0.385f,0.502f},{0.280f,0.578f},{0.225f,0.608f},{0.295f,0.520f},
      {0.375f,0.460f},{0.470f,0.440f},{0.560f,0.385f},{0.590f,0.320f}
    };
    fill_poly_grad(dst, dst_w, dst_h, x, y, size, BODY, (int)(sizeof BODY / sizeof BODY[0]),
                   mp.b1, mp.b2, mp.b3, 1);
    fill_poly_grad(dst, dst_w, dst_h, x, y, size, BELLY, (int)(sizeof BELLY / sizeof BELLY[0]),
                   mp.w1, mp.w1, mp.w2, 0);
    if (!alone) {
      draw_capsule(dst, dst_w, dst_h, x, y, size, 0.468f, 0.340f, 0.369f, 0.430f, 0.008f, mp.line);
      draw_capsule(dst, dst_w, dst_h, x, y, size, 0.703f, 0.272f, 0.877f, 0.350f, 0.006f, mp.line);
      draw_capsule(dst, dst_w, dst_h, x, y, size, 0.23f, 0.83f, 0.38f, 0.79f, 0.011f, mp.b2);
      draw_capsule(dst, dst_w, dst_h, x, y, size, 0.38f, 0.79f, 0.53f, 0.83f, 0.011f, mp.b2);
      draw_capsule(dst, dst_w, dst_h, x, y, size, 0.53f, 0.83f, 0.68f, 0.79f, 0.011f, mp.b2);
      draw_capsule(dst, dst_w, dst_h, x, y, size, 0.68f, 0.79f, 0.82f, 0.83f, 0.011f, mp.b2);
      draw_capsule(dst, dst_w, dst_h, x, y, size, 0.33f, 0.91f, 0.48f, 0.87f, 0.010f, mp.b3);
      draw_capsule(dst, dst_w, dst_h, x, y, size, 0.48f, 0.87f, 0.63f, 0.91f, 0.010f, mp.b3);
      draw_capsule(dst, dst_w, dst_h, x, y, size, 0.63f, 0.91f, 0.76f, 0.87f, 0.010f, mp.b3);
    }
    fill_circle_aa(dst, dst_w, dst_h, x, y, size, 0.681f, 0.230f, 0.026f, mp.eye);
    fill_circle_aa(dst, dst_w, dst_h, x, y, size, 0.688f, 0.223f, 0.010f, RGBA(255, 255, 255));
  } else {
    /* Sleeping pose curled up with closed eyelid and three stars */
    static const vec2f BODY[] = {
      {0.535f,0.149f},{0.380f,0.142f},{0.235f,0.101f},{0.115f,0.116f},{0.105f,0.160f},
      {0.145f,0.240f},{0.075f,0.390f},{0.036f,0.542f},{0.068f,0.682f},{0.165f,0.805f},
      {0.315f,0.892f},{0.470f,0.860f},{0.630f,0.818f},{0.732f,0.720f},{0.650f,0.690f},
      {0.568f,0.640f},{0.520f,0.550f},{0.460f,0.535f},{0.435f,0.630f},{0.450f,0.740f},
      {0.395f,0.752f},{0.372f,0.680f},{0.415f,0.625f},{0.465f,0.685f},{0.535f,0.610f},
      {0.650f,0.615f},{0.795f,0.685f},{0.895f,0.735f},{0.935f,0.690f},{0.915f,0.630f},
      {0.822f,0.520f},{0.815f,0.410f},{0.770f,0.305f},{0.680f,0.205f}
    };
    static const vec2f BELLY[] = {
      {0.545f,0.490f},{0.630f,0.525f},{0.790f,0.645f},{0.650f,0.585f},{0.510f,0.570f},
      {0.400f,0.615f},{0.345f,0.700f},{0.415f,0.785f},{0.320f,0.760f},{0.282f,0.660f},
      {0.360f,0.610f},{0.425f,0.520f}
    };
    fill_poly_grad(dst, dst_w, dst_h, x, y, size, BODY, (int)(sizeof BODY / sizeof BODY[0]),
                   mp.b1, mp.b2, mp.b3, 1);
    fill_poly_grad(dst, dst_w, dst_h, x, y, size, BELLY, (int)(sizeof BELLY / sizeof BELLY[0]),
                   mp.w1, mp.w1, mp.w2, 0);
    if (!alone) {
      draw_capsule(dst, dst_w, dst_h, x, y, size, 0.293f, 0.484f, 0.248f, 0.625f, 0.009f, mp.line);
      draw_capsule(dst, dst_w, dst_h, x, y, size, 0.611f, 0.483f, 0.809f, 0.670f, 0.007f, mp.line);
      draw_star(dst, dst_w, dst_h, x, y, size, 0.860f, 0.275f, 0.055f, &mp);
      draw_star(dst, dst_w, dst_h, x, y, size, 0.928f, 0.149f, 0.036f, &mp);
      draw_star(dst, dst_w, dst_h, x, y, size, 0.790f, 0.125f, 0.022f, &mp);
    }
    /* Closed happy sleeping eyelid */
    draw_capsule(dst, dst_w, dst_h, x, y, size, 0.567f, 0.410f, 0.602f, 0.436f, 0.009f, mp.eye);
    draw_capsule(dst, dst_w, dst_h, x, y, size, 0.602f, 0.436f, 0.635f, 0.423f, 0.009f, mp.eye);
  }
}

void dp_transition_render(
  uint32_t *dst,
  int width,
  int height,
  const uint32_t *menu_frame,
  const uint32_t *game_frame,
  const dp_media_frame *card_preview,
  int card_x,
  int card_y,
  int card_w,
  int card_h,
  dp_transition_kind kind,
  dp_fx_phase phase,
  float t
) {
  if (!dst || width <= 0 || height <= 0) return;
  if (t < 0.0f) t = 0.0f;
  if (t > 1.0f) t = 1.0f;

  static const uint32_t NIGHT = RGBA(0x05, 0x0A, 0x24);
  static const uint32_t BLUE = RGBA(0x1F, 0x5F, 0xD0);
  static const uint32_t SKY = RGBA(0x8F, 0xD1, 0xFF);

  int covering = (phase == DP_FX_COVER || phase == DP_FX_HIDE);
  int reverse_corner = (phase == DP_FX_HIDE || phase == DP_FX_UNCOVER);
  const uint32_t *base = (phase == DP_FX_COVER || phase == DP_FX_UNCOVER) ? menu_frame : game_frame;

  if (base) {
    memcpy(dst, base, (size_t)width * (size_t)height * sizeof(uint32_t));
  } else {
    size_t tot = (size_t)width * (size_t)height;
    for (size_t i = 0u; i < tot; i++) dst[i] = NIGHT;
  }

  if (kind == DP_TRANSITION_PIXELS) {
    const int cols = 24;
    const int rows = 15;
    const float turn = 0.28f;
    for (int y = 0; y < height; y++) {
      int r = (y * rows) / height;
      if (r >= rows) r = rows - 1;
      uint32_t *drow = dst + (size_t)y * (size_t)width;
      for (int x = 0; x < width; x++) {
        int c = (x * cols) / width;
        if (c >= cols) c = cols - 1;
        float along = (float)(c + r) / (float)(cols + rows - 2);
        if (reverse_corner) along = 1.0f - along;
        /* Small deterministic per-cell jitter matching STRAY = 0.12 */
        uint32_t hash = (uint32_t)(c * 73856093u) ^ (uint32_t)(r * 19349663u);
        float jitter = (float)(hash & 255u) / 255.0f * 0.12f;
        float start = along * (1.0f - turn - 0.12f) + jitter;
        float p = (t - start) / turn;
        if (p <= 0.0f) {
          if (!covering) drow[x] = NIGHT;
          continue;
        }
        if (p >= 1.0f) {
          if (covering) drow[x] = NIGHT;
          continue;
        }
        if (covering) {
          if (p < 0.34f) drow[x] = SKY;
          else if (p < 0.68f) drow[x] = BLUE;
          else drow[x] = NIGHT;
        } else {
          if (p < 0.34f) drow[x] = NIGHT;
          else if (p < 0.68f) drow[x] = BLUE;
          else drow[x] = SKY;
        }
      }
    }
    return;
  }

  if (kind == DP_TRANSITION_POWER) {
    if (phase == DP_FX_COVER || phase == DP_FX_UNCOVER) {
      float alpha = (phase == DP_FX_COVER) ? t : (1.0f - t);
      uint8_t cov = (uint8_t)(alpha * 255.0f + 0.5f);
      size_t tot = (size_t)width * (size_t)height;
      for (size_t i = 0u; i < tot; i++) dst[i] = blend_pixel(dst[i], NIGHT, cov);
      return;
    }

    /* Handheld CRT beam open (REVEAL) or collapse (HIDE) */
    float p = (phase == DP_FX_REVEAL) ? t : (1.0f - t);
    float half_w = (p < 0.35f) ? (0.04f + 0.96f * (p / 0.35f)) : 1.0f;
    float half_h = (p < 0.35f) ? 0.015f : (0.015f + 0.985f * ((p - 0.35f) / 0.65f));
    int x0 = (int)((0.5f - 0.5f * half_w) * (float)width);
    int x1 = (int)((0.5f + 0.5f * half_w) * (float)width);
    int y0 = (int)((0.5f - 0.5f * half_h) * (float)height);
    int y1 = (int)((0.5f + 0.5f * half_h) * (float)height);

    for (int y = 0; y < height; y++) {
      uint32_t *drow = dst + (size_t)y * (size_t)width;
      if (y < y0 || y >= y1) {
        for (int x = 0; x < width; x++) drow[x] = NIGHT;
      } else {
        for (int x = 0; x < x0; x++) drow[x] = NIGHT;
        for (int x = x1; x < width; x++) drow[x] = NIGHT;
        if (p < 0.45f) {
          uint8_t flash = (uint8_t)((1.0f - p / 0.45f) * 210.0f);
          for (int x = x0; x < x1; x++) drow[x] = blend_pixel(drow[x], SKY, flash);
        }
      }
    }
    return;
  }

  /* DP_TRANSITION_DIVE: card frame glides smoothly into centered fullscreen / back */
  {
    float dim_alpha = (phase == DP_FX_COVER || phase == DP_FX_HIDE) ? t * 0.85f : (1.0f - t) * 0.85f;
    uint8_t dcov = (uint8_t)(dim_alpha * 255.0f + 0.5f);
    size_t tot = (size_t)width * (size_t)height;
    for (size_t i = 0u; i < tot; i++) dst[i] = blend_pixel(dst[i], NIGHT, dcov);

    float glide = covering ? t : (1.0f - t);
    /* Smooth cubic ease */
    float e = 1.0f - powf(1.0f - glide, 3.0f);
    if (card_w <= 0) card_w = 180;
    if (card_h <= 0) card_h = 110;
    int gx = (int)((float)card_x + (0.0f - (float)card_x) * e);
    int gy = (int)((float)card_y + (0.0f - (float)card_y) * e);
    int gw = (int)((float)card_w + ((float)width - (float)card_w) * e);
    int gh = (int)((float)card_h + ((float)height - (float)card_h) * e);

    if (card_preview && card_preview->pixels && gw > 4 && gh > 4) {
      dp_media_blit_scaled(dst, width, height, gx, gy, gw, gh, card_preview, covering ? (int)(6.0f * (1.0f - e)) : 4);
    } else if (gw > 4 && gh > 4) {
      int cx0 = gx < 0 ? 0 : gx;
      int cy0 = gy < 0 ? 0 : gy;
      int cx1 = gx + gw > width ? width : gx + gw;
      int cy1 = gy + gh > height ? height : gy + gh;
      for (int y = cy0; y < cy1; y++) {
        uint32_t *drow = dst + (size_t)y * (size_t)width;
        for (int x = cx0; x < cx1; x++) drow[x] = blend_pixel(drow[x], BLUE, 220u);
      }
    }
  }
}

int dp_ui_sound_synth(
  dp_ui_sound_kind kind,
  double sample_rate,
  float *out_l,
  float *out_r,
  int max_frames
) {
  if (!out_l || !out_r || max_frames <= 0 || sample_rate <= 0.0) return 0;

  double dur_s = 0.022;
  double f0 = 520.0;
  double f1 = 660.0;
  double amp = 0.07;
  if (kind == DP_UI_SND_SELECT) {
    dur_s = 0.055;
    f0 = 587.33;
    f1 = 880.0;
    amp = 0.09;
  } else if (kind == DP_UI_SND_BACK) {
    dur_s = 0.042;
    f0 = 523.25;
    f1 = 349.23;
    amp = 0.08;
  } else if (kind == DP_UI_SND_TOGGLE) {
    dur_s = 0.032;
    f0 = 740.0;
    f1 = 784.0;
    amp = 0.08;
  }

  int count = (int)(sample_rate * dur_s);
  if (count > max_frames) count = max_frames;
  if (count <= 0) return 0;

  double phase = 0.0;
  for (int i = 0; i < count; i++) {
    double u = (double)i / (double)(count > 1 ? count - 1 : 1);
    double freq = f0 + (f1 - f0) * u;
    double env = sin(3.14159265358979323846 * u);
    float s = (float)(sin(phase) * amp * env);
    out_l[i] = s;
    out_r[i] = s;
    phase += 2.0 * 3.14159265358979323846 * freq / sample_rate;
  }
  return count;
}
