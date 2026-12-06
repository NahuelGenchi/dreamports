/*
 * Interactive pixel-font Game Catalog screen for the Dreamports native launcher.
 * Renders directly to 640x400 RGBA pixels with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#include "catalog_ui.h"

#include <stdio.h>
#include <string.h>

enum {
  PANE_LIST = 0,
  PANE_DETAIL = 1
};

#define VISIBLE_GAMES 6
#define VISIBLE_EXTRAS 4

/* Standard 5x7 column-encoded bitmap font for printable ASCII (32..126). */
static const uint8_t FONT5X7[95][5] = {
  {0x00,0x00,0x00,0x00,0x00}, {0x00,0x00,0x5F,0x00,0x00}, {0x00,0x07,0x00,0x07,0x00}, {0x14,0x7F,0x14,0x7F,0x14},
  {0x24,0x2A,0x7F,0x2A,0x12}, {0x23,0x13,0x08,0x64,0x62}, {0x36,0x49,0x55,0x22,0x50}, {0x00,0x05,0x03,0x00,0x00},
  {0x00,0x1C,0x22,0x41,0x00}, {0x00,0x41,0x22,0x1C,0x00}, {0x08,0x2A,0x1C,0x2A,0x08}, {0x08,0x08,0x3E,0x08,0x08},
  {0x00,0x50,0x30,0x00,0x00}, {0x08,0x08,0x08,0x08,0x08}, {0x00,0x60,0x60,0x00,0x00}, {0x20,0x10,0x08,0x04,0x02},
  {0x3E,0x51,0x49,0x45,0x3E}, {0x00,0x42,0x7F,0x40,0x00}, {0x42,0x61,0x51,0x49,0x46}, {0x21,0x41,0x45,0x4B,0x31},
  {0x18,0x14,0x12,0x7F,0x10}, {0x27,0x45,0x45,0x45,0x39}, {0x3C,0x4A,0x49,0x49,0x30}, {0x01,0x71,0x09,0x05,0x03},
  {0x36,0x49,0x49,0x49,0x36}, {0x06,0x49,0x49,0x29,0x1E}, {0x00,0x36,0x36,0x00,0x00}, {0x00,0x56,0x36,0x00,0x00},
  {0x00,0x08,0x14,0x22,0x41}, {0x14,0x14,0x14,0x14,0x14}, {0x41,0x22,0x14,0x08,0x00}, {0x02,0x01,0x51,0x09,0x06},
  {0x32,0x49,0x79,0x41,0x3E}, {0x7E,0x11,0x11,0x11,0x7E}, {0x7F,0x49,0x49,0x49,0x36}, {0x3E,0x41,0x41,0x41,0x22},
  {0x7F,0x41,0x41,0x22,0x1C}, {0x7F,0x49,0x49,0x49,0x41}, {0x7F,0x09,0x09,0x01,0x01}, {0x3E,0x41,0x41,0x51,0x32},
  {0x7F,0x08,0x08,0x08,0x7F}, {0x00,0x41,0x7F,0x41,0x00}, {0x20,0x40,0x41,0x3F,0x01}, {0x7F,0x08,0x14,0x22,0x41},
  {0x7F,0x40,0x40,0x40,0x40}, {0x7F,0x02,0x04,0x02,0x7F}, {0x7F,0x04,0x08,0x10,0x7F}, {0x3E,0x41,0x41,0x41,0x3E},
  {0x7F,0x09,0x09,0x09,0x06}, {0x3E,0x41,0x51,0x21,0x5E}, {0x7F,0x09,0x19,0x29,0x46}, {0x46,0x49,0x49,0x49,0x31},
  {0x01,0x01,0x7F,0x01,0x01}, {0x3F,0x40,0x40,0x40,0x3F}, {0x1F,0x20,0x40,0x20,0x1F}, {0x7F,0x20,0x18,0x20,0x7F},
  {0x63,0x14,0x08,0x14,0x63}, {0x03,0x04,0x78,0x04,0x03}, {0x61,0x51,0x49,0x45,0x43}, {0x00,0x00,0x7F,0x41,0x41},
  {0x02,0x04,0x08,0x10,0x20}, {0x41,0x41,0x7F,0x00,0x00}, {0x04,0x02,0x01,0x02,0x04}, {0x40,0x40,0x40,0x40,0x40},
  {0x00,0x01,0x02,0x04,0x00}, {0x20,0x54,0x54,0x54,0x78}, {0x7F,0x48,0x44,0x44,0x38}, {0x38,0x44,0x44,0x44,0x20},
  {0x38,0x44,0x44,0x48,0x7F}, {0x38,0x54,0x54,0x54,0x18}, {0x08,0x7E,0x09,0x01,0x02}, {0x08,0x14,0x54,0x54,0x3C},
  {0x7F,0x08,0x04,0x04,0x78}, {0x00,0x44,0x7D,0x40,0x00}, {0x20,0x40,0x44,0x3D,0x00}, {0x00,0x7F,0x10,0x28,0x44},
  {0x00,0x41,0x7F,0x40,0x00}, {0x7C,0x04,0x18,0x04,0x78}, {0x7C,0x08,0x04,0x04,0x78}, {0x38,0x44,0x44,0x44,0x38},
  {0x7C,0x14,0x14,0x14,0x08}, {0x08,0x14,0x14,0x18,0x7C}, {0x7C,0x08,0x04,0x04,0x08}, {0x48,0x54,0x54,0x54,0x20},
  {0x04,0x3F,0x44,0x40,0x20}, {0x3C,0x40,0x40,0x20,0x7C}, {0x1C,0x20,0x40,0x20,0x1C}, {0x3C,0x40,0x30,0x40,0x3C},
  {0x44,0x28,0x10,0x28,0x44}, {0x0C,0x50,0x50,0x50,0x3C}, {0x44,0x64,0x54,0x4C,0x44}, {0x00,0x08,0x36,0x41,0x00},
  {0x00,0x00,0x7F,0x00,0x00}, {0x00,0x41,0x36,0x08,0x00}, {0x08,0x08,0x2A,0x1C,0x08}
};

static void fill_rect(uint32_t *px, int x, int y, int w, int h, uint32_t col) {
  int x0 = x < 0 ? 0 : x;
  int y0 = y < 0 ? 0 : y;
  int x1 = x + w > DP_CATALOG_WIDTH ? DP_CATALOG_WIDTH : x + w;
  int y1 = y + h > DP_CATALOG_HEIGHT ? DP_CATALOG_HEIGHT : y + h;
  for (int yy = y0; yy < y1; yy++) {
    uint32_t *row = px + yy * DP_CATALOG_WIDTH;
    for (int xx = x0; xx < x1; xx++) row[xx] = col;
  }
}

static void stroke_rect(uint32_t *px, int x, int y, int w, int h, int thick, uint32_t col) {
  fill_rect(px, x, y, w, thick, col);
  fill_rect(px, x, y + h - thick, w, thick, col);
  fill_rect(px, x, y, thick, h, col);
  fill_rect(px, x + w - thick, y, thick, h, col);
}

static void draw_text_clipped(uint32_t *px, int x, int y, const char *text, int scale, uint32_t col, int max_chars) {
  if (!text) return;
  int drawn = 0;
  for (const unsigned char *p = (const unsigned char *)text; *p && drawn < max_chars; p++, drawn++) {
    unsigned char ch = *p;
    if (ch < 32 || ch > 126) ch = '?';
    const uint8_t *glyph = FONT5X7[ch - 32];
    int gx = x + drawn * (6 * scale);
    for (int cx = 0; cx < 5; cx++) {
      uint8_t bits = glyph[cx];
      for (int cy = 0; cy < 7; cy++) {
        if (bits & (1u << cy)) fill_rect(px, gx + cx * scale, y + cy * scale, scale, scale, col);
      }
    }
  }
}

static void draw_wrapped_two_lines(
  uint32_t *px,
  int x,
  int y,
  const char *text,
  uint32_t col,
  int max_cols
) {
  if (!text || !text[0] || max_cols <= 0) return;
  size_t len = strlen(text);
  size_t split = len;
  if (len > (size_t)max_cols) {
    split = (size_t)max_cols;
    while (split > 0u && text[split] != ' ') split--;
    if (split == 0u) split = (size_t)max_cols;
  }
  char line1[128];
  size_t l1 = split < sizeof line1 - 1u ? split : sizeof line1 - 1u;
  memcpy(line1, text, l1);
  line1[l1] = '\0';
  draw_text_clipped(px, x, y, line1, 1, col, max_cols);

  if (split < len) {
    const char *rest = text + split;
    while (*rest == ' ') rest++;
    if (*rest) draw_text_clipped(px, x, y + 11, rest, 1, col, max_cols);
  }
}

static int point_in_box(int x, int y, int bx, int by, int bw, int bh) {
  return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

static void clamp_state(dp_catalog_ui *ui, const dp_catalog *cat) {
  if (!ui) return;
  if (!cat || cat->count == 0u) {
    ui->selected = 0;
    ui->list_scroll = 0;
    ui->pane = PANE_LIST;
    ui->detail_item = 0;
    ui->extra_scroll = 0;
    return;
  }
  int cnt = (int)cat->count;
  if (ui->selected < 0) ui->selected = 0;
  if (ui->selected >= cnt) ui->selected = cnt - 1;
  if (ui->selected < ui->list_scroll) ui->list_scroll = ui->selected;
  if (ui->selected >= ui->list_scroll + VISIBLE_GAMES) {
    ui->list_scroll = ui->selected - VISIBLE_GAMES + 1;
  }
  if (ui->list_scroll < 0) ui->list_scroll = 0;

  const dp_catalog_game *g = &cat->games[ui->selected];
  int max_detail = 7 + (int)g->extra_count;
  if (ui->detail_item < 0) ui->detail_item = 0;
  if (ui->detail_item > max_detail) ui->detail_item = max_detail;

  if (g->extra_count == 0u) {
    ui->extra_scroll = 0;
  } else if (ui->detail_item >= 3 && ui->detail_item < 3 + (int)g->extra_count) {
    int eidx = ui->detail_item - 3;
    if (eidx < ui->extra_scroll) ui->extra_scroll = eidx;
    if (eidx >= ui->extra_scroll + VISIBLE_EXTRAS) {
      ui->extra_scroll = eidx - VISIBLE_EXTRAS + 1;
    }
    if (ui->extra_scroll < 0) ui->extra_scroll = 0;
  }
}

void dp_catalog_ui_init(dp_catalog_ui *ui, const dp_catalog *cat) {
  if (!ui) return;
  memset(ui, 0, sizeof *ui);
  ui->prev_mouse_x = -1;
  ui->prev_mouse_y = -1;
  ui->theme_pref = DP_THEME_SYSTEM;
  ui->theme_mode = DP_THEME_MODE_LIGHT;
  clamp_state(ui, cat);
}

void dp_catalog_ui_set_theme(dp_catalog_ui *ui, dp_theme_pref pref, dp_theme_mode mode) {
  if (!ui) return;
  ui->theme_pref = pref;
  ui->theme_mode = mode;
}

void dp_catalog_ui_set_note(dp_catalog_ui *ui, const char *note, int is_error) {
  if (!ui) return;
  snprintf(ui->note, sizeof ui->note, "%s", note ? note : "");
  ui->note_is_error = is_error ? 1 : 0;
}

void dp_catalog_ui_render(dp_catalog_ui *ui, const dp_catalog *cat, dp_frame *out_frame) {
  if (!ui) return;
  clamp_state(ui, cat);
  const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);
  fill_rect(ui->pixels, 0, 0, DP_CATALOG_WIDTH, DP_CATALOG_HEIGHT, pal->page);

  draw_text_clipped(ui->pixels, 20, 14, "Dreamports", 2, pal->ink, 20);
  char hdr[96];
  uint32_t gcount = cat ? cat->count : 0u;
  uint32_t wcount = cat ? cat->warning_count : 0u;
  if (wcount > 0u) {
    snprintf(hdr, sizeof hdr, "%u game%s installed  (%u skipped)",
             (unsigned)gcount, gcount == 1u ? "" : "s", (unsigned)wcount);
  } else {
    snprintf(hdr, sizeof hdr, "%u game%s installed", (unsigned)gcount, gcount == 1u ? "" : "s");
  }
  draw_text_clipped(ui->pixels, 20, 34, hdr, 1, pal->dim, 52);

  int theme_foc = (cat && cat->count > 0u && ui->pane == PANE_DETAIL &&
                   ui->detail_item == 3 + (int)cat->games[ui->selected].extra_count);
  int troph_foc = (cat && cat->count > 0u && ui->pane == PANE_DETAIL &&
                   ui->detail_item == 4 + (int)cat->games[ui->selected].extra_count);
  int settings_foc = (cat && cat->count > 0u && ui->pane == PANE_DETAIL &&
                      ui->detail_item == 5 + (int)cat->games[ui->selected].extra_count);
  int report_foc = (cat && cat->count > 0u && ui->pane == PANE_DETAIL &&
                    ui->detail_item == 6 + (int)cat->games[ui->selected].extra_count);
  fill_rect(ui->pixels, 148, 14, 66, 26, pal->chip);
  stroke_rect(ui->pixels, 148, 14, 66, 26, report_foc ? 2 : 1, report_foc ? pal->focus : pal->line);
  draw_text_clipped(ui->pixels, 163, 23, "Report", 1, pal->on_chip, 10);
  fill_rect(ui->pixels, 222, 14, 96, 26, pal->chip);
  stroke_rect(ui->pixels, 222, 14, 96, 26, settings_foc ? 2 : 1, settings_foc ? pal->focus : pal->line);
  draw_text_clipped(ui->pixels, 242, 23, "Settings", 1, pal->on_chip, 12);
  if (cat && cat->count > 0u) {
    const dp_catalog_game *sg = &cat->games[ui->selected];
    char trlbl[36];
    if (sg->achievement_count > 0u) {
      snprintf(trlbl, sizeof trlbl, "Trophies %u/%u", (unsigned)sg->achievements_earned, (unsigned)sg->achievement_count);
    } else {
      snprintf(trlbl, sizeof trlbl, "Trophies");
    }
    fill_rect(ui->pixels, 326, 14, 128, 26, pal->chip);
    stroke_rect(ui->pixels, 326, 14, 128, 26, troph_foc ? 2 : 1, troph_foc ? pal->focus : pal->line);
    draw_text_clipped(ui->pixels, 336, 23, trlbl, 1, pal->on_chip, 18);
  }
  char tlbl[32];
  snprintf(tlbl, sizeof tlbl, "Theme: %s", dp_theme_pref_label(ui->theme_pref));
  fill_rect(ui->pixels, 462, 14, 160, 26, pal->chip);
  stroke_rect(ui->pixels, 462, 14, 160, 26, theme_foc ? 2 : 1, theme_foc ? pal->focus : pal->line);
  draw_text_clipped(ui->pixels, 476, 23, tlbl, 1, pal->on_chip, 22);

  /* Left pane: installed games list */
  stroke_rect(ui->pixels, 18, 52, 232, 300, 1, ui->pane == PANE_LIST ? pal->focus : pal->line);
  if (!cat || cat->count == 0u) {
    draw_text_clipped(ui->pixels, 30, 86, "No games found.", 1, pal->ink, 32);
    draw_text_clipped(ui->pixels, 30, 104, "Place game libraries in", 1, pal->dim, 34);
    draw_text_clipped(ui->pixels, 30, 118, "<profile>/modules or pass", 1, pal->dim, 34);
    draw_text_clipped(ui->pixels, 30, 132, "--modules-dir <folder>.", 1, pal->dim, 34);
  } else {
    for (int row = 0; row < VISIBLE_GAMES; row++) {
      int idx = ui->list_scroll + row;
      if (idx >= (int)cat->count) break;
      const dp_catalog_game *g = &cat->games[idx];
      int rx = 24;
      int ry = 58 + row * 48;
      int rw = 220;
      int rh = 44;
      int is_sel = (idx == ui->selected);
      int has_focus = is_sel && (ui->pane == PANE_LIST);
      fill_rect(ui->pixels, rx, ry, rw, rh, is_sel ? pal->card : pal->card_dim);
      stroke_rect(ui->pixels, rx, ry, rw, rh, has_focus ? 2 : 1,
                  has_focus ? pal->focus : (is_sel ? pal->dim : pal->line));
      uint32_t accent = g->has_glow ? g->glow_rgba : pal->focus;
      fill_rect(ui->pixels, rx + 2, ry + 2, 4, rh - 4, accent);

      draw_text_clipped(ui->pixels, rx + 12, ry + 8, g->title, 1, pal->ink, 25);
      const char *badge = g->copies_ready ? "[OK]" : "[COPY]";
      draw_text_clipped(ui->pixels, rx + rw - 42, ry + 8, badge, 1, g->copies_ready ? pal->ok : pal->warn, 6);

      char sub[192];
      if (g->achievement_count > 0u && g->year[0]) {
        snprintf(sub, sizeof sub, "%s (%s)  %u/%u", g->platform, g->year,
                 (unsigned)g->achievements_earned, (unsigned)g->achievement_count);
      } else if (g->achievement_count > 0u) {
        snprintf(sub, sizeof sub, "%s  %u/%u", g->platform,
                 (unsigned)g->achievements_earned, (unsigned)g->achievement_count);
      } else if (g->year[0]) {
        snprintf(sub, sizeof sub, "%s (%s)", g->platform, g->year);
      } else {
        snprintf(sub, sizeof sub, "%s", g->platform);
      }
      draw_text_clipped(ui->pixels, rx + 12, ry + 25, sub, 1, pal->dim, 32);
    }
  }

  /* Right pane: selected game details, actions, and C extras switches */
  stroke_rect(ui->pixels, 260, 52, 362, 300, 1, ui->pane == PANE_DETAIL ? pal->focus : pal->line);
  if (cat && cat->count > 0u) {
    const dp_catalog_game *g = &cat->games[ui->selected];
    uint32_t accent = g->has_glow ? g->glow_rgba : pal->focus;
    fill_rect(ui->pixels, 266, 58, 350, 4, accent);

    draw_text_clipped(ui->pixels, 272, 68, g->title, 1, pal->ink, 54);
    char meta[512];
    if (g->year[0] && g->developer[0]) {
      snprintf(meta, sizeof meta, "%s  |  %s  |  %s", g->platform, g->year, g->developer);
    } else if (g->year[0]) {
      snprintf(meta, sizeof meta, "%s  |  %s", g->platform, g->year);
    } else {
      snprintf(meta, sizeof meta, "%s", g->platform);
    }
    draw_text_clipped(ui->pixels, 272, 82, meta, 1, pal->dim, 54);

    if (g->summary[0]) {
      draw_wrapped_two_lines(ui->pixels, 272, 98, g->summary, pal->ink, 54);
    } else if (g->own_copy_confirm[0]) {
      draw_text_clipped(ui->pixels, 272, 98, g->own_copy_confirm, 1, pal->dim, 54);
    }

    char copy_line[300];
    if (g->copies_ready) {
      snprintf(copy_line, sizeof copy_line, "Ready: %s", g->own_copy_confirm);
      draw_text_clipped(ui->pixels, 272, 126, copy_line, 1, pal->ok, 54);
    } else if (g->missing_copies[0]) {
      snprintf(copy_line, sizeof copy_line, "Copy needed: %s", g->missing_copies);
      draw_text_clipped(ui->pixels, 272, 126, copy_line, 1, pal->warn, 54);
    } else if (g->needs[0]) {
      snprintf(copy_line, sizeof copy_line, "Needs: %s", g->needs);
      draw_text_clipped(ui->pixels, 272, 126, copy_line, 1, pal->warn, 54);
    }

    /* Action buttons: Play (0), Copies / ROMs (1), Controls (2) */
    if (g->achievement_count > 0u) {
      const char *st = g->achievement_status == DP_GAME_STATUS_MASTERED
        ? "Mastered"
        : (g->achievement_status == DP_GAME_STATUS_BEATEN ? "Beaten" : "");
      char tline[128];
      if (st[0]) {
        snprintf(tline, sizeof tline, "Trophies: %u / %u (%s)",
                 (unsigned)g->achievements_earned, (unsigned)g->achievement_count, st);
      } else {
        snprintf(tline, sizeof tline, "Trophies: %u / %u",
                 (unsigned)g->achievements_earned, (unsigned)g->achievement_count);
      }
      uint32_t tcol = g->achievement_status != DP_GAME_STATUS_NONE ? pal->ok : pal->dim;
      draw_text_clipped(ui->pixels, 420, 184, tline, 1, tcol, 32);
    }
    int play_foc = (ui->pane == PANE_DETAIL && ui->detail_item == 0);
    fill_rect(ui->pixels, 272, 146, 74, 26, g->copies_ready ? pal->act : pal->chip);
    stroke_rect(ui->pixels, 272, 146, 74, 26, play_foc ? 2 : 1,
                play_foc ? pal->focus : (g->copies_ready ? pal->ok : pal->line));
    draw_text_clipped(ui->pixels, 294, 155, g->copies_ready ? "Play" : "Setup", 1,
                      g->copies_ready ? pal->on_act : pal->on_chip, 8);

    int copies_foc = (ui->pane == PANE_DETAIL && ui->detail_item == 1);
    fill_rect(ui->pixels, 352, 146, 82, 26, pal->chip);
    stroke_rect(ui->pixels, 352, 146, 82, 26, copies_foc ? 2 : 1, copies_foc ? pal->focus : pal->line);
    draw_text_clipped(ui->pixels, 372, 155, "Copies", 1, pal->on_chip, 10);

    int ctrl_foc = (ui->pane == PANE_DETAIL && ui->detail_item == 2);
    fill_rect(ui->pixels, 440, 146, 84, 26, pal->chip);
    stroke_rect(ui->pixels, 440, 146, 84, 26, ctrl_foc ? 2 : 1, ctrl_foc ? pal->focus : pal->line);
    draw_text_clipped(ui->pixels, 456, 155, "Controls", 1, pal->on_chip, 10);

    int view_foc = (ui->pane == PANE_DETAIL && ui->detail_item == 7 + (int)g->extra_count);
    fill_rect(ui->pixels, 530, 146, 80, 26, pal->chip);
    stroke_rect(ui->pixels, 530, 146, 80, 26, view_foc ? 2 : 1, view_foc ? pal->focus : pal->line);
    draw_text_clipped(ui->pixels, 549, 155, "Assets", 1, pal->on_chip, 10);

    /* Extras section: strictly C-module extras */
    draw_text_clipped(ui->pixels, 272, 184, "Extras", 1, pal->dim, 20);
    if (g->extra_count == 0u) {
      draw_text_clipped(ui->pixels, 272, 204, "No extras declared by module.", 1, pal->dim, 48);
    } else {
      for (int row = 0; row < VISIBLE_EXTRAS; row++) {
        uint32_t eidx = (uint32_t)(ui->extra_scroll + row);
        if (eidx >= g->extra_count) break;
        const dp_catalog_extra *ex = &g->extras[eidx];
        int ey = 200 + row * 34;
        int foc = (ui->pane == PANE_DETAIL && ui->detail_item == 3 + (int)eidx);

        fill_rect(ui->pixels, 272, ey, 338, 30, ex->available ? pal->card : pal->card_dim);
        stroke_rect(ui->pixels, 272, ey, 338, 30, foc ? 2 : 1, foc ? pal->focus : pal->line);

        char elbl[512];
        if (!ex->available && ex->needs_copy_label[0]) {
          snprintf(elbl, sizeof elbl, "%s (needs %s)", ex->name, ex->needs_copy_label);
        } else {
          snprintf(elbl, sizeof elbl, "%s", ex->name);
        }
        draw_text_clipped(ui->pixels, 280, ey + 6, elbl, 1, ex->available ? pal->ink : pal->dim, 41);
        if (ex->description[0]) {
          draw_text_clipped(ui->pixels, 280, ey + 17, ex->description, 1, pal->dim, 41);
        }

        int swx = 532;
        int swy = ey + 5;
        int on = ex->available && ex->enabled;
        uint32_t sw_bg = ex->available ? (on ? pal->act : pal->chip) : pal->card_dim;
        uint32_t sw_fg = ex->available ? (on ? pal->on_act : pal->on_chip) : pal->dim;
        fill_rect(ui->pixels, swx, swy, 70, 20, sw_bg);
        stroke_rect(ui->pixels, swx, swy, 70, 20, foc ? 2 : 1, foc ? pal->focus : pal->line);
        draw_text_clipped(ui->pixels, swx + (ex->available ? 24 : 16), swy + 6,
                          ex->available ? (on ? "ON" : "OFF") : "LOCKED", 1, sw_fg, 8);
      }
    }
  }

  if (ui->note[0]) {
    draw_text_clipped(ui->pixels, 20, 360, ui->note, 1, ui->note_is_error ? pal->err : pal->dim, 98);
  }
  draw_text_clipped(
    ui->pixels,
    20,
    378,
    "Up/Down: Browse  Enter/A: Select  T: Trophies  R: Report  M: Theme  B/Esc: Back",
    1,
    pal->dim,
    98
  );

  if (out_frame) {
    out_frame->pixels = ui->pixels;
    out_frame->width = DP_CATALOG_WIDTH;
    out_frame->height = DP_CATALOG_HEIGHT;
    out_frame->stride_pixels = DP_CATALOG_WIDTH;
  }
}

static void toggle_extra_action(dp_catalog_ui *ui, dp_catalog_game *g, int eidx, dp_profile *profile) {
  if (eidx < 0 || (uint32_t)eidx >= g->extra_count) return;
  char msg[256];
  if (!dp_catalog_toggle_extra(g, (uint32_t)eidx, profile, msg, sizeof msg)) {
    dp_catalog_ui_set_note(ui, msg, 1);
  } else {
    char ok[256];
    snprintf(ok, sizeof ok, "%s: %s", g->extras[eidx].name, g->extras[eidx].enabled ? "ON" : "OFF");
    dp_catalog_ui_set_note(ui, ok, 0);
  }
}

int dp_catalog_ui_step_input(
  dp_catalog_ui *ui,
  dp_catalog *cat,
  dp_profile *profile,
  uint32_t ui_keys,
  int mouse_x,
  int mouse_y,
  int mouse_clicked,
  int *out_game_index
) {
  if (out_game_index) *out_game_index = -1;
  if (!ui || !cat) return DP_CATALOG_ACT_NONE;
  clamp_state(ui, cat);

  if (cat->count == 0u) {
    if (ui_keys & DP_UI_THEME) return DP_CATALOG_ACT_THEME;
    if (ui_keys & DP_UI_SETTINGS) return DP_CATALOG_ACT_SETTINGS;
    if (ui_keys & DP_UI_REPORT) return DP_CATALOG_ACT_REPORT;
    if (mouse_clicked && point_in_box(mouse_x, mouse_y, 148, 14, 66, 26)) return DP_CATALOG_ACT_REPORT;
    if (mouse_clicked && point_in_box(mouse_x, mouse_y, 222, 14, 96, 26)) return DP_CATALOG_ACT_SETTINGS;
    if (mouse_clicked && point_in_box(mouse_x, mouse_y, 462, 14, 160, 26)) return DP_CATALOG_ACT_THEME;
    if (ui_keys & DP_UI_BACK) return DP_CATALOG_ACT_QUIT;
    return DP_CATALOG_ACT_NONE;
  }

  int mouse_moved = (mouse_x != ui->prev_mouse_x || mouse_y != ui->prev_mouse_y);
  ui->prev_mouse_x = mouse_x;
  ui->prev_mouse_y = mouse_y;

  if (ui_keys & DP_UI_THEME) return DP_CATALOG_ACT_THEME;
  if (ui_keys & DP_UI_SETTINGS) return DP_CATALOG_ACT_SETTINGS;
  if (ui_keys & DP_UI_REPORT) return DP_CATALOG_ACT_REPORT;
  if (ui_keys & DP_UI_VIEWER) {
    if (out_game_index) *out_game_index = ui->selected;
    return DP_CATALOG_ACT_VIEWER;
  }
  if (ui_keys & DP_UI_TROPHIES) {
    if (out_game_index) *out_game_index = ui->selected;
    return DP_CATALOG_ACT_ACHIEVEMENTS;
  }

  if (mouse_moved || mouse_clicked) {
    if (point_in_box(mouse_x, mouse_y, 148, 14, 66, 26)) {
      ui->pane = PANE_DETAIL;
      ui->detail_item = 6 + (int)cat->games[ui->selected].extra_count;
      if (mouse_clicked) return DP_CATALOG_ACT_REPORT;
    } else if (point_in_box(mouse_x, mouse_y, 222, 14, 96, 26)) {
      ui->pane = PANE_DETAIL;
      ui->detail_item = 5 + (int)cat->games[ui->selected].extra_count;
      if (mouse_clicked) return DP_CATALOG_ACT_SETTINGS;
    } else if (point_in_box(mouse_x, mouse_y, 326, 14, 128, 26)) {
      ui->pane = PANE_DETAIL;
      ui->detail_item = 4 + (int)cat->games[ui->selected].extra_count;
      if (mouse_clicked) {
        if (out_game_index) *out_game_index = ui->selected;
        return DP_CATALOG_ACT_ACHIEVEMENTS;
      }
    } else if (point_in_box(mouse_x, mouse_y, 462, 14, 160, 26)) {
      ui->pane = PANE_DETAIL;
      ui->detail_item = 3 + (int)cat->games[ui->selected].extra_count;
      if (mouse_clicked) return DP_CATALOG_ACT_THEME;
    } else {
      for (int row = 0; row < VISIBLE_GAMES; row++) {
      int idx = ui->list_scroll + row;
      if (idx >= (int)cat->count) break;
      int ry = 58 + row * 48;
      if (point_in_box(mouse_x, mouse_y, 24, ry, 220, 44)) {
        ui->selected = idx;
        ui->pane = PANE_LIST;
        ui->detail_item = 0;
        clamp_state(ui, cat);
        if (mouse_clicked) {
          dp_catalog_ui_set_note(ui, "", 0);
          return DP_CATALOG_ACT_NONE;
        }
        break;
      }
    }

    const dp_catalog_game *cg = &cat->games[ui->selected];
    if (point_in_box(mouse_x, mouse_y, 272, 146, 74, 26)) {
      ui->pane = PANE_DETAIL;
      ui->detail_item = 0;
      if (mouse_clicked) {
        if (out_game_index) *out_game_index = ui->selected;
        return cg->copies_ready ? DP_CATALOG_ACT_PLAY : DP_CATALOG_ACT_SETUP_TO_PLAY;
      }
    } else if (point_in_box(mouse_x, mouse_y, 352, 146, 82, 26)) {
      ui->pane = PANE_DETAIL;
      ui->detail_item = 1;
      if (mouse_clicked) {
        if (out_game_index) *out_game_index = ui->selected;
        return DP_CATALOG_ACT_COPIES;
      }
    } else if (point_in_box(mouse_x, mouse_y, 440, 146, 84, 26)) {
      ui->pane = PANE_DETAIL;
      ui->detail_item = 2;
      if (mouse_clicked) {
        if (out_game_index) *out_game_index = ui->selected;
        return DP_CATALOG_ACT_CONTROLS;
      }
    } else if (point_in_box(mouse_x, mouse_y, 530, 146, 80, 26)) {
      ui->pane = PANE_DETAIL;
      ui->detail_item = 7 + (int)cg->extra_count;
      if (mouse_clicked) {
        if (out_game_index) *out_game_index = ui->selected;
        return DP_CATALOG_ACT_VIEWER;
      }
    } else {
      for (int row = 0; row < VISIBLE_EXTRAS; row++) {
        uint32_t eidx = (uint32_t)(ui->extra_scroll + row);
        if (eidx >= cg->extra_count) break;
        int ey = 200 + row * 34;
        if (point_in_box(mouse_x, mouse_y, 272, ey, 338, 30)) {
          ui->pane = PANE_DETAIL;
          ui->detail_item = 3 + (int)eidx;
          if (mouse_clicked) {
            toggle_extra_action(ui, &cat->games[ui->selected], (int)eidx, profile);
            return DP_CATALOG_ACT_NONE;
          }
          break;
        }
      }
    }
    }
  }

  dp_catalog_game *g = &cat->games[ui->selected];
  if (out_game_index) *out_game_index = ui->selected;

  if (ui_keys & DP_UI_NEXT_PANE) {
    ui->pane = (ui->pane == PANE_LIST) ? PANE_DETAIL : PANE_LIST;
    clamp_state(ui, cat);
    return DP_CATALOG_ACT_NONE;
  }

  if (ui->pane == PANE_LIST) {
    if (ui_keys & DP_UI_BACK) return DP_CATALOG_ACT_QUIT;
    if (ui_keys & DP_UI_UP) {
      ui->selected = (ui->selected + (int)cat->count - 1) % (int)cat->count;
      ui->detail_item = 0;
      ui->extra_scroll = 0;
      dp_catalog_ui_set_note(ui, "", 0);
      clamp_state(ui, cat);
      return DP_CATALOG_ACT_NONE;
    }
    if (ui_keys & DP_UI_DOWN) {
      ui->selected = (ui->selected + 1) % (int)cat->count;
      ui->detail_item = 0;
      ui->extra_scroll = 0;
      dp_catalog_ui_set_note(ui, "", 0);
      clamp_state(ui, cat);
      return DP_CATALOG_ACT_NONE;
    }
    if (ui_keys & DP_UI_RIGHT) {
      ui->pane = PANE_DETAIL;
      clamp_state(ui, cat);
      return DP_CATALOG_ACT_NONE;
    }
    if (ui_keys & DP_UI_SECONDARY) return DP_CATALOG_ACT_COPIES;
    if (ui_keys & (DP_UI_ACTIVATE | DP_UI_PLAY)) {
      return g->copies_ready ? DP_CATALOG_ACT_PLAY : DP_CATALOG_ACT_SETUP_TO_PLAY;
    }
    return DP_CATALOG_ACT_NONE;
  }

  /* PANE_DETAIL */
  if (ui_keys & DP_UI_BACK) {
    ui->pane = PANE_LIST;
    return DP_CATALOG_ACT_NONE;
  }

  int theme_item = 3 + (int)g->extra_count;
  int troph_item = 4 + (int)g->extra_count;
  int settings_item = 5 + (int)g->extra_count;
  int report_item = 6 + (int)g->extra_count;
  int viewer_item = 7 + (int)g->extra_count;
  int max_detail = viewer_item;
  if (ui_keys & DP_UI_LEFT) {
    if (ui->detail_item == 1 || ui->detail_item == 2) {
      ui->detail_item--;
    } else if (ui->detail_item == viewer_item) {
      ui->detail_item = 2;
    } else {
      ui->pane = PANE_LIST;
    }
    return DP_CATALOG_ACT_NONE;
  }
  if (ui_keys & DP_UI_RIGHT) {
    if (ui->detail_item == 0 || ui->detail_item == 1) ui->detail_item++;
    else if (ui->detail_item == 2) ui->detail_item = viewer_item;
    return DP_CATALOG_ACT_NONE;
  }
  if (ui_keys & DP_UI_UP) {
    ui->detail_item = (ui->detail_item == 0) ? max_detail : (ui->detail_item - 1);
    clamp_state(ui, cat);
    return DP_CATALOG_ACT_NONE;
  }
  if (ui_keys & DP_UI_DOWN) {
    ui->detail_item = (ui->detail_item >= max_detail) ? 0 : (ui->detail_item + 1);
    clamp_state(ui, cat);
    return DP_CATALOG_ACT_NONE;
  }
  if (ui_keys & DP_UI_PLAY) {
    return g->copies_ready ? DP_CATALOG_ACT_PLAY : DP_CATALOG_ACT_SETUP_TO_PLAY;
  }
  if (ui_keys & DP_UI_ACTIVATE) {
    if (ui->detail_item == 0) {
      return g->copies_ready ? DP_CATALOG_ACT_PLAY : DP_CATALOG_ACT_SETUP_TO_PLAY;
    }
    if (ui->detail_item == 1) return DP_CATALOG_ACT_COPIES;
    if (ui->detail_item == 2) return DP_CATALOG_ACT_CONTROLS;
    if (ui->detail_item == theme_item) return DP_CATALOG_ACT_THEME;
    if (ui->detail_item == troph_item) return DP_CATALOG_ACT_ACHIEVEMENTS;
    if (ui->detail_item == settings_item) return DP_CATALOG_ACT_SETTINGS;
    if (ui->detail_item == report_item) return DP_CATALOG_ACT_REPORT;
    if (ui->detail_item == viewer_item) return DP_CATALOG_ACT_VIEWER;
    toggle_extra_action(ui, g, ui->detail_item - 3, profile);
    clamp_state(ui, cat);
    return DP_CATALOG_ACT_NONE;
  }
  return DP_CATALOG_ACT_NONE;
}
