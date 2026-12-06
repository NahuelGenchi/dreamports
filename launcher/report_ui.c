/*
 * Interactive pixel-font Report a Problem screen for the Dreamports native launcher.
 * Renders directly to 640x400 RGBA pixels with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#include "report_ui.h"

#include <stdio.h>
#include <string.h>

enum {
  FOCUS_REASON_BASE = 0,
  FOCUS_SAVE_FILE = 4,
  FOCUS_SEND = 5,
  FOCUS_BACK = 6,
  REPORT_FOCUS_COUNT = 7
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
  int x1 = x + w > DP_REPORT_UI_WIDTH ? DP_REPORT_UI_WIDTH : x + w;
  int y1 = y + h > DP_REPORT_UI_HEIGHT ? DP_REPORT_UI_HEIGHT : y + h;
  for (int yy = y0; yy < y1; yy++) {
    uint32_t *row = px + yy * DP_REPORT_UI_WIDTH;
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

void dp_report_ui_init(dp_report_ui *ui, int in_session) {
  if (!ui) return;
  memset(ui, 0, sizeof *ui);
  ui->reason = DP_REPORT_REASON_LOOKED;
  ui->focus = 0;
  ui->in_session = in_session ? 1 : 0;
  ui->prev_mouse_x = -1;
  ui->prev_mouse_y = -1;
  ui->theme_pref = DP_THEME_SYSTEM;
  ui->theme_mode = DP_THEME_MODE_LIGHT;
}

void dp_report_ui_set_theme(dp_report_ui *ui, dp_theme_pref pref, dp_theme_mode mode) {
  if (!ui) return;
  ui->theme_pref = pref;
  ui->theme_mode = mode;
}

void dp_report_ui_set_note(dp_report_ui *ui, const char *note, int is_error) {
  if (!ui) return;
  snprintf(ui->note, sizeof ui->note, "%s", note ? note : "");
  ui->note_is_error = is_error ? 1 : 0;
}

void dp_report_ui_render(
  dp_report_ui *ui,
  const dp_report_session *session,
  dp_frame *out_frame
) {
  if (!ui) return;
  const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);
  fill_rect(ui->pixels, 0, 0, DP_REPORT_UI_WIDTH, DP_REPORT_UI_HEIGHT, pal->page);

  draw_text_clipped(ui->pixels, 20, 14, "REPORT A PROBLEM", 2, pal->ink, 26);

  char tlbl[32];
  snprintf(tlbl, sizeof tlbl, "Theme: %s", dp_theme_pref_label(ui->theme_pref));
  fill_rect(ui->pixels, 462, 14, 158, 26, pal->chip);
  stroke_rect(ui->pixels, 462, 14, 158, 26, 1, pal->line);
  draw_text_clipped(ui->pixels, 474, 23, tlbl, 1, pal->on_chip, 22);

  uint64_t frames = session ? session->frames : 0u;
  unsigned secs = (unsigned)((frames + 30u) / 60u);
  const char *title = (session && session->game_title[0]) ? session->game_title : "Last session";
  const char *save_txt = (session && session->kept_save) ? "Start save kept" : "No save";
  char summary[320];
  snprintf(summary, sizeof summary, "%s  -  %us (%llu frames)  -  %s",
           title, secs, (unsigned long long)frames, save_txt);
  draw_text_clipped(ui->pixels, 20, 44, summary, 1, pal->dim, 96);

  draw_text_clipped(
    ui->pixels,
    20,
    64,
    "What went wrong? Your button presses and starting save can be saved or sent.",
    1,
    pal->ink,
    96
  );

  for (int i = 0; i < (int)DP_REPORT_REASON_COUNT; i++) {
    int ry = 86 + i * 38;
    int foc = (ui->focus == FOCUS_REASON_BASE + i);
    int checked = ((int)ui->reason == i);
    fill_rect(ui->pixels, 20, ry, 600, 32, pal->card);
    stroke_rect(ui->pixels, 20, ry, 600, 32, foc ? 2 : 1, foc ? pal->focus : pal->line);

    fill_rect(ui->pixels, 34, ry + 9, 14, 14, pal->chip);
    stroke_rect(ui->pixels, 34, ry + 9, 14, 14, 1, checked ? pal->act : pal->line);
    if (checked) fill_rect(ui->pixels, 38, ry + 13, 6, 6, pal->act);

    draw_text_clipped(ui->pixels, 60, ry + 12, dp_report_reason_label((dp_report_reason)i), 1, pal->ink, 76);
  }

  int can_send = (frames >= DP_REPORT_FEWEST_FRAMES);
  int foc_save = (ui->focus == FOCUS_SAVE_FILE);
  int foc_send = (ui->focus == FOCUS_SEND);
  int foc_back = (ui->focus == FOCUS_BACK);

  fill_rect(ui->pixels, 20, 248, 174, 30, pal->chip);
  stroke_rect(ui->pixels, 20, 248, 174, 30, foc_save ? 2 : 1, foc_save ? pal->focus : pal->line);
  draw_text_clipped(ui->pixels, 54, 259, "Save as file", 1, pal->on_chip, 20);

  uint32_t send_bg = can_send ? pal->act : pal->card_dim;
  uint32_t send_fg = can_send ? pal->on_act : pal->dim;
  fill_rect(ui->pixels, 210, 248, 174, 30, send_bg);
  stroke_rect(ui->pixels, 210, 248, 174, 30, foc_send ? 2 : 1, foc_send ? pal->focus : pal->line);
  draw_text_clipped(ui->pixels, 252, 259, "Send report", 1, send_fg, 20);

  const char *back_lbl = ui->in_session ? "Back to game" : "Back";
  int back_tx = ui->in_session ? 430 : 466;
  fill_rect(ui->pixels, 400, 248, 174, 30, pal->chip);
  stroke_rect(ui->pixels, 400, 248, 174, 30, foc_back ? 2 : 1, foc_back ? pal->focus : pal->line);
  draw_text_clipped(ui->pixels, back_tx, 259, back_lbl, 1, pal->on_chip, 20);

  draw_wrapped_two_lines(ui->pixels, 20, 290, DP_REPORT_PROMISE, pal->dim, 96);

  if (ui->note[0]) {
    draw_wrapped_two_lines(ui->pixels, 20, 328, ui->note, ui->note_is_error ? pal->err : pal->ok, 96);
  } else if (!can_send) {
    draw_text_clipped(ui->pixels, 20, 328, DP_REPORT_TOO_SHORT_MSG, 1, pal->dim, 96);
  }

  draw_text_clipped(
    ui->pixels,
    20,
    378,
    "Up/Down/Left/Right: Move  Enter/A: Select  M: Theme  B/Esc: Back",
    1,
    pal->dim,
    98
  );

  if (out_frame) {
    out_frame->pixels = ui->pixels;
    out_frame->width = DP_REPORT_UI_WIDTH;
    out_frame->height = DP_REPORT_UI_HEIGHT;
    out_frame->stride_pixels = DP_REPORT_UI_WIDTH;
  }
}

int dp_report_ui_step_input(
  dp_report_ui *ui,
  uint32_t ui_keys,
  int mouse_x,
  int mouse_y,
  int mouse_clicked
) {
  if (!ui) return DP_REPORT_ACT_NONE;
  int mouse_moved = (mouse_x != ui->prev_mouse_x || mouse_y != ui->prev_mouse_y);
  ui->prev_mouse_x = mouse_x;
  ui->prev_mouse_y = mouse_y;

  if (ui_keys & DP_UI_BACK) return DP_REPORT_ACT_BACK;
  if (ui_keys & DP_UI_THEME) return DP_REPORT_ACT_THEME;

  if (mouse_moved || mouse_clicked) {
    if (point_in_box(mouse_x, mouse_y, 462, 14, 158, 26)) {
      if (mouse_clicked) return DP_REPORT_ACT_THEME;
    }
    for (int i = 0; i < (int)DP_REPORT_REASON_COUNT; i++) {
      int ry = 86 + i * 38;
      if (point_in_box(mouse_x, mouse_y, 20, ry, 600, 32)) {
        ui->focus = FOCUS_REASON_BASE + i;
        if (mouse_clicked) {
          ui->reason = (dp_report_reason)i;
          dp_report_ui_set_note(ui, "", 0);
        }
        return DP_REPORT_ACT_NONE;
      }
    }
    if (point_in_box(mouse_x, mouse_y, 20, 248, 174, 30)) {
      ui->focus = FOCUS_SAVE_FILE;
      if (mouse_clicked) return DP_REPORT_ACT_SAVE_FILE;
    } else if (point_in_box(mouse_x, mouse_y, 210, 248, 174, 30)) {
      ui->focus = FOCUS_SEND;
      if (mouse_clicked) return DP_REPORT_ACT_SEND;
    } else if (point_in_box(mouse_x, mouse_y, 400, 248, 174, 30)) {
      ui->focus = FOCUS_BACK;
      if (mouse_clicked) return DP_REPORT_ACT_BACK;
    }
  }

  if (ui_keys & DP_UI_UP) {
    if (ui->focus >= FOCUS_SAVE_FILE) ui->focus = 3;
    else ui->focus = (ui->focus + REPORT_FOCUS_COUNT - 1) % REPORT_FOCUS_COUNT;
    return DP_REPORT_ACT_NONE;
  }
  if (ui_keys & DP_UI_DOWN) {
    if (ui->focus >= FOCUS_SAVE_FILE) ui->focus = 0;
    else ui->focus = (ui->focus + 1) % REPORT_FOCUS_COUNT;
    return DP_REPORT_ACT_NONE;
  }
  if (ui_keys & DP_UI_LEFT) {
    if (ui->focus > FOCUS_SAVE_FILE && ui->focus <= FOCUS_BACK) ui->focus--;
    else if (ui->focus == FOCUS_SAVE_FILE) ui->focus = FOCUS_BACK;
    return DP_REPORT_ACT_NONE;
  }
  if ((ui_keys & DP_UI_RIGHT) || (ui_keys & DP_UI_NEXT_PANE)) {
    if (ui->focus >= FOCUS_SAVE_FILE && ui->focus < FOCUS_BACK) ui->focus++;
    else if (ui->focus == FOCUS_BACK) ui->focus = FOCUS_SAVE_FILE;
    return DP_REPORT_ACT_NONE;
  }
  if (ui_keys & DP_UI_ACTIVATE) {
    if (ui->focus >= 0 && ui->focus < (int)DP_REPORT_REASON_COUNT) {
      ui->reason = (dp_report_reason)ui->focus;
      dp_report_ui_set_note(ui, "", 0);
      return DP_REPORT_ACT_NONE;
    }
    if (ui->focus == FOCUS_SAVE_FILE) return DP_REPORT_ACT_SAVE_FILE;
    if (ui->focus == FOCUS_SEND) return DP_REPORT_ACT_SEND;
    if (ui->focus == FOCUS_BACK) return DP_REPORT_ACT_BACK;
  }
  return DP_REPORT_ACT_NONE;
}
