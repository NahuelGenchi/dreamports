/*
 * Interactive pixel-font Trophies / Achievements screen and toast banner renderer
 * for the Dreamports native launcher. Renders at native window resolution
 * (defaulting to 640x400) with zero SDL3.
 *
 * SPDX-License-Identifier: MIT
 */

#include "achievements_ui.h"
#include "font.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RGBA_COL(r, g, b) \
  (0xFF000000u | ((uint32_t)(b) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(r))

#define TROPHY_GOLD_LIGHT RGBA_COL(212, 146, 0)
#define TROPHY_GOLD_HIGHLIGHT RGBA_COL(255, 210, 63)

typedef struct ach_layout {
  int w;
  int h;
  int card_x;
  int card_w;
  int top_y;
  int theme_x;
  int theme_w;
  int theme_h;
  int bar_y;
  int list_y;
  int row_h;
  int vis_rows;
  int list_h;
  int bot_h;
  int corner_y;
  int corner_h;
  int back_x;
  int back_w;
} ach_layout;

static int point_in_box(int x, int y, int bx, int by, int bw, int bh) {
  return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

static uint32_t *ach_fb(dp_achievements_ui *ui, int *out_w, int *out_h) {
  int w = (ui->vp_w > 0) ? ui->vp_w : DP_ACHIEVEMENTS_UI_WIDTH;
  int h = (ui->vp_h > 0) ? ui->vp_h : DP_ACHIEVEMENTS_UI_HEIGHT;
  if (w == DP_ACHIEVEMENTS_UI_WIDTH && h == DP_ACHIEVEMENTS_UI_HEIGHT) {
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
      *out_w = DP_ACHIEVEMENTS_UI_WIDTH;
      *out_h = DP_ACHIEVEMENTS_UI_HEIGHT;
      return ui->pixels;
    }
    ui->dyn_cap = need;
  }
  *out_w = w;
  *out_h = h;
  return ui->dyn_pixels;
}

static void compute_layout(const dp_achievements_ui *ui, ach_layout *lay) {
  int w = (ui && ui->vp_w > 0) ? ui->vp_w : DP_ACHIEVEMENTS_UI_WIDTH;
  int h = (ui && ui->vp_h > 0) ? ui->vp_h : DP_ACHIEVEMENTS_UI_HEIGHT;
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

  lay->top_y = (h >= 520) ? 24 : 10;
  lay->theme_w = 136;
  lay->theme_h = 26;
  lay->theme_x = w - 18 - lay->theme_w;

  lay->bar_y = lay->top_y + ((h >= 520) ? 52 : 40);
  lay->list_y = lay->bar_y + 18;
  lay->row_h = (h >= 520) ? 50 : 38;

  int avail = h - lay->bot_h - 14 - lay->list_y;
  int vis = (lay->row_h > 0) ? (avail / lay->row_h) : 4;
  if (vis < 4) vis = 4;
  if (vis > 12) vis = 12;
  lay->vis_rows = vis;
  lay->list_h = vis * lay->row_h;
}

static void draw_trophy_icon(uint32_t *px, int bw, int bh, int x, int y, int scale, int earned, uint32_t dim_col) {
  static const uint8_t ROWS[9] = {
    0x7Eu, 0xFFu, 0xFFu, 0x7Eu, 0x3Cu, 0x18u, 0x18u, 0x3Cu, 0x7Eu
  };
  uint32_t body = earned ? TROPHY_GOLD_LIGHT : dim_col;
  uint32_t hi = earned ? TROPHY_GOLD_HIGHLIGHT : dim_col;
  for (int r = 0; r < 9; r++) {
    uint8_t bits = ROWS[r];
    for (int c = 0; c < 8; c++) {
      if (bits & (1u << (7 - c))) {
        uint32_t col = (earned && r < 4 && c >= 2 && c <= 3) ? hi : body;
        dp_ui_fill_rect(px, bw, bh, x + c * scale, y + r * scale, scale, scale, col);
      }
    }
  }
}

static void clamp_scroll(dp_achievements_ui *ui, const dp_catalog_game *game, int vis_rows) {
  if (!ui) return;
  int count = (game && game->achievements) ? (int)game->achievement_count : 0;
  if (count <= 0) {
    ui->selected = 0;
    ui->scroll = 0;
    return;
  }
  if (ui->selected < 0) ui->selected = 0;
  if (ui->selected >= count) ui->selected = count - 1;
  if (ui->selected < ui->scroll) ui->scroll = ui->selected;
  if (ui->selected >= ui->scroll + vis_rows) {
    ui->scroll = ui->selected - vis_rows + 1;
  }
  int max_scroll = count > vis_rows ? count - vis_rows : 0;
  if (ui->scroll > max_scroll) ui->scroll = max_scroll;
  if (ui->scroll < 0) ui->scroll = 0;
}

void dp_achievements_ui_init(dp_achievements_ui *ui) {
  if (!ui) return;
  memset(ui, 0, sizeof *ui);
  ui->prev_mouse_x = -1;
  ui->prev_mouse_y = -1;
  ui->hover_x = -1;
  ui->hover_y = -1;
  ui->theme_pref = DP_THEME_SYSTEM;
  ui->theme_mode = DP_THEME_MODE_LIGHT;
}

void dp_achievements_ui_free(dp_achievements_ui *ui) {
  if (!ui) return;
  free(ui->dyn_pixels);
  ui->dyn_pixels = NULL;
  ui->dyn_cap = 0;
  dp_ui_bg_cache_free(&ui->bg_cache);
}

void dp_achievements_ui_set_viewport(dp_achievements_ui *ui, int w, int h) {
  if (!ui) return;
  if (w < 320) w = 320;
  if (h < 240) h = 240;
  ui->vp_w = w;
  ui->vp_h = h;
}

int dp_achievements_ui_scroll_wheel(dp_achievements_ui *ui, const dp_catalog_game *game, int wheel_y) {
  if (!ui || !game || wheel_y == 0) return 0;
  ach_layout lay;
  compute_layout(ui, &lay);
  int total = (int)game->achievement_count;
  if (total <= lay.vis_rows) return 0;
  int max_scroll = total - lay.vis_rows;
  int next = ui->scroll + (wheel_y < 0 ? 1 : -1);
  if (next < 0) next = 0;
  if (next > max_scroll) next = max_scroll;
  if (next == ui->scroll) return 0;
  ui->scroll = next;
  return 1;
}

void dp_achievements_ui_set_theme(dp_achievements_ui *ui, dp_theme_pref pref, dp_theme_mode mode) {
  if (!ui) return;
  ui->theme_pref = pref;
  ui->theme_mode = mode;
}

void dp_achievements_ui_render(
  dp_achievements_ui *ui,
  const dp_catalog_game *game,
  const dp_achievements_store *store,
  dp_frame *out_frame
) {
  if (!ui) return;
  int W = 0, H = 0;
  uint32_t *fb = ach_fb(ui, &W, &H);
  ach_layout lay;
  compute_layout(ui, &lay);
  clamp_scroll(ui, game, lay.vis_rows);

  const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);
  dp_ui_draw_page_bg(fb, W, H, pal, ui->theme_mode, (ui->vp_w > 0 && ui->vp_h > 0) ? &ui->bg_cache : NULL);

  const char *title = (game && game->title[0]) ? game->title : "Trophies";
  int max_tw = lay.card_w - 20;
  dp_font_draw_clipped(fb, W, H, lay.card_x, lay.top_y, max_tw, DP_FONT_LG_BOLD, pal->ink, title);

  uint32_t total = (game && game->achievements) ? game->achievement_count : 0u;
  uint32_t earned = 0u;
  dp_game_status status = DP_GAME_STATUS_NONE;
  if (game && game->achievements && total > 0u) {
    for (uint32_t i = 0u; i < total; i++) {
      if (store ? dp_achievements_earned_at(store, game->game_id, game->achievements[i].id, NULL) : game->achievements[i].earned) {
        earned++;
      }
    }
    status = store && game->module_achievements
      ? dp_achievements_game_status(store, game->game_id, game->module_achievements, total)
      : game->achievement_status;
  }

  char sub[96];
  snprintf(sub, sizeof sub, "%u / %u trophies", (unsigned)earned, (unsigned)total);
  int sub_y = lay.top_y + (H >= 520 ? 28 : 24);
  dp_font_draw(fb, W, H, lay.card_x, sub_y, DP_FONT_SM, pal->dim, sub);
  int sub_w = dp_font_measure(DP_FONT_SM, sub);

  if (status == DP_GAME_STATUS_MASTERED || status == DP_GAME_STATUS_BEATEN) {
    const char *lbl = status == DP_GAME_STATUS_MASTERED ? "Mastered" : "Beaten";
    uint32_t bg = status == DP_GAME_STATUS_MASTERED ? TROPHY_GOLD_HIGHLIGHT : pal->ok;
    uint32_t fg = status == DP_GAME_STATUS_MASTERED ? 0xFF38170Au : pal->on_act;
    int bw = dp_font_measure(DP_FONT_SM, lbl) + 18;
    int bx = lay.card_x + sub_w + 14;
    dp_ui_draw_notched_box(fb, W, H, bx, sub_y - 2, bw, 20, bg, bg, 1);
    dp_font_draw(fb, W, H, bx + 9, sub_y + 1, DP_FONT_SM, fg, lbl);
  }

  /* Theme toggle pill on top-right */
  char tlbl[32];
  snprintf(tlbl, sizeof tlbl, "Theme: %s", dp_theme_pref_label(ui->theme_pref));
  int theme_hov = point_in_box(ui->hover_x, ui->hover_y, lay.theme_x, lay.top_y, lay.theme_w, lay.theme_h);
  dp_ui_draw_notched_box(fb, W, H, lay.theme_x, lay.top_y, lay.theme_w, lay.theme_h,
                         theme_hov ? pal->hover : pal->paper,
                         ui->focus_theme ? pal->focus : (theme_hov ? pal->blue : pal->line), 2);
  int tw = dp_font_measure(DP_FONT_SM, tlbl);
  dp_font_draw_clipped(fb, W, H, lay.theme_x + (lay.theme_w - tw) / 2,
                       lay.top_y + (lay.theme_h - dp_font_line_height(DP_FONT_SM)) / 2,
                       lay.theme_w - 12, DP_FONT_SM, pal->ink, tlbl);

  /* Progress meter bar (.ach-bar) */
  dp_ui_draw_notched_box(fb, W, H, lay.card_x, lay.bar_y, lay.card_w, 8, pal->paper, pal->line, 1);
  if (total > 0u && earned > 0u) {
    int fill_w = (int)(((uint64_t)(lay.card_w - 4) * earned) / total);
    if (fill_w < 2) fill_w = 2;
    dp_ui_fill_rect(fb, W, H, lay.card_x + 2, lay.bar_y + 2, fill_w, 4,
                    status == DP_GAME_STATUS_MASTERED ? TROPHY_GOLD_HIGHLIGHT : pal->blue);
  }

  dp_ui_draw_notched_box(fb, W, H, lay.card_x, lay.list_y, lay.card_w, lay.list_h,
                         pal->paper, pal->line, 2);

  if (!game || !game->achievements || total == 0u) {
    dp_font_draw(fb, W, H, lay.card_x + 18, lay.list_y + 20, DP_FONT_MD, pal->dim,
                 "This game declares no achievements.");
  } else {
    for (int row = 0; row < lay.vis_rows; row++) {
      int idx = ui->scroll + row;
      if (idx >= (int)total) break;
      const dp_catalog_achievement *a = &game->achievements[idx];
      int64_t ts = a->timestamp_ms;
      int is_earned = a->earned;
      if (store) {
        is_earned = dp_achievements_earned_at(store, game->game_id, a->id, &ts);
      }

      int ry = lay.list_y + row * lay.row_h;
      int is_sel = (!ui->focus_back && !ui->focus_theme && idx == ui->selected);
      int hov = point_in_box(ui->hover_x, ui->hover_y, lay.card_x, ry, lay.card_w, lay.row_h);

      if (row > 0) dp_ui_draw_line_h(fb, W, H, lay.card_x + 2, ry, lay.card_w - 4, 2, pal->line);
      if (hov || is_sel) {
        dp_ui_fill_rect(fb, W, H, lay.card_x + 2, ry + 2, lay.card_w - 4, lay.row_h - 4, pal->hover);
      }
      if (is_sel) {
        dp_ui_draw_notched_box(fb, W, H, lay.card_x + 2, ry + 2, lay.card_w - 4, lay.row_h - 4,
                               0u, pal->focus, 2);
      }

      draw_trophy_icon(fb, W, H, lay.card_x + 16, ry + (lay.row_h - 18) / 2, 2, is_earned, pal->line);

      int tx = lay.card_x + 44;
      int date_w = 94;
      int max_aw = lay.card_w - 58 - date_w;
      if (max_aw < 100) max_aw = 100;
      if (lay.row_h >= 46) {
        dp_font_draw_clipped(fb, W, H, tx, ry + 7, max_aw, DP_FONT_MD, is_earned ? pal->ink : pal->dim, a->title);
        dp_font_draw_clipped(fb, W, H, tx, ry + 26, max_aw, DP_FONT_SM, pal->dim, a->description);
      } else {
        dp_font_draw_clipped(fb, W, H, tx, ry + 4, max_aw, DP_FONT_MD, is_earned ? pal->ink : pal->dim, a->title);
        dp_font_draw_clipped(fb, W, H, tx, ry + 20, max_aw, DP_FONT_SM, pal->dim, a->description);
      }

      if (is_earned && ts > 0) {
        char dbuf[24];
        dp_achievements_format_date(ts, dbuf, sizeof dbuf);
        int dw = dp_font_measure(DP_FONT_SM, dbuf);
        dp_font_draw_clipped(fb, W, H, lay.card_x + lay.card_w - 16 - dw, ry + 10, date_w,
                             DP_FONT_SM, pal->ok, dbuf);
      } else {
        const char *lstr = is_earned ? "Earned" : "Locked";
        int lw = dp_font_measure(DP_FONT_SM, lstr);
        dp_font_draw(fb, W, H, lay.card_x + lay.card_w - 16 - lw, ry + 10,
                     DP_FONT_SM, is_earned ? pal->ok : pal->dim, lstr);
      }
    }

    if ((int)total > lay.vis_rows) {
      int sb_x = lay.card_x + lay.card_w + 6;
      if (sb_x + 4 < W) {
        int track_h = lay.list_h - 4;
        dp_ui_fill_rect(fb, W, H, sb_x, lay.list_y + 2, 3, track_h, pal->line);
        int thumb_h = (track_h * lay.vis_rows) / (int)total;
        if (thumb_h < 16) thumb_h = 16;
        int max_top = (int)total - lay.vis_rows;
        int thumb_y = lay.list_y + 2 + ((track_h - thumb_h) * ui->scroll) / max_top;
        dp_ui_fill_rect(fb, W, H, sb_x, thumb_y, 3, thumb_h, pal->blue);
      }
    }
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

int dp_achievements_ui_step_input(
  dp_achievements_ui *ui,
  const dp_catalog_game *game,
  uint32_t ui_keys,
  int mouse_x,
  int mouse_y,
  int mouse_clicked
) {
  if (!ui) return DP_ACHIEVEMENTS_ACT_NONE;
  if (mouse_x >= 0 && mouse_y >= 0) {
    ui->hover_x = mouse_x;
    ui->hover_y = mouse_y;
  }
  ach_layout lay;
  compute_layout(ui, &lay);
  clamp_scroll(ui, game, lay.vis_rows);

  int mouse_moved = (mouse_x != ui->prev_mouse_x || mouse_y != ui->prev_mouse_y);
  ui->prev_mouse_x = mouse_x;
  ui->prev_mouse_y = mouse_y;

  if (ui_keys & DP_UI_THEME) return DP_ACHIEVEMENTS_ACT_THEME;
  if (ui_keys & DP_UI_BACK) return DP_ACHIEVEMENTS_ACT_BACK;

  if (mouse_moved || mouse_clicked) {
    if (point_in_box(mouse_x, mouse_y, lay.back_x, lay.corner_y, lay.back_w, lay.corner_h)) {
      ui->focus_back = 1;
      ui->focus_theme = 0;
      if (mouse_clicked) return DP_ACHIEVEMENTS_ACT_BACK;
    } else if (point_in_box(mouse_x, mouse_y, lay.theme_x, lay.top_y, lay.theme_w, lay.theme_h)) {
      ui->focus_theme = 1;
      ui->focus_back = 0;
      if (mouse_clicked) return DP_ACHIEVEMENTS_ACT_THEME;
    } else if (game && game->achievement_count > 0u) {
      for (int row = 0; row < lay.vis_rows; row++) {
        int idx = ui->scroll + row;
        if (idx >= (int)game->achievement_count) break;
        int ry = lay.list_y + row * lay.row_h;
        if (point_in_box(mouse_x, mouse_y, lay.card_x, ry, lay.card_w, lay.row_h)) {
          ui->focus_back = 0;
          ui->focus_theme = 0;
          ui->selected = idx;
          break;
        }
      }
    }
  }

  if (ui_keys & DP_UI_UP) {
    if (ui->focus_back) {
      ui->focus_back = 0;
    } else if (ui->selected > 0) {
      ui->selected--;
    } else {
      ui->focus_theme = 1;
    }
    clamp_scroll(ui, game, lay.vis_rows);
  } else if (ui_keys & DP_UI_DOWN) {
    ui->focus_theme = 0;
    int count = (game && game->achievements) ? (int)game->achievement_count : 0;
    if (count > 0 && ui->selected + 1 < count) {
      ui->selected++;
      ui->focus_back = 0;
    } else {
      ui->focus_back = 1;
    }
    clamp_scroll(ui, game, lay.vis_rows);
  } else if (ui_keys & DP_UI_ACTIVATE) {
    if (ui->focus_back) return DP_ACHIEVEMENTS_ACT_BACK;
    if (ui->focus_theme) return DP_ACHIEVEMENTS_ACT_THEME;
  }
  return DP_ACHIEVEMENTS_ACT_NONE;
}

void dp_achievements_render_toast(
  const char *title,
  dp_theme_mode mode,
  uint32_t *pixels,
  int width,
  int height,
  dp_frame *out_frame
) {
  if (!pixels || width <= 0 || height <= 0) return;
  const dp_theme_palette *pal = dp_theme_palette_for(mode);
  dp_ui_fill_rect(pixels, width, height, 0, 0, width, height, pal->paper);
  dp_ui_draw_notched_box(pixels, width, height, 0, 0, width, height, pal->paper, TROPHY_GOLD_LIGHT, 2);
  draw_trophy_icon(pixels, width, height, 10, (height - 18) / 2, 2, 1, pal->line);
  dp_font_draw_clipped(pixels, width, height, 34, 6, width - 42, DP_FONT_SM,
                       TROPHY_GOLD_LIGHT, "Achievement unlocked");
  dp_font_draw_clipped(pixels, width, height, 34, 22, width - 42, DP_FONT_MD,
                       pal->ink, title ? title : "");
  if (out_frame) {
    out_frame->pixels = pixels;
    out_frame->width = width;
    out_frame->height = height;
    out_frame->stride_pixels = width;
  }
}
