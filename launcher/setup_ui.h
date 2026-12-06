/*
 * Interactive pixel-font copy setup screen for the Dreamports native launcher.
 * Renders directly to RGBA pixels with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_SETUP_UI_H
#define DREAMPORTS_LAUNCHER_SETUP_UI_H

#include "copies.h"
#include "theme.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DP_SETUP_WIDTH 640
#define DP_SETUP_HEIGHT 400

typedef struct dp_setup_rect {
  int x;
  int y;
  int w;
  int h;
  int kind;
  int index;
} dp_setup_rect;

typedef enum dp_setup_action {
  DP_SETUP_ACT_NONE = 0,
  DP_SETUP_ACT_PLAY = 1,
  DP_SETUP_ACT_QUIT = 2,
  DP_SETUP_ACT_PICK_FILE = 3,
  DP_SETUP_ACT_CONTROLS = 4,
  DP_SETUP_ACT_THEME = 5,
  DP_SETUP_ACT_VIEWER = 6
} dp_setup_action;

typedef struct dp_setup_ui {
  uint32_t pixels[DP_SETUP_WIDTH * DP_SETUP_HEIGHT];
  int focus;
  int item_count;
  dp_setup_rect items[96];
  char note[256];
  int note_is_error;
  int extras_dirty;
  dp_theme_pref theme_pref;
  dp_theme_mode theme_mode;
} dp_setup_ui;

/** Initializes copy setup screen state and sets initial focus cleanly. */
void dp_setup_ui_init(dp_setup_ui *ui, const dp_copies_state *copies);

/** Updates the active theme preference and resolved mode rendered on screen. */
void dp_setup_ui_set_theme(dp_setup_ui *ui, dp_theme_pref pref, dp_theme_mode mode);

/** Updates the footer status line shown above/beside the Play button. */
void dp_setup_ui_set_note(dp_setup_ui *ui, const char *note, int is_error);

/** Renders the copy setup UI (at 640x400 RGBA) into `ui->pixels` and fills `out_frame`. */
void dp_setup_ui_render(dp_setup_ui *ui, const dp_copies_state *copies, int drag_hover, dp_frame *out_frame);

/**
 * Advances UI focus and applies one frame of navigation/mouse events.
 * Returns one of DP_SETUP_ACT_*. When returning DP_SETUP_ACT_PICK_FILE, sets
 * `*out_pick_slot` to the slot index for the host file picker.
 */
int dp_setup_ui_step_input(
  dp_setup_ui *ui,
  dp_copies_state *copies,
  uint32_t ui_keys,
  int mouse_x,
  int mouse_y,
  int mouse_clicked,
  int *out_pick_slot
);

enum {
  DP_UI_UP = 1u << 0,
  DP_UI_DOWN = 1u << 1,
  DP_UI_LEFT = 1u << 2,
  DP_UI_RIGHT = 1u << 3,
  DP_UI_ACTIVATE = 1u << 4,
  DP_UI_SECONDARY = 1u << 5,
  DP_UI_PLAY = 1u << 6,
  DP_UI_BACK = 1u << 7,
  DP_UI_NEXT_PANE = 1u << 8,
  DP_UI_THEME = 1u << 9,
  DP_UI_TROPHIES = 1u << 10,
  DP_UI_SETTINGS = 1u << 11,
  DP_UI_REPORT = 1u << 12,
  DP_UI_VIEWER = 1u << 13,
  DP_UI_PREV_PART = 1u << 14,
  DP_UI_NEXT_PART = 1u << 15,
  DP_UI_ZOOM = 1u << 16,
  DP_UI_PAGE_PREV = 1u << 17,
  DP_UI_PAGE_NEXT = 1u << 18,
  DP_UI_SEARCH = 1u << 19,
  DP_UI_GET_GAMES = 1u << 20,
  DP_UI_SOUND = 1u << 21
};

#ifdef __cplusplus
}
#endif

#endif
