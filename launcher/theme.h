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

#ifdef __cplusplus
}
#endif

#endif
