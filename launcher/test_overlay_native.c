/*
 * Native-resolution (1280x760) tests for all redesigned launcher overlay cards
 * and catalog Inspect ViewBar: viewport scaling, Light/Dark backgrounds,
 * mouse hover highlight, wheel scrolling, [Esc <-] ViewBar click, and leak-free cleanup.
 *
 * SPDX-License-Identifier: MIT
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "achievements_ui.h"
#include "catalog_ui.h"
#include "controls_ui.h"
#include "downloads_ui.h"
#include "report_ui.h"
#include "settings_ui.h"
#include "setup_ui.h"
#include "viewer_ui.h"

#define CHECK(cond, msg)                                                       \
  do {                                                                         \
    if (!(cond)) {                                                             \
      fprintf(stderr, "FAIL (%s:%d): %s\n", __FILE__, __LINE__, (msg));        \
      exit(1);                                                                 \
    }                                                                          \
  } while (0)

static uint32_t hash_frame(const dp_frame *f) {
  uint32_t h = 2166136261u;
  size_t n = (size_t)f->width * (size_t)f->height;
  for (size_t i = 0; i < n; i++) {
    h ^= f->pixels[i];
    h *= 16777619u;
  }
  return h;
}

static void test_settings_native(const dp_theme_palette *light, const dp_theme_palette *dark) {
  dp_settings_ui *ui = (dp_settings_ui *)calloc(1u, sizeof *ui);
  CHECK(ui != NULL, "alloc settings");
  dp_settings_ui_init(ui);
  dp_settings_ui_set_viewport(ui, 1280, 760);

  dp_settings_view view;
  memset(&view, 0, sizeof view);
  view.volume = 1.0f;
  view.touch_opacity = 60;

  dp_frame f_light, f_dark, f_hov;
  dp_settings_ui_set_theme(ui, DP_THEME_LIGHT, DP_THEME_MODE_LIGHT);
  dp_settings_ui_render(ui, &view, &f_light);
  CHECK(f_light.width == 1280 && f_light.height == 760, "settings 1280x760");
  CHECK(f_light.pixels[1280 * 760 - 1] == light->page, "settings light corner");
  {
    /*
     * The site's Settings card at 1280 by 760: the column 760 wide, so the box's frame starts at 284, and its first
     * row 30 + 32 + 22 under the top bar's 56. Rows are 10px over and under their switch (32) or choice (36), with a
     * 2px line between them, and the logo's row is 10 + 20 + 14 + 6 + 96 + 6 + 14 + 36 + 16 high.
     */
    const uint32_t *col = f_light.pixels + 700;
    CHECK(col[137u * 1280u] != light->line, "nothing of the box over its frame");
    CHECK(col[138u * 1280u] == light->line && col[139u * 1280u] == light->line, "the box's frame is 2px over it");
    CHECK(col[140u * 1280u] == light->paper && col[191u * 1280u] == light->paper, "a switch's row is 52 high");
    static const int lines[] = { 192, 250, 308, 362, 420, 640 };
    for (size_t i = 0; i < sizeof lines / sizeof lines[0]; i++) {
      CHECK(col[(size_t)lines[i] * 1280u] == light->line && col[(size_t)(lines[i] + 1) * 1280u] == light->line,
            "a 2px line between the rows");
      CHECK(col[(size_t)(lines[i] + 2) * 1280u] == light->paper, "the next row starts under its line");
    }
    const uint32_t *row = f_light.pixels + 150u * 1280u;
    CHECK(row[283] != light->line && row[284] == light->line && row[285] == light->line && row[286] == light->paper,
          "the box's frame is 2px left of it at 286");
    CHECK(row[993] == light->paper && row[994] == light->line && row[995] == light->line && row[996] != light->line,
          "the box is 708 wide, its frame ending where the column's 712 does");
  }
  uint32_t h0 = hash_frame(&f_light);

  dp_settings_ui_set_theme(ui, DP_THEME_DARK, DP_THEME_MODE_DARK);
  dp_settings_ui_render(ui, &view, &f_dark);
  CHECK(f_dark.pixels[1280 * 760 - 1] == dark->page, "settings dark corner");
  CHECK(hash_frame(&f_dark) != h0, "settings light vs dark differ");

  dp_settings_ui_set_theme(ui, DP_THEME_LIGHT, DP_THEME_MODE_LIGHT);
  /* Appearance's Dark, which isn't picked, takes the hover colour under the pointer */
  CHECK(dp_settings_ui_step_input(ui, 0u, 945, 221, 0) == DP_SETTINGS_ACT_NONE, "settings hover");
  dp_settings_ui_render(ui, &view, &f_hov);
  CHECK(hash_frame(&f_hov) != h0, "settings hover changes pixels");

  CHECK(dp_settings_ui_scroll_wheel(ui, -1) == 1 && ui->scroll_px > 0, "settings wheel down");
  CHECK(dp_settings_ui_scroll_wheel(ui, 1) == 1 && ui->scroll_px == 0, "settings wheel up");

  CHECK(dp_settings_ui_step_input(ui, 0u, 42, 726, 1) == DP_SETTINGS_ACT_BACK, "settings ViewBar Esc back");

  dp_settings_ui_free(ui);
  free(ui);
}

static void test_setup_native(const dp_theme_palette *light, const dp_theme_palette *dark) {
  static const dp_copy_version VER[] = {
    { "v1", "0123456789abcdef0123456789abcdef01234567", "Rev 1", "R1", 64 }
  };
  static const dp_copy_slot SLOTS[] = {
    { "main", "Main GBA Game", DP_COPY_CARTRIDGE, 1, ".gba", 1024, VER, 1 }
  };
  static const dp_module_info INFO = {
    "setup-test", "Setup Native", "gba", "Game Boy Advance", "direct",
    240, 160, 1, 60, 44100.0, 0, 0, NULL, 0, SLOTS, 1, NULL, 0, NULL, 0
  };
  dp_copies_state *copies = (dp_copies_state *)calloc(1u, sizeof *copies);
  CHECK(copies != NULL, "alloc copies");
  dp_copies_init(copies, &INFO, NULL);

  dp_setup_ui *ui = (dp_setup_ui *)calloc(1u, sizeof *ui);
  CHECK(ui != NULL, "alloc setup");
  dp_setup_ui_init(ui, copies);
  dp_setup_ui_set_viewport(ui, 1280, 760);

  dp_frame f_light, f_dark, f_hov;
  dp_setup_ui_set_theme(ui, DP_THEME_LIGHT, DP_THEME_MODE_LIGHT);
  dp_setup_ui_render(ui, copies, 0, &f_light);
  CHECK(f_light.width == 1280 && f_light.height == 760, "setup 1280x760");
  CHECK(f_light.pixels[1280 * 760 - 1] == light->page, "setup light corner");
  uint32_t h0 = hash_frame(&f_light);

  dp_setup_ui_set_theme(ui, DP_THEME_DARK, DP_THEME_MODE_DARK);
  dp_setup_ui_render(ui, copies, 0, &f_dark);
  CHECK(f_dark.pixels[1280 * 760 - 1] == dark->page, "setup dark corner");
  CHECK(hash_frame(&f_dark) != h0, "setup light vs dark differ");

  int pick = -1;
  dp_setup_ui_set_theme(ui, DP_THEME_LIGHT, DP_THEME_MODE_LIGHT);
  int hx = ui->item_count > 0 ? (ui->items[0].x + 10) : 640;
  int hy = ui->item_count > 0 ? (ui->items[0].y + 10) : 270;
  dp_setup_ui_step_input(ui, copies, 0u, hx, hy, 0, &pick);
  dp_setup_ui_render(ui, copies, 0, &f_hov);
  CHECK(hash_frame(&f_hov) != h0, "setup hover changes pixels");

  CHECK(dp_setup_ui_step_input(ui, copies, 0u, 1235, 28, 1, &pick) == DP_SETUP_ACT_SOUND, "setup top-right sound click");
  CHECK(dp_setup_ui_step_input(ui, copies, DP_UI_SOUND, -1, -1, 0, &pick) == DP_SETUP_ACT_SOUND, "setup DP_UI_SOUND");
  CHECK(dp_setup_ui_step_input(ui, copies, 0u, 42, 726, 1, &pick) == DP_SETUP_ACT_QUIT, "setup ViewBar Esc quit");

  dp_setup_ui_free(ui);
  free(ui);
  free(copies);
}

static void test_controls_native(const dp_theme_palette *light, const dp_theme_palette *dark) {
  dp_console_controls cc;
  dp_controls_resolve(NULL, "ps2", NULL, NULL, 0u, &cc);

  dp_controls_ui *ui = (dp_controls_ui *)calloc(1u, sizeof *ui);
  CHECK(ui != NULL, "alloc controls");
  dp_controls_ui_init(ui, &cc);
  dp_controls_ui_set_viewport(ui, 1280, 760);

  dp_frame f_light, f_dark, f_hov;
  dp_controls_ui_set_theme(ui, DP_THEME_LIGHT, DP_THEME_MODE_LIGHT);
  dp_controls_ui_render(ui, &cc, &f_light);
  CHECK(f_light.width == 1280 && f_light.height == 760, "controls 1280x760");
  CHECK(f_light.pixels[1280 * 760 - 1] == light->page, "controls light corner");
  uint32_t h0 = hash_frame(&f_light);

  dp_controls_ui_set_theme(ui, DP_THEME_DARK, DP_THEME_MODE_DARK);
  dp_controls_ui_render(ui, &cc, &f_dark);
  CHECK(f_dark.pixels[1280 * 760 - 1] == dark->page, "controls dark corner");
  CHECK(hash_frame(&f_dark) != h0, "controls light vs dark differ");

  dp_controls_ui_set_theme(ui, DP_THEME_LIGHT, DP_THEME_MODE_LIGHT);
  dp_controls_ui_step_input(ui, NULL, &cc, NULL, 0u, DP_KEY_NONE, DP_PAD_NONE, 640, 210, 0);
  dp_controls_ui_render(ui, &cc, &f_hov);
  CHECK(hash_frame(&f_hov) != h0, "controls hover changes pixels");

  if (cc.button_count > 12u) {
    CHECK(dp_controls_ui_scroll_wheel(ui, &cc, -1) == 1 && ui->scroll_top > 0, "controls wheel down");
    CHECK(dp_controls_ui_scroll_wheel(ui, &cc, 1) == 1 && ui->scroll_top == 0, "controls wheel up");
  }

  CHECK(dp_controls_ui_step_input(ui, NULL, &cc, NULL, 0u, DP_KEY_NONE, DP_PAD_NONE, 1235, 28, 1) == DP_CONTROLS_ACT_SOUND,
        "controls top-right sound click");
  CHECK(dp_controls_ui_step_input(ui, NULL, &cc, NULL, DP_UI_SOUND, DP_KEY_NONE, DP_PAD_NONE, -1, -1, 0) == DP_CONTROLS_ACT_SOUND,
        "controls DP_UI_SOUND");
  CHECK(dp_controls_ui_step_input(ui, NULL, &cc, NULL, 0u, DP_KEY_NONE, DP_PAD_NONE, 42, 726, 1) == DP_CONTROLS_ACT_BACK,
        "controls ViewBar Esc back");

  dp_controls_ui_free(ui);
  free(ui);
}

static void test_achievements_native(const dp_theme_palette *light, const dp_theme_palette *dark) {
  dp_catalog_game *cg = (dp_catalog_game *)calloc(1u, sizeof *cg);
  CHECK(cg != NULL, "alloc catalog game");
  snprintf(cg->game_id, sizeof cg->game_id, "ach-test");
  snprintf(cg->title, sizeof cg->title, "Trophy Native Test");
  cg->achievement_count = 16u;
  cg->achievements = (dp_catalog_achievement *)calloc(16u, sizeof(dp_catalog_achievement));
  CHECK(cg->achievements != NULL, "alloc achs");
  for (uint32_t i = 0u; i < 16u; i++) {
    snprintf(cg->achievements[i].id, sizeof cg->achievements[i].id, "a%u", (unsigned)i);
    snprintf(cg->achievements[i].title, sizeof cg->achievements[i].title, "Trophy %u", (unsigned)i);
    snprintf(cg->achievements[i].description, sizeof cg->achievements[i].description, "Desc %u", (unsigned)i);
    cg->achievements[i].earned = (i < 4u) ? 1 : 0;
  }

  dp_achievements_ui *ui = (dp_achievements_ui *)calloc(1u, sizeof *ui);
  CHECK(ui != NULL, "alloc ach ui");
  dp_achievements_ui_init(ui);
  dp_achievements_ui_set_viewport(ui, 1280, 760);

  dp_frame f_light, f_dark, f_hov;
  dp_achievements_ui_set_theme(ui, DP_THEME_LIGHT, DP_THEME_MODE_LIGHT);
  dp_achievements_ui_render(ui, cg, NULL, &f_light);
  CHECK(f_light.width == 1280 && f_light.height == 760, "ach 1280x760");
  CHECK(f_light.pixels[1280 * 760 - 1] == light->page, "ach light corner");
  uint32_t h0 = hash_frame(&f_light);

  dp_achievements_ui_set_theme(ui, DP_THEME_DARK, DP_THEME_MODE_DARK);
  dp_achievements_ui_render(ui, cg, NULL, &f_dark);
  CHECK(f_dark.pixels[1280 * 760 - 1] == dark->page, "ach dark corner");
  CHECK(hash_frame(&f_dark) != h0, "ach light vs dark differ");

  dp_achievements_ui_set_theme(ui, DP_THEME_LIGHT, DP_THEME_MODE_LIGHT);
  dp_achievements_ui_step_input(ui, cg, 0u, 640, 300, 0);
  dp_achievements_ui_render(ui, cg, NULL, &f_hov);
  CHECK(hash_frame(&f_hov) != h0, "ach hover changes pixels");

  CHECK(dp_achievements_ui_scroll_wheel(ui, cg, -1) == 1 && ui->scroll > 0, "ach wheel down");
  CHECK(dp_achievements_ui_scroll_wheel(ui, cg, 1) == 1 && ui->scroll == 0, "ach wheel up");

  CHECK(dp_achievements_ui_step_input(ui, cg, 0u, 1235, 28, 1) == DP_ACHIEVEMENTS_ACT_SOUND,
        "ach top-right sound click");
  CHECK(dp_achievements_ui_step_input(ui, cg, DP_UI_SOUND, -1, -1, 0) == DP_ACHIEVEMENTS_ACT_SOUND,
        "ach DP_UI_SOUND");
  CHECK(dp_achievements_ui_step_input(ui, cg, 0u, 42, 726, 1) == DP_ACHIEVEMENTS_ACT_BACK,
        "ach ViewBar Esc back");

  /* Verify 12x10 kit trophy colors (earned gold #ffc510 and locked gray #8b93a6) on screen and toast. */
  {
    int saw_gold = 0, saw_gray = 0;
    for (size_t i = 0; i < 1280u * 760u; i++) {
      if (f_light.pixels[i] == 0xFF10C5FFu) saw_gold = 1;
      if (f_light.pixels[i] == 0xFFA6938Bu) saw_gray = 1;
    }
    CHECK(saw_gold && saw_gray, "Trophies screen draws earned gold and locked gray kit trophies");

    size_t tn = (size_t)(DP_ACHIEVEMENT_TOAST_WIDTH * DP_ACHIEVEMENT_TOAST_HEIGHT);
    uint32_t *toast_px = (uint32_t *)calloc(tn, sizeof(uint32_t));
    CHECK(toast_px != NULL, "alloc toast buffer");
    dp_frame tf;
    dp_achievements_render_toast("First Trophy", DP_THEME_MODE_LIGHT, toast_px,
                                 DP_ACHIEVEMENT_TOAST_WIDTH, DP_ACHIEVEMENT_TOAST_HEIGHT, &tf);
    int toast_gold = 0;
    for (size_t i = 0; i < tn; i++) {
      if (toast_px[i] == 0xFF10C5FFu) toast_gold = 1;
    }
    free(toast_px);
    CHECK(toast_gold, "unlock toast draws 12x10 kit trophy");
  }

  dp_frame f_pad;
  dp_achievements_ui_set_input_mode(ui, DP_UI_INPUT_PAD);
  dp_achievements_ui_render(ui, cg, NULL, &f_pad);
  CHECK(hash_frame(&f_pad) != h0, "Trophies Back corner switches to controller hint in pad mode");
  CHECK(dp_achievements_ui_step_input(ui, cg, 0u, 42, 726, 1) == DP_ACHIEVEMENTS_ACT_BACK,
        "ach ViewBar pad B back");

  dp_achievements_ui_free(ui);
  free(ui);
  free(cg->achievements);
  free(cg);
}

static void test_downloads_native(const dp_theme_palette *light, const dp_theme_palette *dark) {
  dp_download_list *list = (dp_download_list *)calloc(1u, sizeof *list);
  CHECK(list != NULL, "alloc dl list");
  list->count = 16u;
  for (uint32_t i = 0u; i < 16u; i++) {
    snprintf(list->items[i].game_id, sizeof list->items[i].game_id, "dl-%u", (unsigned)i);
    snprintf(list->items[i].title, sizeof list->items[i].title, "Game %u", (unsigned)i);
    snprintf(list->items[i].platform, sizeof list->items[i].platform, "GBA");
    list->items[i].size_bytes = 65536u;
  }

  dp_downloads_ui *ui = (dp_downloads_ui *)calloc(1u, sizeof *ui);
  CHECK(ui != NULL, "alloc dl ui");
  dp_downloads_ui_init(ui);
  dp_downloads_ui_set_viewport(ui, 1280, 760);

  dp_frame f_light, f_dark, f_hov;
  dp_downloads_ui_set_theme(ui, DP_THEME_LIGHT, DP_THEME_MODE_LIGHT);
  dp_downloads_ui_render(ui, list, "linux-x64", &f_light);
  CHECK(f_light.width == 1280 && f_light.height == 760, "dl 1280x760");
  CHECK(f_light.pixels[1280 * 760 - 1] == light->page, "dl light corner");
  uint32_t h0 = hash_frame(&f_light);

  dp_downloads_ui_set_theme(ui, DP_THEME_DARK, DP_THEME_MODE_DARK);
  dp_downloads_ui_render(ui, list, "linux-x64", &f_dark);
  CHECK(f_dark.pixels[1280 * 760 - 1] == dark->page, "dl dark corner");
  CHECK(hash_frame(&f_dark) != h0, "dl light vs dark differ");

  int out_idx = -1;
  dp_downloads_ui_set_theme(ui, DP_THEME_LIGHT, DP_THEME_MODE_LIGHT);
  dp_downloads_ui_step_input(ui, list, 0u, 640, 200, 0, &out_idx);
  dp_downloads_ui_render(ui, list, "linux-x64", &f_hov);
  CHECK(hash_frame(&f_hov) != h0, "dl hover changes pixels");

  CHECK(dp_downloads_ui_scroll_wheel(ui, list, -1) == 1 && ui->scroll > 0, "dl wheel down");
  CHECK(dp_downloads_ui_scroll_wheel(ui, list, 1) == 1 && ui->scroll == 0, "dl wheel up");

  CHECK(dp_downloads_ui_step_input(ui, list, 0u, 1235, 28, 1, &out_idx) == DP_DOWNLOADS_ACT_SOUND,
        "dl top-right sound click");
  CHECK(dp_downloads_ui_step_input(ui, list, DP_UI_SOUND, -1, -1, 0, &out_idx) == DP_DOWNLOADS_ACT_SOUND,
        "dl DP_UI_SOUND");
  CHECK(dp_downloads_ui_step_input(ui, list, 0u, 42, 726, 1, &out_idx) == DP_DOWNLOADS_ACT_BACK,
        "dl ViewBar Esc back");

  dp_downloads_ui_free(ui);
  free(ui);
  free(list);
}

static void test_viewer_native(const dp_theme_palette *light, const dp_theme_palette *dark) {
  dp_viewer_doc *doc = (dp_viewer_doc *)calloc(1u, sizeof *doc);
  CHECK(doc != NULL, "alloc doc");
  doc->has_copy = 1;
  snprintf(doc->game_title, sizeof doc->game_title, "Viewer Native");
  doc->part_count = 1u;
  doc->parts[0].kind = DP_VIEWER_PART_FACTS;
  snprintf(doc->parts[0].title, sizeof doc->parts[0].title, "Facts");
  doc->fact_count = 18u;
  for (uint32_t i = 0u; i < 18u; i++) {
    snprintf(doc->facts[i].label, sizeof doc->facts[i].label, "Key %u", (unsigned)i);
    snprintf(doc->facts[i].value, sizeof doc->facts[i].value, "Val %u", (unsigned)i);
  }

  dp_viewer_ui *ui = (dp_viewer_ui *)calloc(1u, sizeof *ui);
  CHECK(ui != NULL, "alloc viewer ui");
  dp_viewer_ui_init(ui, doc);
  dp_viewer_ui_set_viewport(ui, 1280, 760);

  dp_frame f_light, f_dark, f_hov;
  dp_viewer_ui_set_theme(ui, DP_THEME_LIGHT, DP_THEME_MODE_LIGHT);
  dp_viewer_ui_render(ui, doc, &f_light);
  CHECK(f_light.width == 1280 && f_light.height == 760, "viewer 1280x760");
  CHECK(f_light.pixels[1280 * 760 - 1] == light->page, "viewer light corner");
  uint32_t h0 = hash_frame(&f_light);

  dp_viewer_ui_set_theme(ui, DP_THEME_DARK, DP_THEME_MODE_DARK);
  dp_viewer_ui_render(ui, doc, &f_dark);
  CHECK(f_dark.pixels[1280 * 760 - 1] == dark->page, "viewer dark corner");
  CHECK(hash_frame(&f_dark) != h0, "viewer light vs dark differ");

  dp_viewer_ui_set_theme(ui, DP_THEME_LIGHT, DP_THEME_MODE_LIGHT);
  dp_viewer_ui_step_input(ui, doc, 0u, 1180, 32, 0, -1);
  CHECK(ui->fact_scroll > 0, "viewer wheel scroll down facts");
  dp_viewer_ui_render(ui, doc, &f_hov);
  CHECK(hash_frame(&f_hov) != h0, "viewer hover/scroll changes pixels");

  CHECK(dp_viewer_ui_step_input(ui, doc, 0u, 1235, 28, 1, 0) == DP_VIEWER_ACT_SOUND,
        "viewer top-right sound click");
  CHECK(dp_viewer_ui_step_input(ui, doc, DP_UI_SOUND, -1, -1, 0, 0) == DP_VIEWER_ACT_SOUND,
        "viewer DP_UI_SOUND");
  CHECK(dp_viewer_ui_step_input(ui, doc, 0u, 42, 726, 1, 0) == DP_VIEWER_ACT_BACK,
        "viewer ViewBar Esc back");

  dp_viewer_ui_free(ui);
  free(ui);
  free(doc);
}

static void test_report_native(const dp_theme_palette *light, const dp_theme_palette *dark) {
  dp_report_ui *ui = (dp_report_ui *)calloc(1u, sizeof *ui);
  CHECK(ui != NULL, "alloc report ui");
  dp_report_ui_init(ui, 0);
  dp_report_ui_set_viewport(ui, 1280, 760);

  dp_frame f_light, f_dark, f_hov;
  dp_report_ui_set_theme(ui, DP_THEME_LIGHT, DP_THEME_MODE_LIGHT);
  dp_report_ui_render(ui, NULL, &f_light);
  CHECK(f_light.width == 1280 && f_light.height == 760, "report 1280x760");
  CHECK(f_light.pixels[1280 * 760 - 1] == light->page, "report light corner");
  uint32_t h0 = hash_frame(&f_light);

  dp_report_ui_set_theme(ui, DP_THEME_DARK, DP_THEME_MODE_DARK);
  dp_report_ui_render(ui, NULL, &f_dark);
  CHECK(f_dark.pixels[1280 * 760 - 1] == dark->page, "report dark corner");
  CHECK(hash_frame(&f_dark) != h0, "report light vs dark differ");

  dp_report_ui_set_theme(ui, DP_THEME_LIGHT, DP_THEME_MODE_LIGHT);
  dp_report_ui_step_input(ui, 0u, 640, 210, 0);
  dp_report_ui_render(ui, NULL, &f_hov);
  CHECK(hash_frame(&f_hov) != h0, "report hover changes pixels");

  CHECK(dp_report_ui_step_input(ui, 0u, 1235, 28, 1) == DP_REPORT_ACT_SOUND,
        "report top-right sound click");
  CHECK(dp_report_ui_step_input(ui, DP_UI_SOUND, -1, -1, 0) == DP_REPORT_ACT_SOUND,
        "report DP_UI_SOUND");
  CHECK(dp_report_ui_step_input(ui, 0u, 42, 726, 1) == DP_REPORT_ACT_BACK,
        "report ViewBar Esc back");

  dp_report_ui_free(ui);
  free(ui);
}

static void test_catalog_inspect_viewbar_native(void) {
  dp_catalog *cat = (dp_catalog *)calloc(1u, sizeof *cat);
  dp_catalog_ui *ui = (dp_catalog_ui *)calloc(1u, sizeof *ui);
  CHECK(cat != NULL && ui != NULL, "alloc catalog");
  cat->count = 1u;
  cat->games = (dp_catalog_game *)calloc(1u, sizeof(dp_catalog_game));
  CHECK(cat->games != NULL, "alloc catalog games");
  snprintf(cat->games[0].game_id, sizeof cat->games[0].game_id, "test-gba");
  snprintf(cat->games[0].title, sizeof cat->games[0].title, "Inspect ViewBar Game");
  snprintf(cat->games[0].console_id, sizeof cat->games[0].console_id, "gba");
  snprintf(cat->games[0].platform, sizeof cat->games[0].platform, "Game Boy Advance");
  cat->games[0].copies_ready = 1;

  dp_catalog_ui_init(ui, cat);
  dp_catalog_ui_set_size(ui, 1280, 760);

  /* Into the one system, then open Inspect pane via Activate */
  int gidx = -1;
  dp_catalog_ui_step_input(ui, cat, NULL, DP_UI_ACTIVATE, -1, -1, 0, &gidx);
  CHECK(ui->pane == DP_CATALOG_VIEW_ROW && ui->in_system_view == 1, "entered the system");
  dp_catalog_ui_step_input(ui, cat, NULL, DP_UI_ACTIVATE, -1, -1, 0, &gidx);
  CHECK(ui->pane == DP_CATALOG_VIEW_INSPECT, "entered Inspect pane");

  dp_frame f0, f1;
  dp_catalog_ui_render(ui, cat, &f0);
  CHECK(f0.width == 1280 && f0.height == 760, "inspect 1280x760");
  uint32_t h0 = hash_frame(&f0);

  /* Hover ViewBar [Esc <-] corner (42, 726) changes pixels cleanly */
  dp_catalog_ui_step_input(ui, cat, NULL, 0u, 42, 726, 0, &gidx);
  dp_catalog_ui_render(ui, cat, &f1);
  CHECK(hash_frame(&f1) != h0, "inspect ViewBar hover changes pixels");

  /* Click ViewBar [Esc <-] corner closes Inspect back to row view */
  dp_catalog_ui_step_input(ui, cat, NULL, 0u, 42, 726, 1, &gidx);
  CHECK(ui->pane == DP_CATALOG_VIEW_ROW, "clicking Inspect ViewBar Esc returns to row view");

  dp_catalog_ui_free(ui);
  free(ui);
  dp_catalog_free(cat);
  free(cat);
}

/* The row's measures are the site's own rules (layout() in its launcher), kept here in C. */
static void test_catalog_row_measures(void) {
  dp_catalog *cat = (dp_catalog *)calloc(1u, sizeof *cat);
  dp_catalog_ui *ui = (dp_catalog_ui *)calloc(1u, sizeof *ui);
  CHECK(cat != NULL && ui != NULL, "alloc catalog");
  cat->count = 1u;
  cat->games = (dp_catalog_game *)calloc(1u, sizeof(dp_catalog_game));
  CHECK(cat->games != NULL, "alloc catalog games");
  snprintf(cat->games[0].game_id, sizeof cat->games[0].game_id, "test-gba");
  snprintf(cat->games[0].title, sizeof cat->games[0].title, "Row Measures Game");
  snprintf(cat->games[0].console_id, sizeof cat->games[0].console_id, "gba");
  snprintf(cat->games[0].platform, sizeof cat->games[0].platform, "Game Boy Advance");
  cat->games[0].copies_ready = 1;

  dp_catalog_ui_init(ui, cat);
  dp_frame f;

  /* a window of 1280 by 760: a card 34% of it wide, 435 by 281, raised 9 over a row at 368 */
  dp_catalog_ui_set_size(ui, 1280, 760);
  dp_catalog_ui_render(ui, cat, &f);
  CHECK(f.width == 1280 && f.height == 760, "row 1280x760");
  CHECK(ui->card_rect_w == 435 && ui->card_rect_h == 281, "card is 435 by 281 in a window 1280 wide");
  CHECK(ui->card_rect_x == 422 && ui->card_rect_y == 219, "card stands at 422, 219");

  /*
   * The label under it (.nameplate): its box starts 16 under the cursor, which is 13 under the card. Its two
   * lines, 18 and 14 high and 1 apart, with 5 over and under, make it 43 high, in a frame 2 wide all round.
   * Read down the middle of the window.
   */
  {
    const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);
    const uint32_t *col = f.pixels + 640;
    int top = 219 + 281 + 13 + 16;
    CHECK(col[(size_t)(top - 3) * 1280u] != pal->line, "nothing of the label over its frame");
    CHECK(col[(size_t)(top - 2) * 1280u] == pal->line && col[(size_t)(top - 1) * 1280u] == pal->line,
          "the label's frame is 2 over its box");
    CHECK(col[(size_t)top * 1280u] == pal->paper, "the label's box starts 29 under the card");
    CHECK(col[(size_t)(top + 42) * 1280u] == pal->paper, "the label's box is 43 high");
    CHECK(col[(size_t)(top + 43) * 1280u] == pal->line && col[(size_t)(top + 44) * 1280u] == pal->line,
          "the label's frame is 2 under its box");
    CHECK(col[(size_t)(top + 45) * 1280u] != pal->line, "nothing of the label under its frame");
  }

  /* a window of 2560 by 1440: the card stops at 560 wide */
  dp_catalog_ui_set_size(ui, 2560, 1440);
  dp_catalog_ui_render(ui, cat, &f);
  CHECK(ui->card_rect_w == 560 && ui->card_rect_h == 362, "card stops at 560 by 362");
  CHECK(ui->card_rect_x == 1000, "card is in the middle of a window 2560 wide");

  /* a low window: the card gives way until the row fits between the bars */
  dp_catalog_ui_set_size(ui, 640, 400);
  dp_catalog_ui_render(ui, cat, &f);
  CHECK(ui->card_rect_w == 214 && ui->card_rect_h == 138, "card is 214 by 138 in a window 640 by 400");

  /* a phone held upright: the card takes 68% of the width */
  dp_catalog_ui_set_size(ui, 402, 874);
  dp_catalog_ui_render(ui, cat, &f);
  CHECK(ui->card_rect_w == 273 && ui->card_rect_h == 177, "card is 273 by 177 in a window 402 wide");

  /* controller and touch input modes update button hints cleanly */
  dp_catalog_ui_set_size(ui, 1280, 760);
  dp_catalog_ui_set_input_mode(ui, DP_UI_INPUT_KEYS);
  dp_catalog_ui_render(ui, cat, &f);
  uint32_t h_keys = hash_frame(&f);
  dp_catalog_ui_set_input_mode(ui, DP_UI_INPUT_PAD);
  dp_catalog_ui_render(ui, cat, &f);
  uint32_t h_pad = hash_frame(&f);
  dp_catalog_ui_set_input_mode(ui, DP_UI_INPUT_TOUCH);
  dp_catalog_ui_render(ui, cat, &f);
  uint32_t h_touch = hash_frame(&f);
  CHECK(h_keys != h_pad && h_pad != h_touch && h_keys != h_touch, "catalog hints differ across keys, pad, and touch");

  dp_catalog_ui_free(ui);
  free(ui);
  dp_catalog_free(cat);
  free(cat);
}

int main(void) {
  const dp_theme_palette *light = dp_theme_palette_for(DP_THEME_MODE_LIGHT);
  const dp_theme_palette *dark = dp_theme_palette_for(DP_THEME_MODE_DARK);

  test_settings_native(light, dark);
  test_setup_native(light, dark);
  test_controls_native(light, dark);
  test_achievements_native(light, dark);
  test_downloads_native(light, dark);
  test_viewer_native(light, dark);
  test_report_native(light, dark);
  test_catalog_inspect_viewbar_native();
  test_catalog_row_measures();

  printf("overlay native 1280x760 tests passed\n");
  return 0;
}
