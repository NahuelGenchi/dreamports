/*
 * Interactive pixel-font Controls remapping screen for the Dreamports native
 * launcher. Renders directly to 640x400 RGBA pixels with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_CONTROLS_UI_H
#define DREAMPORTS_LAUNCHER_CONTROLS_UI_H

#include "controls.h"
#include "module.h"
#include "setup_ui.h"
#include "theme.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DP_CONTROLS_WIDTH DP_SETUP_WIDTH
#define DP_CONTROLS_HEIGHT DP_SETUP_HEIGHT

typedef enum dp_controls_action {
  DP_CONTROLS_ACT_NONE = 0,
  DP_CONTROLS_ACT_BACK = 1,
  DP_CONTROLS_ACT_THEME = 2
} dp_controls_action;

typedef struct dp_controls_ui {
  uint32_t pixels[DP_CONTROLS_WIDTH * DP_CONTROLS_HEIGHT];
  int focus_row;
  int focus_col;
  int scroll_top;
  int listening;
  int dirty;
  int prev_mouse_x;
  int prev_mouse_y;
  char note[256];
  int note_is_error;
  dp_theme_pref theme_pref;
  dp_theme_mode theme_mode;
} dp_controls_ui;

/** Initializes controls remapping UI state for `cc`. */
void dp_controls_ui_init(dp_controls_ui *ui, const dp_console_controls *cc);

/** Updates the active theme preference and resolved mode rendered on screen. */
void dp_controls_ui_set_theme(dp_controls_ui *ui, dp_theme_pref pref, dp_theme_mode mode);

/** Sets the footer status message shown on the controls screen. */
void dp_controls_ui_set_note(dp_controls_ui *ui, const char *note, int is_error);

/** Renders the per-button Keyboard/Controller grid, Reset defaults, and Back buttons at 640x400 RGBA. */
void dp_controls_ui_render(dp_controls_ui *ui, const dp_console_controls *cc, dp_frame *out_frame);

/**
 * Advances controls UI navigation, live rebind capture, conflict swapping, and
 * atomic persistence into `controls_path`. Returns DP_CONTROLS_ACT_BACK when closing.
 */
int dp_controls_ui_step_input(
  dp_controls_ui *ui,
  dp_controls_store *store,
  dp_console_controls *cc,
  const char *controls_path,
  uint32_t ui_keys,
  dp_key_code captured_key,
  dp_pad_code captured_pad,
  int mouse_x,
  int mouse_y,
  int mouse_clicked
);

#ifdef __cplusplus
}
#endif

#endif
