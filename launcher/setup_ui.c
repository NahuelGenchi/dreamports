/*
 * Interactive pixel-font copy setup screen for the Dreamports native launcher.
 * Renders directly to 640x400 RGBA pixels with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#include "setup_ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
  ITEM_PICK_SLOT = 1,
  ITEM_REMOVE_SLOT = 2,
  ITEM_TOGGLE_EXTRA = 3,
  ITEM_TOGGLE_REMEMBER = 4,
  ITEM_FORGET = 5,
  ITEM_CONTROLS = 6,
  ITEM_PLAY = 7,
  ITEM_THEME = 8,
  ITEM_VIEWER = 9
};

/* Standard public-domain 5x7 column-encoded bitmap font for printable ASCII (32..126). */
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
  int x1 = x + w > DP_SETUP_WIDTH ? DP_SETUP_WIDTH : x + w;
  int y1 = y + h > DP_SETUP_HEIGHT ? DP_SETUP_HEIGHT : y + h;
  for (int yy = y0; yy < y1; yy++) {
    uint32_t *row = px + yy * DP_SETUP_WIDTH;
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

static void add_item(dp_setup_ui *ui, int x, int y, int w, int h, int kind, int idx) {
  if (ui->item_count >= (int)(sizeof ui->items / sizeof ui->items[0])) return;
  dp_setup_rect *r = &ui->items[ui->item_count++];
  r->x = x;
  r->y = y;
  r->w = w;
  r->h = h;
  r->kind = kind;
  r->index = idx;
}

static void build_layout(dp_setup_ui *ui, const dp_copies_state *copies) {
  ui->item_count = 0;
  if (!copies) return;

  int y = 58;
  uint32_t shown_slots = copies->slot_count > 3u ? 3u : copies->slot_count;
  for (uint32_t i = 0; i < shown_slots; i++) {
    const dp_copy_slot_state *s = &copies->slots[i];
    if (s->ready) {
      add_item(ui, 434, y + 10, 82, 22, ITEM_PICK_SLOT, (int)i);
      add_item(ui, 524, y + 10, 80, 22, ITEM_REMOVE_SLOT, (int)i);
    } else {
      add_item(ui, 504, y + 10, 100, 22, ITEM_PICK_SLOT, (int)i);
    }
    y += 58;
  }

  if (copies->extra_count > 0u) {
    y += 18;
    uint32_t shown_extras = copies->extra_count > 4u ? 4u : copies->extra_count;
    for (uint32_t i = 0; i < shown_extras; i++) {
      add_item(ui, 504, y + 4, 100, 18, ITEM_TOGGLE_EXTRA, (int)i);
      y += 24;
    }
  }

  add_item(ui, 24, 344, 178, 22, ITEM_TOGGLE_REMEMBER, 0);
  if (dp_copies_any_saved(copies)) {
    add_item(ui, 210, 344, 148, 22, ITEM_FORGET, 0);
  }
  add_item(ui, 366, 343, 104, 24, ITEM_CONTROLS, 0);
  add_item(ui, 480, 342, 136, 26, ITEM_PLAY, 0);
  add_item(ui, 368, 14, 86, 26, ITEM_VIEWER, 0);
  add_item(ui, 462, 14, 160, 26, ITEM_THEME, 0);

  if (ui->focus >= ui->item_count) ui->focus = ui->item_count > 0 ? ui->item_count - 1 : 0;
  if (ui->focus < 0) ui->focus = 0;
}

void dp_setup_ui_init(dp_setup_ui *ui, const dp_copies_state *copies) {
  if (!ui) return;
  memset(ui, 0, sizeof *ui);
  ui->theme_pref = DP_THEME_SYSTEM;
  ui->theme_mode = DP_THEME_MODE_LIGHT;
  build_layout(ui, copies);
  if (copies && dp_copies_ready(copies)) {
    for (int i = 0; i < ui->item_count; i++) {
      if (ui->items[i].kind == ITEM_PLAY) {
        ui->focus = i;
        break;
      }
    }
  }
}

void dp_setup_ui_set_theme(dp_setup_ui *ui, dp_theme_pref pref, dp_theme_mode mode) {
  if (!ui) return;
  ui->theme_pref = pref;
  ui->theme_mode = mode;
}

void dp_setup_ui_set_note(dp_setup_ui *ui, const char *note, int is_error) {
  if (!ui) return;
  snprintf(ui->note, sizeof ui->note, "%s", note ? note : "");
  ui->note_is_error = is_error ? 1 : 0;
}

void dp_setup_ui_render(dp_setup_ui *ui, const dp_copies_state *copies, int drag_hover, dp_frame *out_frame) {
  if (!ui) return;
  build_layout(ui, copies);
  const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);
  fill_rect(ui->pixels, 0, 0, DP_SETUP_WIDTH, DP_SETUP_HEIGHT, pal->page);

  const dp_module_info *info = copies ? copies->info : NULL;
  const char *title = (info && info->title && info->title[0]) ? info->title : "Dreamports Launcher";
  const char *con = (info && info->console_name && info->console_name[0]) ? info->console_name : "Console";

  draw_text_clipped(ui->pixels, 24, 16, title, 2, pal->ink, 35);
  char sub[128];
  snprintf(sub, sizeof sub, "%s  |  Drop copy files or pick below", con);
  draw_text_clipped(ui->pixels, 24, 36, sub, 1, pal->dim, 72);

  int item_cursor = 0;
  int y = 58;
  uint32_t shown_slots = (copies && copies->slot_count > 3u) ? 3u : (copies ? copies->slot_count : 0u);

  for (uint32_t i = 0; i < shown_slots; i++) {
    const dp_copy_slot_state *s = &copies->slots[i];
    fill_rect(ui->pixels, 24, y, 592, 50, s->ready ? pal->card : pal->card_dim);
    stroke_rect(ui->pixels, 24, y, 592, 50, 1, s->ready ? pal->ok : pal->line);

    const char *badge = s->ready ? "[OK]" : (s->required ? "[REQ]" : "[OPT]");
    uint32_t bcol = s->ready ? pal->ok : (s->required ? pal->warn : pal->dim);
    draw_text_clipped(ui->pixels, 34, y + 10, badge, 1, bcol, 8);
    draw_text_clipped(ui->pixels, 76, y + 10, s->label, 1, pal->ink, 54);

    char detail[256];
    if (s->ready) {
      char sh[9];
      snprintf(sh, sizeof sh, "%.8s", s->sha1);
      snprintf(detail, sizeof detail, "%s  SHA-1 %s", s->version_name, sh);
    } else if (s->status_is_error && s->status[0]) {
      snprintf(detail, sizeof detail, "%s", s->status);
    } else if (!s->required && s->disabled_extras[0]) {
      snprintf(detail, sizeof detail, "Optional - Off: %s", s->disabled_extras);
    } else {
      snprintf(detail, sizeof detail, "%s", s->required ? "Required - click Add or drop file" : "Optional");
    }
    draw_text_clipped(ui->pixels, 34, y + 26, detail, 1, s->status_is_error ? pal->err : pal->dim, 62);

    if (s->ready) {
      const dp_setup_rect *r1 = &ui->items[item_cursor];
      int foc1 = (ui->focus == item_cursor++);
      fill_rect(ui->pixels, r1->x, r1->y, r1->w, r1->h, pal->chip);
      stroke_rect(ui->pixels, r1->x, r1->y, r1->w, r1->h, foc1 ? 2 : 1, foc1 ? pal->focus : pal->line);
      draw_text_clipped(ui->pixels, r1->x + 14, r1->y + 7, "Change", 1, pal->on_chip, 10);

      const dp_setup_rect *r2 = &ui->items[item_cursor];
      int foc2 = (ui->focus == item_cursor++);
      fill_rect(ui->pixels, r2->x, r2->y, r2->w, r2->h, pal->chip);
      stroke_rect(ui->pixels, r2->x, r2->y, r2->w, r2->h, foc2 ? 2 : 1, foc2 ? pal->focus : pal->line);
      draw_text_clipped(ui->pixels, r2->x + 14, r2->y + 7, "Remove", 1, pal->on_chip, 10);
    } else {
      const dp_setup_rect *r1 = &ui->items[item_cursor];
      int foc1 = (ui->focus == item_cursor++);
      fill_rect(ui->pixels, r1->x, r1->y, r1->w, r1->h, pal->chip);
      stroke_rect(ui->pixels, r1->x, r1->y, r1->w, r1->h, foc1 ? 2 : 1, foc1 ? pal->focus : pal->line);
      draw_text_clipped(ui->pixels, r1->x + 34, r1->y + 7, "Add", 1, pal->on_chip, 8);
    }
    y += 58;
  }

  if (copies && copies->extra_count > 0u) {
    draw_text_clipped(ui->pixels, 24, y + 4, "Extras", 1, pal->dim, 20);
    y += 18;
    uint32_t shown_extras = copies->extra_count > 4u ? 4u : copies->extra_count;
    for (uint32_t i = 0; i < shown_extras; i++) {
      const dp_extra_desc *ex = &info->extras[i];
      int avail = dp_copies_extra_available(copies, i);
      int on = avail && copies->extra_enabled[i];
      const dp_setup_rect *r = &ui->items[item_cursor];
      int foc = (ui->focus == item_cursor++);

      char eline[128];
      if (!avail && ex->needs_copy && ex->needs_copy[0]) {
        int sidx = dp_copies_find_slot(copies, ex->needs_copy);
        const char *need_lbl = sidx >= 0 ? copies->slots[sidx].label : ex->needs_copy;
        snprintf(eline, sizeof eline, "%s (needs %s)", ex->name ? ex->name : ex->id, need_lbl);
      } else {
        snprintf(eline, sizeof eline, "%s", ex->name ? ex->name : ex->id);
      }
      draw_text_clipped(ui->pixels, 32, y + 9, eline, 1, avail ? pal->ink : pal->dim, 74);

      uint32_t sw_bg = avail ? (on ? pal->act : pal->chip) : pal->card_dim;
      uint32_t sw_fg = avail ? (on ? pal->on_act : pal->on_chip) : pal->dim;
      fill_rect(ui->pixels, r->x, r->y, r->w, r->h, sw_bg);
      stroke_rect(ui->pixels, r->x, r->y, r->w, r->h, foc ? 2 : 1, foc ? pal->focus : pal->line);
      draw_text_clipped(ui->pixels, r->x + (avail ? 34 : 20), r->y + 6, avail ? (on ? "ON" : "OFF") : "LOCKED", 1, sw_fg, 10);
      y += 24;
    }
  }

  if (ui->note[0]) {
    draw_text_clipped(ui->pixels, 24, 324, ui->note, 1, ui->note_is_error ? pal->err : pal->dim, 98);
  }

  while (item_cursor < ui->item_count) {
    const dp_setup_rect *r = &ui->items[item_cursor];
    int foc = (ui->focus == item_cursor++);
    if (r->kind == ITEM_TOGGLE_REMEMBER) {
      fill_rect(ui->pixels, r->x, r->y, r->w, r->h, pal->card);
      stroke_rect(ui->pixels, r->x, r->y, r->w, r->h, foc ? 2 : 1, foc ? pal->focus : pal->line);
      char rlbl[48];
      snprintf(rlbl, sizeof rlbl, "[%c] Remember", (copies && copies->remember) ? 'x' : ' ');
      draw_text_clipped(ui->pixels, r->x + 10, r->y + 7, rlbl, 1, pal->ink, 24);
    } else if (r->kind == ITEM_FORGET) {
      fill_rect(ui->pixels, r->x, r->y, r->w, r->h, pal->chip);
      stroke_rect(ui->pixels, r->x, r->y, r->w, r->h, foc ? 2 : 1, foc ? pal->focus : pal->line);
      draw_text_clipped(ui->pixels, r->x + 12, r->y + 7, "Forget saved", 1, pal->on_chip, 20);
    } else if (r->kind == ITEM_CONTROLS) {
      fill_rect(ui->pixels, r->x, r->y, r->w, r->h, pal->chip);
      stroke_rect(ui->pixels, r->x, r->y, r->w, r->h, foc ? 2 : 1, foc ? pal->focus : pal->line);
      draw_text_clipped(ui->pixels, r->x + 22, r->y + 8, "Controls", 1, pal->on_chip, 14);
    } else if (r->kind == ITEM_PLAY) {
      int can_play = copies && dp_copies_ready(copies);
      fill_rect(ui->pixels, r->x, r->y, r->w, r->h, can_play ? pal->act : pal->card_dim);
      stroke_rect(ui->pixels, r->x, r->y, r->w, r->h, foc ? 2 : 1, foc ? pal->focus : (can_play ? pal->ok : pal->line));
      draw_text_clipped(ui->pixels, r->x + 48, r->y + 9, "Play", 1, can_play ? pal->on_act : pal->dim, 10);
    } else if (r->kind == ITEM_VIEWER) {
      fill_rect(ui->pixels, r->x, r->y, r->w, r->h, pal->chip);
      stroke_rect(ui->pixels, r->x, r->y, r->w, r->h, foc ? 2 : 1, foc ? pal->focus : pal->line);
      draw_text_clipped(ui->pixels, r->x + 22, r->y + 9, "Assets", 1, pal->on_chip, 10);
    } else if (r->kind == ITEM_THEME) {
      char tlbl[32];
      snprintf(tlbl, sizeof tlbl, "Theme: %s", dp_theme_pref_label(ui->theme_pref));
      fill_rect(ui->pixels, r->x, r->y, r->w, r->h, pal->chip);
      stroke_rect(ui->pixels, r->x, r->y, r->w, r->h, foc ? 2 : 1, foc ? pal->focus : pal->line);
      draw_text_clipped(ui->pixels, r->x + 14, r->y + 9, tlbl, 1, pal->on_chip, 22);
    }
  }

  if (drag_hover) {
    stroke_rect(ui->pixels, 8, 8, DP_SETUP_WIDTH - 16, DP_SETUP_HEIGHT - 16, 3, pal->focus);
    fill_rect(ui->pixels, 180, 176, 280, 48, pal->page);
    stroke_rect(ui->pixels, 180, 176, 280, 48, 2, pal->focus);
    draw_text_clipped(ui->pixels, 206, 194, "Drop files to attach copies", 1, pal->ink, 36);
  }

  if (out_frame) {
    out_frame->pixels = ui->pixels;
    out_frame->width = DP_SETUP_WIDTH;
    out_frame->height = DP_SETUP_HEIGHT;
    out_frame->stride_pixels = DP_SETUP_WIDTH;
  }
}

static int point_in_rect(const dp_setup_rect *r, int x, int y) {
  return x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h;
}

int dp_setup_ui_step_input(
  dp_setup_ui *ui,
  dp_copies_state *copies,
  uint32_t ui_keys,
  int mouse_x,
  int mouse_y,
  int mouse_clicked,
  int *out_pick_slot
) {
  if (out_pick_slot) *out_pick_slot = -1;
  if (!ui || !copies) return DP_SETUP_ACT_NONE;
  build_layout(ui, copies);

  for (int i = 0; i < ui->item_count; i++) {
    if (point_in_rect(&ui->items[i], mouse_x, mouse_y)) {
      ui->focus = i;
      break;
    }
  }

  if (ui_keys & (DP_UI_UP | DP_UI_LEFT)) {
    if (ui->item_count > 0) ui->focus = (ui->focus + ui->item_count - 1) % ui->item_count;
  } else if (ui_keys & (DP_UI_DOWN | DP_UI_RIGHT)) {
    if (ui->item_count > 0) ui->focus = (ui->focus + 1) % ui->item_count;
  }

  if (ui_keys & DP_UI_BACK) return DP_SETUP_ACT_QUIT;
  if (ui_keys & DP_UI_THEME) return DP_SETUP_ACT_THEME;
  if (ui_keys & DP_UI_VIEWER) return DP_SETUP_ACT_VIEWER;

  if (ui_keys & DP_UI_PLAY) {
    if (dp_copies_ready(copies)) return DP_SETUP_ACT_PLAY;
    dp_setup_ui_set_note(ui, "Attach required copies before playing.", 1);
    return DP_SETUP_ACT_NONE;
  }

  if ((ui_keys & DP_UI_SECONDARY) && ui->focus >= 0 && ui->focus < ui->item_count) {
    const dp_setup_rect *cur = &ui->items[ui->focus];
    if (cur->kind == ITEM_PICK_SLOT || cur->kind == ITEM_REMOVE_SLOT) {
      int sidx = cur->index;
      if (sidx >= 0 && (uint32_t)sidx < copies->slot_count && copies->slots[sidx].ready) {
        char msg[256];
        dp_copies_remove_slot(copies, copies->slots[sidx].id, copies->remember, msg, sizeof msg);
        dp_setup_ui_set_note(ui, msg, 0);
      }
      return DP_SETUP_ACT_NONE;
    }
  }

  int activate = (ui_keys & DP_UI_ACTIVATE) != 0u || mouse_clicked;
  if (!activate || ui->focus < 0 || ui->focus >= ui->item_count) return DP_SETUP_ACT_NONE;

  const dp_setup_rect *sel = &ui->items[ui->focus];
  if (sel->kind == ITEM_PICK_SLOT) {
    if (out_pick_slot) *out_pick_slot = sel->index;
    return DP_SETUP_ACT_PICK_FILE;
  }
  if (sel->kind == ITEM_REMOVE_SLOT) {
    int sidx = sel->index;
    if (sidx >= 0 && (uint32_t)sidx < copies->slot_count) {
      char msg[256];
      dp_copies_remove_slot(copies, copies->slots[sidx].id, copies->remember, msg, sizeof msg);
      dp_setup_ui_set_note(ui, msg, 0);
    }
    return DP_SETUP_ACT_NONE;
  }
  if (sel->kind == ITEM_TOGGLE_EXTRA) {
    int eidx = sel->index;
    if (eidx >= 0 && (uint32_t)eidx < copies->extra_count && copies->info && copies->info->extras) {
      const dp_extra_desc *ex = &copies->info->extras[eidx];
      char err[256];
      if (!dp_copies_set_extra(copies, ex->id, !copies->extra_enabled[eidx], err, sizeof err)) {
        dp_setup_ui_set_note(ui, err, 1);
      } else {
        ui->extras_dirty = 1;
        dp_setup_ui_set_note(ui, "", 0);
      }
    }
    return DP_SETUP_ACT_NONE;
  }
  if (sel->kind == ITEM_TOGGLE_REMEMBER) {
    copies->remember = !copies->remember;
    if (copies->remember) {
      char err[256];
      for (uint32_t i = 0; i < copies->slot_count; i++) {
        if (copies->slots[i].ready) copies->slots[i].saved = 1;
      }
      if (!dp_copies_save(copies, err, sizeof err)) dp_setup_ui_set_note(ui, err, 1);
      else dp_setup_ui_set_note(ui, "Remembered copies enabled.", 0);
    } else {
      dp_setup_ui_set_note(ui, "Copies will not be saved on this device.", 0);
    }
    return DP_SETUP_ACT_NONE;
  }
  if (sel->kind == ITEM_FORGET) {
    char err[256];
    if (dp_copies_forget_all(copies, err, sizeof err)) {
      dp_setup_ui_set_note(ui, "Forgot saved copies on this device.", 0);
    } else {
      dp_setup_ui_set_note(ui, err, 1);
    }
    return DP_SETUP_ACT_NONE;
  }
  if (sel->kind == ITEM_CONTROLS) {
    return DP_SETUP_ACT_CONTROLS;
  }
  if (sel->kind == ITEM_VIEWER) {
    return DP_SETUP_ACT_VIEWER;
  }
  if (sel->kind == ITEM_THEME) {
    return DP_SETUP_ACT_THEME;
  }
  if (sel->kind == ITEM_PLAY) {
    if (dp_copies_ready(copies)) return DP_SETUP_ACT_PLAY;
    dp_setup_ui_set_note(ui, "Attach required copies before playing.", 1);
    return DP_SETUP_ACT_NONE;
  }
  return DP_SETUP_ACT_NONE;
}

