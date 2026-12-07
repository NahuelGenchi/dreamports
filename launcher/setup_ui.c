/*
 * Interactive pixel-font copy setup screen for the Dreamports native launcher
 * matching dreamports.net kit/gba/styles/kit.css. Renders at native window
 * resolution (defaulting to 640x400) with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#include "setup_ui.h"
#include "font.h"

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
  ITEM_VIEWER = 8,
  ITEM_THEME = 9,
  ITEM_BACK = 10
};

static int point_in_box(int x, int y, int bx, int by, int bw, int bh) {
  return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

static uint32_t *setup_fb(dp_setup_ui *ui, int *out_w, int *out_h) {
  int w = (ui->vp_w > 0) ? ui->vp_w : DP_SETUP_WIDTH;
  int h = (ui->vp_h > 0) ? ui->vp_h : DP_SETUP_HEIGHT;
  if (w == DP_SETUP_WIDTH && h == DP_SETUP_HEIGHT) {
    *out_w = w;
    *out_h = h;
    return ui->pixels;
  }
  int need = w * h;
  if (!ui->dyn_pixels || ui->dyn_cap < need) {
    free(ui->dyn_pixels);
    ui->dyn_pixels = (uint32_t *)calloc((size_t)need, sizeof(uint32_t));
    if (!ui->dyn_pixels) {
      ui->dyn_cap = 0;
      *out_w = DP_SETUP_WIDTH;
      *out_h = DP_SETUP_HEIGHT;
      return ui->pixels;
    }
    ui->dyn_cap = need;
  }
  *out_w = w;
  *out_h = h;
  return ui->dyn_pixels;
}

static void add_item(dp_setup_ui *ui, int x, int y, int w, int h, int kind, int index) {
  if (ui->item_count >= (int)(sizeof ui->items / sizeof ui->items[0])) return;
  dp_setup_rect *r = &ui->items[ui->item_count++];
  r->x = x;
  r->y = y;
  r->w = w;
  r->h = h;
  r->kind = kind;
  r->index = index;
}

typedef struct setup_metrics {
  int w;
  int h;
  int col_x;
  int col_w;
  int top_y;
  int bot_h;
  int corner_h;
  int corner_y;
  int back_x;
  int back_w;
  int content_top;
  int content_bot;
  int slot_h;
  int extra_h;
  int play_h;
} setup_metrics;

static void compute_metrics(const dp_setup_ui *ui, setup_metrics *m) {
  int w = (ui && ui->vp_w > 0) ? ui->vp_w : DP_SETUP_WIDTH;
  int h = (ui && ui->vp_h > 0) ? ui->vp_h : DP_SETUP_HEIGHT;
  memset(m, 0, sizeof *m);
  m->w = w;
  m->h = h;
  m->col_w = (w >= 620) ? 560 : (w - 36);
  if (m->col_w < 280) m->col_w = 280;
  m->col_x = (w - m->col_w) / 2;
  m->top_y = (h >= 520) ? 16 : 8;
  m->bot_h = (h >= 520) ? 68 : 48;
  m->corner_h = (h >= 520) ? 38 : 30;
  m->corner_y = h - m->bot_h + (m->bot_h - m->corner_h) / 2;
  m->back_x = 18;
  m->back_w = dp_ui_corner_width_for(DP_HINT_BACK, ui ? ui->input_mode : DP_UI_INPUT_KEYS);
  m->content_top = (h >= 520) ? 56 : 40;
  m->content_bot = h - m->bot_h - 6;
  m->slot_h = (h >= 520) ? 64 : 50;
  m->extra_h = (h >= 520) ? 38 : 26;
  m->play_h = (h >= 520) ? 46 : 30;
}

static void build_layout(dp_setup_ui *ui, const dp_copies_state *copies) {
  setup_metrics m;
  compute_metrics(ui, &m);
  ui->item_count = 0;

  uint32_t shown_slots = copies ? copies->slot_count : 0u;
  if (shown_slots > 6u) shown_slots = 6u;
  uint32_t shown_extras = (copies && copies->extra_count > 0u) ? copies->extra_count : 0u;
  if (shown_extras > 8u) shown_extras = 8u;

  int hdr_h = (m.h >= 520) ? 56 : 42;
  int slots_h = (int)shown_slots * m.slot_h;
  int extras_h = (shown_extras > 0u) ? (24 + (int)shown_extras * m.extra_h + 6) : 0;
  int card_h = slots_h + extras_h;
  if (card_h < 40 && shown_slots == 0u) card_h = 40;
  int note_h = ui->note[0] ? 24 : 0;
  int total_h = hdr_h + card_h + 14 + m.play_h + 12 + 30 + note_h;
  int avail_h = m.content_bot - m.content_top;
  ui->max_scroll = (total_h > avail_h) ? (total_h - avail_h) : 0;
  if (ui->scroll_top < 0) ui->scroll_top = 0;
  if (ui->scroll_top > ui->max_scroll) ui->scroll_top = ui->max_scroll;

  int base_y = m.content_top - ui->scroll_top;
  if (total_h < avail_h) {
    base_y = m.content_top + (avail_h - total_h) / 3;
  }

  int y = base_y + hdr_h;
  for (uint32_t i = 0u; i < shown_slots; i++) {
    const dp_copy_slot_state *s = &copies->slots[i];
    int by = y + (m.slot_h - 28) / 2;
    if (s->ready) {
      add_item(ui, m.col_x + m.col_w - 166, by, 72, 28, ITEM_PICK_SLOT, (int)i);
      add_item(ui, m.col_x + m.col_w - 86, by, 72, 28, ITEM_REMOVE_SLOT, (int)i);
    } else {
      add_item(ui, m.col_x + m.col_w - 94, by, 80, 28, ITEM_PICK_SLOT, (int)i);
    }
    y += m.slot_h;
  }

  if (shown_extras > 0u) {
    y += 24;
    for (uint32_t i = 0u; i < shown_extras; i++) {
      add_item(ui, m.col_x + 12, y, m.col_w - 24, m.extra_h - 2, ITEM_TOGGLE_EXTRA, (int)i);
      y += m.extra_h;
    }
    y += 6;
  }

  y += 14;
  add_item(ui, m.col_x, y, m.col_w, m.play_h, ITEM_PLAY, 0);
  y += m.play_h + 12;

  int fx = m.col_x;
  add_item(ui, fx, y, 134, 28, ITEM_TOGGLE_REMEMBER, 0);
  fx += 142;
  if (dp_copies_any_saved(copies)) {
    add_item(ui, fx, y, 126, 28, ITEM_FORGET, 0);
    fx += 134;
  }
  add_item(ui, fx, y, 102, 28, ITEM_CONTROLS, 0);

  /* Top-right utility pills: Assets + Theme */
  int pill_h = 26;
  int theme_w = 136;
  int theme_x = m.w - 18 - theme_w;
  int viewer_w = 88;
  int viewer_x = theme_x - 8 - viewer_w;
  add_item(ui, viewer_x, m.top_y, viewer_w, pill_h, ITEM_VIEWER, 0);
  add_item(ui, theme_x, m.top_y, theme_w, pill_h, ITEM_THEME, 0);

  /* Bottom-left ViewBar corner: [Esc <-] */
  add_item(ui, m.back_x, m.corner_y, m.back_w, m.corner_h, ITEM_BACK, 0);

  if (ui->focus >= ui->item_count) ui->focus = ui->item_count > 0 ? ui->item_count - 1 : 0;
  if (ui->focus < 0) ui->focus = 0;
}

void dp_setup_ui_init(dp_setup_ui *ui, const dp_copies_state *copies) {
  if (!ui) return;
  memset(ui, 0, sizeof *ui);
  ui->hover_x = -1;
  ui->hover_y = -1;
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

void dp_setup_ui_free(dp_setup_ui *ui) {
  if (!ui) return;
  free(ui->dyn_pixels);
  ui->dyn_pixels = NULL;
  ui->dyn_cap = 0;
  dp_ui_bg_cache_free(&ui->bg_cache);
}

void dp_setup_ui_set_viewport(dp_setup_ui *ui, int w, int h) {
  if (!ui) return;
  if (w < 320) w = 320;
  if (h < 240) h = 240;
  ui->vp_w = w;
  ui->vp_h = h;
}

int dp_setup_ui_scroll_wheel(dp_setup_ui *ui, int wheel_y) {
  if (!ui || wheel_y == 0 || ui->max_scroll <= 0) return 0;
  int next = ui->scroll_top + (wheel_y < 0 ? 32 : -32);
  if (next < 0) next = 0;
  if (next > ui->max_scroll) next = ui->max_scroll;
  if (next == ui->scroll_top) return 0;
  ui->scroll_top = next;
  return 1;
}

void dp_setup_ui_set_theme(dp_setup_ui *ui, dp_theme_pref pref, dp_theme_mode mode) {
  if (!ui) return;
  ui->theme_pref = pref;
  ui->theme_mode = mode;
}

void dp_setup_ui_set_input_mode(dp_setup_ui *ui, dp_ui_input_mode mode) {
  if (!ui) return;
  ui->input_mode = mode;
}

void dp_setup_ui_set_note(dp_setup_ui *ui, const char *note, int is_error) {
  if (!ui) return;
  snprintf(ui->note, sizeof ui->note, "%s", note ? note : "");
  ui->note_is_error = is_error ? 1 : 0;
}

static void draw_notched_btn(
  const dp_setup_ui *ui,
  const setup_metrics *m,
  const dp_theme_palette *pal,
  uint32_t *fb,
  const dp_setup_rect *r,
  int focused,
  uint32_t fill,
  uint32_t border,
  uint32_t fg,
  const char *label,
  dp_font_style font
) {
  int hov = point_in_box(ui->hover_x, ui->hover_y, r->x, r->y, r->w, r->h);
  uint32_t bg = (hov && fill == pal->paper) ? pal->hover : fill;
  uint32_t bd = focused ? pal->focus : (hov ? pal->blue : border);
  dp_ui_draw_notched_box(fb, m->w, m->h, r->x, r->y, r->w, r->h, bg, bd, 2);
  int tw = dp_font_measure(font, label);
  int tx = r->x + (r->w - tw) / 2;
  if (tx < r->x + 6) tx = r->x + 6;
  int ty = r->y + (r->h - dp_font_line_height(font)) / 2;
  dp_font_draw_clipped(fb, m->w, m->h, tx, ty, r->w - 12, font, fg, label);
}

void dp_setup_ui_render(dp_setup_ui *ui, const dp_copies_state *copies, int drag_hover, dp_frame *out_frame) {
  if (!ui) return;
  int W = 0, H = 0;
  uint32_t *fb = setup_fb(ui, &W, &H);
  build_layout(ui, copies);
  setup_metrics m;
  compute_metrics(ui, &m);

  const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);
  dp_ui_draw_page_bg(fb, W, H, pal, ui->theme_mode, (ui->vp_w > 0 && ui->vp_h > 0) ? &ui->bg_cache : NULL);

  const dp_module_info *info = copies ? copies->info : NULL;
  const char *title = (info && info->title && info->title[0]) ? info->title : "Dreamports Launcher";
  const char *con = (info && info->console_name && info->console_name[0]) ? info->console_name : "Console";

  uint32_t shown_slots = copies ? copies->slot_count : 0u;
  if (shown_slots > 6u) shown_slots = 6u;
  uint32_t shown_extras = (copies && copies->extra_count > 0u) ? copies->extra_count : 0u;
  if (shown_extras > 8u) shown_extras = 8u;

  int hdr_h = (H >= 520) ? 56 : 42;
  int slots_h = (int)shown_slots * m.slot_h;
  int extras_h = (shown_extras > 0u) ? (24 + (int)shown_extras * m.extra_h + 6) : 0;
  int card_h = slots_h + extras_h;
  if (card_h < 40 && shown_slots == 0u) card_h = 40;
  int note_h = ui->note[0] ? 24 : 0;
  int total_h = hdr_h + card_h + 14 + m.play_h + 12 + 30 + note_h;
  int avail_h = m.content_bot - m.content_top;

  int base_y = m.content_top - ui->scroll_top;
  if (total_h < avail_h) base_y = m.content_top + (avail_h - total_h) / 3;

  dp_font_draw_clipped(fb, W, H, m.col_x, base_y, m.col_w, DP_FONT_SM, pal->blue, con);
  dp_font_draw_clipped(fb, W, H, m.col_x, base_y + (H >= 520 ? 18 : 14), m.col_w,
                       DP_FONT_LG_BOLD, pal->ink, title);

  int card_y = base_y + hdr_h;
  dp_ui_draw_notched_box(fb, W, H, m.col_x, card_y, m.col_w, card_h, pal->paper, pal->line, 2);

  int item_cursor = 0;
  int y = card_y;
  for (uint32_t i = 0u; i < shown_slots; i++) {
    const dp_copy_slot_state *s = &copies->slots[i];
    if (i > 0u) dp_ui_draw_line_h(fb, W, H, m.col_x + 2, y, m.col_w - 4, 2, pal->line);

    int row_hov = point_in_box(ui->hover_x, ui->hover_y, m.col_x, y, m.col_w, m.slot_h);
    if (row_hov) {
      dp_ui_fill_rect(fb, W, H, m.col_x + 2, y + 2, m.col_w - 4, m.slot_h - 4, pal->hover);
    }

    int tx = m.col_x + 16;
    if (s->ready) {
      dp_ui_draw_notched_box(fb, W, H, tx, y + 12, 12, 12, pal->blue, pal->blue, 1);
      tx += 22;
    }
    int max_lw = (s->ready ? (m.col_w - 196) : (m.col_w - 120)) - (tx - m.col_x);
    if (max_lw < 80) max_lw = 80;
    dp_font_draw_clipped(fb, W, H, tx, y + (H >= 520 ? 10 : 7), max_lw, DP_FONT_MD, pal->ink, s->label);

    char detail[256];
    if (s->ready) {
      char sh[9];
      snprintf(sh, sizeof sh, "%.8s", s->sha1);
      snprintf(detail, sizeof detail, "%s  SHA-1 %s", s->version_name, sh);
    } else if (s->status_is_error && s->status[0]) {
      snprintf(detail, sizeof detail, "! %s", s->status);
    } else if (!s->required && s->disabled_extras[0]) {
      snprintf(detail, sizeof detail, "Optional - Off: %s", s->disabled_extras);
    } else {
      snprintf(detail, sizeof detail, "%s", s->required ? "Required - click Add or drop file" : "Optional");
    }
    dp_font_draw_clipped(fb, W, H, tx, y + (H >= 520 ? 32 : 26), max_lw, DP_FONT_SM,
                         s->status_is_error ? pal->ink : pal->dim, detail);

    if (s->ready) {
      const dp_setup_rect *r1 = &ui->items[item_cursor];
      int foc1 = (ui->focus == item_cursor++);
      draw_notched_btn(ui, &m, pal, fb, r1, foc1, pal->paper, pal->line, pal->ink, "Change", DP_FONT_SM);

      const dp_setup_rect *r2 = &ui->items[item_cursor];
      int foc2 = (ui->focus == item_cursor++);
      draw_notched_btn(ui, &m, pal, fb, r2, foc2, pal->paper, pal->line, pal->ink, "Remove", DP_FONT_SM);
    } else {
      const dp_setup_rect *r1 = &ui->items[item_cursor];
      int foc1 = (ui->focus == item_cursor++);
      uint32_t abg = s->required ? pal->sky : pal->paper;
      uint32_t abd = s->required ? pal->sky : pal->line;
      uint32_t afg = s->required ? 0xFF38170Au : pal->ink;
      draw_notched_btn(ui, &m, pal, fb, r1, foc1, abg, abd, afg, "Add", DP_FONT_SM);
    }
    y += m.slot_h;
  }

  if (shown_extras > 0u) {
    if (shown_slots > 0u) dp_ui_draw_line_h(fb, W, H, m.col_x + 2, y, m.col_w - 4, 2, pal->line);
    dp_font_draw(fb, W, H, m.col_x + 16, y + 6, DP_FONT_SM, pal->dim, "Extras");
    y += 24;
    for (uint32_t i = 0u; i < shown_extras; i++) {
      const dp_extra_desc *ex = &info->extras[i];
      int avail = dp_copies_extra_available(copies, i);
      int on = avail && copies->extra_enabled[i];
      const dp_setup_rect *r = &ui->items[item_cursor];
      int foc = (ui->focus == item_cursor++);
      int hov = point_in_box(ui->hover_x, ui->hover_y, r->x, r->y, r->w, r->h);
      if (hov) dp_ui_fill_rect(fb, W, H, r->x, r->y, r->w, r->h, pal->hover);
      if (foc) dp_ui_draw_notched_box(fb, W, H, r->x, r->y, r->w, r->h, 0u, pal->focus, 2);

      char eline[160];
      if (!avail && ex->needs_copy && ex->needs_copy[0]) {
        int sidx = dp_copies_find_slot(copies, ex->needs_copy);
        const char *need_lbl = sidx >= 0 ? copies->slots[sidx].label : ex->needs_copy;
        snprintf(eline, sizeof eline, "%s (needs %s)", ex->name ? ex->name : ex->id, need_lbl);
      } else {
        snprintf(eline, sizeof eline, "%s", ex->name ? ex->name : ex->id);
      }
      dp_font_draw_clipped(fb, W, H, m.col_x + 24,
                           y + (m.extra_h - dp_font_line_height(DP_FONT_SM)) / 2,
                           m.col_w - 88, DP_FONT_SM, avail ? pal->ink : pal->dim, eline);

      int sw_x = m.col_x + m.col_w - 16 - 36;
      int sw_y = y + (m.extra_h - 20) / 2;
      if (!avail) {
        dp_ui_draw_pixel_icon(fb, W, H, sw_x + 12, sw_y + 3, 2, DP_ICON_LOCK, pal->warn);
      } else {
        dp_ui_draw_switch(fb, W, H, sw_x, sw_y, on, pal);
      }
      y += m.extra_h;
    }
    y += 6;
  } else if (shown_slots == 0u) {
    dp_font_draw(fb, W, H, m.col_x + 16, y + 12, DP_FONT_SM, pal->dim, "No copies required for this game.");
  }

  while (item_cursor < ui->item_count) {
    const dp_setup_rect *r = &ui->items[item_cursor];
    int foc = (ui->focus == item_cursor++);
    if (r->kind == ITEM_PLAY) {
      int can_play = copies && dp_copies_ready(copies);
      int hov = point_in_box(ui->hover_x, ui->hover_y, r->x, r->y, r->w, r->h);
      uint32_t pbg = can_play ? (hov ? pal->act : pal->sky) : pal->hover;
      uint32_t pbd = foc ? pal->focus : (can_play ? (hov ? pal->act : pal->sky) : pal->line);
      uint32_t pfg = can_play ? (hov ? pal->on_act : 0xFF38170Au) : pal->dim;
      dp_ui_draw_notched_box(fb, W, H, r->x, r->y, r->w, r->h, pbg, pbd, 2);
      const char *plab = "Play";
      int pw = dp_font_measure(DP_FONT_MD_BOLD, plab);
      dp_font_draw(fb, W, H, r->x + (r->w - pw) / 2,
                   r->y + (r->h - dp_font_line_height(DP_FONT_MD_BOLD)) / 2,
                   DP_FONT_MD_BOLD, pfg, plab);
    } else if (r->kind == ITEM_TOGGLE_REMEMBER) {
      int hov = point_in_box(ui->hover_x, ui->hover_y, r->x, r->y, r->w, r->h);
      dp_ui_draw_notched_box(fb, W, H, r->x, r->y, r->w, r->h, hov ? pal->hover : pal->paper,
                             foc ? pal->focus : pal->line, 2);
      int cbx = r->x + 10;
      int cby = r->y + (r->h - 14) / 2;
      int rem = (copies && copies->remember) ? 1 : 0;
      dp_ui_draw_notched_box(fb, W, H, cbx, cby, 14, 14, rem ? pal->blue : pal->paper,
                             rem ? pal->blue : pal->dim, 2);
      if (rem) dp_ui_fill_rect(fb, W, H, cbx + 4, cby + 4, 6, 6, pal->paper);
      dp_font_draw_clipped(fb, W, H, cbx + 22, r->y + (r->h - dp_font_line_height(DP_FONT_SM)) / 2,
                           r->w - 38, DP_FONT_SM, pal->ink, "Remember");
    } else if (r->kind == ITEM_FORGET) {
      draw_notched_btn(ui, &m, pal, fb, r, foc, pal->paper, pal->line, pal->ink, "Forget saved", DP_FONT_SM);
    } else if (r->kind == ITEM_CONTROLS) {
      draw_notched_btn(ui, &m, pal, fb, r, foc, pal->paper, pal->line, pal->ink, "Controls", DP_FONT_SM);
    } else if (r->kind == ITEM_VIEWER) {
      draw_notched_btn(ui, &m, pal, fb, r, foc, pal->paper, pal->line, pal->ink, "Assets", DP_FONT_SM);
    } else if (r->kind == ITEM_THEME) {
      char tlbl[32];
      snprintf(tlbl, sizeof tlbl, "Theme: %s", dp_theme_pref_label(ui->theme_pref));
      draw_notched_btn(ui, &m, pal, fb, r, foc, pal->paper, pal->line, pal->ink, tlbl, DP_FONT_SM);
    } else if (r->kind == ITEM_BACK) {
      int hov = point_in_box(ui->hover_x, ui->hover_y, r->x, r->y, r->w, r->h);
      dp_ui_draw_corner_for(fb, W, H, r->x, r->y, r->w, r->h,
                            DP_HINT_BACK, ui->input_mode, DP_ICON_BACK, pal->ink, hov,
                            foc ? pal->focus : pal->line, pal);
    }
  }

  if (ui->note[0]) {
    int ny = y + 14 + m.play_h + 44;
    if (ny + 18 <= m.content_bot) {
      dp_font_draw_clipped(fb, W, H, m.col_x, ny, m.col_w, DP_FONT_SM,
                           ui->note_is_error ? pal->err : pal->dim, ui->note);
    }
  }

  if (drag_hover) {
    dp_ui_draw_notched_box(fb, W, H, 12, 12, W - 24, H - 24, 0u, pal->blue, 2);
    int dw = 320;
    if (dw > W - 40) dw = W - 40;
    int dh = 60;
    int dx = (W - dw) / 2;
    int dy = (H - dh) / 2;
    dp_ui_draw_notched_box(fb, W, H, dx, dy, dw, dh, pal->paper, pal->blue, 2);
    const char *dmsg = "Drop copy files here";
    int dmw = dp_font_measure(DP_FONT_MD, dmsg);
    dp_font_draw(fb, W, H, dx + (dw - dmw) / 2, dy + (dh - dp_font_line_height(DP_FONT_MD)) / 2,
                 DP_FONT_MD, pal->ink, dmsg);
  }

  if (out_frame) {
    out_frame->pixels = fb;
    out_frame->width = W;
    out_frame->height = H;
    out_frame->stride_pixels = W;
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
  if (mouse_x >= 0 && mouse_y >= 0) {
    ui->hover_x = mouse_x;
    ui->hover_y = mouse_y;
  }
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
  if (sel->kind == ITEM_CONTROLS) return DP_SETUP_ACT_CONTROLS;
  if (sel->kind == ITEM_VIEWER) return DP_SETUP_ACT_VIEWER;
  if (sel->kind == ITEM_THEME) return DP_SETUP_ACT_THEME;
  if (sel->kind == ITEM_BACK) return DP_SETUP_ACT_QUIT;
  if (sel->kind == ITEM_PLAY) {
    if (dp_copies_ready(copies)) return DP_SETUP_ACT_PLAY;
    dp_setup_ui_set_note(ui, "Attach required copies before playing.", 1);
    return DP_SETUP_ACT_NONE;
  }
  return DP_SETUP_ACT_NONE;
}
