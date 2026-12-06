/*
 * Interactive pixel-font Settings screen for the Dreamports native launcher
 * (theme, audio, scaling, controls shortcut, and profile export/import).
 * Renders directly to 640x400 RGBA pixels with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_SETTINGS_UI_H
#define DREAMPORTS_LAUNCHER_SETTINGS_UI_H

#include <stdint.h>
#include "setup_ui.h"
#include "theme.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DP_SETTINGS_UI_WIDTH DP_SETUP_WIDTH
#define DP_SETTINGS_UI_HEIGHT DP_SETUP_HEIGHT

typedef enum dp_settings_action {
  DP_SETTINGS_ACT_NONE = 0,
  DP_SETTINGS_ACT_BACK = 1,
  DP_SETTINGS_ACT_THEME = 2,
  DP_SETTINGS_ACT_VOLUME_DOWN = 3,
  DP_SETTINGS_ACT_VOLUME_UP = 4,
  DP_SETTINGS_ACT_MUTE_TOGGLE = 5,
  DP_SETTINGS_ACT_SCALE_TOGGLE = 6,
  DP_SETTINGS_ACT_CONTROLS = 7,
  DP_SETTINGS_ACT_EXPORT = 8,
  DP_SETTINGS_ACT_IMPORT = 9,
  DP_SETTINGS_ACT_SYNC_TOGGLE = 10,
  DP_SETTINGS_ACT_SERVER_RESET = 11,
  DP_SETTINGS_ACT_SIGN_IN_BROWSER = 12,
  DP_SETTINGS_ACT_SIGN_IN_CODE = 13,
  DP_SETTINGS_ACT_SYNC_NOW = 14,
  DP_SETTINGS_ACT_SIGN_OUT = 15,
  DP_SETTINGS_ACT_FLOW_CANCEL = 16
} dp_settings_action;

typedef struct dp_settings_view {
  float volume;
  int muted;
  int integer_scale;
  uint32_t save_count;
  uint32_t achievement_count;
  int drag_hover;
  int sync_enabled;
  int signed_in;
  const char *server_url;
  const char *player_name;
  int flow_kind;
  const char *flow_code;
  const char *flow_url;
} dp_settings_view;

typedef struct dp_settings_ui {
  uint32_t pixels[DP_SETTINGS_UI_WIDTH * DP_SETTINGS_UI_HEIGHT];
  int focus;
  int scroll_top;
  int flow_active;
  int prev_mouse_x;
  int prev_mouse_y;
  char note[256];
  int note_is_error;
  dp_theme_pref theme_pref;
  dp_theme_mode theme_mode;
} dp_settings_ui;

/** Initializes Settings screen state cleanly. */
void dp_settings_ui_init(dp_settings_ui *ui);

/** Updates the active theme preference and resolved mode rendered on screen. */
void dp_settings_ui_set_theme(dp_settings_ui *ui, dp_theme_pref pref, dp_theme_mode mode);

/** Sets the footer status or error message shown on the Settings screen. */
void dp_settings_ui_set_note(dp_settings_ui *ui, const char *note, int is_error);

/** Renders the Settings screen at 640x400 RGBA into `ui->pixels` and fills `out_frame`. */
void dp_settings_ui_render(
  dp_settings_ui *ui,
  const dp_settings_view *view,
  dp_frame *out_frame
);

/**
 * Handles one frame of keyboard, controller, and mouse input on the Settings
 * screen. Returns one of `DP_SETTINGS_ACT_*`.
 */
int dp_settings_ui_step_input(
  dp_settings_ui *ui,
  uint32_t ui_keys,
  int mouse_x,
  int mouse_y,
  int mouse_clicked
);

#ifdef __cplusplus
}
#endif

#endif
