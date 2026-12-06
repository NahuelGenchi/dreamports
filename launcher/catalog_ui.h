/*
 * Interactive pixel-font Game Catalog screen for the Dreamports native launcher
 * (horizontal card row, glow halo, corner cursor, real capture stills/clips,
 * console filters, live search, nameplate, and Game Inspect Card).
 * Renders directly to 640x400 RGBA pixels with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef DREAMPORTS_LAUNCHER_CATALOG_UI_H
#define DREAMPORTS_LAUNCHER_CATALOG_UI_H

#include "catalog.h"
#include "mark.h"
#include "setup_ui.h"
#include "theme.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DP_CATALOG_WIDTH DP_SETUP_WIDTH
#define DP_CATALOG_HEIGHT DP_SETUP_HEIGHT
#define DP_CATALOG_THUMB_SLOTS 8
#define DP_CATALOG_THUMB_MAX_W 192
#define DP_CATALOG_THUMB_MAX_H 128
#define DP_CATALOG_GLOW_SLOTS 2
#define DP_CATALOG_GLOW_MAX_W 256
#define DP_CATALOG_GLOW_MAX_H 192

typedef struct dp_catalog_thumb_slot {
  const uint32_t *src_pixels;
  int src_w;
  int src_h;
  int dst_w;
  int dst_h;
  int corner_radius;
  uint32_t last_used;
  uint32_t pixels[DP_CATALOG_THUMB_MAX_W * DP_CATALOG_THUMB_MAX_H];
} dp_catalog_thumb_slot;

typedef struct dp_catalog_glow_slot {
  int rx;
  int ry;
  int max_alpha;
  uint8_t alpha[DP_CATALOG_GLOW_MAX_W * DP_CATALOG_GLOW_MAX_H];
} dp_catalog_glow_slot;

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
  DP_CATALOG_ACT_VIEWER = 10,
  DP_CATALOG_ACT_GET_GAMES = 11
} dp_catalog_action;

typedef enum dp_catalog_view_mode {
  DP_CATALOG_VIEW_ROW = 0,
  DP_CATALOG_VIEW_INSPECT = 1
} dp_catalog_view_mode;

typedef struct dp_catalog_ui {
  uint32_t pixels[DP_CATALOG_WIDTH * DP_CATALOG_HEIGHT];
  int selected;
  int list_scroll;
  int pane;
  int detail_item;
  int extra_scroll;
  int filter_idx;
  char filter_console[24];
  int search_active;
  char search_query[64];
  int early_dreamports;
  dp_motion_pref motion;
  dp_logo_pose logo_pose;
  dp_logo_colour logo_colour;
  float cam_x;
  uint64_t anim_ms;
  int last_sound;
  int card_rect_x;
  int card_rect_y;
  int card_rect_w;
  int card_rect_h;
  int prev_mouse_x;
  int prev_mouse_y;
  int drag_active;
  int drag_moved;
  int drag_start_x;
  int drag_last_x;
  float drag_start_cam_x;
  uint32_t cache_tick;
  dp_catalog_thumb_slot thumb_cache[DP_CATALOG_THUMB_SLOTS];
  dp_catalog_glow_slot glow_cache[DP_CATALOG_GLOW_SLOTS];
  char note[256];
  int note_is_error;
  dp_theme_pref theme_pref;
  dp_theme_mode theme_mode;
} dp_catalog_ui;

/** Initializes catalog UI selection, row camera, and default look state cleanly. */
void dp_catalog_ui_init(dp_catalog_ui *ui, const dp_catalog *cat);

/** Updates the active theme preference and resolved mode rendered on screen. */
void dp_catalog_ui_set_theme(dp_catalog_ui *ui, dp_theme_pref pref, dp_theme_mode mode);

/** Applies look settings (`motion`, `early_dreamports`, `logo_pose`, `logo_colour`) onto `ui`. */
void dp_catalog_ui_set_look(
  dp_catalog_ui *ui,
  dp_motion_pref motion,
  int early_dreamports,
  dp_logo_pose pose,
  dp_logo_colour colour
);

/** Advances silent clip playback timing and smooth horizontal camera glide by `dt_ms`. */
void dp_catalog_ui_tick(dp_catalog_ui *ui, const dp_catalog *cat, uint32_t dt_ms);

/** Scrolls the horizontal card row or inspect extras list using mouse wheel deltas. Returns 1 when changed. */
int dp_catalog_ui_scroll_wheel(dp_catalog_ui *ui, const dp_catalog *cat, int wheel_y);

/** Updates horizontal mouse-drag scrolling on the card row and sets `*out_suppress_click` after a drag release. */
int dp_catalog_ui_drag(
  dp_catalog_ui *ui,
  const dp_catalog *cat,
  int mouse_x,
  int mouse_y,
  int mouse_down,
  int *out_suppress_click
);

/** Sets the footer status message shown on the catalog screen. */
void dp_catalog_ui_set_note(dp_catalog_ui *ui, const char *note, int is_error);

/** Processes live text input and backspace when search is open (safe no-op otherwise). */
void dp_catalog_ui_handle_text(
  dp_catalog_ui *ui,
  const dp_catalog *cat,
  const char *text_utf8,
  int backspace
);

/** Renders the horizontal card row, nameplate, or Game Inspect Card at 640x400 RGBA. */
void dp_catalog_ui_render(dp_catalog_ui *ui, const dp_catalog *cat, dp_frame *out_frame);

/**
 * Handles one frame of keyboard, controller, and mouse input on the catalog screen.
 * May update `ui`, toggle C extras via `dp_catalog_toggle_extra` (persisting into
 * `profile` when non-NULL), set `ui->last_sound`, and return one of `DP_CATALOG_ACT_*`.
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
