/*
 * Interactive pixel-font Trophies / Achievements screen and toast banner renderer
 * for the Dreamports native launcher. Renders directly to RGBA pixels with zero SDL3.
 *
 * SPDX-License-Identifier: MIT
 */

#include "achievements_ui.h"

#include <stdio.h>
#include <string.h>

#define RGBA_COL(r, g, b) (0xFF000000u | ((uint32_t)(b) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(r))

#define VISIBLE_TROPHIES 7
#define TROPHY_GOLD_LIGHT RGBA_COL(230, 165, 24)
#define TROPHY_GOLD_HIGHLIGHT RGBA_COL(252, 212, 72)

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

/* 10x10 pixel trophy silhouette encoded as 10 rows of 10-bit masks. */
static const uint16_t TROPHY_MASK[10] = {
  0x1FEu, /* .########. */
  0x3FFu, /* ########## */
  0x2FEu, /* #.#######. */
  0x2FCu, /* #.######.. */
  0x0F8u, /* ...#####.. */
  0x070u, /* ....###... */
  0x070u, /* ....###... */
  0x020u, /* .....#.... */
  0x0F8u, /* ...#####.. */
  0x1FCu  /* ..#######. */
};

static void fill_rect_buf(uint32_t *px, int buf_w, int buf_h, int x, int y, int w, int h, uint32_t col) {
  int x0 = x < 0 ? 0 : x;
  int y0 = y < 0 ? 0 : y;
  int x1 = x + w > buf_w ? buf_w : x + w;
  int y1 = y + h > buf_h ? buf_h : y + h;
  for (int yy = y0; yy < y1; yy++) {
    uint32_t *row = px + yy * buf_w;
    for (int xx = x0; xx < x1; xx++) row[xx] = col;
  }
}

static void stroke_rect_buf(uint32_t *px, int buf_w, int buf_h, int x, int y, int w, int h, int thick, uint32_t col) {
  fill_rect_buf(px, buf_w, buf_h, x, y, w, thick, col);
  fill_rect_buf(px, buf_w, buf_h, x, y + h - thick, w, thick, col);
  fill_rect_buf(px, buf_w, buf_h, x, y, thick, h, col);
  fill_rect_buf(px, buf_w, buf_h, x + w - thick, y, thick, h, col);
}

static void draw_text_buf(uint32_t *px, int buf_w, int buf_h, int x, int y, const char *text, int scale, uint32_t col, int max_chars) {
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
        if (bits & (1u << cy)) fill_rect_buf(px, buf_w, buf_h, gx + cx * scale, y + cy * scale, scale, scale, col);
      }
    }
  }
}

static void draw_trophy_icon(uint32_t *px, int buf_w, int buf_h, int x, int y, int scale, int earned, uint32_t locked_col) {
  for (int ry = 0; ry < 10; ry++) {
    uint16_t row = TROPHY_MASK[ry];
    for (int rx = 0; rx < 10; rx++) {
      if ((row & (uint16_t)(1u << (9 - rx))) == 0u) continue;
      uint32_t col = locked_col;
      if (earned) col = (ry <= 3 && rx >= 3 && rx <= 6) ? TROPHY_GOLD_HIGHLIGHT : TROPHY_GOLD_LIGHT;
      fill_rect_buf(px, buf_w, buf_h, x + rx * scale, y + ry * scale, scale, scale, col);
    }
  }
}

static int point_in_box(int x, int y, int bx, int by, int bw, int bh) {
  return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

static void clamp_scroll(dp_achievements_ui *ui, const dp_catalog_game *game) {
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
  if (ui->selected >= ui->scroll + VISIBLE_TROPHIES) {
    ui->scroll = ui->selected - VISIBLE_TROPHIES + 1;
  }
  int max_scroll = count > VISIBLE_TROPHIES ? count - VISIBLE_TROPHIES : 0;
  if (ui->scroll > max_scroll) ui->scroll = max_scroll;
  if (ui->scroll < 0) ui->scroll = 0;
}

void dp_achievements_ui_init(dp_achievements_ui *ui) {
  if (!ui) return;
  memset(ui, 0, sizeof *ui);
  ui->prev_mouse_x = -1;
  ui->prev_mouse_y = -1;
  ui->theme_pref = DP_THEME_SYSTEM;
  ui->theme_mode = DP_THEME_MODE_LIGHT;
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
  clamp_scroll(ui, game);
  const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);
  fill_rect_buf(ui->pixels, DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT, 0, 0,
                DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT, pal->page);

  const char *title = (game && game->title[0]) ? game->title : "Trophies";
  draw_text_buf(ui->pixels, DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT,
                24, 14, title, 2, pal->ink, 34);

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
  draw_text_buf(ui->pixels, DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT,
                24, 38, sub, 1, pal->dim, 26);

  if (status == DP_GAME_STATUS_MASTERED || status == DP_GAME_STATUS_BEATEN) {
    const char *lbl = status == DP_GAME_STATUS_MASTERED ? "Mastered" : "Beaten";
    uint32_t bg = status == DP_GAME_STATUS_MASTERED ? TROPHY_GOLD_HIGHLIGHT : pal->ok;
    uint32_t fg = status == DP_GAME_STATUS_MASTERED ? RGBA_COL(10, 23, 56) : pal->on_act;
    fill_rect_buf(ui->pixels, DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT, 168, 34, 72, 16, bg);
    draw_text_buf(ui->pixels, DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT, 178, 38, lbl, 1, fg, 10);
  }

  char tlbl[32];
  snprintf(tlbl, sizeof tlbl, "Theme: %s", dp_theme_pref_label(ui->theme_pref));
  fill_rect_buf(ui->pixels, DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT, 462, 14, 156, 26, pal->chip);
  stroke_rect_buf(ui->pixels, DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT, 462, 14, 156, 26,
                  ui->focus_theme ? 2 : 1, ui->focus_theme ? pal->focus : pal->line);
  draw_text_buf(ui->pixels, DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT, 474, 23, tlbl, 1, pal->on_chip, 22);

  stroke_rect_buf(ui->pixels, DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT,
                  20, 56, 600, 296, 1, pal->line);

  if (!game || !game->achievements || total == 0u) {
    draw_text_buf(ui->pixels, DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT,
                  36, 92, "This game declares no achievements.", 1, pal->dim, 50);
  } else {
    for (int row = 0; row < VISIBLE_TROPHIES; row++) {
      int idx = ui->scroll + row;
      if (idx >= (int)total) break;
      const dp_catalog_achievement *a = &game->achievements[idx];
      int64_t ts = a->timestamp_ms;
      int is_earned = a->earned;
      if (store) {
        is_earned = dp_achievements_earned_at(store, game->game_id, a->id, &ts);
      }

      int ry = 64 + row * 40;
      int is_sel = (!ui->focus_back && !ui->focus_theme && idx == ui->selected);
      fill_rect_buf(ui->pixels, DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT,
                    28, ry, 584, 34, is_earned ? pal->card : pal->card_dim);
      stroke_rect_buf(ui->pixels, DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT,
                      28, ry, 584, 34, is_sel ? 2 : 1, is_sel ? pal->focus : pal->line);

      draw_trophy_icon(ui->pixels, DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT,
                       38, ry + 7, 2, is_earned, pal->line);

      draw_text_buf(ui->pixels, DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT,
                    68, ry + 6, a->title, 1, is_earned ? pal->ink : pal->dim, 56);
      draw_text_buf(ui->pixels, DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT,
                    68, ry + 20, a->description, 1, pal->dim, 72);

      if (is_earned && ts > 0) {
        char dbuf[24];
        dp_achievements_format_date(ts, dbuf, sizeof dbuf);
        draw_text_buf(ui->pixels, DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT,
                      534, ry + 6, dbuf, 1, pal->ok, 12);
      } else {
        draw_text_buf(ui->pixels, DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT,
                      556, ry + 6, "Locked", 1, pal->dim, 8);
      }
    }
  }

  fill_rect_buf(ui->pixels, DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT, 24, 362, 92, 26, pal->chip);
  stroke_rect_buf(ui->pixels, DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT, 24, 362, 92, 26,
                  ui->focus_back ? 2 : 1, ui->focus_back ? pal->focus : pal->line);
  draw_text_buf(ui->pixels, DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT, 56, 371, "Back", 1, pal->on_chip, 8);

  draw_text_buf(ui->pixels, DP_ACHIEVEMENTS_UI_WIDTH, DP_ACHIEVEMENTS_UI_HEIGHT,
                134, 371, "Up/Down: Scroll   M: Theme   B/Esc: Back", 1, pal->dim, 68);

  if (out_frame) {
    out_frame->pixels = ui->pixels;
    out_frame->width = DP_ACHIEVEMENTS_UI_WIDTH;
    out_frame->height = DP_ACHIEVEMENTS_UI_HEIGHT;
    out_frame->stride_pixels = DP_ACHIEVEMENTS_UI_WIDTH;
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
  clamp_scroll(ui, game);

  int mouse_moved = (mouse_x != ui->prev_mouse_x || mouse_y != ui->prev_mouse_y);
  ui->prev_mouse_x = mouse_x;
  ui->prev_mouse_y = mouse_y;

  if (ui_keys & DP_UI_THEME) return DP_ACHIEVEMENTS_ACT_THEME;
  if (ui_keys & DP_UI_BACK) return DP_ACHIEVEMENTS_ACT_BACK;

  if (mouse_moved || mouse_clicked) {
    if (point_in_box(mouse_x, mouse_y, 24, 362, 92, 26)) {
      ui->focus_back = 1;
      ui->focus_theme = 0;
      if (mouse_clicked) return DP_ACHIEVEMENTS_ACT_BACK;
    } else if (point_in_box(mouse_x, mouse_y, 462, 14, 156, 26)) {
      ui->focus_theme = 1;
      ui->focus_back = 0;
      if (mouse_clicked) return DP_ACHIEVEMENTS_ACT_THEME;
    } else if (game && game->achievement_count > 0u) {
      for (int row = 0; row < VISIBLE_TROPHIES; row++) {
        int idx = ui->scroll + row;
        if (idx >= (int)game->achievement_count) break;
        int ry = 64 + row * 40;
        if (point_in_box(mouse_x, mouse_y, 28, ry, 584, 34)) {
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
    clamp_scroll(ui, game);
  } else if (ui_keys & DP_UI_DOWN) {
    ui->focus_theme = 0;
    int count = (game && game->achievements) ? (int)game->achievement_count : 0;
    if (count > 0 && ui->selected + 1 < count) {
      ui->selected++;
      ui->focus_back = 0;
    } else {
      ui->focus_back = 1;
    }
    clamp_scroll(ui, game);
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
  fill_rect_buf(pixels, width, height, 0, 0, width, height, pal->paper);
  stroke_rect_buf(pixels, width, height, 0, 0, width, height, 2, TROPHY_GOLD_LIGHT);
  draw_trophy_icon(pixels, width, height, 10, 12, 2, 1, pal->line);
  draw_text_buf(pixels, width, height, 38, 10, "Achievement unlocked", 1, TROPHY_GOLD_LIGHT, 26);
  draw_text_buf(pixels, width, height, 38, 24, title ? title : "", 1, pal->ink, 34);
  if (out_frame) {
    out_frame->pixels = pixels;
    out_frame->width = width;
    out_frame->height = height;
    out_frame->stride_pixels = width;
  }
}
