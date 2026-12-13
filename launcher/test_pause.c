/* Unit tests for the pure-C in-game pause / Settings sheet (pause_ui.c). */

#include "pause_ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail(const char *msg) {
  fprintf(stderr, "test_pause failed: %s\n", msg);
  return 1;
}

static int frame_has_variance(const dp_frame *f) {
  if (!f || !f->pixels || f->width <= 0 || f->height <= 0) return 0;
  uint32_t first = f->pixels[0];
  size_t total = (size_t)f->width * (size_t)f->height;
  for (size_t i = 1u; i < total; i++) {
    if (f->pixels[i] != first) return 1;
  }
  return 0;
}

int main(void) {
  dp_pause_ui *ui = (dp_pause_ui *)calloc(1u, sizeof *ui);
  dp_copies_state *copies = (dp_copies_state *)calloc(1u, sizeof *copies);
  uint32_t *bg_pixels = (uint32_t *)malloc((size_t)(64 * 48) * sizeof(uint32_t));
  if (!ui || !copies || !bg_pixels) {
    free(bg_pixels);
    free(copies);
    free(ui);
    return fail("out of memory");
  }

  dp_copy_slot slots[2];
  memset(slots, 0, sizeof slots);
  slots[0].id = "main";
  slots[0].label = "Game Cartridge";
  slots[0].kind = DP_COPY_CARTRIDGE;
  slots[0].required = 1;
  slots[1].id = "opt";
  slots[1].label = "Optional Soundtrack";
  slots[1].kind = DP_COPY_CARTRIDGE;
  slots[1].required = 0;

  dp_extra_desc extras[2];
  memset(extras, 0, sizeof extras);
  extras[0].id = "fast";
  extras[0].name = "Fast screen wipe";
  extras[0].description = "Shorten stage transitions";
  extras[0].needs_copy = NULL;
  extras[0].default_on = 1;
  extras[1].id = "music";
  extras[1].name = "Bonus music";
  extras[1].description = "Play soundtrack from optional copy";
  extras[1].needs_copy = "opt";
  extras[1].default_on = 0;

  dp_module_info info;
  memset(&info, 0, sizeof info);
  info.game_id = "test-pause";
  info.title = "Pause Sheet Test";
  info.copies = slots;
  info.copy_count = 2u;
  info.extras = extras;
  info.extra_count = 2u;

  dp_copies_init(copies, &info, NULL);

  for (int y = 0; y < 48; y++) {
    for (int x = 0; x < 64; x++) {
      uint32_t r = (uint32_t)((x * 4) & 0xFF);
      uint32_t g = (uint32_t)((y * 5) & 0xFF);
      bg_pixels[y * 64 + x] = 0xFF000000u | (0x40u << 16) | (g << 8) | r;
    }
  }

  dp_pause_ui_init(ui);
  dp_pause_ui_set_game_frame(ui, bg_pixels, 64, 48, 64);
  dp_pause_ui_set_extras(ui, &info, copies);
  free(bg_pixels);
  free(copies);
  ui->has_achievements = 1;
  ui->earned_achievements = 2;
  ui->total_achievements = 8;
  ui->has_viewer = 1;

  if (ui->extra_count != 2u) return fail("expected 2 extras populated");
  if (!ui->extras[0].available || !ui->extras[0].enabled) return fail("expected extra 0 available and enabled");
  if (ui->extras[1].available || ui->extras[1].enabled) return fail("expected extra 1 locked and disabled");

  /* Desktop 1280x760 Light render */
  dp_pause_ui_set_viewport(ui, 1280, 760);
  dp_pause_ui_set_theme(ui, DP_THEME_LIGHT, DP_THEME_MODE_LIGHT);
  dp_pause_ui_set_input_mode(ui, DP_UI_INPUT_KEYS, 1);

  dp_frame frame;
  memset(&frame, 0, sizeof frame);
  dp_pause_ui_render(ui, &frame);
  if (frame.width != 1280 || frame.height != 760 || !frame_has_variance(&frame)) {
    return fail("expected non-empty 1280x760 light settings frame");
  }

  /* Compact 640x400 Dark render */
  dp_pause_ui_set_viewport(ui, 640, 400);
  dp_pause_ui_set_theme(ui, DP_THEME_DARK, DP_THEME_MODE_DARK);
  dp_pause_ui_set_input_mode(ui, DP_UI_INPUT_PAD, 1);
  dp_pause_ui_render(ui, &frame);
  if (frame.width != 640 || frame.height != 400 || !frame_has_variance(&frame)) {
    return fail("expected non-empty 640x400 dark settings frame");
  }

  /* sheet_toggle closes cleanly back to game */
  int extra_idx = -1;
  if (dp_pause_ui_step_input(ui, 0u, 1, 0, 0, 0, &extra_idx) != DP_PAUSE_ACT_RESUME) {
    return fail("sheet_toggle should resume the game");
  }

  /* Back to 1280x760 two-column layout for navigation tests */
  dp_pause_ui_set_viewport(ui, 1280, 760);
  dp_pause_ui_set_theme(ui, DP_THEME_LIGHT, DP_THEME_MODE_LIGHT);
  dp_pause_ui_set_input_mode(ui, DP_UI_INPUT_KEYS, 0);

  /* Focus starts on Resume (0); Down moves to Open Quit (1); Activate opens Quit view focused on Back (0) */
  if (dp_pause_ui_step_input(ui, DP_UI_DOWN, 0, 0, 0, 0, &extra_idx) != DP_PAUSE_ACT_NONE) {
    return fail("down from resume should return NONE");
  }
  if (ui->focus != 1) return fail("expected focus on Quit the game row (1)");
  if (dp_pause_ui_step_input(ui, DP_UI_ACTIVATE, 0, 0, 0, 0, &extra_idx) != DP_PAUSE_ACT_NONE) {
    return fail("opening quit confirmation should return NONE");
  }
  if (ui->view != DP_PAUSE_VIEW_QUIT || ui->focus != 0) {
    return fail("expected Quit view focused on Back to the game (0)");
  }

  /* Render Quit confirmation sheet too */
  dp_pause_ui_render(ui, &frame);
  if (frame.width != 1280 || frame.height != 760 || !frame_has_variance(&frame)) {
    return fail("expected non-empty 1280x760 quit frame");
  }

  /* Back returns to Settings restoring focus on Quit (1) */
  if (dp_pause_ui_step_input(ui, DP_UI_BACK, 0, 0, 0, 0, &extra_idx) != DP_PAUSE_ACT_NONE) {
    return fail("back from quit view should return NONE");
  }
  if (ui->view != DP_PAUSE_VIEW_SETTINGS || ui->focus != 1) {
    return fail("expected return to Settings with Quit focused (1)");
  }

  /* Re-open Quit, move down to Quit confirm (1), Activate -> DP_PAUSE_ACT_QUIT */
  dp_pause_ui_step_input(ui, DP_UI_ACTIVATE, 0, 0, 0, 0, &extra_idx);
  dp_pause_ui_step_input(ui, DP_UI_DOWN, 0, 0, 0, 0, &extra_idx);
  if (dp_pause_ui_step_input(ui, DP_UI_ACTIVATE, 0, 0, 0, 0, &extra_idx) != DP_PAUSE_ACT_QUIT) {
    return fail("confirming quit should return DP_PAUSE_ACT_QUIT");
  }

  /* Reset focus to top and test right-column controls: 2 extras + Sound + Int scale + Opacity */
  ui->view = DP_PAUSE_VIEW_SETTINGS;
  ui->focus = 0;
  dp_pause_ui_step_input(ui, DP_UI_RIGHT, 0, 0, 0, 0, &extra_idx);
  if (ui->focus != 6) return fail("expected DP_UI_RIGHT from top-left to land on Extra 0 (stop 6)");

  int act = dp_pause_ui_step_input(ui, DP_UI_ACTIVATE, 0, 0, 0, 0, &extra_idx);
  if (act != DP_PAUSE_ACT_TOGGLE_EXTRA || extra_idx != 0) {
    return fail("expected DP_PAUSE_ACT_TOGGLE_EXTRA for extra 0");
  }

  /* Down past Extra 1 (7) -> Sound (8) */
  dp_pause_ui_step_input(ui, DP_UI_DOWN, 0, 0, 0, 0, &extra_idx);
  dp_pause_ui_step_input(ui, DP_UI_DOWN, 0, 0, 0, 0, &extra_idx);
  if (dp_pause_ui_step_input(ui, DP_UI_ACTIVATE, 0, 0, 0, 0, &extra_idx) != DP_PAUSE_ACT_TOGGLE_SOUND) {
    return fail("expected DP_PAUSE_ACT_TOGGLE_SOUND at stop 8");
  }

  /* Down -> Integer scaling (9) */
  dp_pause_ui_step_input(ui, DP_UI_DOWN, 0, 0, 0, 0, &extra_idx);
  if (dp_pause_ui_step_input(ui, DP_UI_ACTIVATE, 0, 0, 0, 0, &extra_idx) != DP_PAUSE_ACT_TOGGLE_INT_SCALE) {
    return fail("expected DP_PAUSE_ACT_TOGGLE_INT_SCALE at stop 9");
  }

  /* Down -> Button opacity slider (10) */
  dp_pause_ui_step_input(ui, DP_UI_DOWN, 0, 0, 0, 0, &extra_idx);
  int start_op = ui->touch_opacity;
  if (dp_pause_ui_step_input(ui, DP_UI_RIGHT, 0, 0, 0, 0, &extra_idx) != DP_PAUSE_ACT_OPACITY ||
      ui->touch_opacity != dp_touch_clamp_opacity(start_op + 5)) {
    return fail("expected DP_UI_RIGHT on opacity slider to step +5");
  }
  if (dp_pause_ui_step_input(ui, DP_UI_LEFT, 0, 0, 0, 0, &extra_idx) != DP_PAUSE_ACT_OPACITY ||
      ui->touch_opacity != start_op) {
    return fail("expected DP_UI_LEFT on opacity slider to step -5");
  }

  ui->touch_opacity = DP_TOUCH_OPACITY_MAX;
  if (dp_pause_ui_step_input(ui, DP_UI_RIGHT, 0, 0, 0, 0, &extra_idx) != DP_PAUSE_ACT_NONE ||
      ui->touch_opacity != DP_TOUCH_OPACITY_MAX) {
    return fail("opacity should clamp cleanly at max");
  }
  ui->touch_opacity = DP_TOUCH_OPACITY_MIN;
  if (dp_pause_ui_step_input(ui, DP_UI_LEFT, 0, 0, 0, 0, &extra_idx) != DP_PAUSE_ACT_NONE ||
      ui->touch_opacity != DP_TOUCH_OPACITY_MIN) {
    return fail("opacity should clamp cleanly at min");
  }

  /* Clicking outside the sheet (top-left backdrop corner) resumes game */
  if (dp_pause_ui_step_input(ui, 0u, 0, 2, 2, 1, &extra_idx) != DP_PAUSE_ACT_RESUME) {
    return fail("clicking outside sheet should resume");
  }

  /* Note auto-expiration via dp_pause_ui_tick */
  dp_pause_ui_set_note(ui, "Needs the optional copy to turn on.", 1);
  if (!ui->note[0] || !ui->note_is_error) return fail("expected error note set");
  dp_pause_ui_tick(ui, 5000u);
  if (ui->note[0]) return fail("expected note to expire after 5000ms");

  dp_pause_ui_free(ui);
  free(ui);
  printf("test_pause ok\n");
  return 0;
}
