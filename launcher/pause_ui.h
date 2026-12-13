/*
 * Web-matching in-game pause/Settings overlay sheet for the Dreamports native
 * launcher (kit/gba/ui/settings.js, sheet.js, quit-view.js, styles/kit.css).
 * Renders at native window resolution over a blurred paused game frame with
 * zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_PAUSE_UI_H
#define DREAMPORTS_LAUNCHER_PAUSE_UI_H

#include "catalog.h"
#include "setup_ui.h"
#include "theme.h"
#include "touch_ui.h"
#include "ui_draw.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DP_PAUSE_WIDTH DP_SETUP_WIDTH
#define DP_PAUSE_HEIGHT DP_SETUP_HEIGHT

typedef enum dp_pause_view {
  DP_PAUSE_VIEW_SETTINGS = 0,
  DP_PAUSE_VIEW_QUIT = 1
} dp_pause_view;

typedef enum dp_pause_ui_action {
  DP_PAUSE_ACT_NONE = 0,
  DP_PAUSE_ACT_RESUME = 1,
  DP_PAUSE_ACT_QUIT = 2,
  DP_PAUSE_ACT_CONTROLS = 3,
  DP_PAUSE_ACT_ACHIEVEMENTS = 4,
  DP_PAUSE_ACT_VIEWER = 5,
  DP_PAUSE_ACT_REPORT = 6,
  DP_PAUSE_ACT_LAUNCHER_SETTINGS = 7,
  DP_PAUSE_ACT_TOGGLE_EXTRA = 8,
  DP_PAUSE_ACT_TOGGLE_SOUND = 9,
  DP_PAUSE_ACT_TOGGLE_INT_SCALE = 10,
  DP_PAUSE_ACT_OPACITY = 11
} dp_pause_ui_action;

typedef struct dp_pause_extra_item {
  char id[64];
  char name[96];
  char description[160];
  int available;
  int enabled;
} dp_pause_extra_item;

typedef struct dp_pause_ui {
  uint32_t pixels[DP_PAUSE_WIDTH * DP_PAUSE_HEIGHT];
  int vp_w;
  int vp_h;
  uint32_t *dyn_pixels;
  int dyn_cap;

  uint32_t *game_bg;
  int game_w;
  int game_h;
  uint32_t *bg_cache;
  int bg_w;
  int bg_h;
  int bg_mode;
  int bg_int_scale;
  int bg_valid;

  dp_pause_view view;
  int focus;
  int return_focus;
  int keyed;
  int hover_x;
  int hover_y;
  int mouse_down;
  int scroll_top;
  int max_scroll;

  int has_achievements;
  int earned_achievements;
  int total_achievements;
  int has_viewer;

  dp_pause_extra_item extras[DP_CATALOG_MAX_EXTRAS];
  uint32_t extra_count;

  int sound_on;
  int integer_scale;
  int touch_opacity;

  char note[256];
  int note_is_error;
  uint32_t note_ms;

  dp_theme_pref theme_pref;
  dp_theme_mode theme_mode;
  dp_ui_input_mode input_mode;
  int pad_connected;
} dp_pause_ui;

/** Initializes in-game Settings sheet state cleanly. */
void dp_pause_ui_init(dp_pause_ui *ui);

/** Frees dynamic buffers owned by `ui`. */
void dp_pause_ui_free(dp_pause_ui *ui);

/** Sets the native viewport size (in pixels) used for rendering and hit-testing. */
void dp_pause_ui_set_viewport(dp_pause_ui *ui, int w, int h);

/** Captures the paused game's framebuffer to blur softly behind the sheet. */
void dp_pause_ui_set_game_frame(dp_pause_ui *ui, const uint32_t *pixels, int width, int height, int stride_pixels);

/** Populates extras from `copies` (and `info->extras` descriptions) for live in-game toggling. */
void dp_pause_ui_set_extras(dp_pause_ui *ui, const dp_module_info *info, const dp_copies_state *copies);

/** Updates the active theme preference and resolved mode rendered on screen. */
void dp_pause_ui_set_theme(dp_pause_ui *ui, dp_theme_pref pref, dp_theme_mode mode);

/** Updates the active input hint mode (keys, controller, or touch) and controller indicator. */
void dp_pause_ui_set_input_mode(dp_pause_ui *ui, dp_ui_input_mode mode, int pad_connected);

/** Sets a short status or error message inside the sheet. */
void dp_pause_ui_set_note(dp_pause_ui *ui, const char *note, int is_error);

/** Updates hover coordinates and pressed state for clickable sheet rows/buttons. */
void dp_pause_ui_set_mouse(dp_pause_ui *ui, int mouse_x, int mouse_y, int mouse_down);

/** Advances note timer by `dt_ms` milliseconds. */
void dp_pause_ui_tick(dp_pause_ui *ui, uint32_t dt_ms);

/** Scrolls overflowing sheet content via mouse wheel or right stick (`wheel_y > 0` scrolls up). */
int dp_pause_ui_scroll_wheel(dp_pause_ui *ui, int wheel_y);

/**
 * Handles navigation, slider adjustment, back/close, and mouse clicks.
 * Returns one of `dp_pause_ui_action`; when `DP_PAUSE_ACT_TOGGLE_EXTRA` is returned,
 * writes the extra index into `*out_extra_idx`.
 */
int dp_pause_ui_step_input(
  dp_pause_ui *ui,
  uint32_t ui_keys,
  int sheet_toggle,
  int mouse_x,
  int mouse_y,
  int mouse_clicked,
  int *out_extra_idx
);

/** Renders the blurred paused backdrop and Settings / Quit sheet into `out_frame`. */
void dp_pause_ui_render(dp_pause_ui *ui, dp_frame *out_frame);

#ifdef __cplusplus
}
#endif

#endif
