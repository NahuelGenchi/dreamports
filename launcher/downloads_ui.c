/*
 * Interactive pixel-font Get Games screen for downloading Ed25519-verified
 * Dreamport release modules without an account. Pure C11, MIT licensed,
 * renders at native window resolution (defaulting to 640x400), zero SDL3.
 *
 * SPDX-License-Identifier: MIT
 */

#include "downloads_ui.h"
#include "font.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct dl_layout {
  int w;
  int h;
  int card_x;
  int card_w;
  int top_y;
  int ref_x;
  int ref_y;
  int ref_w;
  int ref_h;
  int list_y;
  int row_h;
  int vis_rows;
  int list_h;
  int note_y;
  int bot_h;
  int corner_y;
  int corner_h;
  int back_x;
  int back_w;
} dl_layout;

static int point_in_box(int x, int y, int bx, int by, int bw, int bh) {
  return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

static uint32_t *dl_fb(dp_downloads_ui *ui, int *out_w, int *out_h) {
  int w = (ui->vp_w > 0) ? ui->vp_w : DP_DOWNLOADS_UI_WIDTH;
  int h = (ui->vp_h > 0) ? ui->vp_h : DP_DOWNLOADS_UI_HEIGHT;
  if (w == DP_DOWNLOADS_UI_WIDTH && h == DP_DOWNLOADS_UI_HEIGHT) {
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
      *out_w = DP_DOWNLOADS_UI_WIDTH;
      *out_h = DP_DOWNLOADS_UI_HEIGHT;
      return ui->pixels;
    }
    ui->dyn_cap = need;
  }
  *out_w = w;
  *out_h = h;
  return ui->dyn_pixels;
}

static void compute_layout(const dp_downloads_ui *ui, dl_layout *lay) {
  int w = (ui && ui->vp_w > 0) ? ui->vp_w : DP_DOWNLOADS_UI_WIDTH;
  int h = (ui && ui->vp_h > 0) ? ui->vp_h : DP_DOWNLOADS_UI_HEIGHT;
  memset(lay, 0, sizeof *lay);
  lay->w = w;
  lay->h = h;
  lay->bot_h = (h >= 520) ? 68 : 48;
  lay->corner_h = (h >= 520) ? 38 : 30;
  lay->corner_y = h - lay->bot_h + (lay->bot_h - lay->corner_h) / 2;
  lay->back_x = 18;
  lay->back_w = 64;

  lay->card_w = (w >= 760) ? 620 : ((w >= 620) ? 580 : (w - 32));
  if (lay->card_w < 300) lay->card_w = 300;
  lay->card_x = (w - lay->card_w) / 2;

  lay->top_y = (h >= 520) ? 24 : 12;
  lay->ref_w = 104;
  lay->ref_h = 26;
  lay->ref_x = lay->card_x + lay->card_w - lay->ref_w;
  lay->ref_y = lay->top_y;

  lay->list_y = lay->top_y + ((h >= 520) ? 52 : 38);
  lay->row_h = (h >= 520) ? 56 : 44;
  int avail = h - lay->bot_h - 34 - lay->list_y;
  int vis = (lay->row_h > 0) ? (avail / lay->row_h) : 4;
  if (vis < 4) vis = 4;
  if (vis > 12) vis = 12;
  lay->vis_rows = vis;
  lay->list_h = vis * lay->row_h;
  lay->note_y = lay->list_y + lay->list_h + 10;
}

static void clamp_scroll(dp_downloads_ui *ui, const dp_download_list *list, int vis_rows) {
  int cnt = list ? (int)list->count : 0;
  if (cnt <= 0) {
    ui->selected = 0;
    ui->scroll = 0;
    return;
  }
  if (ui->selected < 0) ui->selected = 0;
  if (ui->selected >= cnt) ui->selected = cnt - 1;
  if (ui->selected < ui->scroll) ui->scroll = ui->selected;
  if (ui->selected >= ui->scroll + vis_rows) {
    ui->scroll = ui->selected - vis_rows + 1;
  }
  int max_scroll = cnt - vis_rows;
  if (max_scroll < 0) max_scroll = 0;
  if (ui->scroll < 0) ui->scroll = 0;
  if (ui->scroll > max_scroll) ui->scroll = max_scroll;
}

void dp_downloads_ui_init(dp_downloads_ui *ui) {
  if (!ui) return;
  memset(ui, 0, sizeof *ui);
  ui->hover_x = -1;
  ui->hover_y = -1;
  ui->theme_pref = DP_THEME_SYSTEM;
  ui->theme_mode = DP_THEME_MODE_LIGHT;
}

void dp_downloads_ui_free(dp_downloads_ui *ui) {
  if (!ui) return;
  free(ui->dyn_pixels);
  ui->dyn_pixels = NULL;
  ui->dyn_cap = 0;
  dp_ui_bg_cache_free(&ui->bg_cache);
}

void dp_downloads_ui_set_viewport(dp_downloads_ui *ui, int w, int h) {
  if (!ui) return;
  if (w < 320) w = 320;
  if (h < 240) h = 240;
  ui->vp_w = w;
  ui->vp_h = h;
}

int dp_downloads_ui_scroll_wheel(dp_downloads_ui *ui, const dp_download_list *list, int wheel_y) {
  if (!ui || !list || wheel_y == 0) return 0;
  dl_layout lay;
  compute_layout(ui, &lay);
  int cnt = (int)list->count;
  if (cnt <= lay.vis_rows) return 0;
  int max_scroll = cnt - lay.vis_rows;
  int next = ui->scroll + (wheel_y < 0 ? 1 : -1);
  if (next < 0) next = 0;
  if (next > max_scroll) next = max_scroll;
  if (next == ui->scroll) return 0;
  ui->scroll = next;
  return 1;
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
  if (mouse_x >= 0 && mouse_y >= 0) {
    ui->hover_x = mouse_x;
    ui->hover_y = mouse_y;
  }
  dl_layout lay;
  compute_layout(ui, &lay);
  clamp_scroll(ui, list, lay.vis_rows);

  if (ui_keys & DP_UI_THEME) return DP_DOWNLOADS_ACT_THEME;
  if (ui_keys & DP_UI_BACK) return DP_DOWNLOADS_ACT_BACK;
  if (ui_keys & DP_UI_REPORT) return DP_DOWNLOADS_ACT_REFRESH;

  ui->focus_back = (mouse_x >= 0 && mouse_y >= 0 &&
                    point_in_box(mouse_x, mouse_y, lay.back_x, lay.corner_y, lay.back_w, lay.corner_h));
  ui->focus_refresh = (mouse_x >= 0 && mouse_y >= 0 &&
                       point_in_box(mouse_x, mouse_y, lay.ref_x, lay.ref_y, lay.ref_w, lay.ref_h));

  int cnt = list ? (int)list->count : 0;
  if (mouse_clicked) {
    if (point_in_box(mouse_x, mouse_y, lay.ref_x, lay.ref_y, lay.ref_w, lay.ref_h)) {
      return DP_DOWNLOADS_ACT_REFRESH;
    }
    if (point_in_box(mouse_x, mouse_y, lay.back_x, lay.corner_y, lay.back_w, lay.corner_h)) {
      return DP_DOWNLOADS_ACT_BACK;
    }
    for (int r = 0; r < lay.vis_rows; r++) {
      int idx = ui->scroll + r;
      if (idx >= cnt) break;
      int ry = lay.list_y + r * lay.row_h;
      if (point_in_box(mouse_x, mouse_y, lay.card_x, ry, lay.card_w, lay.row_h)) {
        ui->selected = idx;
        if (out_index) *out_index = idx;
        return DP_DOWNLOADS_ACT_INSTALL;
      }
    }
  }

  if (cnt <= 0) return DP_DOWNLOADS_ACT_NONE;

  if (ui_keys & DP_UI_UP) {
    ui->selected = (ui->selected + cnt - 1) % cnt;
    clamp_scroll(ui, list, lay.vis_rows);
  } else if (ui_keys & DP_UI_DOWN) {
    ui->selected = (ui->selected + 1) % cnt;
    clamp_scroll(ui, list, lay.vis_rows);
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
  int W = 0, H = 0;
  uint32_t *fb = dl_fb(ui, &W, &H);
  dl_layout lay;
  compute_layout(ui, &lay);
  clamp_scroll(ui, list, lay.vis_rows);

  const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);
  dp_ui_draw_page_bg(fb, W, H, pal, ui->theme_mode, (ui->vp_w > 0 && ui->vp_h > 0) ? &ui->bg_cache : NULL);

  dp_font_draw(fb, W, H, lay.card_x, lay.top_y, DP_FONT_LG_BOLD, pal->ink, "Get Dreamports");
  if (target_triple && target_triple[0]) {
    char tbuf[64];
    snprintf(tbuf, sizeof tbuf, "Ed25519 verified (%s)", target_triple);
    dp_font_draw_clipped(fb, W, H, lay.card_x, lay.top_y + (H >= 520 ? 28 : 24),
                         lay.card_w - lay.ref_w - 16, DP_FONT_SM, pal->dim, tbuf);
  }

  int ref_hov = point_in_box(ui->hover_x, ui->hover_y, lay.ref_x, lay.ref_y, lay.ref_w, lay.ref_h);
  dp_ui_draw_notched_box(fb, W, H, lay.ref_x, lay.ref_y, lay.ref_w, lay.ref_h,
                         ref_hov ? pal->hover : pal->paper,
                         ui->focus_refresh ? pal->focus : (ref_hov ? pal->blue : pal->line), 2);
  const char *rlbl = "Refresh (R)";
  int rlw = dp_font_measure(DP_FONT_SM, rlbl);
  dp_font_draw(fb, W, H, lay.ref_x + (lay.ref_w - rlw) / 2,
               lay.ref_y + (lay.ref_h - dp_font_line_height(DP_FONT_SM)) / 2,
               DP_FONT_SM, pal->ink, rlbl);

  int cnt = list ? (int)list->count : 0;
  dp_ui_draw_notched_box(fb, W, H, lay.card_x, lay.list_y, lay.card_w, lay.list_h,
                         pal->paper, pal->line, 2);

  if (cnt == 0) {
    dp_font_draw(fb, W, H, lay.card_x + 20, lay.list_y + 24, DP_FONT_MD, pal->ink,
                 "No verified release modules loaded.");
    dp_font_draw(fb, W, H, lay.card_x + 20, lay.list_y + 50, DP_FONT_SM, pal->dim,
                 "Press R or Refresh to check releases again (no account needed).");
  } else {
    for (int r = 0; r < lay.vis_rows; r++) {
      int idx = ui->scroll + r;
      if (idx >= cnt) break;
      const dp_download_item *it = &list->items[idx];
      int ry = lay.list_y + r * lay.row_h;
      int foc = (idx == ui->selected);
      int hov = point_in_box(ui->hover_x, ui->hover_y, lay.card_x, ry, lay.card_w, lay.row_h);

      if (r > 0) dp_ui_draw_line_h(fb, W, H, lay.card_x + 2, ry, lay.card_w - 4, 2, pal->line);
      if (hov || foc) {
        dp_ui_fill_rect(fb, W, H, lay.card_x + 2, ry + 2, lay.card_w - 4, lay.row_h - 4, pal->hover);
      }
      if (foc) {
        dp_ui_draw_notched_box(fb, W, H, lay.card_x + 2, ry + 2, lay.card_w - 4, lay.row_h - 4,
                               0u, pal->focus, 2);
      }

      const char *chip_lbl = "Get";
      uint32_t chip_bg = pal->sky;
      uint32_t chip_fg = 0xFF38170Au;
      if (it->state == DP_DL_STATE_INSTALLED) {
        chip_lbl = "Installed";
        chip_bg = pal->ok;
        chip_fg = pal->on_act;
      } else if (it->state == DP_DL_STATE_UPDATE) {
        chip_lbl = "Update";
        chip_bg = pal->warn;
        chip_fg = 0xFF38170Au;
      }
      int cw = 96;
      int ch = 28;
      int cx = lay.card_x + lay.card_w - 16 - cw;
      int cy = ry + (lay.row_h - ch) / 2;
      int max_tw = cx - (lay.card_x + 28);
      dp_font_draw_clipped(fb, W, H, lay.card_x + 16, ry + (lay.row_h >= 52 ? 8 : 5),
                           max_tw, DP_FONT_MD, pal->ink, it->title[0] ? it->title : it->game_id);

      char sub[192];
      unsigned kb = (unsigned)((it->size_bytes + 1023u) / 1024u);
      snprintf(sub, sizeof sub, "%s  \xC2\xB7  %u KiB  \xC2\xB7  Ed25519 verified",
               it->platform[0] ? it->platform : it->game_id, kb);
      dp_font_draw_clipped(fb, W, H, lay.card_x + 16, ry + (lay.row_h >= 52 ? 30 : 23),
                           max_tw, DP_FONT_SM, pal->dim, sub);

      dp_ui_draw_notched_box(fb, W, H, cx, cy, cw, ch, chip_bg, chip_bg, 2);
      int clw = dp_font_measure(DP_FONT_SM, chip_lbl);
      dp_font_draw(fb, W, H, cx + (cw - clw) / 2,
                   cy + (ch - dp_font_line_height(DP_FONT_SM)) / 2,
                   DP_FONT_SM, chip_fg, chip_lbl);
    }

    if (cnt > lay.vis_rows) {
      int sb_x = lay.card_x + lay.card_w + 6;
      if (sb_x + 4 < W) {
        int track_h = lay.list_h - 4;
        dp_ui_fill_rect(fb, W, H, sb_x, lay.list_y + 2, 3, track_h, pal->line);
        int thumb_h = (track_h * lay.vis_rows) / cnt;
        if (thumb_h < 16) thumb_h = 16;
        int max_top = cnt - lay.vis_rows;
        int thumb_y = lay.list_y + 2 + ((track_h - thumb_h) * ui->scroll) / max_top;
        dp_ui_fill_rect(fb, W, H, sb_x, thumb_y, 3, thumb_h, pal->blue);
      }
    }
  }

  if (ui->note[0] && lay.note_y + 18 <= lay.corner_y) {
    dp_font_draw_clipped(fb, W, H, lay.card_x, lay.note_y, lay.card_w, DP_FONT_SM,
                         ui->note_is_error ? pal->err : pal->dim, ui->note);
  }

  /* Bottom-left ViewBar corner: [Esc <-] */
  int back_hov = point_in_box(ui->hover_x, ui->hover_y, lay.back_x, lay.corner_y, lay.back_w, lay.corner_h);
  dp_ui_draw_notched_box(fb, W, H, lay.back_x + 2, lay.corner_y + 2,
                         lay.back_w - 4, lay.corner_h - 4,
                         back_hov ? pal->hover : pal->paper,
                         ui->focus_back ? pal->focus : pal->line, 2);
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
