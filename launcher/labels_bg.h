/*
 * Cached drifting blue-tinted pixel-art background rows matching
 * dreamports.net (src/components/Labels.astro and src/scripts/labels.ts).
 * Pure C11, zero SDL3 headers.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_LABELS_BG_H
#define DREAMPORTS_LAUNCHER_LABELS_BG_H

#include "mark.h"
#include "theme.h"
#include "ui_draw.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct dp_labels_bg dp_labels_bg;

dp_labels_bg *dp_labels_bg_create(void);
void dp_labels_bg_destroy(dp_labels_bg *bg);

/**
 * Draws the radial page-glow background and (when `show_rows != 0`) the cached
 * drifting 60px rows of the site's own scenes (label_scenes.c), cleared around the game: the clearing is
 * `card_w` * 1.6 wide and centred on the game's row, `row_y` from the top.
 */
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
);

#ifdef __cplusplus
}
#endif

#endif
