/*
 * Standalone unit and UI tests for launcher/controls.c and launcher/controls_ui.c.
 * Zero SDL3 dependencies; MIT licensed.
 *
 * SPDX-License-Identifier: MIT
 */

#include "controls.h"
#include "controls_ui.h"
#include "profile.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void fail_msg(const char *msg) {
  fprintf(stderr, "FAIL: %s\n", msg);
  exit(1);
}

#define CHECK(cond, msg) do { if (!(cond)) fail_msg(msg); } while (0)

static void test_labels_and_consoles(void) {
  CHECK(strcmp(dp_key_label(DP_KEY_ENTER), "Enter") == 0, "Enter label");
  CHECK(strcmp(dp_key_label(DP_KEY_SPACE), "Space") == 0, "Space label");
  CHECK(strcmp(dp_key_label(DP_KEY_LSHIFT), "Left Shift") == 0, "Left Shift label");
  CHECK(strcmp(dp_key_label(DP_KEY_UP), "Arrow Up") == 0, "Arrow Up label");
  CHECK(strcmp(dp_key_label(DP_KEY_Z), "Z") == 0, "Z label");
  CHECK(strcmp(dp_key_label(DP_KEY_ESCAPE), "Esc") == 0, "Esc label");
  CHECK(strcmp(dp_pad_label(DP_PAD_A), "A") == 0, "Pad A label");
  CHECK(strcmp(dp_pad_label(DP_PAD_LB), "LB") == 0, "Pad LB label");
  CHECK(strcmp(dp_pad_label(DP_PAD_LT), "LT") == 0, "Pad LT label");
  CHECK(dp_key_from_id("ENTER") == DP_KEY_ENTER, "parse ENTER");
  CHECK(dp_key_from_id("ArrowUp") == DP_KEY_UP, "parse ArrowUp alias");
  CHECK(dp_pad_from_id("LT") == DP_PAD_LT, "parse LT");

  const char *consoles[] = {
    "gba", "nes", "snes", "gb", "gbc", "md", "n64", "ps1", "ps2", "gamecube", "nds", "psp"
  };
  for (size_t i = 0u; i < sizeof consoles / sizeof consoles[0]; i++) {
    uint32_t cnt = 0u;
    const char *const *btns = dp_controls_console_buttons(consoles[i], &cnt);
    CHECK(btns != NULL && cnt > 0u, "known console buttons");
    dp_console_controls cc;
    dp_controls_resolve(NULL, consoles[i], NULL, btns, cnt, &cc);
    CHECK(cc.button_count == cnt, "resolved console button count");
    CHECK(cc.buttons[0].key != DP_KEY_NONE, "default primary key set");
    CHECK(cc.buttons[0].pad != DP_PAD_NONE, "default primary pad set");
  }

  /* GBA buttons use KEYINPUT bit positions even though BTNS_GBA is in display order. */
  uint32_t gba_cnt = 0u;
  const char *const *gba_btns = dp_controls_console_buttons("gba", &gba_cnt);
  CHECK(gba_btns != NULL && gba_cnt == 10u, "gba has 10 buttons");
  static const uint32_t EXPECTED_GBA_BITS[10] = {
    0u, 1u, 9u, 8u, 2u, 3u, 6u, 7u, 5u, 4u
  };
  for (uint32_t i = 0u; i < gba_cnt; i++) {
    CHECK(dp_controls_button_bit("gba", gba_btns[i], i) == EXPECTED_GBA_BITS[i],
          "gba hardware KEYINPUT bit index");
  }
  CHECK(dp_controls_button_bit("nes", "SELECT", 2u) == 2u, "non-gba uses fallback bit");
  CHECK(dp_controls_button_bit("snes", "L", 4u) == 4u, "snes uses fallback bit");
  CHECK(dp_controls_button_bit("nds", "RIGHT", 11u) == 11u, "nds uses fallback bit");
  CHECK(dp_controls_button_bit(NULL, "A", 7u) == 7u, "NULL console uses fallback bit");
}

static void test_rebind_swap_reset_and_persistence(const char *tmp_dir) {
  dp_profile prof;
  char err[256];
  char pdir[4096];
  snprintf(pdir, sizeof pdir, "%s/profile", tmp_dir);
  CHECK(dp_profile_init(&prof, pdir, 1, err, sizeof err), "profile init");

  dp_controls_store store;
  dp_controls_store_init(&store);

  dp_console_controls gba;
  dp_controls_resolve(&store, "gba", NULL, NULL, 0u, &gba);
  CHECK(gba.buttons[0].key == DP_KEY_Z && gba.buttons[0].pad == DP_PAD_A, "GBA default A");
  CHECK(gba.buttons[1].key == DP_KEY_X && gba.buttons[1].pad == DP_PAD_B, "GBA default B");

  /* Esc is reserved and refused without mutating bindings */
  char note[256];
  CHECK(!dp_controls_rebind_key(&store, &gba, 0u, DP_KEY_ESCAPE, note, sizeof note), "Esc refused");
  CHECK(strstr(note, "Esc") != NULL, "Esc refusal message");
  CHECK(gba.buttons[0].key == DP_KEY_Z, "GBA A unchanged after Esc refusal");

  /* Rebind A -> K (no collision), then rebind A -> X (swaps with B: A=X, B=K!) */
  CHECK(dp_controls_rebind_key(&store, &gba, 0u, DP_KEY_K, note, sizeof note), "rebind A -> K");
  CHECK(gba.buttons[0].key == DP_KEY_K, "A key is K");
  CHECK(dp_controls_rebind_key(&store, &gba, 0u, DP_KEY_X, note, sizeof note), "rebind A -> X");
  CHECK(gba.buttons[0].key == DP_KEY_X, "A key is X after swap");
  CHECK(gba.buttons[1].key == DP_KEY_K, "B key swapped to K");
  CHECK(strstr(note, "swapped") != NULL, "swap message reported");

  /* Pad rebind + swap: A pad -> Y, then B pad -> Y (A gets B, B gets Y) */
  CHECK(dp_controls_rebind_pad(&store, &gba, 0u, DP_PAD_Y, note, sizeof note), "rebind A pad -> Y");
  CHECK(dp_controls_rebind_pad(&store, &gba, 1u, DP_PAD_Y, note, sizeof note), "rebind B pad -> Y");
  CHECK(gba.buttons[1].pad == DP_PAD_Y && gba.buttons[0].pad == DP_PAD_B, "pad swap works");

  /* Add an unknown console + unknown button + leftover .tmp, verify preservation */
  FILE *f = fopen(prof.controls_path, "wb");
  CHECK(f != NULL, "write custom base controls.tsv");
  fprintf(f, "# dreamports controls v1\n");
  fprintf(f, "dreamcast\tA\tkey\tZ\n");
  fprintf(f, "gba\tTURBO\tkey\tT\n");
  fprintf(f, "badline\tmissingcols\n");
  fclose(f);

  char tmp_stale[4128];
  snprintf(tmp_stale, sizeof tmp_stale, "%s.tmp", prof.controls_path);
  FILE *ft = fopen(tmp_stale, "wb");
  CHECK(ft != NULL, "create stale tmp");
  fprintf(ft, "gba\tA\tkey\tQ\n");
  fclose(ft);

  dp_controls_store loaded;
  CHECK(dp_controls_load(&loaded, prof.controls_path, err, sizeof err), "load ignoring .tmp");
  dp_console_controls gba_loaded;
  dp_controls_resolve(&loaded, "gba", NULL, NULL, 0u, &gba_loaded);
  CHECK(gba_loaded.buttons[0].key == DP_KEY_Z, ".tmp stale write was ignored");

  /* Mutate NES on `loaded`, save atomically, reload, verify unknown dreamcast/TURBO entries survived */
  dp_console_controls nes;
  dp_controls_resolve(&loaded, "nes", NULL, NULL, 0u, &nes);
  CHECK(dp_controls_rebind_key(&loaded, &nes, 0u, DP_KEY_J, note, sizeof note), "rebind NES A -> J");
  CHECK(dp_controls_rebind_pad(&loaded, &nes, 0u, DP_PAD_RB, note, sizeof note), "rebind NES A pad -> RB");
  CHECK(dp_controls_save(&loaded, prof.controls_path, err, sizeof err), "atomic save controls.tsv");

  dp_controls_store reloaded;
  CHECK(dp_controls_load(&reloaded, prof.controls_path, err, sizeof err), "reload controls.tsv");
  dp_console_controls nes_reloaded;
  dp_controls_resolve(&reloaded, "nes", NULL, NULL, 0u, &nes_reloaded);
  CHECK(nes_reloaded.buttons[0].key == DP_KEY_J && nes_reloaded.buttons[0].pad == DP_PAD_RB, "NES remaps reloaded");

  const char *unknown_btns[] = { "TURBO" };
  dp_console_controls gba_extra;
  dp_controls_resolve(&reloaded, "gba", NULL, unknown_btns, 1u, &gba_extra);
  CHECK(gba_extra.buttons[0].key == DP_KEY_T, "unknown button preserved");

  const char *dc_btns[] = { "A" };
  dp_console_controls dc;
  dp_controls_resolve(&reloaded, "dreamcast", "Dreamcast", dc_btns, 1u, &dc);
  CHECK(dc.buttons[0].key == DP_KEY_Z, "unknown console preserved");

  /* Reset single button and reset single console cleanly */
  dp_controls_reset_console(&reloaded, &nes_reloaded);
  dp_controls_resolve(&reloaded, "nes", NULL, NULL, 0u, &nes_reloaded);
  CHECK(nes_reloaded.buttons[0].key == DP_KEY_Z && nes_reloaded.buttons[0].pad == DP_PAD_A, "console reset");

  /* Interactive UI check: open listening on row 0 col 0, cancel with Esc, rebind K, switch to col 1, bind Xbox B */
  dp_controls_ui *ui = (dp_controls_ui *)malloc(sizeof *ui);
  CHECK(ui != NULL, "alloc controls_ui");
  dp_controls_ui_init(ui, &nes_reloaded);

  dp_controls_ui_step_input(ui, &reloaded, &nes_reloaded, prof.controls_path,
                            DP_UI_ACTIVATE, DP_KEY_ENTER, DP_PAD_NONE, -1, -1, 0);
  CHECK(ui->listening == 1, "entered listening mode without same-frame Enter bind");
  dp_controls_ui_step_input(ui, &reloaded, &nes_reloaded, prof.controls_path,
                            DP_UI_BACK, DP_KEY_ESCAPE, DP_PAD_NONE, -1, -1, 0);
  CHECK(ui->listening == 0 && nes_reloaded.buttons[0].key == DP_KEY_Z, "Esc canceled listening");

  dp_controls_ui_step_input(ui, &reloaded, &nes_reloaded, prof.controls_path,
                            DP_UI_ACTIVATE, DP_KEY_ENTER, DP_PAD_NONE, -1, -1, 0);
  dp_controls_ui_step_input(ui, &reloaded, &nes_reloaded, prof.controls_path,
                            0u, DP_KEY_K, DP_PAD_NONE, -1, -1, 0);
  CHECK(ui->listening == 0 && nes_reloaded.buttons[0].key == DP_KEY_K && ui->dirty == 1, "captured K");

  /* Controller column: Xbox B sends DP_PAD_B AND DP_UI_BACK; must bind B rather than cancel */
  dp_controls_ui_step_input(ui, &reloaded, &nes_reloaded, prof.controls_path,
                            DP_UI_RIGHT, DP_KEY_RIGHT, DP_PAD_NONE, -1, -1, 0);
  CHECK(ui->focus_col == 1, "focused controller col");
  dp_controls_ui_step_input(ui, &reloaded, &nes_reloaded, prof.controls_path,
                            DP_UI_ACTIVATE, DP_KEY_NONE, DP_PAD_A, -1, -1, 0);
  CHECK(ui->listening == 1, "listening controller col");
  dp_controls_ui_step_input(ui, &reloaded, &nes_reloaded, prof.controls_path,
                            DP_UI_BACK, DP_KEY_NONE, DP_PAD_B, -1, -1, 0);
  CHECK(ui->listening == 0 && nes_reloaded.buttons[0].pad == DP_PAD_B, "Xbox B bound cleanly on controller col");

  dp_frame frame;
  dp_controls_ui_render(ui, &nes_reloaded, &frame);
  CHECK(frame.width == DP_CONTROLS_WIDTH && frame.height == DP_CONTROLS_HEIGHT && frame.pixels != NULL, "render 640x400");

  int back_act = dp_controls_ui_step_input(ui, &reloaded, &nes_reloaded, prof.controls_path,
                                           DP_UI_BACK, DP_KEY_ESCAPE, DP_PAD_NONE, -1, -1, 0);
  CHECK(back_act == DP_CONTROLS_ACT_BACK, "Back closes UI cleanly");

  free(ui);
  remove(tmp_stale);
}

static void test_pad_repeat_timing(void) {
  uint32_t held = 0u;
  uint64_t next = 0u;
  CHECK(dp_pad_repeat_step(DP_UI_RIGHT, 1000u, &held, &next) == DP_UI_RIGHT, "initial direction fires at once");
  CHECK(dp_pad_repeat_step(DP_UI_RIGHT, 1379u, &held, &next) == 0u, "no repeat before 380 ms");
  CHECK(dp_pad_repeat_step(DP_UI_RIGHT, 1380u, &held, &next) == DP_UI_RIGHT, "first repeat at 380 ms");
  CHECK(dp_pad_repeat_step(DP_UI_RIGHT, 1499u, &held, &next) == 0u, "no second repeat before 120 ms");
  CHECK(dp_pad_repeat_step(DP_UI_RIGHT, 1500u, &held, &next) == DP_UI_RIGHT, "second repeat at 120 ms");
  CHECK(dp_pad_repeat_step(DP_UI_LEFT, 1510u, &held, &next) == DP_UI_LEFT, "direction change fires immediately");
  CHECK(dp_pad_repeat_step(DP_UI_LEFT, 1889u, &held, &next) == 0u, "new direction waits 380 ms");
  CHECK(dp_pad_repeat_step(DP_UI_LEFT, 1890u, &held, &next) == DP_UI_LEFT, "new direction repeats at 380 ms");
  CHECK(dp_pad_repeat_step(0u, 1900u, &held, &next) == 0u && held == 0u, "release clears held direction");
}

int main(int argc, char **argv) {
  const char *tmp_dir = (argc >= 3 && strcmp(argv[1], "--self-test") == 0) ? argv[2] : ".dreamports/tmp/test-controls";
  test_labels_and_consoles();
  test_pad_repeat_timing();
  test_rebind_swap_reset_and_persistence(tmp_dir);
  printf("controls tests passed\n");
  return 0;
}
