/*
 * Interactive pixel-font Controls remapping screen for the Dreamports native
 * launcher. Renders directly to 640x400 RGBA pixels with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#include "controls_ui.h"

#include <stdio.h>
#include <string.h>

#define VISIBLE_CTRL_ROWS 8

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
  int x1 = x + w > DP_CONTROLS_WIDTH ? DP_CONTROLS_WIDTH : x + w;
  int y1 = y + h > DP_CONTROLS_HEIGHT ? DP_CONTROLS_HEIGHT : y + h;
  for (int yy = y0; yy < y1; yy++) {
    uint32_t *row = px + yy * DP_CONTROLS_WIDTH;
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

static int point_in_box(int x, int y, int bx, int by, int bw, int bh) {
  return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

static void clamp_state(dp_controls_ui *ui, const dp_console_controls *cc) {
  if (!ui) return;
  int btn_cnt = cc ? (int)cc->button_count : 0;
  int max_row = btn_cnt + 1; /* btn_cnt = bottom bar, btn_cnt + 1 = header Theme toggle */
  if (ui->focus_row < 0) ui->focus_row = 0;
  if (ui->focus_row > max_row) ui->focus_row = max_row;
  if (ui->focus_col < 0) ui->focus_col = 0;
  if (ui->focus_col > 1) ui->focus_col = 1;

  if (btn_cnt <= VISIBLE_CTRL_ROWS) {
    ui->scroll_top = 0;
  } else {
    int target = ui->focus_row < btn_cnt ? ui->focus_row : (btn_cnt - 1);
    if (ui->focus_row == max_row) target = 0;
    if (target < ui->scroll_top) ui->scroll_top = target;
    if (target >= ui->scroll_top + VISIBLE_CTRL_ROWS) {
      ui->scroll_top = target - VISIBLE_CTRL_ROWS + 1;
    }
    if (ui->scroll_top < 0) ui->scroll_top = 0;
    if (ui->scroll_top + VISIBLE_CTRL_ROWS > btn_cnt) ui->scroll_top = btn_cnt - VISIBLE_CTRL_ROWS;
  }
}

void dp_controls_ui_init(dp_controls_ui *ui, const dp_console_controls *cc) {
  if (!ui) return;
  memset(ui, 0, sizeof *ui);
  ui->prev_mouse_x = -1;
  ui->prev_mouse_y = -1;
  ui->theme_pref = DP_THEME_SYSTEM;
  ui->theme_mode = DP_THEME_MODE_LIGHT;
  clamp_state(ui, cc);
}

void dp_controls_ui_set_theme(dp_controls_ui *ui, dp_theme_pref pref, dp_theme_mode mode) {
  if (!ui) return;
  ui->theme_pref = pref;
  ui->theme_mode = mode;
}

void dp_controls_ui_set_note(dp_controls_ui *ui, const char *note, int is_error) {
  if (!ui) return;
  snprintf(ui->note, sizeof ui->note, "%s", note ? note : "");
  ui->note_is_error = is_error ? 1 : 0;
}

void dp_controls_ui_render(dp_controls_ui *ui, const dp_console_controls *cc, dp_frame *out_frame) {
  if (!ui) return;
  clamp_state(ui, cc);
  const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);
  fill_rect(ui->pixels, 0, 0, DP_CONTROLS_WIDTH, DP_CONTROLS_HEIGHT, pal->page);

  const char *cname = (cc && cc->console_name[0]) ? cc->console_name : "Console";
  draw_text_clipped(ui->pixels, 24, 14, "Controls", 2, pal->ink, 20);
  char sub[200];
  snprintf(sub, sizeof sub, "%s  |  Select Keyboard or Controller cell to rebind", cname);
  draw_text_clipped(ui->pixels, 24, 34, sub, 1, pal->dim, 70);

  int bar_row = cc ? (int)cc->button_count : 0;
  int theme_foc = (ui->focus_row == bar_row + 1 && !ui->listening);
  char tlbl[32];
  snprintf(tlbl, sizeof tlbl, "Theme: %s", dp_theme_pref_label(ui->theme_pref));
  fill_rect(ui->pixels, 462, 14, 160, 26, pal->chip);
  stroke_rect(ui->pixels, 462, 14, 160, 26, theme_foc ? 2 : 1, theme_foc ? pal->focus : pal->line);
  draw_text_clipped(ui->pixels, 476, 23, tlbl, 1, pal->on_chip, 22);

  draw_text_clipped(ui->pixels, 34, 54, "Button", 1, pal->dim, 20);
  draw_text_clipped(ui->pixels, 232, 54, "Keyboard", 1, pal->dim, 20);
  draw_text_clipped(ui->pixels, 424, 54, "Controller", 1, pal->dim, 20);

  if (cc && cc->button_count > VISIBLE_CTRL_ROWS) {
    char sc[32];
    int hi = ui->scroll_top + VISIBLE_CTRL_ROWS;
    if (hi > (int)cc->button_count) hi = (int)cc->button_count;
    snprintf(sc, sizeof sc, "%d-%d / %u", ui->scroll_top + 1, hi, (unsigned)cc->button_count);
    draw_text_clipped(ui->pixels, 546, 54, sc, 1, pal->dim, 14);
  }

  stroke_rect(ui->pixels, 20, 68, 600, 260, 1, pal->line);
  if (!cc || cc->button_count == 0u) {
    draw_text_clipped(ui->pixels, 36, 92, "No buttons declared.", 1, pal->dim, 40);
  } else {
    for (int r = 0; r < VISIBLE_CTRL_ROWS; r++) {
      int idx = ui->scroll_top + r;
      if (idx >= (int)cc->button_count) break;
      const dp_button_binding *b = &cc->buttons[idx];
      int ry = 72 + r * 32;
      int row_foc = (ui->focus_row == idx);
      fill_rect(ui->pixels, 24, ry, 592, 28, row_foc ? pal->card : pal->card_dim);

      char blabel[64];
      dp_button_label(b->name, blabel, sizeof blabel);
      draw_text_clipped(ui->pixels, 34, ry + 10, blabel, 1, pal->ink, 28);

      int kf = (row_foc && ui->focus_col == 0);
      int kl = (kf && ui->listening);
      int kmod = (b->key != b->default_key);
      fill_rect(ui->pixels, 228, ry + 1, 180, 26, kl ? pal->listen_bg : pal->chip);
      stroke_rect(ui->pixels, 228, ry + 1, 180, 26, kf ? 2 : 1,
                  kf ? pal->focus : (kmod ? pal->ok : pal->line));
      draw_text_clipped(ui->pixels, 238, ry + 10, kl ? "Listening..." : dp_key_label(b->key),
                        1, kl ? pal->listen_fg : pal->on_chip, 26);

      int pf = (row_foc && ui->focus_col == 1);
      int pl = (pf && ui->listening);
      int pmod = (b->pad != b->default_pad);
      fill_rect(ui->pixels, 420, ry + 1, 188, 26, pl ? pal->listen_bg : pal->chip);
      stroke_rect(ui->pixels, 420, ry + 1, 188, 26, pf ? 2 : 1,
                  pf ? pal->focus : (pmod ? pal->ok : pal->line));
      draw_text_clipped(ui->pixels, 430, ry + 10, pl ? "Listening..." : dp_pad_label(b->pad),
                        1, pl ? pal->listen_fg : pal->on_chip, 26);
    }
  }

  int reset_foc = (ui->focus_row == bar_row && ui->focus_col == 0);
  fill_rect(ui->pixels, 24, 336, 180, 24, pal->chip);
  stroke_rect(ui->pixels, 24, 336, 180, 24, reset_foc ? 2 : 1, reset_foc ? pal->focus : pal->line);
  draw_text_clipped(ui->pixels, 60, 344, "Reset defaults", 1, pal->on_chip, 20);

  int back_foc = (ui->focus_row == bar_row && ui->focus_col == 1);
  fill_rect(ui->pixels, 504, 336, 112, 24, pal->chip);
  stroke_rect(ui->pixels, 504, 336, 112, 24, back_foc ? 2 : 1, back_foc ? pal->focus : pal->line);
  draw_text_clipped(ui->pixels, 546, 344, "Back", 1, pal->on_chip, 10);

  if (ui->note[0]) {
    draw_text_clipped(ui->pixels, 24, 366, ui->note, 1, ui->note_is_error ? pal->err : pal->dim, 96);
  }
  draw_text_clipped(
    ui->pixels,
    24,
    382,
    "Up/Down: Button   Left/Right: Key/Pad   Enter/A: Rebind   M: Theme   Esc/B: Back",
    1,
    pal->dim,
    96
  );

  if (out_frame) {
    out_frame->pixels = ui->pixels;
    out_frame->width = DP_CONTROLS_WIDTH;
    out_frame->height = DP_CONTROLS_HEIGHT;
    out_frame->stride_pixels = DP_CONTROLS_WIDTH;
  }
}

static void persist_controls(dp_controls_ui *ui, const dp_controls_store *store, const char *controls_path) {
  if (!store || !controls_path || !controls_path[0]) return;
  char err[256];
  if (!dp_controls_save(store, controls_path, err, sizeof err)) {
    dp_controls_ui_set_note(ui, err, 1);
  }
}

static void start_listen(dp_controls_ui *ui) {
  ui->listening = 1;
  dp_controls_ui_set_note(ui, "Press a key or controller button, or Esc to cancel", 0);
}

int dp_controls_ui_step_input(
  dp_controls_ui *ui,
  dp_controls_store *store,
  dp_console_controls *cc,
  const char *controls_path,
  uint32_t ui_keys,
  dp_key_code captured_key,
  dp_pad_code captured_pad,
  int mouse_x,
  int mouse_y,
  int mouse_clicked
) {
  if (!ui || !cc) return DP_CONTROLS_ACT_NONE;
  clamp_state(ui, cc);
  int bar_row = (int)cc->button_count;

  if (ui->listening) {
    if (captured_key == DP_KEY_ESCAPE) {
      ui->listening = 0;
      dp_controls_ui_set_note(ui, "Canceled rebind.", 0);
      return DP_CONTROLS_ACT_NONE;
    }
    if (ui->focus_row >= 0 && ui->focus_row < bar_row) {
      char msg[256];
      if (ui->focus_col == 0 && captured_key != DP_KEY_NONE) {
        if (dp_controls_rebind_key(store, cc, (uint32_t)ui->focus_row, captured_key, msg, sizeof msg)) {
          ui->listening = 0;
          ui->dirty = 1;
          dp_controls_ui_set_note(ui, msg, 0);
          persist_controls(ui, store, controls_path);
        } else {
          dp_controls_ui_set_note(ui, msg[0] ? msg : "Key cannot be bound.", 1);
        }
        return DP_CONTROLS_ACT_NONE;
      }
      if (ui->focus_col == 1 && captured_pad != DP_PAD_NONE) {
        if (dp_controls_rebind_pad(store, cc, (uint32_t)ui->focus_row, captured_pad, msg, sizeof msg)) {
          ui->listening = 0;
          ui->dirty = 1;
          dp_controls_ui_set_note(ui, msg, 0);
          persist_controls(ui, store, controls_path);
        } else {
          dp_controls_ui_set_note(ui, msg[0] ? msg : "Controller input cannot be bound.", 1);
        }
        return DP_CONTROLS_ACT_NONE;
      }
    }
    return DP_CONTROLS_ACT_NONE;
  }

  int mouse_moved = (mouse_x != ui->prev_mouse_x || mouse_y != ui->prev_mouse_y);
  ui->prev_mouse_x = mouse_x;
  ui->prev_mouse_y = mouse_y;

  if (mouse_moved || mouse_clicked) {
    if (point_in_box(mouse_x, mouse_y, 462, 14, 160, 26)) {
      ui->focus_row = bar_row + 1;
      if (mouse_clicked) return DP_CONTROLS_ACT_THEME;
    } else {
      for (int r = 0; r < VISIBLE_CTRL_ROWS; r++) {
      int idx = ui->scroll_top + r;
      if (idx >= bar_row) break;
      int ry = 72 + r * 32;
      if (point_in_box(mouse_x, mouse_y, 228, ry + 1, 180, 26)) {
        ui->focus_row = idx;
        ui->focus_col = 0;
        if (mouse_clicked) {
          start_listen(ui);
          return DP_CONTROLS_ACT_NONE;
        }
        break;
      }
      if (point_in_box(mouse_x, mouse_y, 420, ry + 1, 188, 26)) {
        ui->focus_row = idx;
        ui->focus_col = 1;
        if (mouse_clicked) {
          start_listen(ui);
          return DP_CONTROLS_ACT_NONE;
        }
        break;
      }
    }
    if (point_in_box(mouse_x, mouse_y, 24, 336, 180, 24)) {
      ui->focus_row = bar_row;
      ui->focus_col = 0;
      if (mouse_clicked) {
        dp_controls_reset_console(store, cc);
        ui->dirty = 1;
        dp_controls_ui_set_note(ui, "Restored console defaults.", 0);
        persist_controls(ui, store, controls_path);
        return DP_CONTROLS_ACT_NONE;
      }
    } else if (point_in_box(mouse_x, mouse_y, 504, 336, 112, 24)) {
      ui->focus_row = bar_row;
      ui->focus_col = 1;
      if (mouse_clicked) return DP_CONTROLS_ACT_BACK;
    }
    }
  }

  if (ui_keys & DP_UI_BACK) return DP_CONTROLS_ACT_BACK;
  if (ui_keys & DP_UI_THEME) return DP_CONTROLS_ACT_THEME;

  int max_row = bar_row + 1;
  if (ui_keys & DP_UI_UP) {
    ui->focus_row = (ui->focus_row == 0) ? max_row : (ui->focus_row - 1);
    clamp_state(ui, cc);
    return DP_CONTROLS_ACT_NONE;
  }
  if (ui_keys & DP_UI_DOWN) {
    ui->focus_row = (ui->focus_row >= max_row) ? 0 : (ui->focus_row + 1);
    clamp_state(ui, cc);
    return DP_CONTROLS_ACT_NONE;
  }
  if (ui_keys & (DP_UI_LEFT | DP_UI_RIGHT | DP_UI_NEXT_PANE)) {
    ui->focus_col = !ui->focus_col;
    return DP_CONTROLS_ACT_NONE;
  }

  if ((ui_keys & DP_UI_SECONDARY) && ui->focus_row >= 0 && ui->focus_row < bar_row) {
    char blabel[64];
    char msg[128];
    dp_controls_reset_button(store, cc, (uint32_t)ui->focus_row);
    dp_button_label(cc->buttons[ui->focus_row].name, blabel, sizeof blabel);
    snprintf(msg, sizeof msg, "%s restored to default.", blabel);
    ui->dirty = 1;
    dp_controls_ui_set_note(ui, msg, 0);
    persist_controls(ui, store, controls_path);
    return DP_CONTROLS_ACT_NONE;
  }

  if (ui_keys & DP_UI_ACTIVATE) {
    if (ui->focus_row == bar_row + 1) {
      return DP_CONTROLS_ACT_THEME;
    }
    if (ui->focus_row < bar_row) {
      start_listen(ui);
      return DP_CONTROLS_ACT_NONE;
    }
    if (ui->focus_col == 0) {
      dp_controls_reset_console(store, cc);
      ui->dirty = 1;
      dp_controls_ui_set_note(ui, "Restored console defaults.", 0);
      persist_controls(ui, store, controls_path);
      return DP_CONTROLS_ACT_NONE;
    }
    return DP_CONTROLS_ACT_BACK;
  }
  return DP_CONTROLS_ACT_NONE;
}
