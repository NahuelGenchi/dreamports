/*
 * Interactive pixel-font Controls remapping screen for the Dreamports native
 * launcher, styled to match launcher/settings_ui.c and src/styles/global.css.
 * Renders at native window resolution with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_CONTROLS_UI_H
#define DREAMPORTS_LAUNCHER_CONTROLS_UI_H

#include "controls.h"
#include "mark.h"
#include "module.h"
#include "setup_ui.h"
#include "theme.h"
#include "ui_draw.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DP_CONTROLS_WIDTH DP_SETUP_WIDTH
#define DP_CONTROLS_HEIGHT DP_SETUP_HEIGHT

typedef enum dp_controls_action {
  DP_CONTROLS_ACT_NONE = 0,
  DP_CONTROLS_ACT_BACK = 1,
  DP_CONTROLS_ACT_THEME = 2,
  DP_CONTROLS_ACT_SOUND = 3
} dp_controls_action;

typedef struct dp_controls_ui {
  uint32_t pixels[DP_CONTROLS_WIDTH * DP_CONTROLS_HEIGHT];
  int vp_w;
  int vp_h;
  uint32_t *dyn_pixels;
  int dyn_cap;
  dp_ui_bg_cache bg_cache;
  int focus_row;
  int focus_col;
  int scroll_top;
  int max_scroll;
  int listening;
  int dirty;
  int keyed;
  int prev_mouse_x;
  int prev_mouse_y;
  int hover_x;
  int hover_y;
  char note[256];
  int note_is_error;
  dp_theme_pref theme_pref;
  dp_theme_mode theme_mode;
  dp_ui_input_mode input_mode;
  dp_logo_pose logo_pose;
  dp_logo_colour logo_colour;
  int menu_sounds;
  int pad_connected;
} dp_controls_ui;

/** Initializes controls remapping UI state for `cc`. */
void dp_controls_ui_init(dp_controls_ui *ui, const dp_console_controls *cc);

/** Frees any dynamic native-resolution framebuffer and cached background allocated on `ui`. */
void dp_controls_ui_free(dp_controls_ui *ui);

/** Sets the native viewport size (in pixels) used for subsequent renders and hit-testing. */
void dp_controls_ui_set_viewport(dp_controls_ui *ui, int w, int h);

/** Scrolls visible controls rows by mouse wheel delta (`wheel_y > 0` scrolls up). */
int dp_controls_ui_scroll_wheel(dp_controls_ui *ui, const dp_console_controls *cc, int wheel_y);

/** Updates the active theme preference and resolved mode rendered on screen. */
void dp_controls_ui_set_theme(dp_controls_ui *ui, dp_theme_pref pref, dp_theme_mode mode);

/** Updates the active input hint mode (keys, controller, or touch). */
void dp_controls_ui_set_input_mode(dp_controls_ui *ui, dp_ui_input_mode mode);

/** Updates the shared top bar state (dolphin logo pose/colour, menu sounds, and controller indicator). */
void dp_controls_ui_set_bar(
  dp_controls_ui *ui,
  dp_logo_pose pose,
  dp_logo_colour colour,
  int menu_sounds,
  int pad_connected
);

/** Sets the footer status message shown on the controls screen. */
void dp_controls_ui_set_note(dp_controls_ui *ui, const char *note, int is_error);

/** Renders the per-button Keyboard/Controller grid, Reset defaults, and Back buttons. */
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
