/*
 * Dreamports light and dark palettes and theme resolution for the native
 * launcher. Zero SDL3 dependencies; MIT licensed.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_THEME_H
#define DREAMPORTS_LAUNCHER_THEME_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum dp_theme_pref {
  DP_THEME_SYSTEM = 0,
  DP_THEME_LIGHT = 1,
  DP_THEME_DARK = 2
} dp_theme_pref;

typedef enum dp_system_theme {
  DP_SYSTEM_THEME_UNKNOWN = 0,
  DP_SYSTEM_THEME_LIGHT = 1,
  DP_SYSTEM_THEME_DARK = 2
} dp_system_theme;

typedef enum dp_theme_mode {
  DP_THEME_MODE_LIGHT = 0,
  DP_THEME_MODE_DARK = 1
} dp_theme_mode;

/** Dreamports RGBA8888 (R in lowest byte) UI palette matching dreamports.net. */
typedef struct dp_theme_palette {
  uint32_t page;
  uint32_t paper;
  uint32_t hover;
  uint32_t line;
  uint32_t sky;
  uint32_t blue;
  uint32_t ink;
  uint32_t dim;
  uint32_t chip;
  uint32_t on_chip;
  uint32_t act;
  uint32_t on_act;
  uint32_t card;
  uint32_t card_dim;
  uint32_t focus;
  uint32_t ok;
  uint32_t warn;
  uint32_t err;
  uint32_t listen_bg;
  uint32_t listen_fg;
  uint32_t faint;
  uint32_t tint;
  uint32_t hollow;
  uint32_t page_glow;
  uint32_t mk_b1;
  uint32_t mk_b2;
  uint32_t mk_b3;
  float glow_o;
} dp_theme_palette;

/** Parses `"system"`, `"light"`, or `"dark"` (case-insensitive). Unknown values default to System (`*out_ok = 0`). */
dp_theme_pref dp_theme_pref_parse(const char *s, int *out_ok);

/** Returns canonical lowercase identifier (`"system"`, `"light"`, or `"dark"`). */
const char *dp_theme_pref_id(dp_theme_pref pref);

/** Returns display label (`"System"`, `"Light"`, or `"Dark"`). */
const char *dp_theme_pref_label(dp_theme_pref pref);

/** Cycles theme preference: System -> Light -> Dark -> System. */
dp_theme_pref dp_theme_pref_next(dp_theme_pref pref);

/** Parses `"light"`, `"dark"`, or `"unknown"` (case-insensitive). Unknown strings return UNKNOWN (`*out_ok = 0`). */
dp_system_theme dp_system_theme_parse(const char *s, int *out_ok);

/** Resolves effective Light or Dark mode from player preference and OS theme (unknown OS defaults cleanly to Light). */
dp_theme_mode dp_theme_resolve(dp_theme_pref pref, dp_system_theme sys_theme);

/** Returns the Dreamports RGBA palette for `mode`. */
const dp_theme_palette *dp_theme_palette_for(dp_theme_mode mode);

/** Extracts 8-bit RGB channels from an RGBA8888 little-endian color word. */
void dp_theme_rgba_to_rgb(uint32_t rgba, uint8_t *r, uint8_t *g, uint8_t *b);

/** Native game pixel scaling preference (`1x..4x`, largest integer fit, or stretched fit). */
typedef enum dp_display_scale {
  DP_DISPLAY_SCALE_LEGACY = 0,
  DP_DISPLAY_SCALE_1X = 1,
  DP_DISPLAY_SCALE_2X = 2,
  DP_DISPLAY_SCALE_3X = 3,
  DP_DISPLAY_SCALE_4X = 4,
  DP_DISPLAY_SCALE_AUTO = 5,
  DP_DISPLAY_SCALE_FIT = 6
} dp_display_scale;

/** Returns canonical lowercase identifier (`"1x"`, `"2x"`, `"3x"`, `"4x"`, `"auto"`, `"fit"`). */
const char *dp_display_scale_id(int scale);

/** Returns display label (`"1x"`, `"2x"`, `"3x"`, `"4x"`, `"Auto"`, `"Fit"`). */
const char *dp_display_scale_label(int scale);

/** Parses scale identifier or integer; unknown strings return DP_DISPLAY_SCALE_1X (`*out_ok = 0`). */
int dp_display_scale_parse(const char *s, int *out_ok);

/** Cycles display scale forward: 1x -> 2x -> 3x -> 4x -> Auto -> Fit -> 1x. */
int dp_display_scale_next(int scale);

/** Cycles display scale backward. */
int dp_display_scale_prev(int scale);

/**
 * Computes centered destination rectangle for `game_w x game_h` inside `win_w x win_h`
 * using `display_scale` (falling back to `integer_scale ? AUTO : FIT` when LEGACY).
 */
void dp_display_scale_rect(
  int win_w,
  int win_h,
  int game_w,
  int game_h,
  int display_scale,
  int integer_scale,
  float *out_x,
  float *out_y,
  float *out_w,
  float *out_h
);

/**
 * Computes dynamic widescreen frame dimensions for `(base_w, base_h)` up to `(max_w, max_h)`
 * inside `(win_w, win_h)` at the active display scale (matching Web `fitScreen()`).
 */
void dp_display_wideview_size(
  int win_w,
  int win_h,
  int base_w,
  int base_h,
  int max_w,
  int max_h,
  int display_scale,
  int integer_scale,
  int *out_w,
  int *out_h
);

#ifdef __cplusplus
}
#endif

#endif
