/*
 * Interactive pixel-font Trophies / Achievements screen and toast banner renderer
 * for the Dreamports native launcher. Renders at native window resolution
 * (defaulting to 640x400) with zero SDL3.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_ACHIEVEMENTS_UI_H
#define DREAMPORTS_LAUNCHER_ACHIEVEMENTS_UI_H

#include "achievements.h"
#include "catalog.h"
#include "setup_ui.h"
#include "theme.h"
#include "ui_draw.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DP_ACHIEVEMENTS_UI_WIDTH DP_SETUP_WIDTH
#define DP_ACHIEVEMENTS_UI_HEIGHT DP_SETUP_HEIGHT
#define DP_ACHIEVEMENT_TOAST_WIDTH 260
#define DP_ACHIEVEMENT_TOAST_HEIGHT 44

typedef enum dp_achievements_action {
  DP_ACHIEVEMENTS_ACT_NONE = 0,
  DP_ACHIEVEMENTS_ACT_BACK = 1,
  DP_ACHIEVEMENTS_ACT_THEME = 2
} dp_achievements_action;

typedef struct dp_achievements_ui {
  uint32_t pixels[DP_ACHIEVEMENTS_UI_WIDTH * DP_ACHIEVEMENTS_UI_HEIGHT];
  int vp_w;
  int vp_h;
  uint32_t *dyn_pixels;
  int dyn_cap;
  dp_ui_bg_cache bg_cache;
  int selected;
  int scroll;
  int focus_back;
  int focus_theme;
  int prev_mouse_x;
  int prev_mouse_y;
  int hover_x;
  int hover_y;
  dp_theme_pref theme_pref;
  dp_theme_mode theme_mode;
  dp_ui_input_mode input_mode;
} dp_achievements_ui;

/** Initializes selection and scroll state for the Achievements screen. */
void dp_achievements_ui_init(dp_achievements_ui *ui);

/** Frees any dynamic native-resolution framebuffer and cached background allocated on `ui`. */
void dp_achievements_ui_free(dp_achievements_ui *ui);

/** Sets the native viewport size (in pixels) used for subsequent renders and hit-testing. */
void dp_achievements_ui_set_viewport(dp_achievements_ui *ui, int w, int h);

/** Scrolls visible trophies by mouse wheel delta (`wheel_y > 0` scrolls up). */
int dp_achievements_ui_scroll_wheel(dp_achievements_ui *ui, const dp_catalog_game *game, int wheel_y);

/** Updates the theme preference and resolved mode rendered on screen. */
void dp_achievements_ui_set_theme(dp_achievements_ui *ui, dp_theme_pref pref, dp_theme_mode mode);

/** Updates the active input hint mode (keys, controller, or touch). */
void dp_achievements_ui_set_input_mode(dp_achievements_ui *ui, dp_ui_input_mode mode);

/**
 * Renders the 640x400 Achievements screen for `game` (using `game->achievements`
 * sorted/synced with `store` if `game` has any, or showing an empty state).
 */
void dp_achievements_ui_render(
  dp_achievements_ui *ui,
  const dp_catalog_game *game,
  const dp_achievements_store *store,
  dp_frame *out_frame
);

/**
 * Handles one frame of keyboard, controller, and mouse input on the Achievements
 * screen cleanly. Returns one of `DP_ACHIEVEMENTS_ACT_*`.
 */
int dp_achievements_ui_step_input(
  dp_achievements_ui *ui,
  const dp_catalog_game *game,
  uint32_t ui_keys,
  int mouse_x,
  int mouse_y,
  int mouse_clicked
);

/**
 * Renders an in-game trophy unlock notification toast into `pixels` (`width` x `height`,
 * expected DP_ACHIEVEMENT_TOAST_WIDTH x DP_ACHIEVEMENT_TOAST_HEIGHT) and fills `out_frame`.
 */
void dp_achievements_render_toast(
  const char *title,
  dp_theme_mode mode,
  uint32_t *pixels,
  int width,
  int height,
  dp_frame *out_frame
);

#ifdef __cplusplus
}
#endif

#endif
