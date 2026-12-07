/*
 * Interactive pixel-font Report a Problem screen for the Dreamports native launcher.
 * Renders at native window resolution (defaulting to 640x400) with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#include "report_ui.h"
#include "font.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
  FOCUS_REASON_BASE = 0,
  FOCUS_SAVE_FILE = DP_REPORT_REASON_COUNT,
  FOCUS_SEND = DP_REPORT_REASON_COUNT + 1,
  FOCUS_BACK = DP_REPORT_REASON_COUNT + 2,
  REPORT_FOCUS_COUNT = DP_REPORT_REASON_COUNT + 3
};

typedef struct report_layout {
  int w;
  int h;
  int card_x;
  int card_w;
  int top_y;
  int theme_x;
  int theme_w;
  int theme_h;
  int list_y;
  int row_h;
  int list_h;
  int btn_y;
  int btn_h;
  int save_x;
  int save_w;
  int send_x;
  int send_w;
  int promise_y;
  int note_y;
  int bot_h;
  int corner_y;
  int corner_h;
  int back_x;
  int back_w;
} report_layout;

static int point_in_box(int x, int y, int bx, int by, int bw, int bh) {
  return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

static uint32_t *report_fb(dp_report_ui *ui, int *out_w, int *out_h) {
  int w = (ui->vp_w > 0) ? ui->vp_w : DP_REPORT_UI_WIDTH;
  int h = (ui->vp_h > 0) ? ui->vp_h : DP_REPORT_UI_HEIGHT;
  if (w == DP_REPORT_UI_WIDTH && h == DP_REPORT_UI_HEIGHT) {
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
      *out_w = DP_REPORT_UI_WIDTH;
      *out_h = DP_REPORT_UI_HEIGHT;
      return ui->pixels;
    }
    ui->dyn_cap = need;
  }
  *out_w = w;
  *out_h = h;
  return ui->dyn_pixels;
}

static void compute_layout(const dp_report_ui *ui, report_layout *lay) {
  int w = (ui && ui->vp_w > 0) ? ui->vp_w : DP_REPORT_UI_WIDTH;
  int h = (ui && ui->vp_h > 0) ? ui->vp_h : DP_REPORT_UI_HEIGHT;
  memset(lay, 0, sizeof *lay);
  lay->w = w;
  lay->h = h;
  lay->bot_h = (h >= 520) ? 68 : 48;
  lay->corner_h = (h >= 520) ? 38 : 30;
  lay->corner_y = h - lay->bot_h + (lay->bot_h - lay->corner_h) / 2;
  lay->back_x = 18;
  lay->back_w = 64;

  lay->card_w = (w >= 760) ? 600 : ((w >= 620) ? 560 : (w - 32));
  if (lay->card_w < 300) lay->card_w = 300;
  lay->card_x = (w - lay->card_w) / 2;

  lay->top_y = (h >= 520) ? 28 : 12;
  lay->theme_w = 136;
  lay->theme_h = 26;
  lay->theme_x = w - 18 - lay->theme_w;

  lay->list_y = lay->top_y + ((h >= 520) ? 84 : 66);
  lay->row_h = (h >= 520) ? 44 : 34;
  lay->list_h = (int)DP_REPORT_REASON_COUNT * lay->row_h;

  lay->btn_y = lay->list_y + lay->list_h + ((h >= 520) ? 18 : 12);
  lay->btn_h = (h >= 520) ? 38 : 30;
  int bw = (lay->card_w - 14) / 2;
  if (bw > 240) bw = 240;
  lay->save_x = lay->card_x;
  lay->save_w = bw;
  lay->send_x = lay->card_x + bw + 14;
  lay->send_w = bw;

  lay->promise_y = lay->btn_y + lay->btn_h + ((h >= 520) ? 16 : 10);
  lay->note_y = lay->promise_y + ((h >= 520) ? 42 : 34);
}

void dp_report_ui_init(dp_report_ui *ui, int in_session) {
  if (!ui) return;
  memset(ui, 0, sizeof *ui);
  ui->reason = DP_REPORT_REASON_LOOKED;
  ui->focus = 0;
  ui->in_session = in_session ? 1 : 0;
  ui->prev_mouse_x = -1;
  ui->prev_mouse_y = -1;
  ui->hover_x = -1;
  ui->hover_y = -1;
  ui->theme_pref = DP_THEME_SYSTEM;
  ui->theme_mode = DP_THEME_MODE_LIGHT;
}

void dp_report_ui_free(dp_report_ui *ui) {
  if (!ui) return;
  free(ui->dyn_pixels);
  ui->dyn_pixels = NULL;
  ui->dyn_cap = 0;
  dp_ui_bg_cache_free(&ui->bg_cache);
}

void dp_report_ui_set_viewport(dp_report_ui *ui, int w, int h) {
  if (!ui) return;
  if (w < 320) w = 320;
  if (h < 240) h = 240;
  ui->vp_w = w;
  ui->vp_h = h;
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
  int W = 0, H = 0;
  uint32_t *fb = report_fb(ui, &W, &H);
  report_layout lay;
  compute_layout(ui, &lay);

  const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);
  dp_ui_draw_page_bg(fb, W, H, pal, ui->theme_mode, (ui->vp_w > 0 && ui->vp_h > 0) ? &ui->bg_cache : NULL);

  dp_font_draw(fb, W, H, lay.card_x, lay.top_y, DP_FONT_LG_BOLD, pal->ink, "Report a problem");

  char tlbl[32];
  snprintf(tlbl, sizeof tlbl, "Theme: %s", dp_theme_pref_label(ui->theme_pref));
  int theme_hov = point_in_box(ui->hover_x, ui->hover_y, lay.theme_x, lay.top_y, lay.theme_w, lay.theme_h);
  dp_ui_draw_notched_box(fb, W, H, lay.theme_x, lay.top_y, lay.theme_w, lay.theme_h,
                         theme_hov ? pal->hover : pal->paper, theme_hov ? pal->blue : pal->line, 2);
  int tw = dp_font_measure(DP_FONT_SM, tlbl);
  dp_font_draw_clipped(fb, W, H, lay.theme_x + (lay.theme_w - tw) / 2,
                       lay.top_y + (lay.theme_h - dp_font_line_height(DP_FONT_SM)) / 2,
                       lay.theme_w - 12, DP_FONT_SM, pal->ink, tlbl);

  uint64_t frames = session ? session->frames : 0u;
  unsigned secs = (unsigned)((frames + 30u) / 60u);
  const char *title = (session && session->game_title[0]) ? session->game_title : "Last session";
  const char *save_txt = (session && session->kept_save) ? "Start save kept" : "No save";
  char summary[320];
  snprintf(summary, sizeof summary, "%s  \xC2\xB7  %us (%llu frames)  \xC2\xB7  %s",
           title, secs, (unsigned long long)frames, save_txt);
  dp_font_draw_clipped(fb, W, H, lay.card_x, lay.top_y + (H >= 520 ? 30 : 24),
                       lay.card_w, DP_FONT_SM, pal->dim, summary);

  dp_font_draw_clipped(
    fb, W, H, lay.card_x, lay.top_y + (H >= 520 ? 52 : 42), lay.card_w, DP_FONT_SM, pal->ink,
    "What went wrong? Your button presses and starting save can be saved or sent."
  );

  dp_ui_draw_notched_box(fb, W, H, lay.card_x, lay.list_y, lay.card_w, lay.list_h,
                         pal->paper, pal->line, 2);

  for (int i = 0; i < (int)DP_REPORT_REASON_COUNT; i++) {
    int ry = lay.list_y + i * lay.row_h;
    int foc = (ui->focus == FOCUS_REASON_BASE + i);
    int hov = point_in_box(ui->hover_x, ui->hover_y, lay.card_x, ry, lay.card_w, lay.row_h);
    int checked = ((int)ui->reason == i);

    if (i > 0) dp_ui_draw_line_h(fb, W, H, lay.card_x + 2, ry, lay.card_w - 4, 2, pal->line);
    if (hov || foc) {
      dp_ui_fill_rect(fb, W, H, lay.card_x + 2, ry + 2, lay.card_w - 4, lay.row_h - 4, pal->hover);
    }
    if (foc) {
      dp_ui_draw_notched_box(fb, W, H, lay.card_x + 2, ry + 2, lay.card_w - 4, lay.row_h - 4,
                             0u, pal->focus, 2);
    }

    int cbx = lay.card_x + 16;
    int cby = ry + (lay.row_h - 14) / 2;
    dp_ui_draw_notched_box(fb, W, H, cbx, cby, 14, 14, checked ? pal->blue : pal->paper,
                           checked ? pal->blue : pal->dim, 2);
    if (checked) dp_ui_fill_rect(fb, W, H, cbx + 4, cby + 4, 6, 6, pal->paper);

    dp_font_draw_clipped(fb, W, H, cbx + 26, ry + (lay.row_h - dp_font_line_height(DP_FONT_MD)) / 2,
                         lay.card_w - 56, DP_FONT_MD, pal->ink, dp_report_reason_label((dp_report_reason)i));
  }

  int can_send = (frames >= DP_REPORT_FEWEST_FRAMES);
  int foc_save = (ui->focus == FOCUS_SAVE_FILE);
  int foc_send = (ui->focus == FOCUS_SEND);
  int foc_back = (ui->focus == FOCUS_BACK);

  int save_hov = point_in_box(ui->hover_x, ui->hover_y, lay.save_x, lay.btn_y, lay.save_w, lay.btn_h);
  dp_ui_draw_notched_box(fb, W, H, lay.save_x, lay.btn_y, lay.save_w, lay.btn_h,
                         save_hov ? pal->hover : pal->paper,
                         foc_save ? pal->focus : (save_hov ? pal->blue : pal->line), 2);
  int sw = dp_font_measure(DP_FONT_MD, "Save as file");
  dp_font_draw(fb, W, H, lay.save_x + (lay.save_w - sw) / 2,
               lay.btn_y + (lay.btn_h - dp_font_line_height(DP_FONT_MD)) / 2,
               DP_FONT_MD, pal->ink, "Save as file");

  int send_hov = point_in_box(ui->hover_x, ui->hover_y, lay.send_x, lay.btn_y, lay.send_w, lay.btn_h);
  uint32_t send_bg = can_send ? (send_hov ? pal->act : pal->sky) : pal->hover;
  uint32_t send_fg = can_send ? (send_hov ? pal->on_act : 0xFF38170Au) : pal->dim;
  uint32_t send_bd = foc_send ? pal->focus : (can_send ? (send_hov ? pal->act : pal->sky) : pal->line);
  dp_ui_draw_notched_box(fb, W, H, lay.send_x, lay.btn_y, lay.send_w, lay.btn_h, send_bg, send_bd, 2);
  int rw = dp_font_measure(DP_FONT_MD_BOLD, "Send report");
  dp_font_draw(fb, W, H, lay.send_x + (lay.send_w - rw) / 2,
               lay.btn_y + (lay.btn_h - dp_font_line_height(DP_FONT_MD_BOLD)) / 2,
               DP_FONT_MD_BOLD, send_fg, "Send report");

  dp_font_draw_wrapped(fb, W, H, lay.card_x, lay.promise_y, lay.card_w, 2, 4,
                       DP_FONT_SM, pal->dim, DP_REPORT_PROMISE);

  if (lay.note_y + 18 <= lay.corner_y) {
    if (ui->note[0]) {
      dp_font_draw_wrapped(fb, W, H, lay.card_x, lay.note_y, lay.card_w, 2, 4,
                           DP_FONT_SM, ui->note_is_error ? pal->err : pal->ok, ui->note);
    } else if (!can_send) {
      dp_font_draw_clipped(fb, W, H, lay.card_x, lay.note_y, lay.card_w,
                           DP_FONT_SM, pal->dim, DP_REPORT_TOO_SHORT_MSG);
    }
  }

  /* Bottom-left ViewBar corner: [Esc <-] */
  int back_hov = point_in_box(ui->hover_x, ui->hover_y, lay.back_x, lay.corner_y, lay.back_w, lay.corner_h);
  dp_ui_draw_notched_box(fb, W, H, lay.back_x + 2, lay.corner_y + 2,
                         lay.back_w - 4, lay.corner_h - 4,
                         back_hov ? pal->hover : pal->paper,
                         foc_back ? pal->focus : pal->line, 2);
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

int dp_report_ui_step_input(
  dp_report_ui *ui,
  uint32_t ui_keys,
  int mouse_x,
  int mouse_y,
  int mouse_clicked
) {
  if (!ui) return DP_REPORT_ACT_NONE;
  if (mouse_x >= 0 && mouse_y >= 0) {
    ui->hover_x = mouse_x;
    ui->hover_y = mouse_y;
  }
  report_layout lay;
  compute_layout(ui, &lay);

  int mouse_moved = (mouse_x != ui->prev_mouse_x || mouse_y != ui->prev_mouse_y);
  ui->prev_mouse_x = mouse_x;
  ui->prev_mouse_y = mouse_y;

  if (ui_keys & DP_UI_BACK) return DP_REPORT_ACT_BACK;
  if (ui_keys & DP_UI_THEME) return DP_REPORT_ACT_THEME;

  if (mouse_moved || mouse_clicked) {
    if (point_in_box(mouse_x, mouse_y, lay.theme_x, lay.top_y, lay.theme_w, lay.theme_h)) {
      if (mouse_clicked) return DP_REPORT_ACT_THEME;
    }
    for (int i = 0; i < (int)DP_REPORT_REASON_COUNT; i++) {
      int ry = lay.list_y + i * lay.row_h;
      if (point_in_box(mouse_x, mouse_y, lay.card_x, ry, lay.card_w, lay.row_h)) {
        ui->focus = FOCUS_REASON_BASE + i;
        if (mouse_clicked) {
          ui->reason = (dp_report_reason)i;
          dp_report_ui_set_note(ui, "", 0);
        }
        return DP_REPORT_ACT_NONE;
      }
    }
    if (point_in_box(mouse_x, mouse_y, lay.save_x, lay.btn_y, lay.save_w, lay.btn_h)) {
      ui->focus = FOCUS_SAVE_FILE;
      if (mouse_clicked) return DP_REPORT_ACT_SAVE_FILE;
    } else if (point_in_box(mouse_x, mouse_y, lay.send_x, lay.btn_y, lay.send_w, lay.btn_h)) {
      ui->focus = FOCUS_SEND;
      if (mouse_clicked) return DP_REPORT_ACT_SEND;
    } else if (point_in_box(mouse_x, mouse_y, lay.back_x, lay.corner_y, lay.back_w, lay.corner_h)) {
      ui->focus = FOCUS_BACK;
      if (mouse_clicked) return DP_REPORT_ACT_BACK;
    }
  }

  if (ui_keys & DP_UI_UP) {
    if (ui->focus >= FOCUS_SAVE_FILE) ui->focus = (int)DP_REPORT_REASON_COUNT - 1;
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
