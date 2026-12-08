/*
 * Interactive pixel-font Report a Problem screen for the Dreamports native
 * launcher, styled to match launcher/settings_ui.c and src/styles/global.css.
 * Renders at native window resolution with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_REPORT_UI_H
#define DREAMPORTS_LAUNCHER_REPORT_UI_H

#include "mark.h"
#include "report.h"
#include "setup_ui.h"
#include "theme.h"
#include "ui_draw.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DP_REPORT_UI_WIDTH DP_SETUP_WIDTH
#define DP_REPORT_UI_HEIGHT DP_SETUP_HEIGHT

typedef enum dp_report_ui_action {
  DP_REPORT_ACT_NONE = 0,
  DP_REPORT_ACT_SAVE_FILE = 1,
  DP_REPORT_ACT_SEND = 2,
  DP_REPORT_ACT_BACK = 3,
  DP_REPORT_ACT_THEME = 4,
  DP_REPORT_ACT_SOUND = 5
} dp_report_ui_action;

typedef struct dp_report_ui {
  uint32_t pixels[DP_REPORT_UI_WIDTH * DP_REPORT_UI_HEIGHT];
  int vp_w;
  int vp_h;
  uint32_t *dyn_pixels;
  int dyn_cap;
  dp_ui_bg_cache bg_cache;
  dp_report_reason reason;
  int focus;
  int scroll_top;
  int max_scroll;
  int keyed;
  int in_session;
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
} dp_report_ui;

/** Initializes Report UI screen state cleanly. */
void dp_report_ui_init(dp_report_ui *ui, int in_session);

/** Frees any dynamic native-resolution framebuffer and cached background allocated on `ui`. */
void dp_report_ui_free(dp_report_ui *ui);

/** Sets the native viewport size (in pixels) used for subsequent renders and hit-testing. */
void dp_report_ui_set_viewport(dp_report_ui *ui, int w, int h);

/** Scrolls Report screen content by mouse wheel delta (`wheel_y > 0` scrolls up). */
int dp_report_ui_scroll_wheel(dp_report_ui *ui, int wheel_y);

/** Updates the active theme preference and resolved mode rendered on screen. */
void dp_report_ui_set_theme(dp_report_ui *ui, dp_theme_pref pref, dp_theme_mode mode);

/** Updates the active input hint mode (keys, controller, or touch). */
void dp_report_ui_set_input_mode(dp_report_ui *ui, dp_ui_input_mode mode);

/** Updates the shared top bar state (dolphin logo pose/colour, menu sounds, and controller indicator). */
void dp_report_ui_set_bar(
  dp_report_ui *ui,
  dp_logo_pose pose,
  dp_logo_colour colour,
  int menu_sounds,
  int pad_connected
);

/** Sets the status or error message shown near the bottom of the screen. */
void dp_report_ui_set_note(dp_report_ui *ui, const char *note, int is_error);

/** Renders the Report a Problem screen into `ui->pixels` (or viewport buffer) and fills `out_frame`. */
void dp_report_ui_render(
  dp_report_ui *ui,
  const dp_report_session *session,
  dp_frame *out_frame
);

/**
 * Handles one frame of keyboard, controller, and mouse input on the Report screen.
 * Returns one of `DP_REPORT_ACT_*`.
 */
int dp_report_ui_step_input(
  dp_report_ui *ui,
  uint32_t ui_keys,
  int mouse_x,
  int mouse_y,
  int mouse_clicked
);

#ifdef __cplusplus
}
#endif

#endif
