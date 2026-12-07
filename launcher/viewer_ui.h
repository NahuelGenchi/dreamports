/*
 * Interactive pixel-font split-pane Asset Viewer UI for the Dreamports native
 * launcher. Renders at native window resolution (defaulting to 640x400) with zero SDL3 headers.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_VIEWER_UI_H
#define DREAMPORTS_LAUNCHER_VIEWER_UI_H

#include "setup_ui.h"
#include "theme.h"
#include "ui_draw.h"
#include "viewer.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DP_VIEWER_UI_WIDTH DP_SETUP_WIDTH
#define DP_VIEWER_UI_HEIGHT DP_SETUP_HEIGHT

typedef enum dp_viewer_ui_action {
  DP_VIEWER_ACT_NONE = 0,
  DP_VIEWER_ACT_BACK = 1,
  DP_VIEWER_ACT_THEME = 2,
  DP_VIEWER_ACT_PICK_FILE = 3,
  DP_VIEWER_ACT_TOGGLE_PLAY = 4,
  DP_VIEWER_ACT_STOP_AUDIO = 5,
  DP_VIEWER_ACT_UPDATE_SHEET = 6
} dp_viewer_ui_action;

typedef struct dp_viewer_ui {
  uint32_t pixels[DP_VIEWER_UI_WIDTH * DP_VIEWER_UI_HEIGHT];
  int vp_w;
  int vp_h;
  uint32_t *dyn_pixels;
  int dyn_cap;
  dp_ui_bg_cache bg_cache;
  int part_idx;
  int part_scroll;
  int fact_scroll;
  int zoom;
  int pic_scroll_x;
  int pic_scroll_y;
  int sound_idx;
  int sound_scroll;
  int playing_sound;
  int palette_idx;
  int bpp_mode;
  uint32_t offset_page;
  int prev_mouse_x;
  int prev_mouse_y;
  int hover_x;
  int hover_y;
  char note[256];
  int note_is_error;
  dp_theme_pref theme_pref;
  dp_theme_mode theme_mode;
  dp_ui_input_mode input_mode;
} dp_viewer_ui;

/** Initializes Asset Viewer UI state cleanly. */
void dp_viewer_ui_init(dp_viewer_ui *ui, const dp_viewer_doc *doc);

/** Frees any dynamic native-resolution framebuffer and cached background allocated on `ui`. */
void dp_viewer_ui_free(dp_viewer_ui *ui);

/** Sets the native viewport size (in pixels) used for subsequent renders and hit-testing. */
void dp_viewer_ui_set_viewport(dp_viewer_ui *ui, int w, int h);

/** Updates the active theme preference and resolved mode rendered on screen. */
void dp_viewer_ui_set_theme(dp_viewer_ui *ui, dp_theme_pref pref, dp_theme_mode mode);

/** Updates the active input hint mode (keys, controller, or touch). */
void dp_viewer_ui_set_input_mode(dp_viewer_ui *ui, dp_ui_input_mode mode);

/** Sets the footer status message rendered on the Asset Viewer screen. */
void dp_viewer_ui_set_note(dp_viewer_ui *ui, const char *note, int is_error);

/** Marks which sound index is currently playing (`-1` when stopped). */
void dp_viewer_ui_set_playing(dp_viewer_ui *ui, int sound_index);

/** Renders the split-pane Asset Viewer at 640x400 RGBA into `ui->pixels` and fills `out_frame`. */
void dp_viewer_ui_render(
  dp_viewer_ui *ui,
  const dp_viewer_doc *doc,
  dp_frame *out_frame
);

/**
 * Handles one frame of keyboard, controller, mouse click, and wheel input on the
 * Asset Viewer screen. Returns one of `DP_VIEWER_ACT_*`.
 */
int dp_viewer_ui_step_input(
  dp_viewer_ui *ui,
  const dp_viewer_doc *doc,
  uint32_t ui_keys,
  int mouse_x,
  int mouse_y,
  int mouse_clicked,
  int mouse_wheel_y
);

#ifdef __cplusplus
}
#endif

#endif
