/*
 * Interactive pixel-font split-pane Asset Viewer UI for the Dreamports native
 * launcher. Renders directly to 640x400 RGBA pixels with zero SDL3 headers.
 *
 * SPDX-License-Identifier: MIT
 */

#include "viewer_ui.h"

#include <stdio.h>
#include <string.h>

#define VISIBLE_PARTS 8
#define VISIBLE_FACTS 8
#define VISIBLE_SOUNDS 6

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

static void fill_rect(uint32_t *px, int x, int y, int w, int h, uint32_t col) {
  int x0 = x < 0 ? 0 : x;
  int y0 = y < 0 ? 0 : y;
  int x1 = x + w > DP_VIEWER_UI_WIDTH ? DP_VIEWER_UI_WIDTH : x + w;
  int y1 = y + h > DP_VIEWER_UI_HEIGHT ? DP_VIEWER_UI_HEIGHT : y + h;
  for (int yy = y0; yy < y1; yy++) {
    uint32_t *row = px + yy * DP_VIEWER_UI_WIDTH;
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

static int point_in_box(int x, int y, int bx, int by, int bw, int bh) {
  return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

static void clamp_state(dp_viewer_ui *ui, const dp_viewer_doc *doc) {
  if (!ui) return;
  if (ui->zoom != 1 && ui->zoom != 2 && ui->zoom != 4) ui->zoom = 2;
  if (!doc || !doc->has_copy || doc->part_count == 0u) {
    ui->part_idx = 0;
    ui->part_scroll = 0;
    ui->fact_scroll = 0;
    ui->sound_idx = 0;
    ui->sound_scroll = 0;
    return;
  }
  int pcnt = (int)doc->part_count;
  if (ui->part_idx < 0) ui->part_idx = 0;
  if (ui->part_idx >= pcnt) ui->part_idx = pcnt - 1;
  if (ui->part_idx < ui->part_scroll) ui->part_scroll = ui->part_idx;
  if (ui->part_idx >= ui->part_scroll + VISIBLE_PARTS) ui->part_scroll = ui->part_idx - VISIBLE_PARTS + 1;
  if (ui->part_scroll < 0) ui->part_scroll = 0;

  int max_facts = (int)doc->fact_count - VISIBLE_FACTS;
  if (max_facts < 0) max_facts = 0;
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
    if (ui->sound_idx >= ui->sound_scroll + VISIBLE_SOUNDS) ui->sound_scroll = ui->sound_idx - VISIBLE_SOUNDS + 1;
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
  ui->theme_pref = DP_THEME_SYSTEM;
  ui->theme_mode = DP_THEME_MODE_LIGHT;
  clamp_state(ui, doc);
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
  const dp_viewer_picture *pic,
  const dp_theme_palette *pal
) {
  const int vx = 186, vy = 90, vw = 424, vh = 256;
  fill_rect(ui->pixels, vx, vy, vw, vh, pal->card_dim);
  stroke_rect(ui->pixels, vx, vy, vw, vh, 1, pal->line);
  if (!pic || !pic->pixels || pic->width <= 0 || pic->height <= 0) {
    draw_text_clipped(ui->pixels, vx + 16, vy + 20, "No picture decoded.", 1, pal->dim, 40);
    return;
  }

  int zoom = ui->zoom;
  int scaled_w = pic->width * zoom;
  int scaled_h = pic->height * zoom;
  int max_sx = scaled_w > (vw - 4) ? scaled_w - (vw - 4) : 0;
  int max_sy = scaled_h > (vh - 4) ? scaled_h - (vh - 4) : 0;
  if (ui->pic_scroll_x < 0) ui->pic_scroll_x = 0;
  if (ui->pic_scroll_x > max_sx) ui->pic_scroll_x = max_sx;
  if (ui->pic_scroll_y < 0) ui->pic_scroll_y = 0;
  if (ui->pic_scroll_y > max_sy) ui->pic_scroll_y = max_sy;

  int dst_x0 = (scaled_w < (vw - 4)) ? (vx + (vw - scaled_w) / 2) : (vx + 2);
  int dst_y0 = (scaled_h < (vh - 4)) ? (vy + (vh - scaled_h) / 2) : (vy + 2);
  int draw_w = scaled_w < (vw - 4) ? scaled_w : (vw - 4);
  int draw_h = scaled_h < (vh - 4) ? scaled_h : (vh - 4);

  for (int dy = 0; dy < draw_h; dy++) {
    int sy = (ui->pic_scroll_y + dy) / zoom;
    if (sy >= pic->height) break;
    uint32_t *out_row = ui->pixels + (dst_y0 + dy) * DP_VIEWER_UI_WIDTH + dst_x0;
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
  clamp_state(ui, doc);
  const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);
  fill_rect(ui->pixels, 0, 0, DP_VIEWER_UI_WIDTH, DP_VIEWER_UI_HEIGHT, pal->page);

  /* Header bar: Back arrow chip, Asset viewer title, Theme chip */
  fill_rect(ui->pixels, 20, 14, 34, 26, pal->chip);
  stroke_rect(ui->pixels, 20, 14, 34, 26, 1, pal->line);
  draw_text_clipped(ui->pixels, 30, 23, "<-", 1, pal->on_chip, 4);

  draw_text_clipped(ui->pixels, 64, 14, "Asset viewer", 2, pal->ink, 20);
  const char *subtitle = (doc && doc->game_title[0]) ? doc->game_title : "Decoded from your copy";
  draw_text_clipped(ui->pixels, 64, 34, subtitle, 1, pal->dim, 62);

  char tlbl[32];
  snprintf(tlbl, sizeof tlbl, "Theme: %s", dp_theme_pref_label(ui->theme_pref));
  fill_rect(ui->pixels, 462, 14, 158, 26, pal->chip);
  stroke_rect(ui->pixels, 462, 14, 158, 26, 1, pal->line);
  draw_text_clipped(ui->pixels, 474, 23, tlbl, 1, pal->on_chip, 22);

  if (!doc || !doc->has_copy) {
    fill_rect(ui->pixels, 20, 56, 600, 296, pal->card);
    stroke_rect(ui->pixels, 20, 56, 600, 296, 1, pal->line);
    char hdr[320];
    snprintf(hdr, sizeof hdr, "Choose your %s file", (doc && doc->copy_label[0]) ? doc->copy_label : "game copy");
    draw_text_clipped(ui->pixels, 44, 108, hdr, 1, pal->ink, 88);
    draw_text_clipped(ui->pixels, 44, 130,
                      "Pick a copy below or drop it onto this window. Nothing is extracted to disk.",
                      1, pal->dim, 88);
    fill_rect(ui->pixels, 44, 174, 180, 30, pal->act);
    stroke_rect(ui->pixels, 44, 174, 180, 30, 2, pal->focus);
    draw_text_clipped(ui->pixels, 90, 185, "Choose copy", 1, pal->on_act, 18);
  } else {
    /* Left parts rail */
    fill_rect(ui->pixels, 20, 52, 146, 302, pal->card_dim);
    stroke_rect(ui->pixels, 20, 52, 146, 302, 1, pal->line);
    for (int row = 0; row < VISIBLE_PARTS; row++) {
      int idx = ui->part_scroll + row;
      if (idx >= (int)doc->part_count) break;
      int ry = 60 + row * 36;
      int active = (idx == ui->part_idx);
      fill_rect(ui->pixels, 26, ry, 134, 30, active ? pal->act : pal->card);
      stroke_rect(ui->pixels, 26, ry, 134, 30, active ? 2 : 1, active ? pal->focus : pal->line);
      draw_text_clipped(ui->pixels, 34, ry + 11, doc->parts[idx].title, 1, active ? pal->on_act : pal->ink, 19);
    }

    /* Right detail panel */
    fill_rect(ui->pixels, 176, 52, 444, 302, pal->card);
    stroke_rect(ui->pixels, 176, 52, 444, 302, 1, pal->line);

    const dp_viewer_part *cur = (ui->part_idx >= 0 && (uint32_t)ui->part_idx < doc->part_count)
      ? &doc->parts[ui->part_idx] : NULL;
    if (cur && cur->kind == DP_VIEWER_PART_FACTS) {
      draw_text_clipped(ui->pixels, 188, 62, "Decoded in memory from your copy", 1, pal->dim, 64);
      for (int r = 0; r < VISIBLE_FACTS; r++) {
        uint32_t fi = (uint32_t)(ui->fact_scroll + r);
        if (fi >= doc->fact_count) break;
        int fy = 86 + r * 32;
        fill_rect(ui->pixels, 186, fy, 424, 28, pal->card_dim);
        stroke_rect(ui->pixels, 186, fy, 424, 28, 1, pal->line);
        draw_text_clipped(ui->pixels, 194, fy + 10, doc->facts[fi].label, 1, pal->dim, 18);
        draw_text_clipped(ui->pixels, 312, fy + 10, doc->facts[fi].value, 1, pal->ink, 48);
      }
    } else if (cur && cur->kind == DP_VIEWER_PART_PICTURE && cur->pic_index < doc->picture_count) {
      const dp_viewer_picture *pic = &doc->pictures[cur->pic_index];
      char pinfo[80];
      snprintf(pinfo, sizeof pinfo, "%s (%dx%d)", pic->title, pic->width, pic->height);
      draw_text_clipped(ui->pixels, 186, 67, pinfo, 1, pal->ink, 28);

      char zlbl[16];
      snprintf(zlbl, sizeof zlbl, "%dx", ui->zoom);
      fill_rect(ui->pixels, 366, 60, 42, 22, pal->chip);
      stroke_rect(ui->pixels, 366, 60, 42, 22, 1, pal->line);
      draw_text_clipped(ui->pixels, 381, 67, zlbl, 1, pal->on_chip, 4);

      if (pic->is_builtin_sheet) {
        char plbl[32];
        snprintf(plbl, sizeof plbl, "Pal:%s", dp_viewer_palette_name(ui->palette_idx));
        fill_rect(ui->pixels, 414, 60, 114, 22, pal->chip);
        stroke_rect(ui->pixels, 414, 60, 114, 22, 1, pal->line);
        draw_text_clipped(ui->pixels, 420, 67, plbl, 1, pal->on_chip, 17);

        fill_rect(ui->pixels, 534, 60, 22, 22, pal->chip);
        stroke_rect(ui->pixels, 534, 60, 22, 22, 1, pal->line);
        draw_text_clipped(ui->pixels, 542, 67, "<", 1, pal->on_chip, 2);

        char pg[16];
        snprintf(pg, sizeof pg, "%u/%u", (unsigned)(ui->offset_page + 1u), (unsigned)(doc->max_pages ? doc->max_pages : 1u));
        draw_text_clipped(ui->pixels, 560, 67, pg, 1, pal->dim, 5);

        fill_rect(ui->pixels, 588, 60, 22, 22, pal->chip);
        stroke_rect(ui->pixels, 588, 60, 22, 22, 1, pal->line);
        draw_text_clipped(ui->pixels, 596, 67, ">", 1, pal->on_chip, 2);
      }

      render_picture_canvas(ui, pic, pal);
    } else if (cur && cur->kind == DP_VIEWER_PART_SOUNDS) {
      draw_text_clipped(ui->pixels, 188, 62, "Playable sounds decoded in memory", 1, pal->dim, 64);
      if (doc->sound_count == 0u) {
        draw_text_clipped(ui->pixels, 188, 96,
                          "No sound banks or audio tracks found in this copy window.",
                          1, pal->dim, 64);
      } else {
        for (int r = 0; r < VISIBLE_SOUNDS; r++) {
          int si = ui->sound_scroll + r;
          if (si >= (int)doc->sound_count) break;
          const dp_viewer_sound *snd = &doc->sounds[si];
          int sy = 86 + r * 43;
          int foc = (si == ui->sound_idx);
          int playing = (si == ui->playing_sound);
          fill_rect(ui->pixels, 186, sy, 424, 38, pal->card_dim);
          stroke_rect(ui->pixels, 186, sy, 424, 38, foc ? 2 : 1, foc ? pal->focus : pal->line);

          draw_text_clipped(ui->pixels, 194, sy + 7, snd->title, 1, pal->ink, 40);
          double secs = snd->sample_rate > 0u ? (double)snd->sample_count / (double)snd->sample_rate : 0.0;
          char meta[48];
          snprintf(meta, sizeof meta, "%.2fs  |  %u Hz", secs, (unsigned)snd->sample_rate);
          draw_text_clipped(ui->pixels, 194, sy + 21, meta, 1, pal->dim, 30);

          /* Mini pixel waveform bar graph */
          int wx = 446, wy = sy + 9, ww = 76, wh = 20;
          fill_rect(ui->pixels, wx, wy, ww, wh, pal->page);
          stroke_rect(ui->pixels, wx, wy, ww, wh, 1, pal->line);
          if (snd->left && snd->sample_count > 0u) {
            for (int bx = 0; bx < ww - 4; bx += 2) {
              uint32_t sidx = (uint32_t)(((uint64_t)bx * snd->sample_count) / (uint64_t)(ww - 4));
              if (sidx >= snd->sample_count) sidx = snd->sample_count - 1u;
              float amp = snd->left[sidx];
              if (amp < 0.0f) amp = -amp;
              int bh = (int)(amp * 16.0f);
              if (bh < 2) bh = 2;
              if (bh > 16) bh = 16;
              fill_rect(ui->pixels, wx + 2 + bx, wy + (wh - bh) / 2, 1, bh, playing ? pal->act : pal->ok);
            }
          }

          fill_rect(ui->pixels, 534, sy + 7, 68, 24, playing ? pal->act : pal->chip);
          stroke_rect(ui->pixels, 534, sy + 7, 68, 24, 1, foc ? pal->focus : pal->line);
          draw_text_clipped(ui->pixels, 554, sy + 15, playing ? "Stop" : "Play", 1,
                            playing ? pal->on_act : pal->on_chip, 6);
        }
      }
    }
  }

  if (ui->note[0]) {
    draw_text_clipped(ui->pixels, 20, 360, ui->note, 1, ui->note_is_error ? pal->err : pal->ok, 98);
  }
  draw_text_clipped(
    ui->pixels,
    20,
    378,
    "Q/E: Part  Arrows: Scroll  Z: Zoom  P: Palette  [/]: Page  Enter: Play  M: Theme  Esc: Back",
    1,
    pal->dim,
    98
  );

  if (out_frame) {
    out_frame->pixels = ui->pixels;
    out_frame->width = DP_VIEWER_UI_WIDTH;
    out_frame->height = DP_VIEWER_UI_HEIGHT;
    out_frame->stride_pixels = DP_VIEWER_UI_WIDTH;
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
  clamp_state(ui, doc);
  int mouse_moved = (mouse_x != ui->prev_mouse_x || mouse_y != ui->prev_mouse_y);
  ui->prev_mouse_x = mouse_x;
  ui->prev_mouse_y = mouse_y;

  if (ui_keys & DP_UI_BACK) return DP_VIEWER_ACT_BACK;
  if (ui_keys & DP_UI_THEME) return DP_VIEWER_ACT_THEME;

  if (mouse_clicked && point_in_box(mouse_x, mouse_y, 20, 14, 34, 26)) return DP_VIEWER_ACT_BACK;
  if (mouse_clicked && point_in_box(mouse_x, mouse_y, 462, 14, 158, 26)) return DP_VIEWER_ACT_THEME;

  if (!doc || !doc->has_copy) {
    if (mouse_clicked && point_in_box(mouse_x, mouse_y, 44, 174, 180, 30)) return DP_VIEWER_ACT_PICK_FILE;
    if (ui_keys & DP_UI_ACTIVATE) return DP_VIEWER_ACT_PICK_FILE;
    return DP_VIEWER_ACT_NONE;
  }

  /* Left rail clicks */
  if (mouse_moved || mouse_clicked) {
    for (int row = 0; row < VISIBLE_PARTS; row++) {
      int idx = ui->part_scroll + row;
      if (idx >= (int)doc->part_count) break;
      int ry = 60 + row * 36;
      if (point_in_box(mouse_x, mouse_y, 26, ry, 134, 30) && mouse_clicked) {
        ui->part_idx = idx;
        ui->pic_scroll_x = 0;
        ui->pic_scroll_y = 0;
        clamp_state(ui, doc);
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
      clamp_state(ui, doc);
    }
    return DP_VIEWER_ACT_NONE;
  }

  const dp_viewer_part *cur = (ui->part_idx >= 0 && (uint32_t)ui->part_idx < doc->part_count)
    ? &doc->parts[ui->part_idx] : NULL;

  if (cur && cur->kind == DP_VIEWER_PART_FACTS) {
    if ((ui_keys & DP_UI_UP) || mouse_wheel_y > 0) ui->fact_scroll--;
    if ((ui_keys & DP_UI_DOWN) || mouse_wheel_y < 0) ui->fact_scroll++;
    clamp_state(ui, doc);
    return DP_VIEWER_ACT_NONE;
  }

  if (cur && cur->kind == DP_VIEWER_PART_PICTURE && cur->pic_index < doc->picture_count) {
    const dp_viewer_picture *pic = &doc->pictures[cur->pic_index];
    if (mouse_clicked && point_in_box(mouse_x, mouse_y, 366, 60, 42, 22)) ui_keys |= DP_UI_ZOOM;
    if (pic->is_builtin_sheet) {
      if (mouse_clicked && point_in_box(mouse_x, mouse_y, 414, 60, 114, 22)) ui_keys |= DP_UI_PLAY;
      if (mouse_clicked && point_in_box(mouse_x, mouse_y, 534, 60, 22, 22)) ui_keys |= DP_UI_PAGE_PREV;
      if (mouse_clicked && point_in_box(mouse_x, mouse_y, 588, 60, 22, 22)) ui_keys |= DP_UI_PAGE_NEXT;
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
      for (int r = 0; r < VISIBLE_SOUNDS; r++) {
        int si = ui->sound_scroll + r;
        if (si >= (int)doc->sound_count) break;
        int sy = 86 + r * 43;
        if (point_in_box(mouse_x, mouse_y, 186, sy, 424, 38)) {
          ui->sound_idx = si;
          if (mouse_clicked && point_in_box(mouse_x, mouse_y, 534, sy + 7, 68, 24)) {
            return DP_VIEWER_ACT_TOGGLE_PLAY;
          }
          break;
        }
      }
    }
    if ((ui_keys & DP_UI_UP) || mouse_wheel_y > 0) ui->sound_idx--;
    if ((ui_keys & DP_UI_DOWN) || mouse_wheel_y < 0) ui->sound_idx++;
    clamp_state(ui, doc);
    if (ui_keys & (DP_UI_ACTIVATE | DP_UI_PLAY)) return DP_VIEWER_ACT_TOGGLE_PLAY;
    if (ui_keys & DP_UI_SECONDARY) return DP_VIEWER_ACT_STOP_AUDIO;
  }

  return DP_VIEWER_ACT_NONE;
}
