/*
 * The drifting rows of pixel-art scenes behind the launcher, as dreamports.net shows them
 * (src/scripts/labels.ts, src/components/Labels.astro, src/styles/global.css): the same rows, the
 * same scenes in the same places (label_scenes.c), tinted the site's blue, fainter around the game,
 * each row gliding the other way from the one below it at the site's own pace.
 * Pure C11, zero SDL3 headers.
 *
 * SPDX-License-Identifier: MIT
 */

#include "labels_bg.h"

#include "label_scenes.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define LABEL_ROW_H DP_LABEL_SCENE_H
/* labels.ts SPEED: pixels a second */
#define LABEL_SPEED_PX 6
/* labels.ts waits this long after the window's size last changed before it draws the rows again, in milliseconds */
#define LABEL_SETTLE_MS 250

/* One row: its picture, tinted, and how it moves. */
typedef struct label_strip {
  int half;         /* the picture's width: the row's places together, shown again and again */
  uint32_t *pixels; /* half x LABEL_ROW_H, tinted */
  uint64_t period;  /* how long the row takes to move `half` pixels, in milliseconds */
  uint64_t ahead;   /* how far into that it starts, in milliseconds */
} label_strip;

struct dp_labels_bg {
  /* the size, the game's width and the theme the mask was made for */
  int w;
  int h;
  int card_w;
  int row_y;
  dp_theme_mode mode;
  int valid;

  /* the rows, counted from the bottom, and the size and theme they were drawn for */
  label_strip *strips;
  int rows;
  int rows_w;
  int rows_h;
  dp_theme_mode rows_mode;

  /* a size the rows are not yet drawn for, when the window last took it, and the clock at the last draw */
  int waiting;
  int want_w;
  int want_h;
  uint64_t changed_ms;
  uint64_t last_ms;

  uint8_t *alpha_mask; /* w * h: how much of the rows shows at each pixel (0..255) */
};

static uint8_t clamp_u8(float v) {
  if (v <= 0.0f) return 0u;
  if (v >= 255.0f) return 255u;
  return (uint8_t)(v + 0.5f);
}

/*
 * Labels.astro's filter: feComponentTransfer softens the contrast and lifts the colour, towards white in
 * light mode and the night blue in dark, and feColorMatrix gives half of it the sky blue's colour. A
 * filter's step keeps each part between 0 and 1, so the first step's result is held there before the second.
 */
static uint32_t tint_pixel_for_mode(uint8_t r, uint8_t g, uint8_t b, dp_theme_mode mode) {
  float slope = (mode == DP_THEME_MODE_DARK) ? 0.45f : 0.63f;
  float inter = (mode == DP_THEME_MODE_DARK) ? 0.10f : 0.385f;
  float fr = ((float)r / 255.0f) * slope + inter;
  float fg = ((float)g / 255.0f) * slope + inter;
  float fb = ((float)b / 255.0f) * slope + inter;
  if (fr > 1.0f) fr = 1.0f;
  if (fg > 1.0f) fg = 1.0f;
  if (fb > 1.0f) fb = 1.0f;

  float or_f = 0.65f * fr + 0.295f * fg + 0.055f * fb - 0.1005f;
  float og_f = 0.15f * fr + 0.795f * fg + 0.055f * fb + 0.0289f;
  float ob_f = 0.15f * fr + 0.295f * fg + 0.555f * fb + 0.1191f;

  uint8_t tr = clamp_u8(or_f * 255.0f);
  uint8_t tg = clamp_u8(og_f * 255.0f);
  uint8_t tb = clamp_u8(ob_f * 255.0f);
  return 0xFF000000u | ((uint32_t)tb << 16) | ((uint32_t)tg << 8) | (uint32_t)tr;
}

static void free_strips(label_strip *strips, int rows) {
  if (!strips) return;
  for (int r = 0; r < rows; r++) free(strips[r].pixels);
  free(strips);
}

/* Number.toFixed(2), in hundredths: the times labels.ts gives the browser are written to two places. */
static uint64_t hundredths(double seconds) {
  return (uint64_t)floor(seconds * 100.0 + 0.5);
}

/*
 * The rows of a window `w` x `h`, as labels.ts builds them with no label showing: the layout's places, a scene
 * or an invitation in each, softened as a whole, then tinted. Each row's track is twice its picture, and moves
 * one picture's width in `half / SPEED` seconds, starting `(r * 29) % seconds` into it.
 */
static int rebuild_rows(dp_labels_bg *bg, int w, int h, dp_theme_mode mode) {
  dp_label_rows *plan = dp_label_layout(w, h, 0, LABEL_ROW_H);
  label_strip *strips;
  if (!plan) return 0;
  strips = (label_strip *)calloc((size_t)plan->count, sizeof(label_strip));
  if (!strips) {
    dp_label_layout_free(plan);
    return 0;
  }
  for (int r = 0; r < plan->count; r++) {
    const dp_label_row *row = &plan->rows[r];
    size_t count = (size_t)row->half * (size_t)LABEL_ROW_H;
    uint8_t *rgba = (uint8_t *)malloc(count * 4u);
    double seconds = (double)row->half / (double)LABEL_SPEED_PX;
    strips[r].half = row->half;
    strips[r].pixels = (uint32_t *)malloc(count * sizeof(uint32_t));
    if (!rgba || !strips[r].pixels || !dp_label_row_picture(row, r, rgba)) {
      free(rgba);
      free_strips(strips, plan->count);
      dp_label_layout_free(plan);
      return 0;
    }
    for (size_t i = 0; i < count; i++) strips[r].pixels[i] = tint_pixel_for_mode(rgba[i * 4u], rgba[i * 4u + 1u], rgba[i * 4u + 2u], mode);
    free(rgba);
    strips[r].period = hundredths(seconds) * 10u;
    strips[r].ahead = hundredths(fmod((double)r * 29.0, seconds)) * 10u;
    if (strips[r].period == 0u) strips[r].period = 1u;
  }
  free_strips(bg->strips, bg->rows);
  bg->strips = strips;
  bg->rows = plan->count;
  bg->rows_w = w;
  bg->rows_h = h;
  bg->rows_mode = mode;
  dp_label_layout_free(plan);
  return 1;
}

/*
 * global.css .label-clear: the page's own background over the rows, through
 * radial-gradient(card_w * 1.6  53% at 50% row_y, 0.65 at 55% -> 0 at 100%), centred on the game's row,, and .label-track's opacity under
 * it. Each pixel is read at its middle, as a browser reads a gradient.
 */
static int rebuild_mask(dp_labels_bg *bg, int w, int h, int card_w, int row_y, dp_theme_mode mode) {
  size_t mask_px = (size_t)w * (size_t)h;
  uint8_t *new_mask = (uint8_t *)realloc(bg->alpha_mask, mask_px);
  if (!new_mask) return 0;
  bg->alpha_mask = new_mask;

  float base_o = (mode == DP_THEME_MODE_DARK) ? 0.30f : 0.32f;
  float rx = (float)(card_w > 0 ? card_w : 280) * 1.6f;
  float ry = (float)h * 0.53f;
  if (rx < 1.0f) rx = 1.0f;
  if (ry < 1.0f) ry = 1.0f;
  float cx = (float)w * 0.5f;
  float cy = (float)row_y;
  float inv_rx2 = 1.0f / (rx * rx);
  float inv_ry2 = 1.0f / (ry * ry);

  for (int y = 0; y < h; y++) {
    float dy = ((float)y + 0.5f) - cy;
    float dy2 = dy * dy * inv_ry2;
    uint8_t *mrow = bg->alpha_mask + (size_t)y * (size_t)w;
    for (int x = 0; x < w; x++) {
      float dx = ((float)x + 0.5f) - cx;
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
  bg->row_y = row_y;
  bg->mode = mode;
  bg->valid = 1;
  return 1;
}

dp_labels_bg *dp_labels_bg_create(void) {
  return (dp_labels_bg *)calloc(1u, sizeof(dp_labels_bg));
}

void dp_labels_bg_destroy(dp_labels_bg *bg) {
  if (!bg) return;
  free_strips(bg->strips, bg->rows);
  free(bg->alpha_mask);
  free(bg);
}

/*
 * Which column of a row's picture stands at the window's left edge, `ms` after the rows began to move. The
 * track is at 0 when its time starts and a whole picture to the left when it ends, for an even row
 * (@keyframes labels-left), and the other way round for an odd one (labels-right); it stands on whole pixels,
 * the one at or left of where it is. Calm motion has no animation, so every row stands at its start.
 */
static int strip_shift(const label_strip *s, int r, dp_motion_pref motion, uint64_t ms) {
  uint64_t half = (uint64_t)s->half;
  uint64_t into, moved;
  if (motion == DP_MOTION_CALM) return 0;
  into = (ms % s->period + s->ahead) % s->period;
  if (r % 2 == 0) {
    /* the track's left edge is at -half * into / period: the pixel at or left of it */
    moved = (half * into + s->period - 1u) / s->period;
    return (int)(moved % half);
  }
  /* the track's left edge is at -half + half * into / period */
  moved = (half * into) / s->period;
  return (int)((half - moved) % half);
}

void dp_labels_bg_draw(
  dp_labels_bg *bg,
  uint32_t *fb,
  int w,
  int h,
  int card_w,
  int row_y,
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

  /* the mask follows the window, the game and the theme at once, as the site's styles do */
  if (!bg->valid || bg->w != w || bg->h != h || bg->card_w != card_w || bg->row_y != row_y || bg->mode != mode) {
    if (!rebuild_mask(bg, w, h, card_w, row_y, mode)) {
      bg->valid = 0;
      return;
    }
  }

  /*
   * The rows are drawn again for a new theme at once. For a new size the site waits until the size has
   * stood still for a quarter of a second, showing the rows it has meanwhile, so a window being dragged
   * wider never draws them again at every step; with the clock standing still there is nothing to wait for.
   */
  if (!bg->strips || bg->rows_mode != mode) {
    if (!rebuild_rows(bg, w, h, mode)) return;
    bg->waiting = 0;
  } else if (bg->rows_w != w || bg->rows_h != h) {
    if (!bg->waiting || bg->want_w != w || bg->want_h != h) {
      bg->waiting = 1;
      bg->want_w = w;
      bg->want_h = h;
      bg->changed_ms = anim_ms;
    }
    if (bg->last_ms == anim_ms || anim_ms < bg->changed_ms || anim_ms - bg->changed_ms >= LABEL_SETTLE_MS) {
      if (!rebuild_rows(bg, w, h, mode)) return;
      bg->waiting = 0;
    }
  } else {
    bg->waiting = 0;
  }

  for (int r = 0; r < bg->rows; r++) {
    const label_strip *strip = &bg->strips[r];
    int hw = strip->half;
    int y_bot = h - r * LABEL_ROW_H;
    int y_top = y_bot - LABEL_ROW_H;
    int shift = strip_shift(strip, r, motion, anim_ms);
    int y0 = y_top < 0 ? 0 : y_top;
    int y1 = y_bot > h ? h : y_bot;
    for (int y = y0; y < y1; y++) {
      int sy = y - y_top;
      const uint32_t *srow = strip->pixels + (size_t)sy * (size_t)hw;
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
  bg->last_ms = anim_ms;
}
