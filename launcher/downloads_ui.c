/*
 * Interactive pixel-font Get Games screen for downloading Ed25519-verified
 * Dreamport release modules without an account, matching the newer Settings
 * layout (760px column, 24px title, exact notched list box, dolphin logo and
 * sound button in the top bar, Back in the bottom bar, keyed focus rings, and
 * no Theme pill or scrollbar). Pure C11, MIT licensed, zero SDL3.
 *
 * SPDX-License-Identifier: MIT
 */

#include "downloads_ui.h"
#include "font.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TITLE_LINE 32
#define SUB_LINE 20
#define LABEL_LINE 20
#define DESC_GAP 4
#define DESC_LINE 20
#define NOTE_LINE 20
#define WHEEL_STEP 48

typedef struct dl_layout {
  int w, h;
  int top_h, bot_h;
  int band_y, band_h;
  int x0, cw;
  int list_x, list_w;
  int title_y;
  int sub_y;
  int ref_x, ref_y, ref_w, ref_h;
  int list_y;
  int row_pad;
  int row_h;
  int list_h;
  int note_y;
  int content_h;
  int max_scroll;
  int corner_y, corner_h, back_x, back_w;
  dp_ui_status_box status;
} dl_layout;

static int point_in_box(int x, int y, int bx, int by, int bw, int bh) {
  return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

static int dl_has_launcher(const dp_download_list *list) {
  return (list && list->launcher.present) ? 1 : 0;
}

static int dl_row_count(const dp_download_list *list) {
  return (list ? (int)list->count : 0) + dl_has_launcher(list);
}

static int text_y(int line_y, int line_h, dp_font_style style) {
  return line_y + dp_font_line_top(style, line_h);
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

static void compute_layout(const dp_downloads_ui *ui, const dp_download_list *list, dl_layout *lay) {
  int w = (ui && ui->vp_w > 0) ? ui->vp_w : DP_DOWNLOADS_UI_WIDTH;
  int h = (ui && ui->vp_h > 0) ? ui->vp_h : DP_DOWNLOADS_UI_HEIGHT;
  memset(lay, 0, sizeof *lay);
  lay->w = w;
  lay->h = h;

  int narrow = w < 560;
  int phone = w <= 640;
  int compact = h < 500;
  lay->top_h = narrow ? 50 : 56;
  lay->bot_h = narrow ? 60 : 68;
  lay->band_y = lay->top_h;
  lay->band_h = h - lay->top_h - lay->bot_h;
  if (lay->band_h < 40) lay->band_h = 40;

  int col_w = w < 760 ? w : 760;
  int pad = phone ? 16 : 24;
  lay->x0 = (w - col_w) / 2 + pad;
  lay->cw = col_w - 2 * pad;
  lay->list_x = lay->x0 + 2;
  lay->list_w = lay->cw - 4;

  lay->title_y = compact ? 14 : (phone ? 22 : 30);
  lay->sub_y = lay->title_y + TITLE_LINE + 6;
  lay->ref_h = compact ? 30 : 32;
  lay->ref_w = dp_font_measure(DP_FONT_13_5, "Refresh (R)") + 28;
  lay->ref_x = lay->list_x + lay->list_w - lay->ref_w;
  lay->ref_y = lay->title_y + (TITLE_LINE - lay->ref_h) / 2;

  lay->list_y = lay->sub_y + SUB_LINE + (compact ? 14 : 20);
  lay->row_pad = compact ? 8 : ((w >= 700 && h <= 820) ? 10 : 12);
  lay->row_h = lay->row_pad * 2 + LABEL_LINE + DESC_GAP + DESC_LINE;

  int cnt = dl_row_count(list);
  lay->list_h = (cnt > 0) ? (cnt * lay->row_h + (cnt - 1) * 2) : (lay->row_pad * 2 + LABEL_LINE + DESC_GAP + DESC_LINE);
  lay->note_y = lay->list_y + lay->list_h + 14;

  int pad_bottom = (w >= 700) ? 16 : 24;
  lay->content_h = lay->note_y + NOTE_LINE + pad_bottom;
  lay->max_scroll = lay->content_h - lay->band_h;
  if (lay->max_scroll < 0) lay->max_scroll = 0;

  lay->corner_h = 38;
  lay->corner_y = h - lay->bot_h + (lay->bot_h - lay->corner_h) / 2;
  lay->back_x = 18;
  dp_ui_input_mode imode = ui ? ui->input_mode : DP_UI_INPUT_KEYS;
  lay->back_w = dp_ui_corner_width_for(DP_HINT_BACK, imode);
  dp_ui_status_layout_for(w, lay->top_h, ui ? ui->pad_connected : 0, imode, &lay->status);
}

static void clamp_state(dp_downloads_ui *ui, const dp_download_list *list, const dl_layout *lay) {
  int cnt = dl_row_count(list);
  ui->max_scroll = lay->max_scroll;
  if (cnt <= 0) {
    ui->selected = 0;
    ui->scroll = 0;
    return;
  }
  if (ui->selected < 0) ui->selected = 0;
  if (ui->selected >= cnt) ui->selected = cnt - 1;
  if (ui->scroll < 0) ui->scroll = 0;
  if (ui->scroll > lay->max_scroll) ui->scroll = lay->max_scroll;
}

static void show_selected(dp_downloads_ui *ui, const dl_layout *lay) {
  if (!ui) return;
  if (ui->selected == 0) {
    ui->scroll = 0;
    return;
  }
  int ry = lay->list_y + ui->selected * (lay->row_h + 2);
  if (ry - 8 < ui->scroll) ui->scroll = ry - 8;
  if (ry + lay->row_h + 12 > ui->scroll + lay->band_h) ui->scroll = ry + lay->row_h + 12 - lay->band_h;
  if (ui->scroll < 0) ui->scroll = 0;
  if (ui->scroll > lay->max_scroll) ui->scroll = lay->max_scroll;
}

void dp_downloads_ui_init(dp_downloads_ui *ui) {
  if (!ui) return;
  memset(ui, 0, sizeof *ui);
  ui->hover_x = -1;
  ui->hover_y = -1;
  ui->theme_pref = DP_THEME_SYSTEM;
  ui->theme_mode = DP_THEME_MODE_LIGHT;
  ui->logo_pose = DP_LOGO_POSE_LEAP;
  ui->logo_colour = DP_LOGO_COLOUR_DEEP;
}

void dp_downloads_ui_free(dp_downloads_ui *ui) {
  if (!ui) return;
  free(ui->dyn_pixels);
  ui->dyn_pixels = NULL;
  ui->dyn_cap = 0;
  dp_ui_bg_cache_free(&ui->bg_cache);
  dp_ui_view_anim_free(&ui->view_anim);
  dp_ui_fade_buf_free(&ui->fade_buf);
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
  compute_layout(ui, list, &lay);
  clamp_state(ui, list, &lay);
  if (lay.max_scroll <= 0) return 0;
  int next = ui->scroll + (wheel_y < 0 ? WHEEL_STEP : -WHEEL_STEP);
  if (next < 0) next = 0;
  if (next > lay.max_scroll) next = lay.max_scroll;
  if (next == ui->scroll) return 0;
  ui->scroll = next;
  return 1;
}

void dp_downloads_ui_set_theme(dp_downloads_ui *ui, dp_theme_pref pref, dp_theme_mode mode) {
  if (!ui) return;
  ui->theme_pref = pref;
  ui->theme_mode = mode;
}

void dp_downloads_ui_set_input_mode(dp_downloads_ui *ui, dp_ui_input_mode mode) {
  if (!ui) return;
  ui->input_mode = mode;
}

void dp_downloads_ui_set_bar(
  dp_downloads_ui *ui,
  dp_logo_pose pose,
  dp_logo_colour colour,
  int menu_sounds,
  int pad_connected
) {
  if (!ui) return;
  ui->logo_pose = pose;
  ui->logo_colour = colour;
  ui->menu_sounds = menu_sounds ? 1 : 0;
  ui->pad_connected = pad_connected ? 1 : 0;
}

void dp_downloads_ui_set_note(dp_downloads_ui *ui, const char *note, int is_error) {
  if (!ui) return;
  snprintf(ui->note, sizeof ui->note, "%s", note ? note : "");
  ui->note_is_error = is_error ? 1 : 0;
}

void dp_downloads_ui_set_loading(dp_downloads_ui *ui, int loading) {
  if (!ui) return;
  ui->loading = loading ? 1 : 0;
}

void dp_downloads_ui_set_mouse_down(dp_downloads_ui *ui, int mouse_down) {
  if (!ui) return;
  ui->mouse_down = mouse_down ? 1 : 0;
}

void dp_downloads_ui_begin_open(
  dp_downloads_ui *ui,
  const uint32_t *underlay,
  int w,
  int h,
  dp_motion_pref motion
) {
  if (!ui) return;
  dp_ui_view_anim_begin_open(&ui->view_anim, underlay, w, h, motion);
}

void dp_downloads_ui_begin_close(dp_downloads_ui *ui, dp_motion_pref motion) {
  if (!ui) return;
  dp_ui_view_anim_begin_close(&ui->view_anim, motion);
}

void dp_downloads_ui_tick(dp_downloads_ui *ui, uint32_t dt_ms) {
  if (!ui) return;
  dp_ui_view_anim_tick(&ui->view_anim, dt_ms);
}

int dp_downloads_ui_close_done(const dp_downloads_ui *ui) {
  return ui ? dp_ui_view_anim_close_done(&ui->view_anim) : 1;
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
  if (ui_keys) ui->keyed = 1;
  if (mouse_clicked) ui->keyed = 0;

  dl_layout lay;
  compute_layout(ui, list, &lay);
  clamp_state(ui, list, &lay);

  if (ui_keys & DP_UI_THEME) return DP_DOWNLOADS_ACT_THEME;
  if (ui_keys & DP_UI_SOUND) return DP_DOWNLOADS_ACT_SOUND;
  if (ui_keys & DP_UI_BACK) return DP_DOWNLOADS_ACT_BACK;
  if (ui_keys & (DP_UI_REPORT | DP_UI_TAB_NEXT)) return DP_DOWNLOADS_ACT_REFRESH;

  int in_band = (mouse_x >= 0 && mouse_y >= lay.band_y && mouse_y < lay.band_y + lay.band_h);
  int py = in_band ? (mouse_y - lay.band_y + ui->scroll) : -100000;

  ui->focus_back = (mouse_x >= 0 && mouse_y >= 0 &&
                    point_in_box(mouse_x, mouse_y, lay.back_x, lay.corner_y, lay.back_w, lay.corner_h));
  ui->focus_refresh = (in_band && point_in_box(mouse_x, py, lay.ref_x, lay.ref_y, lay.ref_w, lay.ref_h));

  int has_launcher = dl_has_launcher(list);
  int cnt = dl_row_count(list);
  if (mouse_clicked && mouse_x >= 0 && mouse_y >= 0) {
    if (point_in_box(mouse_x, mouse_y, lay.status.x, lay.status.y, lay.status.w, lay.status.h)) {
      return DP_DOWNLOADS_ACT_SOUND;
    }
    if (point_in_box(mouse_x, mouse_y, lay.back_x, lay.corner_y, lay.back_w, lay.corner_h)) {
      return DP_DOWNLOADS_ACT_BACK;
    }
    if (in_band && point_in_box(mouse_x, py, lay.ref_x, lay.ref_y, lay.ref_w, lay.ref_h)) {
      return DP_DOWNLOADS_ACT_REFRESH;
    }
    if (in_band) {
      for (int row = 0; row < cnt; row++) {
        int ry = lay.list_y + row * (lay.row_h + 2);
        if (point_in_box(mouse_x, py, lay.list_x, ry, lay.list_w, lay.row_h)) {
          ui->selected = row;
          if (has_launcher && row == 0) return DP_DOWNLOADS_ACT_UPDATE_LAUNCHER;
          if (out_index) *out_index = row - has_launcher;
          return DP_DOWNLOADS_ACT_INSTALL;
        }
      }
    }
  }

  if (cnt <= 0) return DP_DOWNLOADS_ACT_NONE;

  if (ui_keys & DP_UI_UP) {
    ui->selected = (ui->selected + cnt - 1) % cnt;
    show_selected(ui, &lay);
  } else if (ui_keys & DP_UI_DOWN) {
    ui->selected = (ui->selected + 1) % cnt;
    show_selected(ui, &lay);
  } else if (ui_keys & DP_UI_HOME) {
    ui->selected = 0;
    ui->scroll = 0;
  } else if (ui_keys & DP_UI_END) {
    ui->selected = cnt - 1;
    show_selected(ui, &lay);
  } else if (ui_keys & (DP_UI_ACTIVATE | DP_UI_PLAY)) {
    if (has_launcher && ui->selected == 0) return DP_DOWNLOADS_ACT_UPDATE_LAUNCHER;
    if (out_index) *out_index = ui->selected - has_launcher;
    return DP_DOWNLOADS_ACT_INSTALL;
  }
  return DP_DOWNLOADS_ACT_NONE;
}

static void dl_chip_style(
  dp_dl_state state,
  int is_launcher,
  const dp_theme_palette *pal,
  const char **out_label,
  uint32_t *out_bg,
  uint32_t *out_fg
) {
  if (state == DP_DL_STATE_INSTALLED) {
    *out_label = is_launcher ? "Up to date" : "Installed";
    *out_bg = pal->ok;
    *out_fg = pal->on_act;
  } else if (state == DP_DL_STATE_UPDATE) {
    *out_label = "Update";
    *out_bg = pal->warn;
    *out_fg = 0xFF38170Au;
  } else {
    *out_label = "Get";
    *out_bg = pal->sky;
    *out_fg = 0xFF38170Au;
  }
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
  compute_layout(ui, list, &lay);
  clamp_state(ui, list, &lay);

  const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);
  dp_ui_draw_page_bg(fb, W, H, pal, ui->theme_mode, (ui->vp_w > 0 && ui->vp_h > 0) ? &ui->bg_cache : NULL);

  uint32_t *dst = dp_ui_view_anim_begin_frame(&ui->view_anim, fb, W, H);
  if (dst) {
    uint32_t *band = dst + (size_t)lay.band_y * (size_t)W;
    int BH = lay.band_h;
    if (lay.band_y + BH > H) BH = H - lay.band_y;
    int fade_top = (ui->vp_w > 0 && ui->vp_h > 0 && ui->scroll > 0) ? 20 : 0;
    int fade_bot = (ui->vp_w > 0 && ui->vp_h > 0 && ui->max_scroll > 0 && ui->scroll < ui->max_scroll) ? 36 : 0;
    dp_ui_fade_capture(&ui->fade_buf, dst, W, H, lay.x0 - 4, lay.band_y, lay.cw + 8, BH, fade_top, fade_bot);

    int oy = -ui->scroll;
    int hx = ui->hover_x;
    int hy = (ui->hover_y >= lay.band_y && ui->hover_y < lay.band_y + BH)
      ? (ui->hover_y - lay.band_y - oy) : -100000;

    dp_font_draw(band, W, BH, lay.x0, text_y(lay.title_y + oy, TITLE_LINE, DP_FONT_24),
                 DP_FONT_24, pal->ink, "Get Dreamports");
    if (target_triple && target_triple[0]) {
      char tbuf[96];
      snprintf(tbuf, sizeof tbuf, "Ed25519 verified (%s)", target_triple);
      dp_font_draw_clipped(band, W, BH, lay.x0, text_y(lay.sub_y + oy, SUB_LINE, DP_FONT_13_5),
                           lay.cw, DP_FONT_13_5, pal->dim, tbuf);
    }

    int ref_hov = point_in_box(hx, hy, lay.ref_x, lay.ref_y, lay.ref_w, lay.ref_h);
    int ref_dy = (ref_hov && ui->mouse_down) ? 2 : 0;
    dp_ui_draw_notched_box(band, W, BH, lay.ref_x, lay.ref_y + oy + ref_dy, lay.ref_w, lay.ref_h,
                           ref_hov ? pal->hover : pal->paper,
                           ref_hov ? pal->blue : pal->line, 2);
    if (ui->keyed && ui->focus_refresh) {
      dp_ui_draw_outline(band, W, BH, lay.ref_x, lay.ref_y + oy + ref_dy, lay.ref_w, lay.ref_h, 4, 2, pal->blue);
    }
    const char *rlbl = "Refresh (R)";
    int rlw = dp_font_measure(DP_FONT_13_5, rlbl);
    dp_font_draw(band, W, BH, lay.ref_x + (lay.ref_w - rlw) / 2,
                 text_y(lay.ref_y + oy + ref_dy, lay.ref_h, DP_FONT_13_5), DP_FONT_13_5, pal->ink, rlbl);

    int has_launcher = dl_has_launcher(list);
    int cnt = dl_row_count(list);
    dp_ui_draw_notched_box(band, W, BH, lay.list_x, lay.list_y + oy, lay.list_w, lay.list_h,
                           pal->paper, pal->line, 2);

    if (cnt == 0) {
      int ty = lay.list_y + lay.row_pad + oy;
      const char *head = ui->loading ? "Checking release sources..." : "No verified release modules loaded.";
      const char *sub = ui->loading
        ? "Looking for signed Dreamports without an account."
        : "Press R or Refresh to check releases again (no account needed).";
      dp_font_draw_clipped(band, W, BH, lay.list_x + 16, text_y(ty, LABEL_LINE, DP_FONT_15),
                           lay.list_w - 32, DP_FONT_15, pal->ink, head);
      dp_font_draw_clipped(band, W, BH, lay.list_x + 16, text_y(ty + LABEL_LINE + DESC_GAP, DESC_LINE, DP_FONT_13_5),
                           lay.list_w - 32, DP_FONT_13_5, pal->dim, sub);
    } else {
      for (int row = 0; row < cnt; row++) {
        int ry = lay.list_y + row * (lay.row_h + 2);
        if (row > 0) dp_ui_fill_rect(band, W, BH, lay.list_x, ry - 2 + oy, lay.list_w, 2, pal->line);
        if (ry + lay.row_h + oy < 0 || ry + oy >= BH) continue;

        int foc = (row == ui->selected);
        int hov = point_in_box(hx, hy, lay.list_x, ry, lay.list_w, lay.row_h);
        if (hov) {
          dp_ui_fill_rect(band, W, BH, lay.list_x, ry + oy, lay.list_w, lay.row_h, pal->hover);
        }
        if (ui->keyed && foc) {
          dp_ui_draw_outline(band, W, BH, lay.list_x + 2, ry + oy + 2, lay.list_w - 4, lay.row_h - 4, 0, 2, pal->blue);
        }

        const char *row_title = NULL;
        char sub[192];
        const char *chip_lbl = "Get";
        uint32_t chip_bg = pal->sky;
        uint32_t chip_fg = 0xFF38170Au;
        if (has_launcher && row == 0) {
          const dp_launcher_release *lr = &list->launcher;
          unsigned kb = (unsigned)((lr->size_bytes + 1023u) / 1024u);
          row_title = "Dreamports Launcher";
          if (lr->state == DP_DL_STATE_UPDATE) {
            snprintf(sub, sizeof sub, "Version %s (current %s)  \xC2\xB7  %u KiB  \xC2\xB7  Ed25519 verified",
                     lr->version, DP_LAUNCHER_VERSION, kb);
          } else {
            snprintf(sub, sizeof sub, "Version %s  \xC2\xB7  %u KiB  \xC2\xB7  Ed25519 verified",
                     lr->version, kb);
          }
          dl_chip_style(lr->state, 1, pal, &chip_lbl, &chip_bg, &chip_fg);
        } else {
          const dp_download_item *it = &list->items[row - has_launcher];
          unsigned kb = (unsigned)((it->size_bytes + 1023u) / 1024u);
          row_title = it->title[0] ? it->title : it->game_id;
          snprintf(sub, sizeof sub, "%s  \xC2\xB7  %u KiB  \xC2\xB7  Ed25519 verified",
                   it->platform[0] ? it->platform : it->game_id, kb);
          dl_chip_style(it->state, 0, pal, &chip_lbl, &chip_bg, &chip_fg);
        }

        int clw = dp_font_measure(DP_FONT_13_5, chip_lbl);
        int cw = (clw + 24 > 104) ? (clw + 24) : 104;
        int ch = 32;
        int cx = lay.list_x + lay.list_w - 16 - cw;
        int cy = ry + (lay.row_h - ch) / 2 + oy + ((hov && ui->mouse_down) ? 2 : 0);
        int max_tw = cx - (lay.list_x + 28);
        int ty = ry + lay.row_pad + oy;
        dp_font_draw_clipped(band, W, BH, lay.list_x + 16, text_y(ty, LABEL_LINE, DP_FONT_15),
                             max_tw, DP_FONT_15, pal->ink, row_title);
        dp_font_draw_clipped(band, W, BH, lay.list_x + 16, text_y(ty + LABEL_LINE + DESC_GAP, DESC_LINE, DP_FONT_13_5),
                             max_tw, DP_FONT_13_5, pal->dim, sub);

        dp_ui_draw_notched_box(band, W, BH, cx, cy, cw, ch, chip_bg, chip_bg, 2);
        dp_font_draw(band, W, BH, cx + (cw - clw) / 2, text_y(cy, ch, DP_FONT_13_5),
                     DP_FONT_13_5, chip_fg, chip_lbl);
      }
    }

    if (ui->note[0]) {
      dp_font_draw_clipped(band, W, BH, lay.list_x, text_y(lay.note_y + oy, NOTE_LINE, DP_FONT_13_5),
                           lay.list_w, DP_FONT_13_5, ui->note_is_error ? pal->err : pal->dim, ui->note);
    }

    dp_ui_fade_apply(&ui->fade_buf, dst, W, H, lay.x0 - 4, lay.band_y, lay.cw + 8, BH, fade_top, fade_bot);

    /* Top bar corners: dolphin logo and sound status button */
    dp_mark_draw(dst, W, H, 20, (lay.top_h - 26) / 2, 26, ui->logo_pose, ui->logo_colour, ui->theme_mode, 1);
    dp_ui_status_box st = lay.status;
    int st_hov = point_in_box(ui->hover_x, ui->hover_y, st.x, st.y, st.w, st.h);
    if (st_hov && ui->mouse_down) st.y += 2;
    dp_ui_draw_status_for(dst, W, H, &st, lay.top_h, ui->menu_sounds, st_hov, ui->input_mode, pal);

    /* Bottom-left ViewBar corner */
    int back_hov = point_in_box(ui->hover_x, ui->hover_y, lay.back_x, lay.corner_y, lay.back_w, lay.corner_h);
    int back_dy = (back_hov && ui->mouse_down) ? 2 : 0;
    dp_ui_draw_corner_for(dst, W, H, lay.back_x, lay.corner_y + back_dy, lay.back_w, lay.corner_h,
                          DP_HINT_BACK, ui->input_mode, DP_ICON_BACK, pal->ink, back_hov, pal->line, pal);
    if (ui->keyed && ui->focus_back) {
      dp_ui_draw_outline(dst, W, H, lay.back_x + 2, lay.corner_y + back_dy + 2, lay.back_w - 4, lay.corner_h - 4, 4, 2, pal->blue);
    }

    dp_ui_view_anim_end_frame(&ui->view_anim, fb, W, H, lay.top_h, lay.bot_h);
  }

  if (out_frame) {
    out_frame->pixels = fb;
    out_frame->width = W;
    out_frame->height = H;
    out_frame->stride_pixels = W;
  }
}
