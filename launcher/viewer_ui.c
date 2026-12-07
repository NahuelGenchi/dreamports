/*
 * Interactive pixel-font split-pane Asset Viewer UI for the Dreamports native
 * launcher. Renders at native window resolution (defaulting to 640x400) with zero SDL3 headers.
 *
 * SPDX-License-Identifier: MIT
 */

#include "viewer_ui.h"
#include "font.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct viewer_layout {
  int w;
  int h;
  int col_x;
  int col_w;
  int top_y;
  int theme_x;
  int theme_w;
  int theme_h;
  int body_y;
  int body_h;
  int rail_x;
  int rail_w;
  int part_row_h;
  int vis_parts;
  int det_x;
  int det_w;
  int fact_row_h;
  int vis_facts;
  int snd_row_h;
  int vis_sounds;
  int zoom_x;
  int zoom_y;
  int zoom_w;
  int zoom_h;
  int pal_x;
  int pal_w;
  int pg_prev_x;
  int pg_next_x;
  int pg_btn_w;
  int canvas_x;
  int canvas_y;
  int canvas_w;
  int canvas_h;
  int pick_x;
  int pick_y;
  int pick_w;
  int pick_h;
  int note_y;
  int bot_h;
  int corner_y;
  int corner_h;
  int back_x;
  int back_w;
} viewer_layout;

static int point_in_box(int x, int y, int bx, int by, int bw, int bh) {
  return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

static uint32_t *viewer_fb(dp_viewer_ui *ui, int *out_w, int *out_h) {
  int w = (ui->vp_w > 0) ? ui->vp_w : DP_VIEWER_UI_WIDTH;
  int h = (ui->vp_h > 0) ? ui->vp_h : DP_VIEWER_UI_HEIGHT;
  if (w == DP_VIEWER_UI_WIDTH && h == DP_VIEWER_UI_HEIGHT) {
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
      *out_w = DP_VIEWER_UI_WIDTH;
      *out_h = DP_VIEWER_UI_HEIGHT;
      return ui->pixels;
    }
    ui->dyn_cap = need;
  }
  *out_w = w;
  *out_h = h;
  return ui->dyn_pixels;
}

static void compute_layout(const dp_viewer_ui *ui, viewer_layout *lay) {
  int w = (ui && ui->vp_w > 0) ? ui->vp_w : DP_VIEWER_UI_WIDTH;
  int h = (ui && ui->vp_h > 0) ? ui->vp_h : DP_VIEWER_UI_HEIGHT;
  memset(lay, 0, sizeof *lay);
  lay->w = w;
  lay->h = h;
  lay->bot_h = (h >= 520) ? 68 : 48;
  lay->corner_h = (h >= 520) ? 38 : 30;
  lay->corner_y = h - lay->bot_h + (lay->bot_h - lay->corner_h) / 2;
  lay->back_x = 18;
  lay->back_w = 64;

  lay->col_w = (w >= 1120) ? 1040 : (w - 36);
  if (lay->col_w < 300) lay->col_w = 300;
  lay->col_x = (w - lay->col_w) / 2;

  lay->top_y = (h >= 520) ? 20 : 10;
  lay->theme_w = 136;
  lay->theme_h = 26;
  lay->theme_x = w - 18 - lay->theme_w;

  lay->body_y = lay->top_y + ((h >= 520) ? 52 : 40);
  lay->body_h = h - lay->bot_h - 26 - lay->body_y;
  if (lay->body_h < 180) lay->body_h = 180;
  lay->note_y = lay->body_y + lay->body_h + 6;

  lay->rail_x = lay->col_x;
  lay->rail_w = (w >= 900) ? 210 : 148;
  lay->part_row_h = (h >= 520) ? 40 : 34;
  lay->vis_parts = (lay->body_h - 16) / lay->part_row_h;
  if (lay->vis_parts < 3) lay->vis_parts = 3;

  lay->det_x = lay->rail_x + lay->rail_w + 14;
  lay->det_w = lay->col_w - lay->rail_w - 14;
  if (lay->det_w < 180) lay->det_w = 180;

  lay->fact_row_h = (h >= 520) ? 38 : 30;
  lay->vis_facts = (lay->body_h - 46) / lay->fact_row_h;
  if (lay->vis_facts < 3) lay->vis_facts = 3;

  lay->snd_row_h = (h >= 520) ? 50 : 42;
  lay->vis_sounds = (lay->body_h - 46) / lay->snd_row_h;
  if (lay->vis_sounds < 2) lay->vis_sounds = 2;

  lay->zoom_y = lay->body_y + 10;
  lay->zoom_h = 24;
  lay->zoom_w = 96;
  lay->pg_btn_w = 24;
  lay->pg_next_x = lay->det_x + lay->det_w - 14 - lay->pg_btn_w;
  lay->pg_prev_x = lay->pg_next_x - 42 - lay->pg_btn_w;
  lay->pal_w = 112;
  lay->pal_x = lay->pg_prev_x - 8 - lay->pal_w;
  lay->zoom_x = lay->pal_x - 8 - lay->zoom_w;

  lay->canvas_x = lay->det_x + 12;
  lay->canvas_y = lay->zoom_y + lay->zoom_h + 10;
  lay->canvas_w = lay->det_w - 24;
  lay->canvas_h = lay->body_y + lay->body_h - 12 - lay->canvas_y;
  if (lay->canvas_h < 60) lay->canvas_h = 60;

  lay->pick_w = 180;
  lay->pick_h = 34;
  lay->pick_x = lay->col_x + 24;
  lay->pick_y = lay->body_y + 106;
}

static void clamp_state(dp_viewer_ui *ui, const dp_viewer_doc *doc, const viewer_layout *lay) {
  if (!ui) return;
  if (ui->zoom != 1 && ui->zoom != 2 && ui->zoom != 4) ui->zoom = 2;
  if (!doc || doc->part_count == 0u) {
    ui->part_idx = 0;
    ui->part_scroll = 0;
    ui->fact_scroll = 0;
    ui->sound_idx = 0;
    ui->sound_scroll = 0;
    return;
  }
  int cnt = (int)doc->part_count;
  if (ui->part_idx < 0) ui->part_idx = 0;
  if (ui->part_idx >= cnt) ui->part_idx = cnt - 1;
  if (ui->part_idx < ui->part_scroll) ui->part_scroll = ui->part_idx;
  if (ui->part_idx >= ui->part_scroll + lay->vis_parts) ui->part_scroll = ui->part_idx - lay->vis_parts + 1;
  if (ui->part_scroll < 0) ui->part_scroll = 0;

  int max_facts = (int)doc->fact_count > lay->vis_facts ? (int)doc->fact_count - lay->vis_facts : 0;
  if (ui->fact_scroll < 0) ui->fact_scroll = 0;
  if (ui->fact_scroll > max_facts) ui->fact_scroll = max_facts;

  if (doc->sound_count == 0u) {
    ui->sound_idx = 0;
    ui->sound_scroll = 0;
  } else {
    int scnt = (int)doc->sound_count;
    if (ui->sound_idx < 0) ui->sound_idx = 0;
    if (ui->sound_idx >= scnt) ui->sound_idx = scnt - 1;
    if (ui->sound_idx < ui->sound_scroll) ui->sound_scroll = ui->sound_idx;
    if (ui->sound_idx >= ui->sound_scroll + lay->vis_sounds) ui->sound_scroll = ui->sound_idx - lay->vis_sounds + 1;
    if (ui->sound_scroll < 0) ui->sound_scroll = 0;
  }
}

void dp_viewer_ui_init(dp_viewer_ui *ui, const dp_viewer_doc *doc) {
  if (!ui) return;
  memset(ui, 0, sizeof *ui);
  ui->zoom = 2;
  ui->playing_sound = -1;
  ui->palette_idx = doc ? doc->palette_idx : 2;
  ui->bpp_mode = doc ? doc->bpp_mode : 0;
  ui->offset_page = doc ? doc->offset_page : 0u;
  ui->prev_mouse_x = -1;
  ui->prev_mouse_y = -1;
  ui->hover_x = -1;
  ui->hover_y = -1;
  ui->theme_pref = DP_THEME_SYSTEM;
  ui->theme_mode = DP_THEME_MODE_LIGHT;
  viewer_layout lay;
  compute_layout(ui, &lay);
  clamp_state(ui, doc, &lay);
}

void dp_viewer_ui_free(dp_viewer_ui *ui) {
  if (!ui) return;
  free(ui->dyn_pixels);
  ui->dyn_pixels = NULL;
  ui->dyn_cap = 0;
  dp_ui_bg_cache_free(&ui->bg_cache);
}

void dp_viewer_ui_set_viewport(dp_viewer_ui *ui, int w, int h) {
  if (!ui) return;
  if (w < 320) w = 320;
  if (h < 240) h = 240;
  ui->vp_w = w;
  ui->vp_h = h;
}

void dp_viewer_ui_set_theme(dp_viewer_ui *ui, dp_theme_pref pref, dp_theme_mode mode) {
  if (!ui) return;
  ui->theme_pref = pref;
  ui->theme_mode = mode;
}

void dp_viewer_ui_set_note(dp_viewer_ui *ui, const char *note, int is_error) {
  if (!ui) return;
  snprintf(ui->note, sizeof ui->note, "%s", note ? note : "");
  ui->note_is_error = is_error ? 1 : 0;
}

void dp_viewer_ui_set_playing(dp_viewer_ui *ui, int sound_index) {
  if (!ui) return;
  ui->playing_sound = sound_index;
}

static void render_picture_canvas(
  dp_viewer_ui *ui,
  const viewer_layout *lay,
  const dp_viewer_picture *pic,
  const dp_theme_palette *pal,
  uint32_t *fb
) {
  int vx = lay->canvas_x, vy = lay->canvas_y, vw = lay->canvas_w, vh = lay->canvas_h;
  dp_ui_draw_notched_box(fb, lay->w, lay->h, vx, vy, vw, vh, pal->card_dim, pal->line, 2);
  if (!pic || !pic->pixels || pic->width <= 0 || pic->height <= 0) {
    dp_font_draw(fb, lay->w, lay->h, vx + 16, vy + 20, DP_FONT_MD, pal->dim, "No picture decoded.");
    return;
  }

  int zoom = ui->zoom;
  int scaled_w = pic->width * zoom;
  int scaled_h = pic->height * zoom;
  int max_sx = scaled_w > (vw - 8) ? scaled_w - (vw - 8) : 0;
  int max_sy = scaled_h > (vh - 8) ? scaled_h - (vh - 8) : 0;
  if (ui->pic_scroll_x < 0) ui->pic_scroll_x = 0;
  if (ui->pic_scroll_x > max_sx) ui->pic_scroll_x = max_sx;
  if (ui->pic_scroll_y < 0) ui->pic_scroll_y = 0;
  if (ui->pic_scroll_y > max_sy) ui->pic_scroll_y = max_sy;

  int dst_x0 = (scaled_w < (vw - 8)) ? (vx + (vw - scaled_w) / 2) : (vx + 4);
  int dst_y0 = (scaled_h < (vh - 8)) ? (vy + (vh - scaled_h) / 2) : (vy + 4);
  int draw_w = scaled_w < (vw - 8) ? scaled_w : (vw - 8);
  int draw_h = scaled_h < (vh - 8) ? scaled_h : (vh - 8);

  for (int dy = 0; dy < draw_h; dy++) {
    int sy = (ui->pic_scroll_y + dy) / zoom;
    if (sy >= pic->height) break;
    uint32_t *out_row = fb + (dst_y0 + dy) * lay->w + dst_x0;
    const uint32_t *in_row = pic->pixels + (size_t)sy * (size_t)pic->width;
    for (int dx = 0; dx < draw_w; dx++) {
      int sx = (ui->pic_scroll_x + dx) / zoom;
      if (sx >= pic->width) break;
      out_row[dx] = in_row[sx];
    }
  }
}

void dp_viewer_ui_render(
  dp_viewer_ui *ui,
  const dp_viewer_doc *doc,
  dp_frame *out_frame
) {
  if (!ui) return;
  int W = 0, H = 0;
  uint32_t *fb = viewer_fb(ui, &W, &H);
  viewer_layout lay;
  compute_layout(ui, &lay);
  clamp_state(ui, doc, &lay);

  const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);
  dp_ui_draw_page_bg(fb, W, H, pal, ui->theme_mode, (ui->vp_w > 0 && ui->vp_h > 0) ? &ui->bg_cache : NULL);

  dp_font_draw(fb, W, H, lay.col_x, lay.top_y, DP_FONT_LG_BOLD, pal->ink, "Assets");
  const char *subtitle = (doc && doc->game_title[0]) ? doc->game_title : "Decoded in memory from your copy";
  dp_font_draw_clipped(fb, W, H, lay.col_x, lay.top_y + (H >= 520 ? 28 : 24),
                       lay.col_w - lay.theme_w - 16, DP_FONT_SM, pal->dim, subtitle);

  int theme_hov = point_in_box(ui->hover_x, ui->hover_y, lay.theme_x, lay.top_y, lay.theme_w, lay.theme_h);
  char tlbl[32];
  snprintf(tlbl, sizeof tlbl, "Theme: %s", dp_theme_pref_label(ui->theme_pref));
  dp_ui_draw_notched_box(fb, W, H, lay.theme_x, lay.top_y, lay.theme_w, lay.theme_h,
                         theme_hov ? pal->hover : pal->paper, theme_hov ? pal->blue : pal->line, 2);
  int tw = dp_font_measure(DP_FONT_SM, tlbl);
  dp_font_draw_clipped(fb, W, H, lay.theme_x + (lay.theme_w - tw) / 2,
                       lay.top_y + (lay.theme_h - dp_font_line_height(DP_FONT_SM)) / 2,
                       lay.theme_w - 12, DP_FONT_SM, pal->ink, tlbl);

  if (!doc || !doc->has_copy) {
    dp_ui_draw_notched_box(fb, W, H, lay.col_x, lay.body_y, lay.col_w, lay.body_h,
                           pal->paper, pal->line, 2);
    char hdr[320];
    snprintf(hdr, sizeof hdr, "Choose your %s file", (doc && doc->copy_label[0]) ? doc->copy_label : "game copy");
    dp_font_draw_clipped(fb, W, H, lay.col_x + 24, lay.body_y + 28, lay.col_w - 48,
                         DP_FONT_MD_BOLD, pal->ink, hdr);
    dp_font_draw_wrapped(fb, W, H, lay.col_x + 24, lay.body_y + 56, lay.col_w - 48, 2, 4,
                         DP_FONT_SM, pal->dim,
                         "Pick a copy below or drop it onto this window. Nothing is extracted to disk.");

    int phov = point_in_box(ui->hover_x, ui->hover_y, lay.pick_x, lay.pick_y, lay.pick_w, lay.pick_h);
    dp_ui_draw_notched_box(fb, W, H, lay.pick_x, lay.pick_y, lay.pick_w, lay.pick_h,
                           phov ? pal->act : pal->sky, pal->focus, 2);
    const char *plbl = "Choose copy";
    int plw = dp_font_measure(DP_FONT_MD_BOLD, plbl);
    dp_font_draw(fb, W, H, lay.pick_x + (lay.pick_w - plw) / 2,
                 lay.pick_y + (lay.pick_h - dp_font_line_height(DP_FONT_MD_BOLD)) / 2,
                 DP_FONT_MD_BOLD, phov ? pal->on_act : 0xFF38170Au, plbl);
  } else {
    dp_ui_draw_notched_box(fb, W, H, lay.rail_x, lay.body_y, lay.rail_w, lay.body_h,
                           pal->paper, pal->line, 2);
    for (int row = 0; row < lay.vis_parts; row++) {
      int idx = ui->part_scroll + row;
      if (idx >= (int)doc->part_count) break;
      int ry = lay.body_y + 8 + row * lay.part_row_h;
      int active = (idx == ui->part_idx);
      int hov = point_in_box(ui->hover_x, ui->hover_y, lay.rail_x + 8, ry, lay.rail_w - 16, lay.part_row_h - 6);
      uint32_t pbg = active ? pal->sky : (hov ? pal->hover : pal->paper);
      uint32_t pbd = active ? pal->sky : (hov ? pal->blue : pal->line);
      uint32_t pfg = active ? 0xFF38170Au : pal->ink;
      dp_ui_draw_notched_box(fb, W, H, lay.rail_x + 8, ry, lay.rail_w - 16, lay.part_row_h - 6, pbg, pbd, 2);
      dp_font_draw_clipped(fb, W, H, lay.rail_x + 18,
                           ry + ((lay.part_row_h - 6) - dp_font_line_height(DP_FONT_SM)) / 2,
                           lay.rail_w - 36, DP_FONT_SM, pfg, doc->parts[idx].title);
    }

    dp_ui_draw_notched_box(fb, W, H, lay.det_x, lay.body_y, lay.det_w, lay.body_h,
                           pal->paper, pal->line, 2);

    const dp_viewer_part *cur = (ui->part_idx >= 0 && (uint32_t)ui->part_idx < doc->part_count)
      ? &doc->parts[ui->part_idx] : NULL;
    if (cur && cur->kind == DP_VIEWER_PART_FACTS) {
      dp_font_draw(fb, W, H, lay.det_x + 14, lay.body_y + 12, DP_FONT_SM, pal->dim,
                   "Decoded in memory from your copy");
      int fy0 = lay.body_y + 34;
      for (int r = 0; r < lay.vis_facts; r++) {
        uint32_t fi = (uint32_t)(ui->fact_scroll + r);
        if (fi >= doc->fact_count) break;
        int fy = fy0 + r * lay.fact_row_h;
        if (r > 0) dp_ui_draw_line_h(fb, W, H, lay.det_x + 12, fy, lay.det_w - 24, 1, pal->line);
        int kw = (lay.det_w > 460) ? 140 : 108;
        int lh = dp_font_line_height(DP_FONT_SM);
        dp_font_draw_clipped(fb, W, H, lay.det_x + 16, fy + (lay.fact_row_h - lh) / 2,
                             kw, DP_FONT_SM, pal->dim, doc->facts[fi].label);
        dp_font_draw_clipped(fb, W, H, lay.det_x + 22 + kw, fy + (lay.fact_row_h - lh) / 2,
                             lay.det_w - kw - 36, DP_FONT_SM, pal->ink, doc->facts[fi].value);
      }
    } else if (cur && cur->kind == DP_VIEWER_PART_PICTURE && cur->pic_index < doc->picture_count) {
      const dp_viewer_picture *pic = &doc->pictures[cur->pic_index];
      char pinfo[80];
      snprintf(pinfo, sizeof pinfo, "%s (%dx%d)", pic->title, pic->width, pic->height);
      int max_pw = lay.zoom_x - (lay.det_x + 20);
      if (max_pw < 80) max_pw = 80;
      dp_font_draw_clipped(fb, W, H, lay.det_x + 14, lay.zoom_y + 5, max_pw, DP_FONT_SM, pal->ink, pinfo);

      static const char *const ZOOM_LABS[3] = { "1x", "2x", "4x" };
      int zi = (ui->zoom == 4) ? 2 : ((ui->zoom == 2) ? 1 : 0);
      dp_ui_draw_seg(fb, W, H, lay.zoom_x, lay.zoom_y, lay.zoom_w, lay.zoom_h, ZOOM_LABS, 3, zi, pal);

      if (pic->is_builtin_sheet) {
        char plbl[32];
        snprintf(plbl, sizeof plbl, "Pal:%s", dp_viewer_palette_name(ui->palette_idx));
        int pal_hov = point_in_box(ui->hover_x, ui->hover_y, lay.pal_x, lay.zoom_y, lay.pal_w, lay.zoom_h);
        dp_ui_draw_notched_box(fb, W, H, lay.pal_x, lay.zoom_y, lay.pal_w, lay.zoom_h,
                               pal_hov ? pal->hover : pal->card_dim, pal->line, 2);
        dp_font_draw_clipped(fb, W, H, lay.pal_x + 8, lay.zoom_y + 5, lay.pal_w - 16,
                             DP_FONT_SM, pal->ink, plbl);

        int prev_hov = point_in_box(ui->hover_x, ui->hover_y, lay.pg_prev_x, lay.zoom_y, lay.pg_btn_w, lay.zoom_h);
        dp_ui_draw_notched_box(fb, W, H, lay.pg_prev_x, lay.zoom_y, lay.pg_btn_w, lay.zoom_h,
                               prev_hov ? pal->hover : pal->card_dim, pal->line, 2);
        dp_font_draw(fb, W, H, lay.pg_prev_x + 8, lay.zoom_y + 5, DP_FONT_SM, pal->ink, "<");

        char pg[16];
        snprintf(pg, sizeof pg, "%u/%u", (unsigned)(ui->offset_page + 1u),
                 (unsigned)(doc->max_pages ? doc->max_pages : 1u));
        dp_font_draw_clipped(fb, W, H, lay.pg_prev_x + lay.pg_btn_w + 4, lay.zoom_y + 5, 36,
                             DP_FONT_SM, pal->dim, pg);

        int next_hov = point_in_box(ui->hover_x, ui->hover_y, lay.pg_next_x, lay.zoom_y, lay.pg_btn_w, lay.zoom_h);
        dp_ui_draw_notched_box(fb, W, H, lay.pg_next_x, lay.zoom_y, lay.pg_btn_w, lay.zoom_h,
                               next_hov ? pal->hover : pal->card_dim, pal->line, 2);
        dp_font_draw(fb, W, H, lay.pg_next_x + 8, lay.zoom_y + 5, DP_FONT_SM, pal->ink, ">");
      }

      render_picture_canvas(ui, &lay, pic, pal, fb);
    } else if (cur && cur->kind == DP_VIEWER_PART_SOUNDS) {
      dp_font_draw(fb, W, H, lay.det_x + 14, lay.body_y + 12, DP_FONT_SM, pal->dim,
                   "Playable sounds decoded in memory");
      if (doc->sound_count == 0u) {
        dp_font_draw(fb, W, H, lay.det_x + 14, lay.body_y + 40, DP_FONT_MD, pal->dim,
                     "No sound banks or audio tracks found in this copy window.");
      } else {
        int sy0 = lay.body_y + 34;
        for (int r = 0; r < lay.vis_sounds; r++) {
          int si = ui->sound_scroll + r;
          if (si >= (int)doc->sound_count) break;
          const dp_viewer_sound *snd = &doc->sounds[si];
          int sy = sy0 + r * lay.snd_row_h;
          int rh = lay.snd_row_h - 6;
          int foc = (si == ui->sound_idx);
          int playing = (si == ui->playing_sound);
          int hov = point_in_box(ui->hover_x, ui->hover_y, lay.det_x + 12, sy, lay.det_w - 24, rh);
          dp_ui_draw_notched_box(fb, W, H, lay.det_x + 12, sy, lay.det_w - 24, rh,
                                 hov ? pal->hover : pal->card_dim,
                                 foc ? pal->focus : pal->line, 2);

          int pbw = 72;
          int pbx = lay.det_x + lay.det_w - 22 - pbw;
          int wx = pbx - 88;
          int max_sw = wx - (lay.det_x + 30);
          if (max_sw < 80) max_sw = 80;
          dp_font_draw_clipped(fb, W, H, lay.det_x + 22, sy + 5, max_sw, DP_FONT_SM, pal->ink, snd->title);
          double secs = snd->sample_rate > 0u ? (double)snd->sample_count / (double)snd->sample_rate : 0.0;
          char meta[48];
          snprintf(meta, sizeof meta, "%.2fs  \xC2\xB7  %u Hz", secs, (unsigned)snd->sample_rate);
          dp_font_draw_clipped(fb, W, H, lay.det_x + 22, sy + 21, max_sw, DP_FONT_SM, pal->dim, meta);

          int wy = sy + (rh - 22) / 2;
          dp_ui_draw_notched_box(fb, W, H, wx, wy, 78, 22, pal->page, pal->line, 1);
          if (snd->left && snd->sample_count > 0u) {
            for (int bx = 0; bx < 72; bx += 2) {
              uint32_t sidx = (uint32_t)(((uint64_t)bx * snd->sample_count) / 72u);
              if (sidx >= snd->sample_count) sidx = snd->sample_count - 1u;
              float amp = snd->left[sidx];
              if (amp < 0.0f) amp = -amp;
              int bh = (int)(amp * 16.0f);
              if (bh < 2) bh = 2;
              if (bh > 16) bh = 16;
              dp_ui_fill_rect(fb, W, H, wx + 3 + bx, wy + (22 - bh) / 2, 1, bh, playing ? pal->blue : pal->ok);
            }
          }

          int pby = sy + (rh - 26) / 2;
          dp_ui_draw_notched_box(fb, W, H, pbx, pby, pbw, 26, playing ? pal->act : pal->sky,
                                 foc ? pal->focus : (playing ? pal->act : pal->sky), 2);
          const char *pl = playing ? "Stop" : "Play";
          int plw = dp_font_measure(DP_FONT_SM, pl);
          dp_font_draw(fb, W, H, pbx + (pbw - plw) / 2,
                       pby + (26 - dp_font_line_height(DP_FONT_SM)) / 2,
                       DP_FONT_SM, playing ? pal->on_act : 0xFF38170Au, pl);
        }
      }
    }
  }

  if (ui->note[0]) {
    dp_font_draw_clipped(fb, W, H, lay.col_x, lay.note_y, lay.col_w, DP_FONT_SM,
                         ui->note_is_error ? pal->err : pal->ok, ui->note);
  }

  /* Bottom-left ViewBar corner: [Esc <-] */
  int back_hov = point_in_box(ui->hover_x, ui->hover_y, lay.back_x, lay.corner_y, lay.back_w, lay.corner_h);
  dp_ui_draw_notched_box(fb, W, H, lay.back_x + 2, lay.corner_y + 2,
                         lay.back_w - 4, lay.corner_h - 4,
                         back_hov ? pal->hover : pal->paper, pal->line, 2);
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

int dp_viewer_ui_step_input(
  dp_viewer_ui *ui,
  const dp_viewer_doc *doc,
  uint32_t ui_keys,
  int mouse_x,
  int mouse_y,
  int mouse_clicked,
  int mouse_wheel_y
) {
  if (!ui) return DP_VIEWER_ACT_NONE;
  if (mouse_x >= 0 && mouse_y >= 0) {
    ui->hover_x = mouse_x;
    ui->hover_y = mouse_y;
  }
  viewer_layout lay;
  compute_layout(ui, &lay);
  clamp_state(ui, doc, &lay);

  int mouse_moved = (mouse_x != ui->prev_mouse_x || mouse_y != ui->prev_mouse_y);
  ui->prev_mouse_x = mouse_x;
  ui->prev_mouse_y = mouse_y;

  if (ui_keys & DP_UI_BACK) return DP_VIEWER_ACT_BACK;
  if (ui_keys & DP_UI_THEME) return DP_VIEWER_ACT_THEME;

  if (mouse_clicked && point_in_box(mouse_x, mouse_y, lay.back_x, lay.corner_y, lay.back_w, lay.corner_h)) {
    return DP_VIEWER_ACT_BACK;
  }
  if (mouse_clicked && point_in_box(mouse_x, mouse_y, lay.theme_x, lay.top_y, lay.theme_w, lay.theme_h)) {
    return DP_VIEWER_ACT_THEME;
  }

  if (!doc || !doc->has_copy) {
    if (mouse_clicked && point_in_box(mouse_x, mouse_y, lay.pick_x, lay.pick_y, lay.pick_w, lay.pick_h)) {
      return DP_VIEWER_ACT_PICK_FILE;
    }
    if (ui_keys & DP_UI_ACTIVATE) return DP_VIEWER_ACT_PICK_FILE;
    return DP_VIEWER_ACT_NONE;
  }

  /* Left rail clicks */
  if (mouse_clicked) {
    for (int row = 0; row < lay.vis_parts; row++) {
      int idx = ui->part_scroll + row;
      if (idx >= (int)doc->part_count) break;
      int ry = lay.body_y + 8 + row * lay.part_row_h;
      if (point_in_box(mouse_x, mouse_y, lay.rail_x + 8, ry, lay.rail_w - 16, lay.part_row_h - 6)) {
        ui->part_idx = idx;
        ui->pic_scroll_x = 0;
        ui->pic_scroll_y = 0;
        clamp_state(ui, doc, &lay);
        return DP_VIEWER_ACT_NONE;
      }
    }
  }

  if (ui_keys & (DP_UI_PREV_PART | DP_UI_NEXT_PART | DP_UI_NEXT_PANE)) {
    if (doc->part_count > 0u) {
      int dir = (ui_keys & DP_UI_PREV_PART) ? -1 : 1;
      ui->part_idx = (ui->part_idx + (int)doc->part_count + dir) % (int)doc->part_count;
      ui->pic_scroll_x = 0;
      ui->pic_scroll_y = 0;
      clamp_state(ui, doc, &lay);
    }
    return DP_VIEWER_ACT_NONE;
  }

  const dp_viewer_part *cur = (ui->part_idx >= 0 && (uint32_t)ui->part_idx < doc->part_count)
    ? &doc->parts[ui->part_idx] : NULL;

  if (cur && cur->kind == DP_VIEWER_PART_FACTS) {
    if ((ui_keys & DP_UI_UP) || mouse_wheel_y > 0) ui->fact_scroll--;
    if ((ui_keys & DP_UI_DOWN) || mouse_wheel_y < 0) ui->fact_scroll++;
    clamp_state(ui, doc, &lay);
    return DP_VIEWER_ACT_NONE;
  }

  if (cur && cur->kind == DP_VIEWER_PART_PICTURE && cur->pic_index < doc->picture_count) {
    const dp_viewer_picture *pic = &doc->pictures[cur->pic_index];
    if (mouse_clicked && point_in_box(mouse_x, mouse_y, lay.zoom_x, lay.zoom_y, lay.zoom_w, lay.zoom_h)) {
      int seg = ((mouse_x - lay.zoom_x) * 3) / lay.zoom_w;
      ui->zoom = (seg == 0) ? 1 : ((seg == 1) ? 2 : 4);
      ui->pic_scroll_x = 0;
      ui->pic_scroll_y = 0;
      return DP_VIEWER_ACT_NONE;
    }
    if (pic->is_builtin_sheet) {
      if (mouse_clicked && point_in_box(mouse_x, mouse_y, lay.pal_x, lay.zoom_y, lay.pal_w, lay.zoom_h)) {
        ui_keys |= DP_UI_PLAY;
      }
      if (mouse_clicked && point_in_box(mouse_x, mouse_y, lay.pg_prev_x, lay.zoom_y, lay.pg_btn_w, lay.zoom_h)) {
        ui_keys |= DP_UI_PAGE_PREV;
      }
      if (mouse_clicked && point_in_box(mouse_x, mouse_y, lay.pg_next_x, lay.zoom_y, lay.pg_btn_w, lay.zoom_h)) {
        ui_keys |= DP_UI_PAGE_NEXT;
      }
    }

    if (ui_keys & DP_UI_ZOOM) {
      ui->zoom = (ui->zoom == 1) ? 2 : (ui->zoom == 2 ? 4 : 1);
      ui->pic_scroll_x = 0;
      ui->pic_scroll_y = 0;
      return DP_VIEWER_ACT_NONE;
    }
    if (pic->is_builtin_sheet && (ui_keys & DP_UI_PLAY)) {
      ui->palette_idx = (ui->palette_idx + 1) % DP_VIEWER_PALETTE_COUNT;
      return DP_VIEWER_ACT_UPDATE_SHEET;
    }
    if (pic->is_builtin_sheet && (ui_keys & DP_UI_SECONDARY)) {
      ui->bpp_mode = !ui->bpp_mode;
      return DP_VIEWER_ACT_UPDATE_SHEET;
    }
    if (pic->is_builtin_sheet && (ui_keys & (DP_UI_PAGE_PREV | DP_UI_PAGE_NEXT))) {
      uint32_t mp = doc->max_pages ? doc->max_pages : 1u;
      if (ui_keys & DP_UI_PAGE_PREV) ui->offset_page = (ui->offset_page + mp - 1u) % mp;
      else ui->offset_page = (ui->offset_page + 1u) % mp;
      return DP_VIEWER_ACT_UPDATE_SHEET;
    }

    if ((ui_keys & DP_UI_UP) || mouse_wheel_y > 0) ui->pic_scroll_y -= 24;
    if ((ui_keys & DP_UI_DOWN) || mouse_wheel_y < 0) ui->pic_scroll_y += 24;
    if (ui_keys & DP_UI_LEFT) ui->pic_scroll_x -= 24;
    if (ui_keys & DP_UI_RIGHT) ui->pic_scroll_x += 24;
    if (ui->pic_scroll_x < 0) ui->pic_scroll_x = 0;
    if (ui->pic_scroll_y < 0) ui->pic_scroll_y = 0;
    return DP_VIEWER_ACT_NONE;
  }

  if (cur && cur->kind == DP_VIEWER_PART_SOUNDS && doc->sound_count > 0u) {
    if (mouse_moved || mouse_clicked) {
      int sy0 = lay.body_y + 34;
      for (int r = 0; r < lay.vis_sounds; r++) {
        int si = ui->sound_scroll + r;
        if (si >= (int)doc->sound_count) break;
        int sy = sy0 + r * lay.snd_row_h;
        int rh = lay.snd_row_h - 6;
        if (point_in_box(mouse_x, mouse_y, lay.det_x + 12, sy, lay.det_w - 24, rh)) {
          ui->sound_idx = si;
          int pbw = 72;
          int pbx = lay.det_x + lay.det_w - 22 - pbw;
          int pby = sy + (rh - 26) / 2;
          if (mouse_clicked && point_in_box(mouse_x, mouse_y, pbx, pby, pbw, 26)) {
            return DP_VIEWER_ACT_TOGGLE_PLAY;
          }
          break;
        }
      }
    }
    if ((ui_keys & DP_UI_UP) || mouse_wheel_y > 0) ui->sound_idx--;
    if ((ui_keys & DP_UI_DOWN) || mouse_wheel_y < 0) ui->sound_idx++;
    clamp_state(ui, doc, &lay);
    if (ui_keys & (DP_UI_ACTIVATE | DP_UI_PLAY)) return DP_VIEWER_ACT_TOGGLE_PLAY;
    if (ui_keys & DP_UI_SECONDARY) return DP_VIEWER_ACT_STOP_AUDIO;
  }

  return DP_VIEWER_ACT_NONE;
}
