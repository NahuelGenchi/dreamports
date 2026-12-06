/*
 * Interactive pixel-font Report a Problem screen for the Dreamports native launcher.
 * Renders directly to 640x400 RGBA pixels with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_REPORT_UI_H
#define DREAMPORTS_LAUNCHER_REPORT_UI_H

#include "report.h"
#include "setup_ui.h"
#include "theme.h"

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
  DP_REPORT_ACT_THEME = 4
} dp_report_ui_action;

typedef struct dp_report_ui {
  uint32_t pixels[DP_REPORT_UI_WIDTH * DP_REPORT_UI_HEIGHT];
  dp_report_reason reason;
  int focus;
  int in_session;
  int prev_mouse_x;
  int prev_mouse_y;
  char note[256];
  int note_is_error;
  dp_theme_pref theme_pref;
  dp_theme_mode theme_mode;
} dp_report_ui;

/** Initializes Report UI screen state cleanly. */
void dp_report_ui_init(dp_report_ui *ui, int in_session);

/** Updates the active theme preference and resolved mode rendered on screen. */
void dp_report_ui_set_theme(dp_report_ui *ui, dp_theme_pref pref, dp_theme_mode mode);

/** Sets the status or error message shown near the bottom of the screen. */
void dp_report_ui_set_note(dp_report_ui *ui, const char *note, int is_error);

/** Renders the Report a Problem screen at 640x400 RGBA into `ui->pixels` and fills `out_frame`. */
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
