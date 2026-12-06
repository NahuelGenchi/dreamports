/*
 * Interactive pixel-font Game Catalog screen for the Dreamports native launcher.
 * Renders directly to 640x400 RGBA pixels with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_CATALOG_UI_H
#define DREAMPORTS_LAUNCHER_CATALOG_UI_H

#include "catalog.h"
#include "setup_ui.h"
#include "theme.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DP_CATALOG_WIDTH DP_SETUP_WIDTH
#define DP_CATALOG_HEIGHT DP_SETUP_HEIGHT

typedef enum dp_catalog_action {
  DP_CATALOG_ACT_NONE = 0,
  DP_CATALOG_ACT_PLAY = 1,
  DP_CATALOG_ACT_COPIES = 2,
  DP_CATALOG_ACT_SETUP_TO_PLAY = 3,
  DP_CATALOG_ACT_QUIT = 4,
  DP_CATALOG_ACT_CONTROLS = 5,
  DP_CATALOG_ACT_THEME = 6,
  DP_CATALOG_ACT_ACHIEVEMENTS = 7,
  DP_CATALOG_ACT_SETTINGS = 8,
  DP_CATALOG_ACT_REPORT = 9,
  DP_CATALOG_ACT_VIEWER = 10
} dp_catalog_action;

typedef struct dp_catalog_ui {
  uint32_t pixels[DP_CATALOG_WIDTH * DP_CATALOG_HEIGHT];
  int selected;
  int list_scroll;
  int pane;
  int detail_item;
  int extra_scroll;
  int prev_mouse_x;
  int prev_mouse_y;
  char note[256];
  int note_is_error;
  dp_theme_pref theme_pref;
  dp_theme_mode theme_mode;
} dp_catalog_ui;

/** Initializes catalog UI selection and scroll state cleanly. */
void dp_catalog_ui_init(dp_catalog_ui *ui, const dp_catalog *cat);

/** Updates the active theme preference and resolved mode rendered on screen. */
void dp_catalog_ui_set_theme(dp_catalog_ui *ui, dp_theme_pref pref, dp_theme_mode mode);

/** Sets the footer status message shown on the catalog screen. */
void dp_catalog_ui_set_note(dp_catalog_ui *ui, const char *note, int is_error);

/** Renders the game list, selected game metadata, actions, and C extras switches at 640x400 RGBA. */
void dp_catalog_ui_render(dp_catalog_ui *ui, const dp_catalog *cat, dp_frame *out_frame);

/**
 * Handles one frame of keyboard, controller, and mouse input on the catalog screen.
 * May update `ui`, toggle C extras via `dp_catalog_toggle_extra` (persisting into
 * `profile` when non-NULL), and return one of `DP_CATALOG_ACT_*`.
 */
int dp_catalog_ui_step_input(
  dp_catalog_ui *ui,
  dp_catalog *cat,
  dp_profile *profile,
  uint32_t ui_keys,
  int mouse_x,
  int mouse_y,
  int mouse_clicked,
  int *out_game_index
);

#ifdef __cplusplus
}
#endif

#endif
