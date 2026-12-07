/*
 * Pure C11 Monocraft font renderer over baked glyph alpha atlases.
 * Zero SDL3 headers.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DP_LAUNCHER_FONT_H
#define DP_LAUNCHER_FONT_H

#include <stddef.h>
#include <stdint.h>

typedef enum dp_font_style {
  DP_FONT_SM = 0,
  DP_FONT_MD = 1,
  DP_FONT_MD_BOLD = 2,
  DP_FONT_LG_BOLD = 3,
  /* the main screen's sizes, named by their pixels: a letter of these is not a whole number of pixels wide */
  DP_FONT_11 = 4,
  DP_FONT_11_5 = 5,
  DP_FONT_12_BOLD = 6,
  DP_FONT_13_5 = 7,
  DP_FONT_13_5_BOLD = 8,
  DP_FONT_14 = 9,
  DP_FONT_14_BOLD = 10,
  DP_FONT_STYLE_COUNT = 11
} dp_font_style;

int dp_font_line_height(dp_font_style style);
int dp_font_measure(dp_font_style style, const char *utf8);
int dp_font_measure_n(dp_font_style style, const char *utf8, size_t max_bytes);

/* The width of one letter of `style` in pixels, which the site's rules call 1ch. */
double dp_font_ch(dp_font_style style);

void dp_font_draw(uint32_t *fb, int fb_w, int fb_h, int x, int y,
                  dp_font_style style, uint32_t rgba, const char *utf8);

void dp_font_draw_clipped(uint32_t *fb, int fb_w, int fb_h, int x, int y,
                          int max_w, dp_font_style style, uint32_t rgba,
                          const char *utf8);

int dp_font_draw_wrapped(uint32_t *fb, int fb_w, int fb_h, int x, int y,
                         int max_w, int max_lines, int line_gap,
                         dp_font_style style, uint32_t rgba, const char *utf8);

#endif
