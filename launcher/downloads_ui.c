/*
 * Interactive pixel-font Get Games screen for downloading Ed25519-verified
 * Dreamport release modules without an account. Pure C11, MIT licensed,
 * zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#include "downloads_ui.h"

#include <stdio.h>
#include <string.h>

enum {
  VISIBLE_ROWS = 6
};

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
  int x1 = x + w > DP_DOWNLOADS_UI_WIDTH ? DP_DOWNLOADS_UI_WIDTH : x + w;
  int y1 = y + h > DP_DOWNLOADS_UI_HEIGHT ? DP_DOWNLOADS_UI_HEIGHT : y + h;
  for (int yy = y0; yy < y1; yy++) {
    uint32_t *row = px + yy * DP_DOWNLOADS_UI_WIDTH;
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
    int gx = x + drawn * 6 * scale;
    for (int col_i = 0; col_i < 5; col_i++) {
      uint8_t bits = glyph[col_i];
      for (int row_i = 0; row_i < 7; row_i++) {
        if ((bits >> row_i) & 1u) {
          fill_rect(px, gx + col_i * scale, y + row_i * scale, scale, scale, col);
        }
      }
    }
  }
}

static int point_in_box(int mx, int my, int x, int y, int w, int h) {
  return mx >= x && mx < x + w && my >= y && my < y + h;
}

static void clamp_scroll(dp_downloads_ui *ui, const dp_download_list *list) {
  int cnt = list ? (int)list->count : 0;
  if (cnt <= 0) {
    ui->selected = 0;
    ui->scroll = 0;
    return;
  }
  if (ui->selected < 0) ui->selected = 0;
  if (ui->selected >= cnt) ui->selected = cnt - 1;
  if (ui->selected < ui->scroll) ui->scroll = ui->selected;
  if (ui->selected >= ui->scroll + VISIBLE_ROWS) ui->scroll = ui->selected - VISIBLE_ROWS + 1;
  if (ui->scroll < 0) ui->scroll = 0;
}

void dp_downloads_ui_init(dp_downloads_ui *ui) {
  if (!ui) return;
  memset(ui, 0, sizeof *ui);
  ui->theme_pref = DP_THEME_SYSTEM;
  ui->theme_mode = DP_THEME_MODE_LIGHT;
}

void dp_downloads_ui_set_theme(dp_downloads_ui *ui, dp_theme_pref pref, dp_theme_mode mode) {
  if (!ui) return;
  ui->theme_pref = pref;
  ui->theme_mode = mode;
}

void dp_downloads_ui_set_note(dp_downloads_ui *ui, const char *note, int is_error) {
  if (!ui) return;
  snprintf(ui->note, sizeof ui->note, "%s", note ? note : "");
  ui->note_is_error = is_error ? 1 : 0;
}

dp_downloads_action dp_downloads_ui_step_input(
  dp_downloads_ui *ui,
  const dp_download_list *list,
  uint32_t ui_keys,
  int mouse_x,
  int mouse_y,
  int mouse_clicked,
  int *out_index
) {
  if (out_index) *out_index = -1;
  if (!ui) return DP_DOWNLOADS_ACT_NONE;
  clamp_scroll(ui, list);

  if (ui_keys & DP_UI_THEME) return DP_DOWNLOADS_ACT_THEME;
  if (ui_keys & DP_UI_BACK) return DP_DOWNLOADS_ACT_BACK;
  if (ui_keys & DP_UI_REPORT) return DP_DOWNLOADS_ACT_REFRESH;

  if (mouse_clicked) {
    if (point_in_box(mouse_x, mouse_y, 420, 14, 96, 22)) return DP_DOWNLOADS_ACT_REFRESH;
    if (point_in_box(mouse_x, mouse_y, 524, 14, 98, 22)) return DP_DOWNLOADS_ACT_BACK;
    int cnt = list ? (int)list->count : 0;
    for (int r = 0; r < VISIBLE_ROWS; r++) {
      int idx = ui->scroll + r;
      if (idx >= cnt) break;
      int ry = 54 + r * 48;
      if (point_in_box(mouse_x, mouse_y, 20, ry, 600, 44)) {
        ui->selected = idx;
        if (out_index) *out_index = idx;
        return DP_DOWNLOADS_ACT_INSTALL;
      }
    }
  }

  int cnt = list ? (int)list->count : 0;
  if (cnt <= 0) return DP_DOWNLOADS_ACT_NONE;

  if (ui_keys & DP_UI_UP) {
    ui->selected = (ui->selected + cnt - 1) % cnt;
    clamp_scroll(ui, list);
  } else if (ui_keys & DP_UI_DOWN) {
    ui->selected = (ui->selected + 1) % cnt;
    clamp_scroll(ui, list);
  } else if (ui_keys & (DP_UI_ACTIVATE | DP_UI_PLAY)) {
    if (out_index) *out_index = ui->selected;
    return DP_DOWNLOADS_ACT_INSTALL;
  }
  return DP_DOWNLOADS_ACT_NONE;
}

void dp_downloads_ui_render(
  dp_downloads_ui *ui,
  const dp_download_list *list,
  const char *target_triple,
  dp_frame *out_frame
) {
  if (!ui) return;
  const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);
  fill_rect(ui->pixels, 0, 0, DP_DOWNLOADS_UI_WIDTH, DP_DOWNLOADS_UI_HEIGHT, pal->page);
  clamp_scroll(ui, list);

  draw_text_clipped(ui->pixels, 20, 16, "Get Dreamports", 2, pal->ink, 18);
  if (target_triple && target_triple[0]) {
    fill_rect(ui->pixels, 260, 14, 150, 22, pal->card_dim);
    stroke_rect(ui->pixels, 260, 14, 150, 22, 1, pal->line);
    char tbuf[48];
    snprintf(tbuf, sizeof tbuf, "Signed (%s)", target_triple);
    draw_text_clipped(ui->pixels, 268, 21, tbuf, 1, pal->dim, 22);
  }

  fill_rect(ui->pixels, 420, 14, 96, 22, pal->chip);
  stroke_rect(ui->pixels, 420, 14, 96, 22, 1, pal->line);
  draw_text_clipped(ui->pixels, 428, 21, "Refresh (R)", 1, pal->on_chip, 14);

  fill_rect(ui->pixels, 524, 14, 98, 22, pal->chip);
  stroke_rect(ui->pixels, 524, 14, 98, 22, 1, pal->line);
  draw_text_clipped(ui->pixels, 536, 21, "Back (Esc)", 1, pal->on_chip, 14);

  int cnt = list ? (int)list->count : 0;
  if (cnt == 0) {
    fill_rect(ui->pixels, 20, 54, 600, 286, pal->paper);
    stroke_rect(ui->pixels, 20, 54, 600, 286, 1, pal->line);
    draw_text_clipped(ui->pixels, 40, 130, "No verified release modules loaded.", 1, pal->ink, 56);
    draw_text_clipped(ui->pixels, 40, 154, "Press R to check releases again (no account needed).", 1, pal->dim, 64);
  } else {
    for (int r = 0; r < VISIBLE_ROWS; r++) {
      int idx = ui->scroll + r;
      if (idx >= cnt) break;
      const dp_download_item *it = &list->items[idx];
      int foc = (idx == ui->selected);
      int ry = 54 + r * 48;

      fill_rect(ui->pixels, 20, ry, 600, 44, foc ? pal->card : pal->paper);
      stroke_rect(ui->pixels, 20, ry, 600, 44, foc ? 2 : 1, foc ? pal->focus : pal->line);

      draw_text_clipped(ui->pixels, 32, ry + 8, it->title[0] ? it->title : it->game_id, 1, pal->ink, 54);
      char sub[192];
      unsigned kb = (unsigned)((it->size_bytes + 1023u) / 1024u);
      snprintf(sub, sizeof sub, "%s  |  %u KiB  |  Ed25519 verified",
               it->platform[0] ? it->platform : it->game_id, kb);
      draw_text_clipped(ui->pixels, 32, ry + 24, sub, 1, pal->dim, 64);

      const char *chip_lbl = "Get";
      uint32_t chip_bg = pal->act;
      uint32_t chip_fg = pal->on_act;
      if (it->state == DP_DL_STATE_INSTALLED) {
        chip_lbl = "Installed";
        chip_bg = pal->ok;
        chip_fg = pal->on_act;
      } else if (it->state == DP_DL_STATE_UPDATE) {
        chip_lbl = "Update";
        chip_bg = pal->warn;
        chip_fg = pal->on_act;
      }
      fill_rect(ui->pixels, 518, ry + 10, 88, 24, chip_bg);
      stroke_rect(ui->pixels, 518, ry + 10, 88, 24, 1, pal->line);
      draw_text_clipped(ui->pixels, 528, ry + 18, chip_lbl, 1, chip_fg, 12);
    }
  }

  if (ui->note[0]) {
    draw_text_clipped(ui->pixels, 20, 356, ui->note, 1, ui->note_is_error ? pal->err : pal->dim, 98);
  }
  draw_text_clipped(
    ui->pixels, 20, 378,
    "Up/Down: Choose  Enter/A: Install  R: Refresh  M: Theme  Esc/B: Back",
    1, pal->dim, 98
  );

  if (out_frame) {
    out_frame->pixels = ui->pixels;
    out_frame->width = DP_DOWNLOADS_UI_WIDTH;
    out_frame->height = DP_DOWNLOADS_UI_HEIGHT;
    out_frame->stride_pixels = DP_DOWNLOADS_UI_WIDTH;
  }
}
