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

/* a CSS cubic-bezier(x1, y1, x2, y2) at `t` */
static double fx_bezier(double x1, double y1, double x2, double y2, double t) {
  if (t <= 0.0) return 0.0;
  if (t >= 1.0) return 1.0;
  double lo = 0.0, hi = 1.0, u = t;
  for (int i = 0; i < 24; i++) {
    double x = 3.0 * (1.0 - u) * (1.0 - u) * u * x1 + 3.0 * (1.0 - u) * u * u * x2 + u * u * u;
    if (x < t) lo = u; else hi = u;
    u = (lo + hi) / 2.0;
  }
  return 3.0 * (1.0 - u) * (1.0 - u) * u * y1 + 3.0 * (1.0 - u) * u * u * y2 + u * u * u;
}
static double fx_ease_in(double t) { return fx_bezier(0.42, 0.0, 1.0, 1.0, t); }
static double fx_ease_out(double t) { return fx_bezier(0.0, 0.0, 0.58, 1.0, t); }
static double fx_ease_in_out(double t) { return fx_bezier(0.42, 0.0, 0.58, 1.0, t); }
static double fx_part(double ms, double wait, double length) {
  double t = (ms - wait) / length;
  return t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t);
}

/* which of Pixels' shades a square shows at `t`: 0 sky, 1 blue, 2 night, or -1 for none */
static int fx_pixel_shade(int c, int r, int cols, int rows, int covering, int reverse_corner, double t) {
  const double turn = 0.24, stray = 0.14;
  double along = (double)(c + r) / (double)(cols + rows - 2);
  if (reverse_corner) along = 1.0 - along;
  /* the site strays each square by chance; here each has its own stray, the same every time */
  uint32_t hash = ((uint32_t)c * 73856093u) ^ ((uint32_t)r * 19349663u);
  hash ^= hash >> 13;
  hash *= 0x5bd1e995u;
  hash ^= hash >> 15;
  double start = along * (1.0 - turn - stray) + (double)(hash & 1023u) / 1023.0 * stray;
  double p = (t - start) / turn;
  if (p < 0.0) p = 0.0;
  if (p > 1.0) p = 1.0;
  if (covering) {
    /* nothing, sky, blue, night */
    if (p < 0.25) return -1;
    int shade = (int)floor(p * 4.0) - 1;
    return shade > 2 ? 2 : shade;
  }
  /* night, blue, sky, nothing */
  if (p >= 1.0) return -1;
  int shade = (int)floor(p * 3.0);
  return 2 - (shade > 2 ? 2 : shade);
}

/* Dive's lengths: the picture holds, then glides; back, it glides, then fades off the menu's own */
#define DIVE_LIFT_MS 90.0
#define DIVE_GLIDE_MS 500.0
#define DIVE_LAND_MS 180.0

uint32_t dp_transition_ms(dp_transition_kind kind, dp_fx_phase phase) {
  switch (kind) {
    case DP_TRANSITION_PIXELS: return 460u;
    case DP_TRANSITION_POWER:
      return phase == DP_FX_COVER ? 190u : (phase == DP_FX_REVEAL ? 520u : (phase == DP_FX_HIDE ? 420u : 260u));
    case DP_TRANSITION_DIVE:
      return phase == DP_FX_COVER ? (uint32_t)(DIVE_LIFT_MS + DIVE_GLIDE_MS)
        : (phase == DP_FX_REVEAL ? 180u : (phase == DP_FX_HIDE ? 140u : (uint32_t)(DIVE_GLIDE_MS + DIVE_LAND_MS)));
    default: return 180u;
  }
}

static void fx_night(uint32_t *dst, size_t count, uint32_t night, double level) {
  uint8_t cov = (uint8_t)((level < 0.0 ? 0.0 : (level > 1.0 ? 1.0 : level)) * 255.0 + 0.5);
  if (cov == 0u) return;
  for (size_t i = 0u; i < count; i++) dst[i] = blend_pixel(dst[i], night, cov);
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
  uint32_t ground,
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
  size_t tot = (size_t)width * (size_t)height;

  if (base) {
    memcpy(dst, base, tot * sizeof(uint32_t));
  } else {
    for (size_t i = 0u; i < tot; i++) dst[i] = NIGHT;
  }

  /* Dive with no picture to fly fades, as Calm does (dive()'s `plain`) */
  if (kind == DP_TRANSITION_DIVE && (phase == DP_FX_COVER || phase == DP_FX_UNCOVER) &&
      (!card_preview || !card_preview->pixels || card_preview->width <= 0 || card_preview->height <= 0 || card_w <= 0 || card_h <= 0)) {
    kind = DP_TRANSITION_FADE;
  }

  if (kind == DP_TRANSITION_FADE) {
    /* night in or out over 180 ms, ease-in-out (fade()) */
    double level = fx_ease_in_out((double)t);
    fx_night(dst, tot, NIGHT, covering ? level : 1.0 - level);
    return;
  }

  if (kind == DP_TRANSITION_PIXELS) {
    /* big squares from one corner, sky, then blue, then night, and off again the same way (pixels()): 30 across,
       14 in a narrow window, each taking 0.24 of the move to turn and straying up to 0.14 from the sweep */
    static const uint32_t SHADES[3] = { RGBA(0x8F, 0xD1, 0xFF), RGBA(0x1F, 0x5F, 0xD0), RGBA(0x05, 0x0A, 0x24) };
    const int cols = width < 560 ? 14 : 30;
    const double cell = (double)width / (double)cols;
    const int rows = (int)ceil((double)height / cell);
    (void)SKY;
    (void)BLUE;
    for (int y = 0; y < height; y++) {
      int r = (int)((double)y / cell);
      if (r >= rows) r = rows - 1;
      uint32_t *drow = dst + (size_t)y * (size_t)width;
      for (int x = 0; x < width; x++) {
        int c = (int)((double)x / cell);
        if (c >= cols) c = cols - 1;
        int shade = fx_pixel_shade(c, r, cols, rows, covering, reverse_corner, (double)t);
        if (shade >= 0) drow[x] = SHADES[shade];
      }
    }
    return;
  }

  if (kind == DP_TRANSITION_POWER) {
    if (phase == DP_FX_COVER || phase == DP_FX_UNCOVER) {
      /* the menu goes to night in 190 ms, ease-in, and night comes off it in 260, ease-out (power()) */
      fx_night(dst, tot, NIGHT, phase == DP_FX_COVER ? fx_ease_in((double)t) : 1.0 - fx_ease_out((double)t));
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

  /* DP_TRANSITION_DIVE: the picture that was pressed glides to the middle, where the game's screen will be, and
     back to its place on the menu (dive()) */
  if (phase == DP_FX_REVEAL || phase == DP_FX_HIDE) {
    double level = phase == DP_FX_REVEAL ? 1.0 - fx_ease_out((double)t) : (double)t;
    fx_night(dst, tot, NIGHT, level);
    return;
  }
  {
    double ms = (double)t * (double)dp_transition_ms(DP_TRANSITION_DIVE, phase);
    /* where it rests: the largest box of the picture's shape that fits the window, in its middle */
    double shape = (double)card_preview->width / (double)card_preview->height;
    double rw = (double)height * shape < (double)width ? (double)height * shape : (double)width;
    double rh = rw / shape;
    double rx = ((double)width - rw) / 2.0, ry = ((double)height - rh) / 2.0;
    double dim, night, glide, flyer = 1.0;
    int landed = 0;
    if (phase == DP_FX_COVER) {
      /* the menu dims in 220 ms, night comes over it in 300 from 60 on, and the picture holds 90 ms, then glides 500 */
      dim = 1.0 - fx_ease_out(fx_part(ms, 0.0, 220.0));
      night = fx_ease_in_out(fx_part(ms, 60.0, 300.0));
      glide = fx_bezier(0.5, 0.0, 0.12, 1.0, fx_part(ms, DIVE_LIFT_MS, DIVE_GLIDE_MS));
    } else {
      /* the picture glides back in 500 ms while night comes off in 320 from 200 on and the menu returns in 300
         from 240 on; landed, it fades off the menu's own picture in 180 */
      dim = fx_ease_out(fx_part(ms, 240.0, 300.0));
      night = 1.0 - fx_ease_in_out(fx_part(ms, 200.0, 320.0));
      glide = 1.0 - fx_bezier(0.5, 0.0, 0.12, 1.0, fx_part(ms, 0.0, DIVE_GLIDE_MS));
      landed = ms >= DIVE_GLIDE_MS;
      if (landed) flyer = 1.0 - fx_part(ms, DIVE_GLIDE_MS, DIVE_LAND_MS);
    }
    /* the menu's own picture is out of sight while its copy flies */
    if (!landed) {
      int hx0 = card_x < 0 ? 0 : card_x, hy0 = card_y < 0 ? 0 : card_y;
      int hx1 = card_x + card_w > width ? width : card_x + card_w, hy1 = card_y + card_h > height ? height : card_y + card_h;
      for (int y = hy0; y < hy1; y++) {
        uint32_t *drow = dst + (size_t)y * (size_t)width;
        for (int x = hx0; x < hx1; x++) drow[x] = NIGHT;
      }
    }
    uint8_t keep = (uint8_t)(dim * 255.0 + 0.5);
    if (keep != 255u) {
      for (size_t i = 0u; i < tot; i++) dst[i] = blend_pixel(ground | 0xFF000000u, dst[i], keep);
    }
    fx_night(dst, tot, NIGHT, night);

    double fx = (double)card_x + (rx - (double)card_x) * glide, fy = (double)card_y + (ry - (double)card_y) * glide;
    double fw = (double)card_w + (rw - (double)card_w) * glide, fh = (double)card_h + (rh - (double)card_h) * glide;
    int gx = (int)floor(fx + 0.5), gy = (int)floor(fy + 0.5);
    int gw = (int)floor(fx + fw + 0.5) - gx, gh = (int)floor(fy + fh + 0.5) - gy;
    if (gw <= 0 || gh <= 0 || flyer <= 0.0) return;
    if (flyer >= 1.0) {
      dp_media_blit_scaled(dst, width, height, gx, gy, gw, gh, card_preview, 0);
      return;
    }
    /* fading: drawn on a copy of what is under it, and laid back at its strength */
    int cx0 = gx < 0 ? 0 : gx, cy0 = gy < 0 ? 0 : gy;
    int cx1 = gx + gw > width ? width : gx + gw, cy1 = gy + gh > height ? height : gy + gh;
    if (cx1 <= cx0 || cy1 <= cy0) return;
    int cw = cx1 - cx0, chh = cy1 - cy0;
    uint32_t *under = (uint32_t *)malloc((size_t)cw * (size_t)chh * sizeof(uint32_t));
    if (!under) return;
    for (int y = 0; y < chh; y++) memcpy(under + (size_t)y * (size_t)cw, dst + (size_t)(cy0 + y) * (size_t)width + cx0, (size_t)cw * sizeof(uint32_t));
    dp_media_blit_scaled(dst, width, height, gx, gy, gw, gh, card_preview, 0);
    uint8_t cov = (uint8_t)(flyer * 255.0 + 0.5);
    for (int y = 0; y < chh; y++) {
      uint32_t *drow = dst + (size_t)(cy0 + y) * (size_t)width + cx0;
      const uint32_t *urow = under + (size_t)y * (size_t)cw;
      for (int x = 0; x < cw; x++) drow[x] = blend_pixel(urow[x], drow[x], cov);
    }
    free(under);
  }
}

#define RGBA_A(r, g, b, a) ((uint32_t)(r) | ((uint32_t)(g) << 8) | ((uint32_t)(b) << 16) | ((uint32_t)(a) << 24))

void dp_transition_layer(
  uint32_t *dst,
  int width,
  int height,
  const dp_media_frame *picture,
  dp_transition_kind kind,
  dp_fx_phase phase,
  float t
) {
  if (!dst || width <= 0 || height <= 0) return;
  if (t < 0.0f) t = 0.0f;
  if (t > 1.0f) t = 1.0f;
  int hiding = (phase == DP_FX_HIDE);
  size_t tot = (size_t)width * (size_t)height;
  const uint32_t night_rgb = RGBA_A(0x05, 0x0A, 0x24, 0);
  int has_picture = picture && picture->pixels && picture->width > 0 && picture->height > 0;
  if (kind == DP_TRANSITION_DIVE && !has_picture) kind = DP_TRANSITION_FADE;

  if (kind == DP_TRANSITION_FADE) {
    double level = fx_ease_in_out((double)t);
    uint32_t px = night_rgb | ((uint32_t)((hiding ? level : 1.0 - level) * 255.0 + 0.5) << 24);
    for (size_t i = 0u; i < tot; i++) dst[i] = px;
    return;
  }

  if (kind == DP_TRANSITION_PIXELS) {
    /* off the game from the near corner, and back over it from the far one (pixels()'s reveal and hide) */
    static const uint32_t SHADES[3] = { RGBA_A(0x8F, 0xD1, 0xFF, 255), RGBA_A(0x1F, 0x5F, 0xD0, 255), RGBA_A(0x05, 0x0A, 0x24, 255) };
    const int cols = width < 560 ? 14 : 30;
    const double cell = (double)width / (double)cols;
    const int rows = (int)ceil((double)height / cell);
    for (int y = 0; y < height; y++) {
      int r = (int)((double)y / cell);
      if (r >= rows) r = rows - 1;
      uint32_t *drow = dst + (size_t)y * (size_t)width;
      for (int x = 0; x < width; x++) {
        int c = (int)((double)x / cell);
        if (c >= cols) c = cols - 1;
        int shade = fx_pixel_shade(c, r, cols, rows, hiding, hiding, (double)t);
        drow[x] = shade < 0 ? 0u : SHADES[shade];
      }
    }
    return;
  }

  if (kind == DP_TRANSITION_POWER) {
    /* the game is a dot, then a line of light across the window, then opens, like a handheld switching on, and
       closes the other way (power()'s reveal and hide): night lies over all but that opening */
    double side, edge, glow, beam;
    if (!hiding) {
      /* 520 ms: dot to line by 0.3, line to whole by the end; the beam widens by 0.3 and then fades, ease-out */
      double p = (double)t;
      side = p < 0.3 ? 0.47 * (1.0 - fx_bezier(0.2, 0.8, 0.2, 1.0, p / 0.3)) : 0.0;
      edge = p < 0.3 ? 0.497 : 0.497 * (1.0 - fx_bezier(0.2, 0.7, 0.1, 1.0, (p - 0.3) / 0.7));
      double b = fx_ease_out(p);
      beam = b < 0.3 ? 0.06 + 0.94 * (b / 0.3) : 1.0;
      glow = b < 0.3 ? 1.0 : 1.0 - (b - 0.3) / 0.7;
    } else {
      /* 420 ms: whole to line by 0.62, line to dot by the end; the beam comes by 0.6 and narrows away, ease-in */
      double p = (double)t;
      edge = p < 0.62 ? 0.497 * fx_bezier(0.6, 0.0, 0.9, 0.4, p / 0.62) : 0.497;
      side = p < 0.62 ? 0.0 : 0.47 * fx_ease_in((p - 0.62) / 0.38);
      double b = fx_ease_in(p);
      beam = b < 0.6 ? 1.0 : 1.0 - 0.94 * ((b - 0.6) / 0.4);
      glow = b < 0.6 ? b / 0.6 : 1.0 - (b - 0.6) / 0.4;
      if (t >= 1.0f) side = 0.5; /* the dot gone: all night */
    }
    int x0 = (int)floor((double)width * side + 0.5), x1 = (int)floor((double)width * (1.0 - side) + 0.5);
    int y0 = (int)floor((double)height * edge + 0.5), y1 = (int)floor((double)height * (1.0 - edge) + 0.5);
    if (side < 0.5 && y1 <= y0) y1 = y0 + 1; /* the line is never thinner than one row */
    uint32_t night = night_rgb | 0xFF000000u;
    for (int y = 0; y < height; y++) {
      uint32_t *drow = dst + (size_t)y * (size_t)width;
      int open = (y >= y0 && y < y1);
      for (int x = 0; x < width; x++) drow[x] = (open && x >= x0 && x < x1) ? 0u : night;
    }
    /* the beam: 3 high across the middle, #bfe6ff */
    uint8_t cov = (uint8_t)((glow < 0.0 ? 0.0 : (glow > 1.0 ? 1.0 : glow)) * 255.0 + 0.5);
    if (cov > 0u) {
      int bw = (int)floor((double)width * beam + 0.5);
      int bx0 = (width - bw) / 2, bx1 = bx0 + bw;
      int by0 = height / 2 - 1;
      for (int y = by0; y < by0 + 3; y++) {
        if (y < 0 || y >= height) continue;
        uint32_t *drow = dst + (size_t)y * (size_t)width;
        for (int x = bx0 < 0 ? 0 : bx0; x < bx1 && x < width; x++) {
          uint32_t under = drow[x];
          uint32_t ua = under >> 24;
          /* the beam over night is the two mixed, whole; over the game it is the beam alone at its strength */
          drow[x] = ua ? (blend_pixel(under, RGBA_A(0xBF, 0xE6, 0xFF, 0), cov) | 0xFF000000u) : RGBA_A(0xBF, 0xE6, 0xFF, cov);
        }
      }
    }
    return;
  }

  /* Dive: the picture that glided to the middle fades off the game in 180 ms, ease-out; quitting, night comes
     over the game in 140 ms and the picture back over its screen in 110 (dive()'s reveal and hide) */
  {
    double shape = (double)picture->width / (double)picture->height;
    double rw = (double)height * shape < (double)width ? (double)height * shape : (double)width;
    double rh = rw / shape;
    int gx = (int)floor(((double)width - rw) / 2.0 + 0.5), gy = (int)floor(((double)height - rh) / 2.0 + 0.5);
    int gw = (int)floor(rw + 0.5), gh = (int)floor(rh + 0.5);
    double night = hiding ? (double)t : 0.0;
    double flyer = hiding ? fx_part((double)t * 140.0, 0.0, 110.0) : 1.0 - fx_ease_out((double)t);
    uint32_t px = night_rgb | ((uint32_t)(night * 255.0 + 0.5) << 24);
    for (size_t i = 0u; i < tot; i++) dst[i] = px;
    if (flyer <= 0.0 || gw <= 0 || gh <= 0) return;
    /* the picture over that night: where both show, the picture's part is what it covers of what is left */
    uint8_t fa = (uint8_t)(flyer * 255.0 + 0.5);
    uint8_t na = (uint8_t)(night * 255.0 + 0.5);
    uint32_t out_a = (uint32_t)fa + (uint32_t)na * (255u - fa) / 255u;
    uint8_t mix = out_a ? (uint8_t)(((uint32_t)fa * 255u + out_a / 2u) / out_a) : 0u;
    dp_media_blit_scaled(dst, width, height, gx, gy, gw, gh, picture, 0);
    int cx0 = gx < 0 ? 0 : gx, cy0 = gy < 0 ? 0 : gy;
    int cx1 = gx + gw > width ? width : gx + gw, cy1 = gy + gh > height ? height : gy + gh;
    for (int y = cy0; y < cy1; y++) {
      uint32_t *drow = dst + (size_t)y * (size_t)width;
      for (int x = cx0; x < cx1; x++) {
        drow[x] = (blend_pixel(night_rgb, drow[x], mix) & 0x00FFFFFFu) | (out_a << 24);
      }
    }
  }
}

enum {
  UI_WAVE_TRIANGLE = 0,
  UI_WAVE_SINE = 1,
  UI_WAVE_SQUARE = 2
};

typedef struct ui_tone_spec {
  double f;
  double f2;
  int wave;
  double start_s;
  double dur_s;
  double gain;
  double lp_hz;
} ui_tone_spec;

static void mix_ui_tone(
  float *out,
  int total_frames,
  double sample_rate,
  const ui_tone_spec *t
) {
  static const double PI2 = 6.28318530717958647692;
  static const double MASTER_GAIN = 0.6;
  static const double ENV_FLOOR = 0.0001;

  int i0 = (int)(t->start_s * sample_rate + 0.5);
  int len = (int)(t->dur_s * sample_rate + 0.5);
  if (i0 < 0) i0 = 0;
  if (len <= 0 || i0 >= total_frames) return;
  int i1 = i0 + len;
  if (i1 > total_frames) i1 = total_frames;

  /* Optional Web Audio BiquadFilterNode lowpass (Q = 1.0) when lp_hz > 0. */
  int use_lp = (t->lp_hz > 0.0 && t->lp_hz < sample_rate * 0.49);
  double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
  if (use_lp) {
    double w0 = PI2 * t->lp_hz / sample_rate;
    double cw = cos(w0);
    double alpha = sin(w0) * 0.5;
    double a0 = 1.0 + alpha;
    b0 = (1.0 - cw) * 0.5 / a0;
    b1 = (1.0 - cw) / a0;
    b2 = b0;
    a1 = (-2.0 * cw) / a0;
    a2 = (1.0 - alpha) / a0;
  }

  double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
  double phase = 0.0;
  double atk_s = t->dur_s * 0.5;
  if (atk_s > 0.006) atk_s = 0.006;
  double rel_s = t->dur_s - atk_s;
  double ratio_f = (t->f2 > 0.0 && t->f > 0.0) ? (t->f2 / t->f) : 1.0;

  for (int i = i0; i < i1; i++) {
    double local_s = (double)(i - i0) / sample_rate;
    double u = (t->dur_s > 0.0) ? (local_s / t->dur_s) : 1.0;
    if (u > 1.0) u = 1.0;
    double freq = (t->f2 > 0.0) ? (t->f * pow(ratio_f, u)) : t->f;

    double osc = 0.0;
    double frac = phase - floor(phase);
    if (t->wave == UI_WAVE_SINE) {
      osc = sin(PI2 * frac);
    } else if (t->wave == UI_WAVE_SQUARE) {
      osc = (frac < 0.5) ? 1.0 : -1.0;
    } else {
      osc = 1.0 - 4.0 * fabs(frac - 0.5);
    }
    phase += freq / sample_rate;

    double filtered = osc;
    if (use_lp) {
      filtered = b0 * osc + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
      x2 = x1;
      x1 = osc;
      y2 = y1;
      y1 = filtered;
    }

    double env = ENV_FLOOR;
    if (local_s < atk_s && atk_s > 0.0) {
      env = ENV_FLOOR * pow(t->gain / ENV_FLOOR, local_s / atk_s);
    } else if (rel_s > 0.0) {
      double ru = (local_s - atk_s) / rel_s;
      if (ru > 1.0) ru = 1.0;
      env = t->gain * pow(ENV_FLOOR / t->gain, ru);
    }

    out[i] += (float)(filtered * env * MASTER_GAIN);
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

  /* Exact recipes from sound.play() in src/scripts/launcher.ts. */
  ui_tone_spec tones[3];
  int tone_count = 0;

  switch (kind) {
    case DP_UI_SND_MOVE:
      tones[tone_count++] = (ui_tone_spec){ 659.25, 0.0, UI_WAVE_TRIANGLE, 0.0, 0.11, 0.09, 0.0 };
      tones[tone_count++] = (ui_tone_spec){ 1318.51, 0.0, UI_WAVE_SINE, 0.0, 0.06, 0.025, 0.0 };
      break;
    case DP_UI_SND_OPEN:
      tones[tone_count++] = (ui_tone_spec){ 659.25, 0.0, UI_WAVE_TRIANGLE, 0.0, 0.12, 0.07, 0.0 };
      tones[tone_count++] = (ui_tone_spec){ 987.77, 0.0, UI_WAVE_TRIANGLE, 0.06, 0.16, 0.07, 0.0 };
      break;
    case DP_UI_SND_CLOSE:
      tones[tone_count++] = (ui_tone_spec){ 987.77, 0.0, UI_WAVE_TRIANGLE, 0.0, 0.09, 0.06, 0.0 };
      tones[tone_count++] = (ui_tone_spec){ 659.25, 0.0, UI_WAVE_TRIANGLE, 0.05, 0.13, 0.06, 0.0 };
      break;
    case DP_UI_SND_TICK:
      tones[tone_count++] = (ui_tone_spec){ 1318.51, 0.0, UI_WAVE_SQUARE, 0.0, 0.04, 0.035, 3000.0 };
      break;
    case DP_UI_SND_EDGE:
      tones[tone_count++] = (ui_tone_spec){ 150.0, 92.0, UI_WAVE_SINE, 0.0, 0.14, 0.20, 0.0 };
      break;
    case DP_UI_SND_EMPTY:
      tones[tone_count++] = (ui_tone_spec){ 196.0, 130.0, UI_WAVE_SQUARE, 0.0, 0.11, 0.05, 900.0 };
      break;
    case DP_UI_SND_FILTER_NEXT:
      tones[tone_count++] = (ui_tone_spec){ 659.25, 0.0, UI_WAVE_SQUARE, 0.0, 0.07, 0.06, 2400.0 };
      tones[tone_count++] = (ui_tone_spec){ 987.77, 0.0, UI_WAVE_SQUARE, 0.055, 0.09, 0.06, 2400.0 };
      break;
    case DP_UI_SND_FILTER_PREV:
      tones[tone_count++] = (ui_tone_spec){ 987.77, 0.0, UI_WAVE_SQUARE, 0.0, 0.07, 0.06, 2400.0 };
      tones[tone_count++] = (ui_tone_spec){ 659.25, 0.0, UI_WAVE_SQUARE, 0.055, 0.09, 0.06, 2400.0 };
      break;
    case DP_UI_SND_ON:
      tones[tone_count++] = (ui_tone_spec){ 523.25, 0.0, UI_WAVE_TRIANGLE, 0.0, 0.15, 0.08, 0.0 };
      tones[tone_count++] = (ui_tone_spec){ 659.25, 0.0, UI_WAVE_TRIANGLE, 0.06, 0.15, 0.08, 0.0 };
      tones[tone_count++] = (ui_tone_spec){ 783.99, 0.0, UI_WAVE_TRIANGLE, 0.12, 0.15, 0.08, 0.0 };
      break;
    case DP_UI_SND_OFF:
      tones[tone_count++] = (ui_tone_spec){ 783.99, 0.0, UI_WAVE_TRIANGLE, 0.0, 0.13, 0.07, 0.0 };
      tones[tone_count++] = (ui_tone_spec){ 523.25, 0.0, UI_WAVE_TRIANGLE, 0.06, 0.13, 0.07, 0.0 };
      break;
    default:
      tones[tone_count++] = (ui_tone_spec){ 659.25, 0.0, UI_WAVE_TRIANGLE, 0.0, 0.11, 0.09, 0.0 };
      break;
  }

  double total_s = 0.0;
  for (int k = 0; k < tone_count; k++) {
    double end_s = tones[k].start_s + tones[k].dur_s;
    if (end_s > total_s) total_s = end_s;
  }

  int count = (int)(sample_rate * total_s + 0.5);
  if (count > max_frames) count = max_frames;
  if (count <= 0) return 0;

  memset(out_l, 0, (size_t)count * sizeof(float));
  for (int k = 0; k < tone_count; k++) {
    mix_ui_tone(out_l, count, sample_rate, &tones[k]);
  }
  for (int i = 0; i < count; i++) {
    float s = out_l[i];
    if (s > 0.95f) s = 0.95f;
    if (s < -0.95f) s = -0.95f;
    out_l[i] = s;
    out_r[i] = s;
  }
  return count;
}
