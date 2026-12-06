/*
 * Interactive pixel-font Controls remapping screen for the Dreamports native
 * launcher. Renders at native window resolution (defaulting to 640x400) with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#include "controls_ui.h"
#include "font.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct controls_layout {
  int w;
  int h;
  int card_x;
  int card_w;
  int top_y;
  int theme_x;
  int theme_w;
  int theme_h;
  int col_lbl_y;
  int list_y;
  int row_h;
  int vis_rows;
  int list_h;
  int key_x;
  int key_w;
  int pad_x;
  int pad_w;
  int cell_h;
  int reset_x;
  int reset_y;
  int reset_w;
  int reset_h;
  int note_y;
  int bot_h;
  int corner_y;
  int corner_h;
  int back_x;
  int back_w;
} controls_layout;

static int point_in_box(int x, int y, int bx, int by, int bw, int bh) {
  return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

static uint32_t *controls_fb(dp_controls_ui *ui, int *out_w, int *out_h) {
  int w = (ui->vp_w > 0) ? ui->vp_w : DP_CONTROLS_WIDTH;
  int h = (ui->vp_h > 0) ? ui->vp_h : DP_CONTROLS_HEIGHT;
  if (w == DP_CONTROLS_WIDTH && h == DP_CONTROLS_HEIGHT) {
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
      *out_w = DP_CONTROLS_WIDTH;
      *out_h = DP_CONTROLS_HEIGHT;
      return ui->pixels;
    }
    ui->dyn_cap = need;
  }
  *out_w = w;
  *out_h = h;
  return ui->dyn_pixels;
}

static void compute_layout(const dp_controls_ui *ui, controls_layout *lay) {
  int w = (ui && ui->vp_w > 0) ? ui->vp_w : DP_CONTROLS_WIDTH;
  int h = (ui && ui->vp_h > 0) ? ui->vp_h : DP_CONTROLS_HEIGHT;
  memset(lay, 0, sizeof *lay);
  lay->w = w;
  lay->h = h;
  lay->bot_h = (h >= 520) ? 68 : 48;
  lay->corner_h = (h >= 520) ? 38 : 30;
  lay->corner_y = h - lay->bot_h + (lay->bot_h - lay->corner_h) / 2;
  lay->back_x = 18;
  lay->back_w = 64;

  lay->card_w = (w >= 760) ? 640 : ((w >= 620) ? 592 : (w - 32));
  if (lay->card_w < 300) lay->card_w = 300;
  lay->card_x = (w - lay->card_w) / 2;

  lay->top_y = (h >= 520) ? 24 : 10;
  lay->theme_w = 136;
  lay->theme_h = 26;
  lay->theme_x = w - 18 - lay->theme_w;

  lay->col_lbl_y = lay->top_y + ((h >= 520) ? 54 : 42);
  lay->list_y = lay->col_lbl_y + 20;
  lay->row_h = (h >= 520) ? 42 : 30;
  lay->cell_h = (h >= 520) ? 28 : 22;

  int footer_reserve = 58;
  int avail = h - lay->bot_h - footer_reserve - lay->list_y;
  int vis = (lay->row_h > 0) ? (avail / lay->row_h) : 4;
  if (vis < 4) vis = 4;
  if (vis > 14) vis = 14;
  lay->vis_rows = vis;
  lay->list_h = vis * lay->row_h;

  int col_space = (lay->card_w >= 580) ? 186 : ((lay->card_w - 180) / 2);
  if (col_space < 96) col_space = 96;
  lay->pad_w = col_space - 8;
  lay->pad_x = lay->card_x + lay->card_w - 14 - lay->pad_w;
  lay->key_w = col_space - 8;
  lay->key_x = lay->pad_x - 10 - lay->key_w;

  lay->reset_x = lay->card_x;
  lay->reset_y = lay->list_y + lay->list_h + 10;
  lay->reset_w = 152;
  lay->reset_h = 28;
  lay->note_y = lay->reset_y + lay->reset_h + 6;
}

static void clamp_state(dp_controls_ui *ui, const dp_console_controls *cc, int vis_rows) {
  int count = cc ? (int)cc->button_count : 0;
  int max_row = count + 1;
  if (ui->focus_row < 0) ui->focus_row = 0;
  if (ui->focus_row > max_row) ui->focus_row = max_row;
  if (ui->focus_col < 0) ui->focus_col = 0;
  if (ui->focus_col > 1) ui->focus_col = 1;

  if (count <= vis_rows) {
    ui->scroll_top = 0;
    return;
  }
  if (ui->focus_row < count) {
    if (ui->focus_row < ui->scroll_top) ui->scroll_top = ui->focus_row;
    if (ui->focus_row >= ui->scroll_top + vis_rows) ui->scroll_top = ui->focus_row - vis_rows + 1;
  }
  int max_scroll = count - vis_rows;
  if (ui->scroll_top < 0) ui->scroll_top = 0;
  if (ui->scroll_top > max_scroll) ui->scroll_top = max_scroll;
}

void dp_controls_ui_init(dp_controls_ui *ui, const dp_console_controls *cc) {
  if (!ui) return;
  memset(ui, 0, sizeof *ui);
  ui->prev_mouse_x = -1;
  ui->prev_mouse_y = -1;
  ui->hover_x = -1;
  ui->hover_y = -1;
  ui->theme_pref = DP_THEME_SYSTEM;
  ui->theme_mode = DP_THEME_MODE_LIGHT;
  controls_layout lay;
  compute_layout(ui, &lay);
  clamp_state(ui, cc, lay.vis_rows);
}

void dp_controls_ui_free(dp_controls_ui *ui) {
  if (!ui) return;
  free(ui->dyn_pixels);
  ui->dyn_pixels = NULL;
  ui->dyn_cap = 0;
  dp_ui_bg_cache_free(&ui->bg_cache);
}

void dp_controls_ui_set_viewport(dp_controls_ui *ui, int w, int h) {
  if (!ui) return;
  if (w < 320) w = 320;
  if (h < 240) h = 240;
  ui->vp_w = w;
  ui->vp_h = h;
}

int dp_controls_ui_scroll_wheel(dp_controls_ui *ui, const dp_console_controls *cc, int wheel_y) {
  if (!ui || !cc || ui->listening || wheel_y == 0) return 0;
  controls_layout lay;
  compute_layout(ui, &lay);
  int count = (int)cc->button_count;
  if (count <= lay.vis_rows) return 0;
  int max_top = count - lay.vis_rows;
  int next = ui->scroll_top + (wheel_y < 0 ? 1 : -1);
  if (next < 0) next = 0;
  if (next > max_top) next = max_top;
  if (next == ui->scroll_top) return 0;
  ui->scroll_top = next;
  return 1;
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
  int W = 0, H = 0;
  uint32_t *fb = controls_fb(ui, &W, &H);
  controls_layout lay;
  compute_layout(ui, &lay);
  clamp_state(ui, cc, lay.vis_rows);

  const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);
  dp_ui_draw_page_bg(fb, W, H, pal, ui->theme_mode, (ui->vp_w > 0 && ui->vp_h > 0) ? &ui->bg_cache : NULL);

  const char *cname = (cc && cc->console_name[0]) ? cc->console_name : "Console";
  dp_font_draw(fb, W, H, lay.card_x, lay.top_y, DP_FONT_LG_BOLD, pal->ink, "Controls");
  char sub[200];
  snprintf(sub, sizeof sub, "%s  \xC2\xB7  Select Keyboard or Controller to rebind", cname);
  dp_font_draw_clipped(fb, W, H, lay.card_x, lay.top_y + (H >= 520 ? 28 : 24),
                       lay.card_w, DP_FONT_SM, pal->dim, sub);

  int bar_row = cc ? (int)cc->button_count : 0;
  int theme_foc = (ui->focus_row == bar_row + 1 && !ui->listening);
  int theme_hov = point_in_box(ui->hover_x, ui->hover_y, lay.theme_x, lay.top_y, lay.theme_w, lay.theme_h);
  char tlbl[32];
  snprintf(tlbl, sizeof tlbl, "Theme: %s", dp_theme_pref_label(ui->theme_pref));
  dp_ui_draw_notched_box(fb, W, H, lay.theme_x, lay.top_y, lay.theme_w, lay.theme_h,
                         theme_hov ? pal->hover : pal->paper,
                         theme_foc ? pal->focus : (theme_hov ? pal->blue : pal->line), 2);
  int tw = dp_font_measure(DP_FONT_SM, tlbl);
  dp_font_draw_clipped(fb, W, H, lay.theme_x + (lay.theme_w - tw) / 2,
                       lay.top_y + (lay.theme_h - dp_font_line_height(DP_FONT_SM)) / 2,
                       lay.theme_w - 12, DP_FONT_SM, pal->ink, tlbl);

  dp_font_draw(fb, W, H, lay.card_x + 16, lay.col_lbl_y, DP_FONT_SM, pal->dim, "Button");
  dp_font_draw(fb, W, H, lay.key_x + 4, lay.col_lbl_y, DP_FONT_SM, pal->dim, "Keyboard");
  dp_font_draw(fb, W, H, lay.pad_x + 4, lay.col_lbl_y, DP_FONT_SM, pal->dim, "Controller");

  if (cc && (int)cc->button_count > lay.vis_rows) {
    char sc[32];
    int hi = ui->scroll_top + lay.vis_rows;
    if (hi > (int)cc->button_count) hi = (int)cc->button_count;
    snprintf(sc, sizeof sc, "%d-%d / %u", ui->scroll_top + 1, hi, (unsigned)cc->button_count);
    int sw = dp_font_measure(DP_FONT_SM, sc);
    dp_font_draw(fb, W, H, lay.card_x + lay.card_w - sw, lay.col_lbl_y, DP_FONT_SM, pal->dim, sc);
  }

  dp_ui_draw_notched_box(fb, W, H, lay.card_x, lay.list_y, lay.card_w, lay.list_h,
                         pal->paper, pal->line, 2);

  if (!cc || cc->button_count == 0u) {
    dp_font_draw(fb, W, H, lay.card_x + 16, lay.list_y + 18, DP_FONT_MD, pal->dim, "No buttons declared.");
  } else {
    for (int r = 0; r < lay.vis_rows; r++) {
      int idx = ui->scroll_top + r;
      if (idx >= (int)cc->button_count) break;
      const dp_button_binding *b = &cc->buttons[idx];
      int ry = lay.list_y + r * lay.row_h;
      int row_foc = (ui->focus_row == idx);
      int row_hov = point_in_box(ui->hover_x, ui->hover_y, lay.card_x, ry, lay.card_w, lay.row_h);

      if (r > 0) dp_ui_draw_line_h(fb, W, H, lay.card_x + 2, ry, lay.card_w - 4, 2, pal->line);
      if (row_hov || row_foc) {
        dp_ui_fill_rect(fb, W, H, lay.card_x + 2, ry + 2, lay.card_w - 4, lay.row_h - 4, pal->hover);
      }

      char blabel[64];
      dp_button_label(b->name, blabel, sizeof blabel);
      int max_bw = lay.key_x - (lay.card_x + 24);
      dp_font_draw_clipped(fb, W, H, lay.card_x + 16,
                           ry + (lay.row_h - dp_font_line_height(DP_FONT_MD)) / 2,
                           max_bw > 40 ? max_bw : 40, DP_FONT_MD, pal->ink, blabel);

      int cy = ry + (lay.row_h - lay.cell_h) / 2;
      int kf = (row_foc && ui->focus_col == 0);
      int kl = (kf && ui->listening);
      int khov = point_in_box(ui->hover_x, ui->hover_y, lay.key_x, cy, lay.key_w, lay.cell_h);
      int kmod = (b->key != b->default_key);
      uint32_t kbg = kl ? pal->listen_bg : (khov ? pal->hover : pal->card_dim);
      uint32_t kbd = kf ? pal->focus : (kl ? pal->focus : (kmod ? pal->ok : (khov ? pal->blue : pal->line)));
      dp_ui_draw_notched_box(fb, W, H, lay.key_x, cy, lay.key_w, lay.cell_h, kbg, kbd, 2);
      const char *ktxt = kl ? "Listening..." : dp_key_label(b->key);
      int ktw = dp_font_measure(DP_FONT_SM, ktxt);
      int ktx = lay.key_x + (lay.key_w - ktw) / 2;
      if (ktx < lay.key_x + 8) ktx = lay.key_x + 8;
      dp_font_draw_clipped(fb, W, H, ktx, cy + (lay.cell_h - dp_font_line_height(DP_FONT_SM)) / 2,
                           lay.key_w - 16, DP_FONT_SM, kl ? pal->listen_fg : pal->ink, ktxt);

      int pf = (row_foc && ui->focus_col == 1);
      int pl = (pf && ui->listening);
      int phov = point_in_box(ui->hover_x, ui->hover_y, lay.pad_x, cy, lay.pad_w, lay.cell_h);
      int pmod = (b->pad != b->default_pad);
      uint32_t pbg = pl ? pal->listen_bg : (phov ? pal->hover : pal->card_dim);
      uint32_t pbd = pf ? pal->focus : (pl ? pal->focus : (pmod ? pal->ok : (phov ? pal->blue : pal->line)));
      dp_ui_draw_notched_box(fb, W, H, lay.pad_x, cy, lay.pad_w, lay.cell_h, pbg, pbd, 2);
      const char *ptxt = pl ? "Listening..." : dp_pad_label(b->pad);
      int ptw = dp_font_measure(DP_FONT_SM, ptxt);
      int ptx = lay.pad_x + (lay.pad_w - ptw) / 2;
      if (ptx < lay.pad_x + 8) ptx = lay.pad_x + 8;
      dp_font_draw_clipped(fb, W, H, ptx, cy + (lay.cell_h - dp_font_line_height(DP_FONT_SM)) / 2,
                           lay.pad_w - 16, DP_FONT_SM, pl ? pal->listen_fg : pal->ink, ptxt);
    }

    if ((int)cc->button_count > lay.vis_rows) {
      int sb_x = lay.card_x + lay.card_w + 6;
      if (sb_x + 4 < W) {
        int track_h = lay.list_h - 4;
        dp_ui_fill_rect(fb, W, H, sb_x, lay.list_y + 2, 3, track_h, pal->line);
        int thumb_h = (track_h * lay.vis_rows) / (int)cc->button_count;
        if (thumb_h < 16) thumb_h = 16;
        int max_top = (int)cc->button_count - lay.vis_rows;
        int thumb_y = lay.list_y + 2 + ((track_h - thumb_h) * ui->scroll_top) / max_top;
        dp_ui_fill_rect(fb, W, H, sb_x, thumb_y, 3, thumb_h, pal->blue);
      }
    }
  }

  int reset_foc = (ui->focus_row == bar_row && ui->focus_col == 0);
  int reset_hov = point_in_box(ui->hover_x, ui->hover_y, lay.reset_x, lay.reset_y, lay.reset_w, lay.reset_h);
  dp_ui_draw_notched_box(fb, W, H, lay.reset_x, lay.reset_y, lay.reset_w, lay.reset_h,
                         reset_hov ? pal->hover : pal->paper,
                         reset_foc ? pal->focus : (reset_hov ? pal->blue : pal->line), 2);
  const char *rlbl = "Reset defaults";
  int rlw = dp_font_measure(DP_FONT_SM, rlbl);
  dp_font_draw(fb, W, H, lay.reset_x + (lay.reset_w - rlw) / 2,
               lay.reset_y + (lay.reset_h - dp_font_line_height(DP_FONT_SM)) / 2,
               DP_FONT_SM, pal->ink, rlbl);

  if (ui->note[0] && lay.note_y + 18 <= lay.corner_y) {
    dp_font_draw_clipped(fb, W, H, lay.card_x, lay.note_y, lay.card_w, DP_FONT_SM,
                         ui->note_is_error ? pal->err : pal->ok, ui->note);
  }

  /* Bottom-left ViewBar corner: [Esc <-] */
  int back_foc = (ui->focus_row == bar_row && ui->focus_col == 1);
  int back_hov = point_in_box(ui->hover_x, ui->hover_y, lay.back_x, lay.corner_y, lay.back_w, lay.corner_h);
  dp_ui_draw_notched_box(fb, W, H, lay.back_x + 2, lay.corner_y + 2,
                         lay.back_w - 4, lay.corner_h - 4,
                         back_hov ? pal->hover : pal->paper,
                         back_foc ? pal->focus : pal->line, 2);
  int kw = dp_ui_draw_keycap(fb, W, H, lay.back_x + 6, lay.corner_y + (lay.corner_h - 22) / 2,
                             "Esc", pal, 0);
  dp_ui_draw_pixel_icon(fb, W, H, lay.back_x + 6 + kw + 6, lay.corner_y + (lay.corner_h - 9) / 2,
                        1, DP_ICON_BACK, pal->ink);

  if (out_frame) {
    out_frame->pixels = fb;
    out_frame->width = W;
    out_frame->height = H;
    out_frame->stride_pixels = W;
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
  if (mouse_x >= 0 && mouse_y >= 0) {
    ui->hover_x = mouse_x;
    ui->hover_y = mouse_y;
  }
  controls_layout lay;
  compute_layout(ui, &lay);
  clamp_state(ui, cc, lay.vis_rows);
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
    if (point_in_box(mouse_x, mouse_y, lay.theme_x, lay.top_y, lay.theme_w, lay.theme_h)) {
      ui->focus_row = bar_row + 1;
      if (mouse_clicked) return DP_CONTROLS_ACT_THEME;
    } else if (point_in_box(mouse_x, mouse_y, lay.back_x, lay.corner_y, lay.back_w, lay.corner_h)) {
      ui->focus_row = bar_row;
      ui->focus_col = 1;
      if (mouse_clicked) return DP_CONTROLS_ACT_BACK;
    } else if (point_in_box(mouse_x, mouse_y, lay.reset_x, lay.reset_y, lay.reset_w, lay.reset_h)) {
      ui->focus_row = bar_row;
      ui->focus_col = 0;
      if (mouse_clicked) {
        dp_controls_reset_console(store, cc);
        ui->dirty = 1;
        dp_controls_ui_set_note(ui, "Restored console defaults.", 0);
        persist_controls(ui, store, controls_path);
        return DP_CONTROLS_ACT_NONE;
      }
    } else {
      for (int r = 0; r < lay.vis_rows; r++) {
        int idx = ui->scroll_top + r;
        if (idx >= bar_row) break;
        int ry = lay.list_y + r * lay.row_h;
        int cy = ry + (lay.row_h - lay.cell_h) / 2;
        if (point_in_box(mouse_x, mouse_y, lay.key_x, cy, lay.key_w, lay.cell_h)) {
          ui->focus_row = idx;
          ui->focus_col = 0;
          if (mouse_clicked) {
            start_listen(ui);
            return DP_CONTROLS_ACT_NONE;
          }
          break;
        }
        if (point_in_box(mouse_x, mouse_y, lay.pad_x, cy, lay.pad_w, lay.cell_h)) {
          ui->focus_row = idx;
          ui->focus_col = 1;
          if (mouse_clicked) {
            start_listen(ui);
            return DP_CONTROLS_ACT_NONE;
          }
          break;
        }
      }
    }
  }

  if (ui_keys & DP_UI_BACK) return DP_CONTROLS_ACT_BACK;
  if (ui_keys & DP_UI_THEME) return DP_CONTROLS_ACT_THEME;

  int max_row = bar_row + 1;
  if (ui_keys & DP_UI_UP) {
    ui->focus_row = (ui->focus_row == 0) ? max_row : (ui->focus_row - 1);
    clamp_state(ui, cc, lay.vis_rows);
    return DP_CONTROLS_ACT_NONE;
  }
  if (ui_keys & DP_UI_DOWN) {
    ui->focus_row = (ui->focus_row >= max_row) ? 0 : (ui->focus_row + 1);
    clamp_state(ui, cc, lay.vis_rows);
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
