/*
 * Cached drifting blue-tinted pixel-art background rows matching
 * dreamports.net (src/components/Labels.astro and src/scripts/labels.ts).
 * Pure C11, zero SDL3 headers.
 *
 * SPDX-License-Identifier: MIT
 */

#include "labels_bg.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define LABEL_ROW_H 60
#define LABEL_TILE_W 240
#define LABEL_SPEED_PX 6

struct dp_labels_bg {
  int w;
  int h;
  int card_w;
  dp_theme_mode mode;
  int valid;

  int rows;
  int half_w;
  uint32_t *strips;    /* rows * LABEL_ROW_H * half_w tinted RGBA pixels */
  uint8_t *alpha_mask; /* w * h effective per-pixel opacity (0..255) */
};

static uint32_t xorshift32(uint32_t *s) {
  uint32_t x = *s;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  *s = x ? x : 1u;
  return *s;
}

static int rng_range(uint32_t *s, int lo, int hi) {
  if (hi <= lo) return lo;
  return lo + (int)(xorshift32(s) % (uint32_t)(hi - lo + 1));
}

static float bayer4(int x, int y) {
  static const uint8_t B[16] = {
    0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5
  };
  return ((float)B[((y & 3) << 2) | (x & 3)] + 0.5f) / 16.0f;
}

static uint8_t clamp_u8(float v) {
  if (v <= 0.0f) return 0u;
  if (v >= 255.0f) return 255u;
  return (uint8_t)(v + 0.5f);
}

/* Exact Labels.astro SVG filter: feComponentTransfer + blue feColorMatrix. */
static uint32_t tint_pixel_for_mode(uint8_t r, uint8_t g, uint8_t b, dp_theme_mode mode) {
  float slope = (mode == DP_THEME_MODE_DARK) ? 0.45f : 0.63f;
  float inter = (mode == DP_THEME_MODE_DARK) ? 0.10f : 0.385f;
  float fr = ((float)r / 255.0f) * slope + inter;
  float fg = ((float)g / 255.0f) * slope + inter;
  float fb = ((float)b / 255.0f) * slope + inter;

  float or_f = 0.65f * fr + 0.295f * fg + 0.055f * fb - 0.1005f;
  float og_f = 0.15f * fr + 0.795f * fg + 0.055f * fb + 0.0289f;
  float ob_f = 0.15f * fr + 0.295f * fg + 0.555f * fb + 0.1191f;

  uint8_t tr = clamp_u8(or_f * 255.0f);
  uint8_t tg = clamp_u8(og_f * 255.0f);
  uint8_t tb = clamp_u8(ob_f * 255.0f);
  return 0xFF000000u | ((uint32_t)tb << 16) | ((uint32_t)tg << 8) | (uint32_t)tr;
}

static void put_tile_px(uint32_t *tile, int tw, int x, int y, uint32_t rgb) {
  if (x < 0 || x >= tw || y < 0 || y >= LABEL_ROW_H) return;
  tile[y * tw + x] = rgb;
}

static void fill_tile_rect(uint32_t *tile, int tw, int x, int y, int rw, int rh, uint32_t rgb) {
  for (int yy = y; yy < y + rh; yy++) {
    for (int xx = x; xx < x + rw; xx++) put_tile_px(tile, tw, xx, yy, rgb);
  }
}

static void draw_cloud(uint32_t *tile, int tw, int cx, int cy, int rad, uint32_t c_hi, uint32_t c_lo) {
  for (int dy = -rad; dy <= rad / 2; dy++) {
    for (int dx = -rad * 2; dx <= rad * 2; dx++) {
      float u = (float)dx / (float)(rad * 2);
      float v = (float)dy / (float)rad;
      if (u * u + v * v <= 1.0f) {
        put_tile_px(tile, tw, cx + dx, cy + dy, (dy > 0) ? c_lo : c_hi);
      }
    }
  }
}

static void draw_scene_tile(uint32_t *tile, int tw, int kind, uint32_t seed) {
  static const uint32_t SKY_DAY[5] = { 0x2F6FD6u, 0x4A8BE6u, 0x78B0F3u, 0xADDAFFu, 0xE0F4FFu };
  static const uint32_t SKY_GOLD[5] = { 0x4B66C0u, 0x7E8CD6u, 0xCFA0C2u, 0xFFC99Bu, 0xFFF0CFu };
  static const uint32_t SKY_NIGHT[5] = { 0x101C48u, 0x1D2E6Au, 0x2F468Cu, 0x4862A8u, 0x6A84C4u };
  static const uint32_t WATER_PAL[5] = { 0xBFE6FFu, 0x6FBDF1u, 0x3F95DCu, 0x2B72BFu, 0x1D5296u };

  uint32_t s = seed ? seed : 0x9E3779B9u;
  int sc = kind % 5;
  int hz = rng_range(&s, 28, 36);

  if (sc == 4) {
    /* Soft handheld sky + geometric blueprint checker strip */
    for (int y = 0; y < LABEL_ROW_H; y++) {
      uint32_t base = ((y / 12) < 4) ? SKY_DAY[y / 12] : SKY_DAY[4];
      for (int x = 0; x < tw; x++) {
        uint32_t c = (((x / 12) + (y / 12)) & 1) ? base : 0xCDE3F8u;
        put_tile_px(tile, tw, x, y, c);
      }
    }
    fill_tile_rect(tile, tw, 12, 18, tw - 24, 24, 0xEEF7FFu);
    fill_tile_rect(tile, tw, 24, 26, tw / 3, 8, 0x8FD1FFu);
    fill_tile_rect(tile, tw, tw / 2 + 12, 24, tw / 4, 12, 0x78B0F3u);
    return;
  }

  const uint32_t *sky = (sc == 2) ? SKY_NIGHT : ((sc == 3) ? SKY_GOLD : SKY_DAY);
  for (int y = 0; y < hz; y++) {
    float fy = (float)y / (float)(hz > 0 ? hz : 1) * 4.0f;
    int idx = (int)fy;
    if (idx > 3) idx = 3;
    float frac = fy - (float)idx;
    for (int x = 0; x < tw; x++) {
      uint32_t c = (frac > bayer4(x, y)) ? sky[idx + 1] : sky[idx];
      put_tile_px(tile, tw, x, y, c);
    }
  }

  if (sc == 2) {
    /* Night ridge with crescent moon and twinkling stars */
    int mx = rng_range(&s, 24, tw - 24);
    for (int dy = -6; dy <= 6; dy++) {
      for (int dx = -6; dx <= 6; dx++) {
        if (dx * dx + dy * dy <= 36 && (dx - 3) * (dx - 3) + (dy + 1) * (dy + 1) > 25) {
          put_tile_px(tile, tw, mx + dx, 13 + dy, 0xFFFBE6u);
        }
      }
    }
    /*
     * Each draw is named, last first: C leaves the order a call's own words are worked out in to the
     * compiler, and Intel's and ARM's took opposite ones, so the stars, clouds and waves stood elsewhere.
     */
    for (int i = 0; i < 18; i++) {
      int star_y = rng_range(&s, 2, hz - 4);
      int star_x = rng_range(&s, 2, tw - 3);
      put_tile_px(tile, tw, star_x, star_y, 0xFFFFFFu);
    }
  } else {
    int sx = rng_range(&s, 28, tw - 28);
    int sy = rng_range(&s, 7, hz - 8);
    for (int dy = -5; dy <= 5; dy++) {
      for (int dx = -5; dx <= 5; dx++) {
        if (dx * dx + dy * dy <= 25) put_tile_px(tile, tw, sx + dx, sy + dy, 0xFFFDF0u);
      }
    }
    int nc = rng_range(&s, 2, 3);
    for (int c = 0; c < nc; c++) {
      int cloud_rad = rng_range(&s, 6, 10);
      int cloud_y = rng_range(&s, 7, hz - 6);
      int cloud_x = rng_range(&s, 18, tw - 18);
      draw_cloud(tile, tw, cloud_x, cloud_y, cloud_rad, 0xFFFFFFu, 0xC4D6F0u);
    }
  }

  if (sc == 0 || sc == 3) {
    /* Ocean water + gentle waves + horizon boat silhouette */
    for (int y = hz; y < LABEL_ROW_H; y++) {
      float fy = (float)(y - hz) / (float)(LABEL_ROW_H - hz) * 4.0f;
      int idx = (int)fy;
      if (idx > 3) idx = 3;
      float frac = fy - (float)idx;
      for (int x = 0; x < tw; x++) {
        uint32_t c = (frac > bayer4(x, y)) ? WATER_PAL[idx + 1] : WATER_PAL[idx];
        put_tile_px(tile, tw, x, y, c);
      }
    }
    for (int wv = 0; wv < 9; wv++) {
      int wave_w = rng_range(&s, 8, 16);
      int wave_y = rng_range(&s, hz + 3, LABEL_ROW_H - 3);
      int wave_x = rng_range(&s, 4, tw - 20);
      fill_tile_rect(tile, tw, wave_x, wave_y, wave_w, 1, 0xEEF8FFu);
    }
    int bx = rng_range(&s, 40, tw - 50);
    for (int i = 0; i < 8; i++) fill_tile_rect(tile, tw, bx - i / 2, hz - 9 + i, 1 + i / 2, 1, 0xFBF6EAu);
    fill_tile_rect(tile, tw, bx - 5, hz - 1, 10, 2, 0x8A4A3Au);
  } else {
    /* Layered rolling hills and pixel pine treeline */
    float p1 = (float)(xorshift32(&s) & 255u) * 0.04f;
    float p2 = (float)(xorshift32(&s) & 255u) * 0.04f;
    uint32_t h1 = (sc == 2) ? 0x263A66u : 0x80BC7Cu;
    uint32_t h2 = (sc == 2) ? 0x162448u : 0x3C8C3Eu;
    for (int x = 0; x < tw; x++) {
      int y_far = hz - 4 + (int)(sinf((float)x * 0.04f + p1) * 5.0f);
      int y_near = hz + 4 + (int)(cosf((float)x * 0.06f + p2) * 4.0f);
      for (int y = y_far; y < y_near && y < LABEL_ROW_H; y++) {
        if (y >= 0) put_tile_px(tile, tw, x, y, h1);
      }
      for (int y = y_near; y < LABEL_ROW_H; y++) {
        if (y >= 0) put_tile_px(tile, tw, x, y, h2);
      }
    }
    for (int tx = 10; tx < tw - 10; tx += rng_range(&s, 18, 30)) {
      int top = hz + 2 - rng_range(&s, 4, 10);
      for (int tier = 0; tier < 4; tier++) {
        fill_tile_rect(tile, tw, tx - tier - 1, top + tier * 3, tier * 2 + 3, 3,
                       (sc == 2) ? 0x0E1838u : 0x2E7046u);
      }
    }
  }
}

static int rebuild_cache(dp_labels_bg *bg, int w, int h, int card_w, dp_theme_mode mode) {
  int rows = (h + LABEL_ROW_H - 1) / LABEL_ROW_H;
  if (rows < 1) rows = 1;
  int ntiles = (w + LABEL_TILE_W) / LABEL_TILE_W;
  if (ntiles < 2) ntiles = 2;
  int half_w = ntiles * LABEL_TILE_W;

  size_t strip_px = (size_t)rows * (size_t)LABEL_ROW_H * (size_t)half_w;
  size_t mask_px = (size_t)w * (size_t)h;
  uint32_t *new_strips = (uint32_t *)realloc(bg->strips, strip_px * sizeof(uint32_t));
  if (!new_strips) return 0;
  bg->strips = new_strips;
  uint8_t *new_mask = (uint8_t *)realloc(bg->alpha_mask, mask_px);
  if (!new_mask) return 0;
  bg->alpha_mask = new_mask;

  uint32_t *tile = (uint32_t *)malloc((size_t)LABEL_TILE_W * (size_t)LABEL_ROW_H * sizeof(uint32_t));
  if (!tile) return 0;

  for (int r = 0; r < rows; r++) {
    uint32_t *dst_row_base = bg->strips + (size_t)r * (size_t)LABEL_ROW_H * (size_t)half_w;
    for (int t = 0; t < ntiles; t++) {
      uint32_t seed = ((uint32_t)(r + 1) * 73856093u) ^ ((uint32_t)(t + 1) * 19349663u) ^ 0xA511E9B3u;
      int kind = (r * 3 + t * 2) % 5;
      draw_scene_tile(tile, LABEL_TILE_W, kind, seed);
      for (int y = 0; y < LABEL_ROW_H; y++) {
        uint32_t *dst = dst_row_base + (size_t)y * (size_t)half_w + (size_t)t * (size_t)LABEL_TILE_W;
        const uint32_t *src = tile + (size_t)y * (size_t)LABEL_TILE_W;
        for (int x = 0; x < LABEL_TILE_W; x++) {
          uint32_t c = src[x];
          dst[x] = tint_pixel_for_mode(
            (uint8_t)((c >> 16) & 0xFFu),
            (uint8_t)((c >> 8) & 0xFFu),
            (uint8_t)(c & 0xFFu),
            mode
          );
        }
      }
    }
  }
  free(tile);

  /* global.css .label-clear: radial-gradient(card_w * 1.6  53% at 50% 50%, 0.65 at 55% -> 0 at 100%). */
  float base_o = (mode == DP_THEME_MODE_DARK) ? 0.30f : 0.32f;
  float rx = (float)(card_w > 0 ? card_w : 280) * 1.6f;
  float ry = (float)h * 0.53f;
  if (rx < 1.0f) rx = 1.0f;
  if (ry < 1.0f) ry = 1.0f;
  float cx = (float)w * 0.5f;
  float cy = (float)h * 0.5f;
  float inv_rx2 = 1.0f / (rx * rx);
  float inv_ry2 = 1.0f / (ry * ry);

  for (int y = 0; y < h; y++) {
    float dy = (float)y - cy;
    float dy2 = dy * dy * inv_ry2;
    uint8_t *mrow = bg->alpha_mask + (size_t)y * (size_t)w;
    for (int x = 0; x < w; x++) {
      float dx = (float)x - cx;
      float d2 = dx * dx * inv_rx2 + dy2;
      float clear_a = 0.0f;
      if (d2 < 1.0f) {
        float d = sqrtf(d2);
        if (d <= 0.55f) clear_a = 0.65f;
        else clear_a = 0.65f * (1.0f - (d - 0.55f) / 0.45f);
      }
      float eff = base_o * (1.0f - clear_a);
      int ia = (int)(eff * 255.0f + 0.5f);
      mrow[x] = (uint8_t)(ia < 0 ? 0 : (ia > 255 ? 255 : ia));
    }
  }

  bg->w = w;
  bg->h = h;
  bg->card_w = card_w;
  bg->mode = mode;
  bg->rows = rows;
  bg->half_w = half_w;
  bg->valid = 1;
  return 1;
}

dp_labels_bg *dp_labels_bg_create(void) {
  return (dp_labels_bg *)calloc(1u, sizeof(dp_labels_bg));
}

void dp_labels_bg_destroy(dp_labels_bg *bg) {
  if (!bg) return;
  free(bg->strips);
  free(bg->alpha_mask);
  free(bg);
}

void dp_labels_bg_draw(
  dp_labels_bg *bg,
  uint32_t *fb,
  int w,
  int h,
  int card_w,
  const dp_theme_palette *pal,
  dp_theme_mode mode,
  dp_motion_pref motion,
  uint64_t anim_ms,
  int show_rows,
  dp_ui_bg_cache *bg_cache
) {
  if (!fb || w <= 0 || h <= 0 || !pal) return;
  dp_ui_draw_page_bg(fb, w, h, pal, mode, bg_cache);
  if (!show_rows || !bg) return;

  if (!bg->valid || bg->w != w || bg->h != h || bg->card_w != card_w || bg->mode != mode) {
    if (!rebuild_cache(bg, w, h, card_w, mode)) return;
  }

  double secs = (motion == DP_MOTION_CALM) ? 0.0 : ((double)anim_ms / 1000.0);
  int hw = bg->half_w;
  if (hw <= 0) return;

  for (int r = 0; r < bg->rows; r++) {
    int y_bot = h - r * LABEL_ROW_H;
    int y_top = y_bot - LABEL_ROW_H;
    int off_base = (r * 29 * LABEL_SPEED_PX) % hw;
    int travel = ((int)(secs * (double)LABEL_SPEED_PX) + off_base) % hw;
    int shift = (r % 2 == 0) ? travel : ((hw - travel) % hw);

    const uint32_t *row_strip = bg->strips + (size_t)r * (size_t)LABEL_ROW_H * (size_t)hw;
    int y0 = y_top < 0 ? 0 : y_top;
    int y1 = y_bot > h ? h : y_bot;
    for (int y = y0; y < y1; y++) {
      int sy = y - y_top;
      const uint32_t *srow = row_strip + (size_t)sy * (size_t)hw;
      const uint8_t *arow = bg->alpha_mask + (size_t)y * (size_t)w;
      uint32_t *drow = fb + (size_t)y * (size_t)w;
      int sx = shift;
      for (int x = 0; x < w; x++) {
        uint32_t a = arow[x];
        if (a > 0u) {
          uint32_t sp = srow[sx];
          uint32_t dp = drow[x];
          uint32_t inv = 256u - a;
          uint32_t rr = (((sp & 0xFFu) * a) + ((dp & 0xFFu) * inv)) >> 8;
          uint32_t gg = ((((sp >> 8) & 0xFFu) * a) + (((dp >> 8) & 0xFFu) * inv)) >> 8;
          uint32_t bb = ((((sp >> 16) & 0xFFu) * a) + (((dp >> 16) & 0xFFu) * inv)) >> 8;
          drow[x] = 0xFF000000u | (bb << 16) | (gg << 8) | rr;
        }
        if (++sx >= hw) sx = 0;
      }
    }
  }
}
