/*
 * Pure-C11 Dreamports web-matching UI drawing primitives for native-resolution
 * framebuffers (page radial glow cache, 2px pixel-notched frames, keycaps,
 * switches, segmented controls, crisp pixel icons, and baked system icons).
 * Zero SDL3 headers.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_UI_DRAW_H
#define DREAMPORTS_LAUNCHER_UI_DRAW_H

#include "theme.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum dp_ui_icon_id {
  DP_ICON_BACK = 0,
  DP_ICON_SETTINGS = 1,
  DP_ICON_INFO = 2,
  DP_ICON_PROFILE = 3,
  DP_ICON_SEARCH = 4,
  DP_ICON_CLOSE = 5,
  DP_ICON_SOUND_ON = 6,
  DP_ICON_SOUND_OFF = 7,
  DP_ICON_PAD = 8,
  DP_ICON_LOCK = 9,
  DP_ICON_GET = 10,
  DP_ICON_TROPHY = 11,
  DP_ICON_COUNT = 12
} dp_ui_icon_id;

typedef struct dp_ui_bg_cache {
  uint32_t *pixels;
  int width;
  int height;
  dp_theme_mode mode;
  int valid;
} dp_ui_bg_cache;

void dp_ui_bg_cache_free(dp_ui_bg_cache *cache);

void dp_ui_fill_rect(uint32_t *fb, int fb_w, int fb_h, int x, int y, int w, int h, uint32_t rgba);
void dp_ui_blend_rect(uint32_t *fb, int fb_w, int fb_h, int x, int y, int w, int h, uint32_t rgba);
void dp_ui_draw_line_h(uint32_t *fb, int fb_w, int fb_h, int x, int y, int len, int thickness, uint32_t rgba);
void dp_ui_draw_line_v(uint32_t *fb, int fb_w, int fb_h, int x, int y, int len, int thickness, uint32_t rgba);
void dp_ui_draw_dashed_rect(uint32_t *fb, int fb_w, int fb_h, int x, int y, int w, int h, int thickness, int dash, uint32_t rgba);

/**
 * Fills `fb` (`w x h`) with `pal->page` plus the CSS radial `--page-glow` gradient.
 * Reuses cached pixels in O(1) when `(w, h, mode)` is unchanged.
 */
void dp_ui_draw_page_bg(
  uint32_t *fb,
  int w,
  int h,
  const dp_theme_palette *pal,
  dp_theme_mode mode,
  dp_ui_bg_cache *cache
);

/**
 * Draws the Dreamports pixel-notched frame (`[x, x+w) x [y, y+h)` interior filled
 * with `fill`, plus 4 outer border bars of `border_px` width leaving `border_px x border_px`
 * corners notched open). Pass `border_px <= 0` for fill only, or `fill & 0xFF000000 == 0` for border only.
 */
void dp_ui_draw_notched_box(
  uint32_t *fb,
  int fb_w,
  int fb_h,
  int x,
  int y,
  int w,
  int h,
  uint32_t fill,
  uint32_t border,
  int border_px
);

/** Draws a notched keycap hint pill at `(x, y)` and returns its outer content width (`>= 20`). */
int dp_ui_draw_keycap(
  uint32_t *fb,
  int fb_w,
  int fb_h,
  int x,
  int y,
  const char *label,
  const dp_theme_palette *pal,
  int active
);

/** Draws a 32x16 notched toggle switch with 12x12 sliding knob at `(x, y)`. */
void dp_ui_draw_switch(
  uint32_t *fb,
  int fb_w,
  int fb_h,
  int x,
  int y,
  int on,
  const dp_theme_palette *pal
);

/** Draws a notched multi-option segmented control at `(x, y, w, h)` with `count` segments. */
void dp_ui_draw_seg(
  uint32_t *fb,
  int fb_w,
  int fb_h,
  int x,
  int y,
  int w,
  int h,
  const char *const *labels,
  int count,
  int active_idx,
  const dp_theme_palette *pal
);

/** Draws a crisp SVG-matched pixel icon scaled by `scale` at `(x, y)`. */
void dp_ui_draw_pixel_icon(
  uint32_t *fb,
  int fb_w,
  int fb_h,
  int x,
  int y,
  int scale,
  dp_ui_icon_id icon,
  uint32_t rgba
);

/**
 * Draws the same pixel icon to fit `w` by `h` at `(x, y)`, each square of its drawing ending on the nearest
 * whole pixel: the site draws a 9 by 9 icon at 15, and a square is then 1 or 2 pixels.
 */
void dp_ui_draw_pixel_icon_fit(
  uint32_t *fb,
  int fb_w,
  int fb_h,
  int x,
  int y,
  int w,
  int h,
  dp_ui_icon_id icon,
  uint32_t rgba
);

/** Returns intrinsic grid width and height of `icon` (at `scale == 1`). */
void dp_ui_pixel_icon_size(dp_ui_icon_id icon, int *out_w, int *out_h);

/** Returns 1 if a baked 96x96 console icon exists for `console_id`, 0 otherwise. */
int dp_ui_has_system_icon(const char *console_id);

/**
 * Draws the baked monochrome system icon for `console_id` resized cleanly to `size x size`
 * and tinted with `pal->mk_b1 -> pal->mk_b2 -> pal->mk_b3` diagonal linear gradient.
 * Returns 1 if drawn, 0 if unknown `console_id`.
 */
int dp_ui_draw_system_icon(
  uint32_t *fb,
  int fb_w,
  int fb_h,
  int x,
  int y,
  int size,
  const char *console_id,
  const dp_theme_palette *pal
);

/** The same, drawn at `opacity` of 255, for a card that is seen through. */
int dp_ui_draw_system_icon_opacity(
  uint32_t *fb,
  int fb_w,
  int fb_h,
  int x,
  int y,
  int size,
  const char *console_id,
  const dp_theme_palette *pal,
  int opacity
);

#ifdef __cplusplus
}
#endif

#endif
