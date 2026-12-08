/*
 * The native launcher's Settings screen, drawn as the site's Settings card (src/components/SettingsCard.astro):
 * menu sounds, appearance, motion, early Dreamports, transitions and the logo, then the settings only the
 * launcher has (sound, scaling, touch buttons, controls, the profile file and syncing), with Forget my choices
 * under them. Renders at the window's own size (640x400 when none is set) with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_SETTINGS_UI_H
#define DREAMPORTS_LAUNCHER_SETTINGS_UI_H

#include <stdint.h>
#include "mark.h"
#include "setup_ui.h"
#include "theme.h"
#include "ui_draw.h"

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
  DP_SETTINGS_ACT_FLOW_CANCEL = 16,
  DP_SETTINGS_ACT_MENU_SOUNDS_TOGGLE = 17,
  DP_SETTINGS_ACT_MOTION_TOGGLE = 18,
  DP_SETTINGS_ACT_EARLY_TOGGLE = 19,
  DP_SETTINGS_ACT_TRANSITION_NEXT = 20,
  DP_SETTINGS_ACT_TRANSITION_PREV = 21,
  DP_SETTINGS_ACT_POSE_NEXT = 22,
  DP_SETTINGS_ACT_POSE_PREV = 23,
  DP_SETTINGS_ACT_COLOUR_NEXT = 24,
  DP_SETTINGS_ACT_COLOUR_PREV = 25,
  DP_SETTINGS_ACT_FORGET_CHOICES = 26,
  DP_SETTINGS_ACT_TOUCH_OPACITY_DOWN = 27,
  DP_SETTINGS_ACT_TOUCH_OPACITY_UP = 28
} dp_settings_action;

typedef struct dp_settings_view {
  float volume;
  int muted;
  int integer_scale;
  int menu_sounds;
  dp_motion_pref motion;
  int early_dreamports;
  dp_transition_kind transition;
  dp_logo_pose logo_pose;
  dp_logo_colour logo_colour;
  int touch_opacity;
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
  /* whether a controller is connected, for its icon beside the sound's in the top corner */
  int pad_connected;
  dp_ui_input_mode input_mode;
} dp_settings_view;

typedef struct dp_settings_ui {
  uint32_t pixels[DP_SETTINGS_UI_WIDTH * DP_SETTINGS_UI_HEIGHT];
  int vp_w;
  int vp_h;
  uint32_t *dyn_pixels;
  int dyn_cap;
  dp_ui_bg_cache bg_cache;
  int focus;
  /* how far the page has moved up, in pixels: the title, the box and the note move as one, as the site's do */
  int scroll_px;
  /* whether a key or a controller's button has been pressed here: as on the site, focus shows only after one */
  int keyed;
  /* whether the last view drawn had a controller connected, for where the top corner's buttons go */
  int last_pad;
  dp_ui_input_mode input_mode;
  int flow_active;
  int prev_mouse_x;
  int prev_mouse_y;
  int hover_x;
  int hover_y;
  char note[256];
  int note_is_error;
  dp_theme_pref theme_pref;
  dp_theme_mode theme_mode;
} dp_settings_ui;

/** Initializes Settings screen state cleanly. */
void dp_settings_ui_init(dp_settings_ui *ui);

/** Frees any dynamic native-resolution framebuffer and cached background allocated on `ui`. */
void dp_settings_ui_free(dp_settings_ui *ui);

/** Sets the native viewport size (in pixels) used for subsequent renders and hit-testing. */
void dp_settings_ui_set_viewport(dp_settings_ui *ui, int w, int h);

/** Moves the page by a mouse wheel's notches (`wheel_y > 0` moves it down, to what is above). */
int dp_settings_ui_scroll_wheel(dp_settings_ui *ui, int wheel_y);

/** Moves the page vertically by `dy` pixels (for controller right stick). Returns 1 when changed. */
int dp_settings_ui_scroll_pixels(dp_settings_ui *ui, int dy);

/** Updates the active theme preference and resolved mode rendered on screen. */
void dp_settings_ui_set_theme(dp_settings_ui *ui, dp_theme_pref pref, dp_theme_mode mode);

/** Sets the footer status or error message shown on the Settings screen. */
void dp_settings_ui_set_note(dp_settings_ui *ui, const char *note, int is_error);

/** Renders the Settings screen at the viewport's size (640x400 when none is set) and fills `out_frame`. */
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
