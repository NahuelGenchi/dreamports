/*
 * Interactive pixel-font Settings screen for the Dreamports native launcher
 * (site appearance, motion, menu sounds, transitions, logo pose/colour,
 * sound, scaling, controls, portable archive, profile sync, and Forget my choices).
 * Renders at native window resolution (defaulting to 640x400) with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#include "settings_ui.h"
#include "font.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
  ROW_MENU_SOUNDS = 0,
  ROW_THEME = 1,
  ROW_MOTION = 2,
  ROW_EARLY = 3,
  ROW_TRANSITION = 4,
  ROW_LOGO_POSE = 5,
  ROW_LOGO_COLOUR = 6,
  ROW_FORGET = 7,
  ROW_VOLUME = 8,
  ROW_MUTE = 9,
  ROW_SCALE = 10,
  ROW_CONTROLS = 11,
  ROW_EXPORT = 12,
  ROW_IMPORT = 13,
  ROW_SYNC_TOGGLE = 14,
  ROW_SERVER = 15,
  ROW_SIGN_IN_BROWSER = 16,
  ROW_SIGN_IN_CODE = 17,
  ROW_SYNC_NOW = 18,
  ROW_SIGN_OUT = 19,
  ROW_TOUCH_OPACITY = 20,
  ROW_COUNT = 21,
  ROW_BACK = 21,
  SETTINGS_FOCUS_COUNT = 22
};

typedef struct settings_layout {
  int w;
  int h;
  int card_x;
  int card_w;
  int top_y;
  int mark_x;
  int mark_y;
  int mark_sz;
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
  int dec_x;
  int val_x;
  int inc_x;
  int step_btn_w;
  int step_val_w;
  int step_h;
  int flow_y;
  int flow_h;
  int cancel_x;
  int cancel_y;
  int cancel_w;
  int cancel_h;
} settings_layout;

static int point_in_box(int x, int y, int bx, int by, int bw, int bh) {
  return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

static uint32_t *settings_fb(dp_settings_ui *ui, int *out_w, int *out_h) {
  int w = (ui->vp_w > 0) ? ui->vp_w : DP_SETTINGS_UI_WIDTH;
  int h = (ui->vp_h > 0) ? ui->vp_h : DP_SETTINGS_UI_HEIGHT;
  if (w == DP_SETTINGS_UI_WIDTH && h == DP_SETTINGS_UI_HEIGHT) {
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
      *out_w = DP_SETTINGS_UI_WIDTH;
      *out_h = DP_SETTINGS_UI_HEIGHT;
      return ui->pixels;
    }
    ui->dyn_cap = need;
  }
  *out_w = w;
  *out_h = h;
  return ui->dyn_pixels;
}

static void compute_layout(const dp_settings_ui *ui, int drag_hover, settings_layout *lay) {
  int w = (ui && ui->vp_w > 0) ? ui->vp_w : DP_SETTINGS_UI_WIDTH;
  int h = (ui && ui->vp_h > 0) ? ui->vp_h : DP_SETTINGS_UI_HEIGHT;
  memset(lay, 0, sizeof *lay);
  lay->w = w;
  lay->h = h;
  lay->bot_h = (h >= 520) ? 68 : 48;
  lay->corner_h = (h >= 520) ? 38 : 30;
  lay->corner_y = h - lay->bot_h + (lay->bot_h - lay->corner_h) / 2;
  lay->back_x = 18;
  lay->back_w = 64;

  lay->card_w = (w >= 760) ? 600 : ((w >= 620) ? 560 : (w - 32));
  if (lay->card_w < 280) lay->card_w = 280;
  lay->card_x = (w - lay->card_w) / 2;

  lay->top_y = (h >= 520) ? 26 : 12;
  lay->mark_sz = (h >= 520) ? 40 : 32;
  lay->mark_x = lay->card_x + lay->card_w - lay->mark_sz;
  lay->mark_y = lay->top_y - 4;
  if (lay->mark_y < 4) lay->mark_y = 4;

  int hdr_h = (h >= 520) ? 46 : 36;
  if (drag_hover) hdr_h += 28;
  lay->list_y = lay->top_y + hdr_h;

  int footer_h = 30;
  lay->row_h = (h >= 520) ? 46 : 36;
  int avail = h - lay->bot_h - footer_h - lay->list_y;
  int vis = (lay->row_h > 0) ? (avail / lay->row_h) : 4;
  if (vis < 4) vis = 4;
  if (vis > ROW_COUNT) vis = ROW_COUNT;
  lay->vis_rows = vis;
  lay->list_h = vis * lay->row_h;
  lay->note_y = lay->list_y + lay->list_h + 8;

  lay->step_btn_w = 28;
  lay->step_val_w = 54;
  lay->step_h = 24;
  lay->inc_x = lay->card_x + lay->card_w - 16 - lay->step_btn_w;
  lay->val_x = lay->inc_x - 4 - lay->step_val_w;
  lay->dec_x = lay->val_x - 4 - lay->step_btn_w;

  lay->flow_h = (h >= 520) ? 260 : 226;
  lay->flow_y = lay->list_y + 10;
  lay->cancel_w = 136;
  lay->cancel_h = 32;
  lay->cancel_x = lay->card_x + (lay->card_w - lay->cancel_w) / 2;
  lay->cancel_y = lay->flow_y + lay->flow_h - lay->cancel_h - 18;
}

void dp_settings_ui_init(dp_settings_ui *ui) {
  if (!ui) return;
  memset(ui, 0, sizeof *ui);
  ui->prev_mouse_x = -1;
  ui->prev_mouse_y = -1;
  ui->hover_x = -1;
  ui->hover_y = -1;
  ui->theme_pref = DP_THEME_SYSTEM;
  ui->theme_mode = DP_THEME_MODE_LIGHT;
}

void dp_settings_ui_free(dp_settings_ui *ui) {
  if (!ui) return;
  free(ui->dyn_pixels);
  ui->dyn_pixels = NULL;
  ui->dyn_cap = 0;
  dp_ui_bg_cache_free(&ui->bg_cache);
}

void dp_settings_ui_set_viewport(dp_settings_ui *ui, int w, int h) {
  if (!ui) return;
  if (w < 320) w = 320;
  if (h < 240) h = 240;
  ui->vp_w = w;
  ui->vp_h = h;
}

void dp_settings_ui_set_theme(dp_settings_ui *ui, dp_theme_pref pref, dp_theme_mode mode) {
  if (!ui) return;
  ui->theme_pref = pref;
  ui->theme_mode = mode;
}

void dp_settings_ui_set_note(dp_settings_ui *ui, const char *note, int is_error) {
  if (!ui) return;
  snprintf(ui->note, sizeof ui->note, "%s", note ? note : "");
  ui->note_is_error = is_error ? 1 : 0;
}

static void clamp_scroll(dp_settings_ui *ui, int vis_rows) {
  if (vis_rows < 1) vis_rows = 1;
  if (ui->focus < ROW_COUNT) {
    if (ui->focus < ui->scroll_top) ui->scroll_top = ui->focus;
    if (ui->focus >= ui->scroll_top + vis_rows) ui->scroll_top = ui->focus - vis_rows + 1;
  }
  int max_top = ROW_COUNT - vis_rows;
  if (max_top < 0) max_top = 0;
  if (ui->scroll_top < 0) ui->scroll_top = 0;
  if (ui->scroll_top > max_top) ui->scroll_top = max_top;
}

int dp_settings_ui_scroll_wheel(dp_settings_ui *ui, int wheel_y) {
  if (!ui || ui->flow_active || wheel_y == 0) return 0;
  settings_layout lay;
  compute_layout(ui, 0, &lay);
  int max_top = ROW_COUNT - lay.vis_rows;
  if (max_top <= 0) return 0;
  int next = ui->scroll_top + (wheel_y < 0 ? 1 : -1);
  if (next < 0) next = 0;
  if (next > max_top) next = max_top;
  if (next == ui->scroll_top) return 0;
  ui->scroll_top = next;
  return 1;
}

static void draw_row_chrome(
  const dp_settings_ui *ui,
  const settings_layout *lay,
  const dp_theme_palette *pal,
  uint32_t *fb,
  int slot,
  int focused,
  const char *title,
  const char *subtitle,
  int right_reserved_w
) {
  int ry = lay->list_y + slot * lay->row_h;
  int rx = lay->card_x;
  int rw = lay->card_w;
  int rh = lay->row_h;
  int hov = point_in_box(ui->hover_x, ui->hover_y, rx, ry, rw, rh);

  if (slot > 0) dp_ui_draw_line_h(fb, lay->w, lay->h, rx + 2, ry, rw - 4, 2, pal->line);
  if (hov || focused) {
    int iy = ry + (slot > 0 ? 2 : 2);
    int ih = rh - (slot > 0 ? 2 : 4);
    if (ih > 0) dp_ui_fill_rect(fb, lay->w, lay->h, rx + 2, iy, rw - 4, ih, pal->hover);
  }
  if (focused) {
    dp_ui_draw_notched_box(fb, lay->w, lay->h, rx + 2, ry + 2, rw - 4, rh - 4,
                           0u, pal->focus, 2);
  }

  int tx = rx + 16;
  int max_tw = rw - 32 - right_reserved_w;
  if (max_tw < 80) max_tw = 80;
  if (subtitle && subtitle[0] && rh >= 42) {
    dp_font_draw_clipped(fb, lay->w, lay->h, tx, ry + 6, max_tw, DP_FONT_MD, pal->ink, title);
    dp_font_draw_clipped(fb, lay->w, lay->h, tx, ry + 24, max_tw, DP_FONT_SM, pal->dim, subtitle);
  } else if (subtitle && subtitle[0]) {
    dp_font_draw_clipped(fb, lay->w, lay->h, tx, ry + 4, max_tw, DP_FONT_MD, pal->ink, title);
    dp_font_draw_clipped(fb, lay->w, lay->h, tx, ry + 19, max_tw, DP_FONT_SM, pal->dim, subtitle);
  } else {
    int th = dp_font_line_height(DP_FONT_MD);
    dp_font_draw_clipped(fb, lay->w, lay->h, tx, ry + (rh - th) / 2, max_tw, DP_FONT_MD, pal->ink, title);
  }
}

static void draw_switch_row(
  const dp_settings_ui *ui,
  const settings_layout *lay,
  const dp_theme_palette *pal,
  uint32_t *fb,
  int slot,
  int focused,
  const char *title,
  const char *subtitle,
  int on
) {
  int ry = lay->list_y + slot * lay->row_h;
  draw_row_chrome(ui, lay, pal, fb, slot, focused, title, subtitle, 46);
  int sx = lay->card_x + lay->card_w - 16 - 36;
  int sy = ry + (lay->row_h - 20) / 2;
  dp_ui_draw_switch(fb, lay->w, lay->h, sx, sy, on, pal);
}

static void draw_seg_row(
  const dp_settings_ui *ui,
  const settings_layout *lay,
  const dp_theme_palette *pal,
  uint32_t *fb,
  int slot,
  int focused,
  const char *title,
  const char *subtitle,
  const char *const *labels,
  int count,
  int active_idx
) {
  int total_w = 16;
  for (int i = 0; i < count; i++) {
    int lw = dp_font_measure(DP_FONT_SM, labels[i]);
    total_w += lw + 18;
  }
  if (total_w < 120) total_w = 120;
  if (total_w > 240) total_w = 240;

  draw_row_chrome(ui, lay, pal, fb, slot, focused, title, subtitle, total_w + 12);
  int ry = lay->list_y + slot * lay->row_h;
  int sh = 26;
  int sx = lay->card_x + lay->card_w - 16 - total_w;
  int sy = ry + (lay->row_h - sh) / 2;
  dp_ui_draw_seg(fb, lay->w, lay->h, sx, sy, total_w, sh, labels, count, active_idx, pal);
}

static void draw_chip_row(
  const dp_settings_ui *ui,
  const settings_layout *lay,
  const dp_theme_palette *pal,
  uint32_t *fb,
  int slot,
  int focused,
  const char *title,
  const char *subtitle,
  const char *chip_text,
  int is_accent
) {
  int tw = dp_font_measure(DP_FONT_SM, chip_text);
  int cw = tw + 24;
  if (cw < 84) cw = 84;
  if (cw > 176) cw = 176;
  draw_row_chrome(ui, lay, pal, fb, slot, focused, title, subtitle, cw + 12);

  int ry = lay->list_y + slot * lay->row_h;
  int ch = 26;
  int cx = lay->card_x + lay->card_w - 16 - cw;
  int cy = ry + (lay->row_h - ch) / 2;
  uint32_t bg = is_accent ? pal->sky : pal->paper;
  uint32_t fg = is_accent ? 0xFF38170Au : pal->ink;
  uint32_t bd = focused ? pal->focus : (is_accent ? pal->sky : pal->line);
  dp_ui_draw_notched_box(fb, lay->w, lay->h, cx, cy, cw, ch, bg, bd, 2);
  int tx = cx + (cw - tw) / 2;
  if (tx < cx + 6) tx = cx + 6;
  dp_font_draw_clipped(fb, lay->w, lay->h, tx, cy + (ch - dp_font_line_height(DP_FONT_SM)) / 2,
                       cw - 12, DP_FONT_SM, fg, chip_text);
}

static void draw_step_row(
  const dp_settings_ui *ui,
  const settings_layout *lay,
  const dp_theme_palette *pal,
  uint32_t *fb,
  int slot,
  int focused,
  const char *title,
  const char *subtitle,
  int pct
) {
  int total_w = lay->step_btn_w * 2 + lay->step_val_w + 8;
  draw_row_chrome(ui, lay, pal, fb, slot, focused, title, subtitle, total_w + 12);
  int ry = lay->list_y + slot * lay->row_h;
  int sy = ry + (lay->row_h - lay->step_h) / 2;

  int hov_dec = point_in_box(ui->hover_x, ui->hover_y, lay->dec_x, sy, lay->step_btn_w, lay->step_h);
  int hov_inc = point_in_box(ui->hover_x, ui->hover_y, lay->inc_x, sy, lay->step_btn_w, lay->step_h);

  dp_ui_draw_notched_box(fb, lay->w, lay->h, lay->dec_x, sy, lay->step_btn_w, lay->step_h,
                         hov_dec ? pal->hover : pal->paper, pal->line, 2);
  int mw = dp_font_measure(DP_FONT_SM, "-");
  dp_font_draw(fb, lay->w, lay->h, lay->dec_x + (lay->step_btn_w - mw) / 2,
               sy + (lay->step_h - dp_font_line_height(DP_FONT_SM)) / 2, DP_FONT_SM, pal->ink, "-");

  char vbuf[24];
  snprintf(vbuf, sizeof vbuf, "%d%%", pct);
  dp_ui_draw_notched_box(fb, lay->w, lay->h, lay->val_x, sy, lay->step_val_w, lay->step_h,
                         pal->card_dim, pal->line, 2);
  int vw = dp_font_measure(DP_FONT_SM, vbuf);
  dp_font_draw_clipped(fb, lay->w, lay->h, lay->val_x + (lay->step_val_w - vw) / 2,
                       sy + (lay->step_h - dp_font_line_height(DP_FONT_SM)) / 2,
                       lay->step_val_w - 6, DP_FONT_SM, pal->ink, vbuf);

  dp_ui_draw_notched_box(fb, lay->w, lay->h, lay->inc_x, sy, lay->step_btn_w, lay->step_h,
                         hov_inc ? pal->hover : pal->paper, pal->line, 2);
  int pw = dp_font_measure(DP_FONT_SM, "+");
  dp_font_draw(fb, lay->w, lay->h, lay->inc_x + (lay->step_btn_w - pw) / 2,
               sy + (lay->step_h - dp_font_line_height(DP_FONT_SM)) / 2, DP_FONT_SM, pal->ink, "+");
}

static void render_flow_card(
  const dp_settings_ui *ui,
  const settings_layout *lay,
  const dp_theme_palette *pal,
  const dp_settings_view *v,
  uint32_t *fb
) {
  dp_ui_draw_notched_box(fb, lay->w, lay->h, lay->card_x, lay->flow_y,
                         lay->card_w, lay->flow_h, pal->paper, pal->focus, 2);
  int tx = lay->card_x + 22;
  int mw = lay->card_w - 44;
  int cy = lay->flow_y + 20;

  if (v->flow_kind == 1) {
    dp_font_draw_clipped(fb, lay->w, lay->h, tx, cy, mw, DP_FONT_LG_BOLD, pal->ink,
                         "Waiting for browser sign-in");
    cy += dp_font_line_height(DP_FONT_LG_BOLD) + 10;
    dp_font_draw_wrapped(fb, lay->w, lay->h, tx, cy, mw, 2, 4, DP_FONT_MD, pal->dim,
                         "Approve this app in your browser, then return here.");
    cy += 44;
    if (v->server_url && v->server_url[0]) {
      char srv_line[128];
      snprintf(srv_line, sizeof srv_line, "Server: %.96s", v->server_url);
      dp_font_draw_clipped(fb, lay->w, lay->h, tx, cy, mw, DP_FONT_SM, pal->dim, srv_line);
    }
  } else {
    dp_font_draw_clipped(fb, lay->w, lay->h, tx, cy, mw, DP_FONT_LG_BOLD, pal->ink,
                         "Sign in with device code");
    cy += dp_font_line_height(DP_FONT_LG_BOLD) + 8;
    if (v->flow_url && v->flow_url[0]) {
      char url_line[160];
      snprintf(url_line, sizeof url_line, "Open: %.110s", v->flow_url);
      dp_font_draw_clipped(fb, lay->w, lay->h, tx, cy, mw, DP_FONT_SM, pal->dim, url_line);
      cy += dp_font_line_height(DP_FONT_SM) + 10;
    }
    if (v->flow_code && v->flow_code[0]) {
      int bw = 280;
      if (bw > mw) bw = mw;
      int bx = lay->card_x + (lay->card_w - bw) / 2;
      int bh = 48;
      dp_ui_draw_notched_box(fb, lay->w, lay->h, bx, cy, bw, bh, pal->card_dim, pal->line, 2);
      int cw = dp_font_measure(DP_FONT_LG_BOLD, v->flow_code);
      int cx = bx + (bw - cw) / 2;
      if (cx < bx + 8) cx = bx + 8;
      dp_font_draw_clipped(fb, lay->w, lay->h, cx, cy + (bh - dp_font_line_height(DP_FONT_LG_BOLD)) / 2,
                           bw - 16, DP_FONT_LG_BOLD, pal->ink, v->flow_code);
      cy += bh + 12;
    }
    dp_font_draw_clipped(fb, lay->w, lay->h, tx, cy, mw, DP_FONT_SM, pal->dim,
                         "Checking automatically until you allow or cancel...");
  }

  int hov = point_in_box(ui->hover_x, ui->hover_y, lay->cancel_x, lay->cancel_y, lay->cancel_w, lay->cancel_h);
  dp_ui_draw_notched_box(fb, lay->w, lay->h, lay->cancel_x, lay->cancel_y, lay->cancel_w, lay->cancel_h,
                         hov ? pal->act : pal->sky, pal->focus, 2);
  int cw = dp_font_measure(DP_FONT_MD_BOLD, "Cancel");
  dp_font_draw(fb, lay->w, lay->h, lay->cancel_x + (lay->cancel_w - cw) / 2,
               lay->cancel_y + (lay->cancel_h - dp_font_line_height(DP_FONT_MD_BOLD)) / 2,
               DP_FONT_MD_BOLD, hov ? pal->on_act : 0xFF38170Au, "Cancel");
}

void dp_settings_ui_render(
  dp_settings_ui *ui,
  const dp_settings_view *view,
  dp_frame *out_frame
) {
  if (!ui) return;
  int W = 0, H = 0;
  uint32_t *fb = settings_fb(ui, &W, &H);
  const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);
  dp_ui_draw_page_bg(fb, W, H, pal, ui->theme_mode, (ui->vp_w > 0 && ui->vp_h > 0) ? &ui->bg_cache : NULL);

  dp_settings_view def_view;
  memset(&def_view, 0, sizeof def_view);
  def_view.volume = 1.0f;
  def_view.touch_opacity = 60;
  const dp_settings_view *v = view ? view : &def_view;
  ui->flow_active = (v->flow_kind != 0) ? 1 : 0;

  settings_layout lay;
  compute_layout(ui, v->drag_hover, &lay);

  dp_font_draw(fb, W, H, lay.card_x, lay.top_y, DP_FONT_LG_BOLD, pal->ink, "Settings");
  dp_mark_draw(fb, W, H, lay.mark_x, lay.mark_y, lay.mark_sz,
               v->logo_pose, v->logo_colour, ui->theme_mode, 0);

  if (v->drag_hover) {
    dp_ui_draw_notched_box(fb, W, H, lay.card_x, lay.list_y - 24, lay.card_w, 20,
                           pal->hover, pal->focus, 2);
    dp_font_draw_clipped(fb, W, H, lay.card_x + 10, lay.list_y - 20, lay.card_w - 20, DP_FONT_SM,
                         pal->ink, "Drop .dpprofile file to import saves, settings, controls, and trophies");
  }

  if (ui->flow_active) {
    render_flow_card(ui, &lay, pal, v, fb);
  } else {
    clamp_scroll(ui, lay.vis_rows);
    dp_ui_draw_notched_box(fb, W, H, lay.card_x, lay.list_y, lay.card_w, lay.list_h,
                           pal->paper, pal->line, 2);

    const char *srv_disp = (v->server_url && v->server_url[0]) ? v->server_url : "https://dreamports.net";
    static const char *const THEME_LABS[3] = { "System", "Light", "Dark" };
    static const char *const MOTION_LABS[2] = { "Full", "Calm" };
    static const char *const TRANS_LABS[3] = { "Pixels", "Power", "Dive" };
    static const char *const POSE_LABS[3] = { "Leap", "Jump", "Sleep" };
    static const char *const COL_LABS[3] = { "Deep", "Soft", "Lagoon" };

    for (int slot = 0; slot < lay.vis_rows; slot++) {
      int row = ui->scroll_top + slot;
      if (row >= ROW_COUNT) break;
      int foc = (ui->focus == row);
      if (row == ROW_MENU_SOUNDS) {
        draw_switch_row(ui, &lay, pal, fb, slot, foc,
                        "Menu sounds", "Subtle chimes while moving through cards",
                        v->menu_sounds ? 1 : 0);
      } else if (row == ROW_THEME) {
        int ti = (ui->theme_pref == DP_THEME_LIGHT) ? 1 : ((ui->theme_pref == DP_THEME_DARK) ? 2 : 0);
        draw_seg_row(ui, &lay, pal, fb, slot, foc,
                     "Appearance", "System, Light, or Dark look", THEME_LABS, 3, ti);
      } else if (row == ROW_MOTION) {
        draw_seg_row(ui, &lay, pal, fb, slot, foc,
                     "Motion", "Full glides and animates clips; Calm snaps",
                     MOTION_LABS, 2, (v->motion == DP_MOTION_CALM) ? 1 : 0);
      } else if (row == ROW_EARLY) {
        draw_switch_row(ui, &lay, pal, fb, slot, foc,
                        "Early Dreamports", "Show early Dreamports still being finished",
                        v->early_dreamports ? 1 : 0);
      } else if (row == ROW_TRANSITION) {
        int ti = (v->transition == DP_TRANSITION_POWER) ? 1 : ((v->transition == DP_TRANSITION_DIVE) ? 2 : 0);
        draw_seg_row(ui, &lay, pal, fb, slot, foc,
                     "Transition", "How a game opens over the menu", TRANS_LABS, 3, ti);
      } else if (row == ROW_LOGO_POSE) {
        int pi = (v->logo_pose == DP_LOGO_POSE_JUMP) ? 1 : ((v->logo_pose == DP_LOGO_POSE_SLEEP) ? 2 : 0);
        draw_seg_row(ui, &lay, pal, fb, slot, foc,
                     "Logo pose", "Pose for the Dreamports mark", POSE_LABS, 3, pi);
      } else if (row == ROW_LOGO_COLOUR) {
        int ci = (v->logo_colour == DP_LOGO_COLOUR_SOFT) ? 1 : ((v->logo_colour == DP_LOGO_COLOUR_LAGOON) ? 2 : 0);
        draw_seg_row(ui, &lay, pal, fb, slot, foc,
                     "Logo colour", "Palette for the Dreamports mark", COL_LABS, 3, ci);
      } else if (row == ROW_FORGET) {
        draw_chip_row(ui, &lay, pal, fb, slot, foc,
                      "Forget my choices", "Reset look, logo, transition, and motion",
                      "Forget", 0);
      } else if (row == ROW_VOLUME) {
        float clamped = isfinite(v->volume) ? v->volume : 1.0f;
        if (clamped < 0.0f) clamped = 0.0f;
        if (clamped > 2.0f) clamped = 2.0f;
        draw_step_row(ui, &lay, pal, fb, slot, foc,
                      "Sound volume", "Left/Right or - / + to adjust volume",
                      (int)(clamped * 100.0f + 0.5f));
      } else if (row == ROW_MUTE) {
        draw_switch_row(ui, &lay, pal, fb, slot, foc,
                        "Mute sound", "Silence audio without changing volume",
                        v->muted ? 1 : 0);
      } else if (row == ROW_SCALE) {
        draw_switch_row(ui, &lay, pal, fb, slot, foc,
                        "Integer pixel scaling", "Keep crisp whole-pixel multiples (F11)",
                        v->integer_scale ? 1 : 0);
      } else if (row == ROW_CONTROLS) {
        draw_chip_row(ui, &lay, pal, fb, slot, foc,
                      "Controls", "Remap keyboard and Xbox buttons per console",
                      "Customize", 0);
      } else if (row == ROW_EXPORT) {
        char stats_sub[128];
        snprintf(stats_sub, sizeof stats_sub, "Current profile: %u save%s, %u troph%s",
                 (unsigned)v->save_count, v->save_count == 1u ? "" : "s",
                 (unsigned)v->achievement_count, v->achievement_count == 1u ? "y" : "ies");
        draw_chip_row(ui, &lay, pal, fb, slot, foc,
                      "Export profile", stats_sub, "Export", 1);
      } else if (row == ROW_IMPORT) {
        draw_chip_row(ui, &lay, pal, fb, slot, foc,
                      "Import profile", "Choose or drop a .dpprofile archive",
                      "Import", 0);
      } else if (row == ROW_SYNC_TOGGLE) {
        char sync_sub[160];
        if (v->signed_in && v->player_name && v->player_name[0]) {
          snprintf(sync_sub, sizeof sync_sub, "Signed in as %.40s on %.64s", v->player_name, srv_disp);
        } else {
          snprintf(sync_sub, sizeof sync_sub, "Off by default; keeps everything offline");
        }
        draw_switch_row(ui, &lay, pal, fb, slot, foc,
                        "Sync achievements", sync_sub, v->sync_enabled ? 1 : 0);
      } else if (row == ROW_SERVER) {
        char srv_sub[160];
        snprintf(srv_sub, sizeof srv_sub, "Origin: %.96s", srv_disp);
        draw_chip_row(ui, &lay, pal, fb, slot, foc,
                      "Server address", srv_sub,
                      strcmp(srv_disp, "https://dreamports.net") == 0 ? "Default" : "Reset", 0);
      } else if (row == ROW_SIGN_IN_BROWSER) {
        draw_chip_row(ui, &lay, pal, fb, slot, foc,
                      "Sign in (browser)", "Opens your browser and returns safely",
                      v->signed_in ? "Reconnect" : "Open browser", 1);
      } else if (row == ROW_SIGN_IN_CODE) {
        draw_chip_row(ui, &lay, pal, fb, slot, foc,
                      "Sign in with code", "Shows a short 8-character code",
                      "Get code", 0);
      } else if (row == ROW_SYNC_NOW) {
        draw_chip_row(ui, &lay, pal, fb, slot, foc,
                      "Sync now", "Join unlocked achievements across devices",
                      v->signed_in ? "Sync now" : "Sign in", v->signed_in ? 1 : 0);
      } else if (row == ROW_SIGN_OUT) {
        draw_chip_row(ui, &lay, pal, fb, slot, foc,
                      "Sign out", "Removes token while keeping local trophies",
                      v->signed_in ? "Sign out" : "Signed out", 0);
      } else if (row == ROW_TOUCH_OPACITY) {
        int pct = v->touch_opacity;
        if (pct < 20) pct = 60;
        if (pct > 100) pct = 100;
        draw_step_row(ui, &lay, pal, fb, slot, foc,
                      "Button opacity", "Opacity of on-screen touch controls (20% to 100%)",
                      pct);
      }
    }

    if (ROW_COUNT > lay.vis_rows) {
      int sb_x = lay.card_x + lay.card_w + 6;
      if (sb_x + 4 < W) {
        int track_h = lay.list_h - 4;
        dp_ui_fill_rect(fb, W, H, sb_x, lay.list_y + 2, 3, track_h, pal->line);
        int thumb_h = (track_h * lay.vis_rows) / ROW_COUNT;
        if (thumb_h < 16) thumb_h = 16;
        int max_top = ROW_COUNT - lay.vis_rows;
        int thumb_y = lay.list_y + 2 + ((track_h - thumb_h) * ui->scroll_top) / max_top;
        dp_ui_fill_rect(fb, W, H, sb_x, thumb_y, 3, thumb_h, pal->blue);
      }
    }
  }

  if (ui->note[0]) {
    dp_font_draw_clipped(fb, W, H, lay.card_x, lay.note_y, lay.card_w, DP_FONT_SM,
                         ui->note_is_error ? pal->err : pal->ok, ui->note);
  } else if (!ui->flow_active) {
    dp_font_draw_clipped(fb, W, H, lay.card_x, lay.note_y, lay.card_w, DP_FONT_SM,
                         pal->dim, "What you change here stays in this profile.");
  }

  /* Bottom-left ViewBar corner: [Esc <-] */
  if (!ui->flow_active) {
    int back_foc = (ui->focus == ROW_BACK);
    int back_hov = point_in_box(ui->hover_x, ui->hover_y, lay.back_x, lay.corner_y, lay.back_w, lay.corner_h);
    dp_ui_draw_notched_box(fb, W, H, lay.back_x + 2, lay.corner_y + 2,
                           lay.back_w - 4, lay.corner_h - 4,
                           back_hov ? pal->hover : pal->paper,
                           back_foc ? pal->focus : pal->line, 2);
    int kw = dp_ui_draw_keycap(fb, W, H, lay.back_x + 6, lay.corner_y + (lay.corner_h - 22) / 2,
                               "Esc", pal, 0);
    dp_ui_draw_pixel_icon(fb, W, H, lay.back_x + 6 + kw + 6, lay.corner_y + (lay.corner_h - 9) / 2,
                          1, DP_ICON_BACK, pal->ink);
  }

  if (out_frame) {
    out_frame->pixels = fb;
    out_frame->width = W;
    out_frame->height = H;
    out_frame->stride_pixels = W;
  }
}

static int action_for_row(int row, int delta) {
  switch (row) {
    case ROW_MENU_SOUNDS: return DP_SETTINGS_ACT_MENU_SOUNDS_TOGGLE;
    case ROW_THEME: return DP_SETTINGS_ACT_THEME;
    case ROW_MOTION: return DP_SETTINGS_ACT_MOTION_TOGGLE;
    case ROW_EARLY: return DP_SETTINGS_ACT_EARLY_TOGGLE;
    case ROW_TRANSITION: return delta < 0 ? DP_SETTINGS_ACT_TRANSITION_PREV : DP_SETTINGS_ACT_TRANSITION_NEXT;
    case ROW_LOGO_POSE: return delta < 0 ? DP_SETTINGS_ACT_POSE_PREV : DP_SETTINGS_ACT_POSE_NEXT;
    case ROW_LOGO_COLOUR: return delta < 0 ? DP_SETTINGS_ACT_COLOUR_PREV : DP_SETTINGS_ACT_COLOUR_NEXT;
    case ROW_FORGET: return DP_SETTINGS_ACT_FORGET_CHOICES;
    case ROW_VOLUME: return delta < 0 ? DP_SETTINGS_ACT_VOLUME_DOWN : DP_SETTINGS_ACT_VOLUME_UP;
    case ROW_MUTE: return DP_SETTINGS_ACT_MUTE_TOGGLE;
    case ROW_SCALE: return DP_SETTINGS_ACT_SCALE_TOGGLE;
    case ROW_CONTROLS: return DP_SETTINGS_ACT_CONTROLS;
    case ROW_EXPORT: return DP_SETTINGS_ACT_EXPORT;
    case ROW_IMPORT: return DP_SETTINGS_ACT_IMPORT;
    case ROW_SYNC_TOGGLE: return DP_SETTINGS_ACT_SYNC_TOGGLE;
    case ROW_SERVER: return DP_SETTINGS_ACT_SERVER_RESET;
    case ROW_SIGN_IN_BROWSER: return DP_SETTINGS_ACT_SIGN_IN_BROWSER;
    case ROW_SIGN_IN_CODE: return DP_SETTINGS_ACT_SIGN_IN_CODE;
    case ROW_SYNC_NOW: return DP_SETTINGS_ACT_SYNC_NOW;
    case ROW_SIGN_OUT: return DP_SETTINGS_ACT_SIGN_OUT;
    case ROW_TOUCH_OPACITY: return delta < 0 ? DP_SETTINGS_ACT_TOUCH_OPACITY_DOWN : DP_SETTINGS_ACT_TOUCH_OPACITY_UP;
    case ROW_BACK: return DP_SETTINGS_ACT_BACK;
    default: return DP_SETTINGS_ACT_NONE;
  }
}

static int row_accepts_lr(int row) {
  return row == ROW_MENU_SOUNDS || row == ROW_THEME || row == ROW_MOTION || row == ROW_EARLY ||
         row == ROW_TRANSITION || row == ROW_LOGO_POSE || row == ROW_LOGO_COLOUR ||
         row == ROW_VOLUME || row == ROW_MUTE || row == ROW_SCALE || row == ROW_SYNC_TOGGLE ||
         row == ROW_TOUCH_OPACITY;
}

int dp_settings_ui_step_input(
  dp_settings_ui *ui,
  uint32_t ui_keys,
  int mouse_x,
  int mouse_y,
  int mouse_clicked
) {
  if (!ui) return DP_SETTINGS_ACT_NONE;
  if (mouse_x >= 0 && mouse_y >= 0) {
    ui->hover_x = mouse_x;
    ui->hover_y = mouse_y;
  }

  settings_layout lay;
  compute_layout(ui, 0, &lay);

  if (ui->flow_active) {
    if ((ui_keys & (DP_UI_BACK | DP_UI_ACTIVATE)) ||
        (mouse_clicked && point_in_box(mouse_x, mouse_y, lay.cancel_x, lay.cancel_y, lay.cancel_w, lay.cancel_h))) {
      return DP_SETTINGS_ACT_FLOW_CANCEL;
    }
    return DP_SETTINGS_ACT_NONE;
  }

  if (ui_keys & DP_UI_BACK) return DP_SETTINGS_ACT_BACK;
  if (ui_keys & DP_UI_THEME) return DP_SETTINGS_ACT_THEME;

  int mouse_moved = (mouse_x != ui->prev_mouse_x || mouse_y != ui->prev_mouse_y);
  ui->prev_mouse_x = mouse_x;
  ui->prev_mouse_y = mouse_y;

  if (mouse_moved || mouse_clicked) {
    if (point_in_box(mouse_x, mouse_y, lay.back_x, lay.corner_y, lay.back_w, lay.corner_h)) {
      ui->focus = ROW_BACK;
      if (mouse_clicked) return DP_SETTINGS_ACT_BACK;
    } else {
      for (int slot = 0; slot < lay.vis_rows; slot++) {
        int row = ui->scroll_top + slot;
        if (row >= ROW_COUNT) break;
        int ry = lay.list_y + slot * lay.row_h;
        if (point_in_box(mouse_x, mouse_y, lay.card_x, ry, lay.card_w, lay.row_h)) {
          ui->focus = row;
          if (mouse_clicked) {
            int sy = ry + (lay.row_h - lay.step_h) / 2;
            if (row == ROW_VOLUME) {
              if (point_in_box(mouse_x, mouse_y, lay.dec_x, sy, lay.step_btn_w, lay.step_h)) {
                return DP_SETTINGS_ACT_VOLUME_DOWN;
              }
              return DP_SETTINGS_ACT_VOLUME_UP;
            }
            if (row == ROW_TOUCH_OPACITY) {
              if (point_in_box(mouse_x, mouse_y, lay.dec_x, sy, lay.step_btn_w, lay.step_h)) {
                return DP_SETTINGS_ACT_TOUCH_OPACITY_DOWN;
              }
              return DP_SETTINGS_ACT_TOUCH_OPACITY_UP;
            }
            return action_for_row(row, 1);
          }
          break;
        }
      }
    }
  }

  if (ui_keys & DP_UI_UP) {
    ui->focus = (ui->focus + SETTINGS_FOCUS_COUNT - 1) % SETTINGS_FOCUS_COUNT;
    clamp_scroll(ui, lay.vis_rows);
    return DP_SETTINGS_ACT_NONE;
  }
  if (ui_keys & DP_UI_DOWN) {
    ui->focus = (ui->focus + 1) % SETTINGS_FOCUS_COUNT;
    clamp_scroll(ui, lay.vis_rows);
    return DP_SETTINGS_ACT_NONE;
  }
  if (ui_keys & DP_UI_LEFT) {
    if (row_accepts_lr(ui->focus)) return action_for_row(ui->focus, -1);
    return DP_SETTINGS_ACT_NONE;
  }
  if (ui_keys & DP_UI_RIGHT) {
    if (row_accepts_lr(ui->focus)) return action_for_row(ui->focus, 1);
    return DP_SETTINGS_ACT_NONE;
  }
  if (ui_keys & DP_UI_ACTIVATE) {
    return action_for_row(ui->focus, 1);
  }

  return DP_SETTINGS_ACT_NONE;
}
