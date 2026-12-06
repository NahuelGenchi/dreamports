/*
 * Interactive pixel-font Game Catalog screen for the Dreamports native launcher
 * (horizontal card row, glow halo, corner cursor, real capture stills/clips,
 * console filters, live search, nameplate, and Game Inspect Card).
 * Renders directly to 640x400 RGBA pixels with zero SDL3 dependencies.
 *
 * SPDX-License-Identifier: MIT
 */

#include "catalog_ui.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ROW_CARD_W 196
#define ROW_CARD_H 130
#define ROW_CARD_GAP 26
#define ROW_CARD_STEP (ROW_CARD_W + ROW_CARD_GAP)
#define VISIBLE_EXTRAS 3
#define MAX_FILTER_CONSOLES 16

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

static uint32_t blend_rgba(uint32_t bg, uint32_t fg, uint8_t a) {
  if (a == 0u) return bg;
  if (a == 255u) return fg;
  uint32_t inv = 255u - (uint32_t)a;
  uint32_t r = (((fg & 0xFFu) * a) + ((bg & 0xFFu) * inv)) / 255u;
  uint32_t g = ((((fg >> 8) & 0xFFu) * a) + (((bg >> 8) & 0xFFu) * inv)) / 255u;
  uint32_t b = ((((fg >> 16) & 0xFFu) * a) + (((bg >> 16) & 0xFFu) * inv)) / 255u;
  return 0xFF000000u | (b << 16) | (g << 8) | r;
}

static void fill_rect(uint32_t *px, int x, int y, int w, int h, uint32_t col) {
  int x0 = x < 0 ? 0 : x;
  int y0 = y < 0 ? 0 : y;
  int x1 = x + w > DP_CATALOG_WIDTH ? DP_CATALOG_WIDTH : x + w;
  int y1 = y + h > DP_CATALOG_HEIGHT ? DP_CATALOG_HEIGHT : y + h;
  for (int yy = y0; yy < y1; yy++) {
    uint32_t *row = px + yy * DP_CATALOG_WIDTH;
    for (int xx = x0; xx < x1; xx++) row[xx] = col;
  }
}

static void stroke_rect(uint32_t *px, int x, int y, int w, int h, int thick, uint32_t col) {
  fill_rect(px, x, y, w, thick, col);
  fill_rect(px, x, y + h - thick, w, thick, col);
  fill_rect(px, x, y, thick, h, col);
  fill_rect(px, x + w - thick, y, thick, h, col);
}

static void draw_glow_halo(
  dp_catalog_ui *ui,
  uint32_t *px,
  int cx,
  int cy,
  int rx,
  int ry,
  uint32_t glow_col,
  int max_alpha
) {
  if (rx <= 0 || ry <= 0 || max_alpha <= 0) return;
  int gw = rx * 2 + 1;
  int gh = ry * 2 + 1;
  int x0 = cx - rx; if (x0 < 0) x0 = 0;
  int y0 = cy - ry; if (y0 < 0) y0 = 0;
  int x1 = cx + rx; if (x1 >= DP_CATALOG_WIDTH) x1 = DP_CATALOG_WIDTH - 1;
  int y1 = cy + ry; if (y1 >= DP_CATALOG_HEIGHT) y1 = DP_CATALOG_HEIGHT - 1;

  if (ui && gw <= DP_CATALOG_GLOW_MAX_W && gh <= DP_CATALOG_GLOW_MAX_H) {
    dp_catalog_glow_slot *slot = NULL;
    for (int i = 0; i < DP_CATALOG_GLOW_SLOTS; i++) {
      if (ui->glow_cache[i].rx == rx &&
          ui->glow_cache[i].ry == ry &&
          ui->glow_cache[i].max_alpha == max_alpha) {
        slot = &ui->glow_cache[i];
        break;
      }
    }
    if (!slot) {
      static int next_slot = 0;
      slot = &ui->glow_cache[next_slot % DP_CATALOG_GLOW_SLOTS];
      next_slot = (next_slot + 1) % DP_CATALOG_GLOW_SLOTS;
      slot->rx = rx;
      slot->ry = ry;
      slot->max_alpha = max_alpha;
      for (int oy = -ry; oy <= ry; oy++) {
        float dy = (float)oy / (float)ry;
        uint8_t *arow = slot->alpha + (size_t)(oy + ry) * (size_t)gw;
        for (int ox = -rx; ox <= rx; ox++) {
          float dx = (float)ox / (float)rx;
          float d2 = dx * dx + dy * dy;
          if (d2 >= 1.0f) {
            arow[ox + rx] = 0u;
          } else {
            float w = 1.0f - d2;
            int a = (int)(w * w * (float)max_alpha);
            arow[ox + rx] = a > 0 ? (uint8_t)a : 0u;
          }
        }
      }
    }
    for (int y = y0; y <= y1; y++) {
      const uint8_t *arow = slot->alpha + (size_t)(y - (cy - ry)) * (size_t)gw;
      uint32_t *row = px + (size_t)y * DP_CATALOG_WIDTH;
      for (int x = x0; x <= x1; x++) {
        uint8_t a = arow[x - (cx - rx)];
        if (a > 0u) row[x] = blend_rgba(row[x], glow_col, a);
      }
    }
    return;
  }

  for (int y = y0; y <= y1; y++) {
    float dy = (float)(y - cy) / (float)ry;
    uint32_t *row = px + (size_t)y * DP_CATALOG_WIDTH;
    for (int x = x0; x <= x1; x++) {
      float dx = (float)(x - cx) / (float)rx;
      float d2 = dx * dx + dy * dy;
      if (d2 >= 1.0f) continue;
      float w = 1.0f - d2;
      int a = (int)(w * w * (float)max_alpha);
      if (a > 0) row[x] = blend_rgba(row[x], glow_col, (uint8_t)a);
    }
  }
}

static void blit_cached_preview(
  dp_catalog_ui *ui,
  uint32_t *dst,
  int dx,
  int dy,
  int dw,
  int dh,
  const dp_media_frame *src,
  int corner_radius
) {
  if (!dst || !src || !src->pixels || src->width <= 0 || src->height <= 0 || dw <= 0 || dh <= 0) return;
  if (!ui || dw > DP_CATALOG_THUMB_MAX_W || dh > DP_CATALOG_THUMB_MAX_H) {
    dp_media_blit_scaled(dst, DP_CATALOG_WIDTH, DP_CATALOG_HEIGHT, dx, dy, dw, dh, src, corner_radius);
    return;
  }

  ui->cache_tick++;
  dp_catalog_thumb_slot *slot = NULL;
  dp_catalog_thumb_slot *lru = &ui->thumb_cache[0];
  for (int i = 0; i < DP_CATALOG_THUMB_SLOTS; i++) {
    dp_catalog_thumb_slot *cand = &ui->thumb_cache[i];
    if (cand->src_pixels == src->pixels &&
        cand->src_w == src->width &&
        cand->src_h == src->height &&
        cand->dst_w == dw &&
        cand->dst_h == dh &&
        cand->corner_radius == corner_radius) {
      slot = cand;
      break;
    }
    if (cand->last_used < lru->last_used) lru = cand;
  }

  if (!slot) {
    slot = lru;
    slot->src_pixels = src->pixels;
    slot->src_w = src->width;
    slot->src_h = src->height;
    slot->dst_w = dw;
    slot->dst_h = dh;
    slot->corner_radius = corner_radius;
    for (int ry = 0; ry < dh; ry++) {
      int sy = (ry * src->height) / dh;
      if (sy >= src->height) sy = src->height - 1;
      const uint32_t *srow = src->pixels + (size_t)sy * (size_t)src->width;
      uint32_t *trow = slot->pixels + (size_t)ry * (size_t)dw;
      int cy = (corner_radius > 0)
        ? (ry < corner_radius ? (corner_radius - 1 - ry)
           : (ry >= dh - corner_radius ? (ry - (dh - corner_radius)) : -1))
        : -1;
      for (int rx = 0; rx < dw; rx++) {
        if (corner_radius > 0 && cy >= 0) {
          int cx = rx < corner_radius ? (corner_radius - 1 - rx)
            : (rx >= dw - corner_radius ? (rx - (dw - corner_radius)) : -1);
          if (cx >= 0 && cx * cx + cy * cy > corner_radius * corner_radius) {
            trow[rx] = 0u;
            continue;
          }
        }
        int sx = (rx * src->width) / dw;
        if (sx >= src->width) sx = src->width - 1;
        trow[rx] = srow[sx];
      }
    }
  }
  slot->last_used = ui->cache_tick;

  int x0 = dx < 0 ? 0 : dx;
  int y0 = dy < 0 ? 0 : dy;
  int x1 = dx + dw > DP_CATALOG_WIDTH ? DP_CATALOG_WIDTH : dx + dw;
  int y1 = dy + dh > DP_CATALOG_HEIGHT ? DP_CATALOG_HEIGHT : dy + dh;
  for (int y = y0; y < y1; y++) {
    const uint32_t *srow = slot->pixels + (size_t)(y - dy) * (size_t)dw;
    uint32_t *drow = dst + (size_t)y * DP_CATALOG_WIDTH;
    for (int x = x0; x < x1; x++) {
      uint32_t sp = srow[x - dx];
      uint32_t a = sp >> 24;
      if (a == 0u) continue;
      if (a == 255u) drow[x] = sp;
      else drow[x] = blend_rgba(drow[x], sp, (uint8_t)a);
    }
  }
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

static void draw_wrapped_two_lines(uint32_t *px, int x, int y, const char *text, uint32_t col, int max_cols) {
  if (!text || !text[0]) return;
  size_t len = strlen(text);
  if ((int)len <= max_cols) {
    draw_text_clipped(px, x, y, text, 1, col, max_cols);
    return;
  }
  int split = max_cols;
  while (split > 8 && text[split] != ' ') split--;
  if (split <= 8) split = max_cols;
  char line1[128];
  size_t c1 = (size_t)split < sizeof line1 - 1u ? (size_t)split : sizeof line1 - 1u;
  memcpy(line1, text, c1);
  line1[c1] = '\0';
  draw_text_clipped(px, x, y, line1, 1, col, max_cols);
  const char *rest = text + split;
  while (*rest == ' ') rest++;
  draw_text_clipped(px, x, y + 12, rest, 1, col, max_cols);
}

static int point_in_box(int x, int y, int bx, int by, int bw, int bh) {
  return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

static int ci_eq_s(const char *a, const char *b) {
  const unsigned char *pa = (const unsigned char *)(a ? a : "");
  const unsigned char *pb = (const unsigned char *)(b ? b : "");
  while (*pa && *pb) {
    if (tolower(*pa) != tolower(*pb)) return 0;
    pa++;
    pb++;
  }
  return *pa == '\0' && *pb == '\0';
}

static int ci_contains(const char *haystack, const char *needle) {
  if (!needle || !needle[0]) return 1;
  if (!haystack || !haystack[0]) return 0;
  size_t nlen = strlen(needle);
  size_t hlen = strlen(haystack);
  if (nlen > hlen) return 0;
  for (size_t i = 0u; i + nlen <= hlen; i++) {
    int ok = 1;
    for (size_t j = 0u; j < nlen; j++) {
      if (tolower((unsigned char)haystack[i + j]) != tolower((unsigned char)needle[j])) {
        ok = 0;
        break;
      }
    }
    if (ok) return 1;
  }
  return 0;
}

static int game_matches_search(const dp_catalog_game *g, const char *query) {
  if (!query || !query[0]) return 1;
  return ci_contains(g->title, query) ||
         ci_contains(g->platform, query) ||
         ci_contains(g->developer, query) ||
         ci_contains(g->year, query) ||
         ci_contains(g->game_id, query) ||
         ci_contains(g->console_id, query);
}

static int build_console_filters(
  const dp_catalog *cat,
  int early_on,
  char out[MAX_FILTER_CONSOLES][24]
) {
  int count = 0;
  snprintf(out[count++], 24, "All");
  if (!cat) return count;
  for (uint32_t i = 0u; i < cat->count && count < MAX_FILTER_CONSOLES; i++) {
    const dp_catalog_game *g = &cat->games[i];
    if (g->is_early && !early_on) continue;
    const char *cid = g->console_id[0] ? g->console_id : g->platform;
    if (!cid || !cid[0]) continue;
    int seen = 0;
    for (int j = 1; j < count; j++) {
      if (ci_eq_s(out[j], cid)) {
        seen = 1;
        break;
      }
    }
    if (!seen) {
      snprintf(out[count++], 24, "%.23s", cid);
    }
  }
  return count;
}

static int collect_visible_games(
  const dp_catalog_ui *ui,
  const dp_catalog *cat,
  int *out_indices,
  int max_indices
) {
  if (!cat || cat->count == 0u || !out_indices || max_indices <= 0) return 0;
  int n = 0;
  for (uint32_t i = 0u; i < cat->count && n < max_indices; i++) {
    const dp_catalog_game *g = &cat->games[i];
    if (g->is_early && !ui->early_dreamports) continue;
    if (!ui->search_query[0] && ui->filter_console[0] &&
        !ci_eq_s(ui->filter_console, "All")) {
      const char *cid = g->console_id[0] ? g->console_id : g->platform;
      if (!ci_eq_s(cid, ui->filter_console)) continue;
    }
    if (!game_matches_search(g, ui->search_query)) continue;
    out_indices[n++] = (int)i;
  }
  return n;
}

static int find_visible_pos(const int *vis, int vis_count, int real_idx) {
  for (int i = 0; i < vis_count; i++) {
    if (vis[i] == real_idx) return i;
  }
  return vis_count > 0 ? 0 : -1;
}

static void upper_ascii(const char *src, char *dst, size_t dst_sz) {
  size_t i = 0u;
  if (!src || !dst || dst_sz == 0u) return;
  for (; src[i] && i + 1u < dst_sz; i++) dst[i] = (char)toupper((unsigned char)src[i]);
  dst[i] = '\0';
}

static void clamp_state(dp_catalog_ui *ui, const dp_catalog *cat) {
  int vis[256];
  int vis_count = collect_visible_games(ui, cat, vis, 256);
  if (vis_count <= 0) {
    ui->selected = 0;
    ui->list_scroll = 0;
    ui->detail_item = 0;
    ui->extra_scroll = 0;
    ui->pane = DP_CATALOG_VIEW_ROW;
    return;
  }
  int pos = find_visible_pos(vis, vis_count, ui->selected);
  if (pos < 0) pos = 0;
  ui->selected = vis[pos];

  const dp_catalog_game *g = &cat->games[ui->selected];
  int max_detail = 6 + (int)g->extra_count - 1;
  if (ui->detail_item < 0) ui->detail_item = 0;
  if (ui->detail_item > max_detail) ui->detail_item = max_detail;
  int max_ex_scroll = (int)g->extra_count - VISIBLE_EXTRAS;
  if (max_ex_scroll < 0) max_ex_scroll = 0;
  if (ui->detail_item >= 6) {
    int ex = ui->detail_item - 6;
    if (ex < ui->extra_scroll) ui->extra_scroll = ex;
    if (ex >= ui->extra_scroll + VISIBLE_EXTRAS) ui->extra_scroll = ex - VISIBLE_EXTRAS + 1;
  }
  if (ui->extra_scroll < 0) ui->extra_scroll = 0;
  if (ui->extra_scroll > max_ex_scroll) ui->extra_scroll = max_ex_scroll;
}

void dp_catalog_ui_init(dp_catalog_ui *ui, const dp_catalog *cat) {
  if (!ui) return;
  memset(ui, 0, sizeof *ui);
  ui->prev_mouse_x = -1;
  ui->prev_mouse_y = -1;
  ui->last_sound = -1;
  ui->theme_pref = DP_THEME_SYSTEM;
  ui->theme_mode = DP_THEME_MODE_LIGHT;
  ui->motion = DP_MOTION_FULL;
  ui->logo_pose = DP_LOGO_POSE_LEAP;
  ui->logo_colour = DP_LOGO_COLOUR_DEEP;
  ui->card_rect_x = (DP_CATALOG_WIDTH - ROW_CARD_W) / 2;
  ui->card_rect_y = 84;
  ui->card_rect_w = ROW_CARD_W;
  ui->card_rect_h = ROW_CARD_H;
  clamp_state(ui, cat);
}

void dp_catalog_ui_set_theme(dp_catalog_ui *ui, dp_theme_pref pref, dp_theme_mode mode) {
  if (!ui) return;
  ui->theme_pref = pref;
  ui->theme_mode = mode;
}

void dp_catalog_ui_set_look(
  dp_catalog_ui *ui,
  dp_motion_pref motion,
  int early_dreamports,
  dp_logo_pose pose,
  dp_logo_colour colour
) {
  if (!ui) return;
  ui->motion = motion;
  ui->early_dreamports = early_dreamports ? 1 : 0;
  ui->logo_pose = pose;
  ui->logo_colour = colour;
  if (ui->motion == DP_MOTION_CALM) {
    ui->cam_x = (float)ui->list_scroll * (float)ROW_CARD_STEP;
  }
}

void dp_catalog_ui_tick(dp_catalog_ui *ui, const dp_catalog *cat, uint32_t dt_ms) {
  if (!ui) return;
  ui->anim_ms += (uint64_t)dt_ms;
  if (ui->drag_active && ui->drag_moved) return;
  int vis[256];
  int vis_count = collect_visible_games(ui, cat, vis, 256);
  int vpos = find_visible_pos(vis, vis_count, ui->selected);
  if (vpos < 0) vpos = 0;
  float target = (float)vpos * (float)ROW_CARD_STEP;
  if (ui->motion == DP_MOTION_CALM) {
    ui->cam_x = target;
  } else {
    float diff = target - ui->cam_x;
    if (diff > -0.5f && diff < 0.5f) {
      ui->cam_x = target;
    } else {
      float k = (float)(dt_ms > 0u ? dt_ms : 16u) * (0.35f / 16.0f);
      if (k < 0.05f) k = 0.05f;
      if (k > 0.85f) k = 0.85f;
      ui->cam_x += diff * k;
    }
  }
}

void dp_catalog_ui_set_note(dp_catalog_ui *ui, const char *note, int is_error) {
  if (!ui) return;
  snprintf(ui->note, sizeof ui->note, "%s", note ? note : "");
  ui->note_is_error = is_error ? 1 : 0;
}

void dp_catalog_ui_handle_text(
  dp_catalog_ui *ui,
  const dp_catalog *cat,
  const char *text_utf8,
  int backspace
) {
  if (!ui || !ui->search_active) return;
  if (backspace) {
    size_t len = strlen(ui->search_query);
    if (len > 0u) ui->search_query[len - 1u] = '\0';
  }
  if (text_utf8 && text_utf8[0]) {
    size_t len = strlen(ui->search_query);
    for (const unsigned char *p = (const unsigned char *)text_utf8; *p && len + 1u < sizeof ui->search_query; p++) {
      if (*p == '/' && len == 0u) continue;
      if (*p >= 32u && *p <= 126u) ui->search_query[len++] = (char)*p;
    }
    ui->search_query[len] = '\0';
  }
  clamp_state(ui, cat);
}

static void draw_card_preview_box(
  dp_catalog_ui *ui,
  uint32_t *px,
  const dp_theme_palette *pal,
  const dp_catalog_game *g,
  int x,
  int y,
  int w,
  int h,
  int is_focused,
  dp_motion_pref motion,
  uint64_t anim_ms,
  dp_theme_mode theme_mode
) {
  uint32_t accent = g->has_glow ? g->glow_rgba : pal->blue;
  if (is_focused) {
    draw_glow_halo(ui, px, x + w / 2, y + h / 2, w / 2 + 28, h / 2 + 22, accent,
                   theme_mode == DP_THEME_MODE_DARK ? 92 : 120);
  }

  fill_rect(px, x, y, w, h, pal->paper);
  if (g->preview.frame_count > 0u) {
    uint32_t fi = 0u;
    if (is_focused && motion == DP_MOTION_FULL && g->preview.frame_count > 1u) {
      uint32_t d = g->preview.frame_delay_ms ? g->preview.frame_delay_ms : 110u;
      fi = (uint32_t)((anim_ms / (uint64_t)d) % (uint64_t)g->preview.frame_count);
    }
    blit_cached_preview(ui, px, x + 3, y + 3, w - 6, h - 6, &g->preview.frames[fi], 3);
  } else {
    /* Clean typographic card with glow band & console tag (never fake game art). */
    fill_rect(px, x + 3, y + 3, w - 6, h - 6, pal->card_dim);
    draw_glow_halo(ui, px, x + w / 2, y + h / 2, w / 2 - 4, h / 2 - 4, accent, 56);
    fill_rect(px, x + 3, y + 3, w - 6, 4, accent);
    char cid[16];
    upper_ascii(g->console_id[0] ? g->console_id : g->platform, cid, sizeof cid);
    fill_rect(px, x + 10, y + 14, 42, 16, pal->chip);
    stroke_rect(px, x + 10, y + 14, 42, 16, 1, pal->line);
    draw_text_clipped(px, x + 16, y + 18, cid[0] ? cid : "GAME", 1, pal->on_chip, 5);
    draw_wrapped_two_lines(px, x + 12, y + 48, g->title, pal->ink, (w - 24) / 6);
    if (g->year[0]) draw_text_clipped(px, x + 12, y + h - 20, g->year, 1, pal->dim, 8);
  }

  stroke_rect(px, x, y, w, h, is_focused ? 2 : 1, is_focused ? pal->focus : pal->line);

  if (g->is_early) {
    fill_rect(px, x + w - 44, y + 8, 36, 14, pal->warn);
    draw_text_clipped(px, x + w - 41, y + 11, "Early", 1, pal->on_act, 5);
  }
}

static void draw_corner_cursor(
  uint32_t *px,
  const dp_theme_palette *pal,
  int x,
  int y,
  int w,
  int h,
  dp_motion_pref motion,
  uint64_t anim_ms
) {
  int gap = 6;
  if (motion == DP_MOTION_FULL && ((anim_ms / 1000u) & 1u)) gap = 8;
  int cx0 = x - gap;
  int cy0 = y - gap;
  int cw = w + gap * 2;
  int ch = h + gap * 2;
  int arm = 12;
  int th = 3;
  uint32_t c = pal->blue;
  /* Top-left */
  fill_rect(px, cx0, cy0, arm, th, c);
  fill_rect(px, cx0, cy0, th, arm, c);
  /* Top-right */
  fill_rect(px, cx0 + cw - arm, cy0, arm, th, c);
  fill_rect(px, cx0 + cw - th, cy0, th, arm, c);
  /* Bottom-left */
  fill_rect(px, cx0, cy0 + ch - th, arm, th, c);
  fill_rect(px, cx0, cy0 + ch - arm, th, arm, c);
  /* Bottom-right */
  fill_rect(px, cx0 + cw - arm, cy0 + ch - th, arm, th, c);
  fill_rect(px, cx0 + cw - th, cy0 + ch - arm, th, arm, c);
}

static void render_inspect_view(
  dp_catalog_ui *ui,
  const dp_catalog *cat,
  const dp_theme_palette *pal
) {
  const dp_catalog_game *g = &cat->games[ui->selected];
  fill_rect(ui->pixels, 18, 52, 604, 300, pal->card);
  stroke_rect(ui->pixels, 18, 52, 604, 300, 1, pal->line);

  ui->card_rect_x = 30;
  ui->card_rect_y = 64;
  ui->card_rect_w = 192;
  ui->card_rect_h = 114;
  draw_card_preview_box(ui, ui->pixels, pal, g, 30, 64, 192, 114, 1, ui->motion, ui->anim_ms, ui->theme_mode);

  draw_text_clipped(ui->pixels, 236, 64, g->title, 1, pal->ink, 60);
  char meta[512];
  if (g->year[0] && g->developer[0]) {
    snprintf(meta, sizeof meta, "%s  |  %s  |  %s", g->platform, g->year, g->developer);
  } else if (g->year[0]) {
    snprintf(meta, sizeof meta, "%s  |  %s", g->platform, g->year);
  } else {
    snprintf(meta, sizeof meta, "%s", g->platform);
  }
  draw_text_clipped(ui->pixels, 236, 78, meta, 1, pal->dim, 60);
  if (g->summary[0]) {
    draw_wrapped_two_lines(ui->pixels, 236, 94, g->summary, pal->ink, 60);
  } else if (g->own_copy_confirm[0]) {
    draw_text_clipped(ui->pixels, 236, 94, g->own_copy_confirm, 1, pal->dim, 60);
  }

  char copy_line[300];
  if (g->copies_ready) {
    snprintf(copy_line, sizeof copy_line, "Ready: %s", g->own_copy_confirm);
    draw_text_clipped(ui->pixels, 236, 124, copy_line, 1, pal->ok, 60);
  } else if (g->missing_copies[0]) {
    snprintf(copy_line, sizeof copy_line, "Copy needed: %s", g->missing_copies);
    draw_text_clipped(ui->pixels, 236, 124, copy_line, 1, pal->warn, 60);
  } else if (g->needs[0]) {
    snprintf(copy_line, sizeof copy_line, "Needs: %s", g->needs);
    draw_text_clipped(ui->pixels, 236, 124, copy_line, 1, pal->warn, 60);
  }

  if (g->achievement_count > 0u) {
    const char *st = g->achievement_status == DP_GAME_STATUS_MASTERED
      ? " (Mastered)"
      : (g->achievement_status == DP_GAME_STATUS_BEATEN ? " (Beaten)" : "");
    char tline[128];
    snprintf(tline, sizeof tline, "Trophies: %u / %u%s",
             (unsigned)g->achievements_earned, (unsigned)g->achievement_count, st);
    draw_text_clipped(ui->pixels, 236, 140, tline, 1,
                      g->achievement_status != DP_GAME_STATUS_NONE ? pal->ok : pal->dim, 56);
  }

  /* 6 action buttons across the inspect toolbar */
  static const int BX[6] = { 30, 120, 224, 314, 412, 502 };
  static const int BW[6] = { 84, 98, 84, 92, 84, 108 };
  const char *BLABELS[6] = {
    g->copies_ready ? "Play" : "Setup",
    "Copies/ROMs",
    "Controls",
    "Trophies",
    "Assets",
    "Report"
  };
  for (int i = 0; i < 6; i++) {
    int foc = (ui->detail_item == i);
    uint32_t bg = (i == 0 && g->copies_ready) ? pal->act : pal->chip;
    uint32_t fg = (i == 0 && g->copies_ready) ? pal->on_act : pal->on_chip;
    fill_rect(ui->pixels, BX[i], 188, BW[i], 26, bg);
    stroke_rect(ui->pixels, BX[i], 188, BW[i], 26, foc ? 2 : 1,
                foc ? pal->focus : (i == 0 && g->copies_ready ? pal->ok : pal->line));
    draw_text_clipped(ui->pixels, BX[i] + 10, 197, BLABELS[i], 1, fg, 14);
  }

  draw_text_clipped(ui->pixels, 30, 222, "Extras", 1, pal->dim, 20);
  if (g->extra_count == 0u) {
    draw_text_clipped(ui->pixels, 30, 240, "No extras declared by module.", 1, pal->dim, 48);
  } else {
    for (int row = 0; row < VISIBLE_EXTRAS; row++) {
      uint32_t eidx = (uint32_t)(ui->extra_scroll + row);
      if (eidx >= g->extra_count) break;
      const dp_catalog_extra *ex = &g->extras[eidx];
      int ey = 236 + row * 34;
      int foc = (ui->detail_item == 6 + (int)eidx);
      fill_rect(ui->pixels, 30, ey, 580, 30, ex->available ? pal->paper : pal->card_dim);
      stroke_rect(ui->pixels, 30, ey, 580, 30, foc ? 2 : 1, foc ? pal->focus : pal->line);
      draw_text_clipped(ui->pixels, 42, ey + 6, ex->name, 1, pal->ink, 46);
      if (!ex->available && ex->needs_copy_label[0]) {
        char req[128];
        snprintf(req, sizeof req, "Needs %s", ex->needs_copy_label);
        draw_text_clipped(ui->pixels, 42, ey + 18, req, 1, pal->warn, 68);
      } else if (ex->description[0]) {
        draw_text_clipped(ui->pixels, 42, ey + 18, ex->description, 1, pal->dim, 68);
      }
      const char *pill = !ex->available ? "LOCKED" : (ex->enabled ? "ON" : "OFF");
      uint32_t pcol = !ex->available ? pal->card_dim : (ex->enabled ? pal->ok : pal->chip);
      uint32_t ptcol = !ex->available ? pal->warn : (ex->enabled ? pal->on_act : pal->on_chip);
      fill_rect(ui->pixels, 542, ey + 4, 58, 22, pcol);
      stroke_rect(ui->pixels, 542, ey + 4, 58, 22, 1, pal->line);
      draw_text_clipped(ui->pixels, 554, ey + 11, pill, 1, ptcol, 8);
    }
  }
}

void dp_catalog_ui_render(dp_catalog_ui *ui, const dp_catalog *cat, dp_frame *out_frame) {
  if (!ui) return;
  const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);
  fill_rect(ui->pixels, 0, 0, DP_CATALOG_WIDTH, DP_CATALOG_HEIGHT, pal->page);

  clamp_state(ui, cat);

  /* Top bar: La Plata dolphin mark + Dreamports + system filter pills + Search + Settings */
  dp_mark_draw(ui->pixels, DP_CATALOG_WIDTH, DP_CATALOG_HEIGHT, 16, 10, 28,
               ui->logo_pose, ui->logo_colour, ui->theme_mode, 1);
  draw_text_clipped(ui->pixels, 48, 17, "Dreamports", 1, pal->ink, 12);

  /* Compact top bar: console filters, Get, Search, Trophies, Theme, Settings */
  char filters[MAX_FILTER_CONSOLES][24];
  int fcount = build_console_filters(cat, ui->early_dreamports, filters);
  if (ui->filter_idx >= fcount) ui->filter_idx = 0;
  int px_x = 122;
  for (int f = 0; f < fcount && px_x < 246; f++) {
    int len = (int)strlen(filters[f]);
    int pw = len * 6 + 12;
    if (px_x + pw > 250) break;
    int active = (ui->filter_console[0] ? ci_eq_s(ui->filter_console, filters[f]) : (f == 0));
    fill_rect(ui->pixels, px_x, 14, pw, 22, active ? pal->act : pal->chip);
    stroke_rect(ui->pixels, px_x, 14, pw, 22, 1, active ? pal->focus : pal->line);
    draw_text_clipped(ui->pixels, px_x + 6, 21, filters[f], 1, active ? pal->on_act : pal->on_chip, 8);
    px_x += pw + 4;
  }

  /* Get / Search / Trophies / Theme / Settings top-right buttons */
  fill_rect(ui->pixels, 254, 14, 44, 22, pal->act);
  stroke_rect(ui->pixels, 254, 14, 44, 22, 1, pal->line);
  draw_text_clipped(ui->pixels, 261, 21, "Get G", 1, pal->on_act, 6);

  fill_rect(ui->pixels, 306, 14, 68, 22, ui->search_active ? pal->act : pal->chip);
  stroke_rect(ui->pixels, 306, 14, 68, 22, 1, ui->search_active ? pal->focus : pal->line);
  draw_text_clipped(ui->pixels, 314, 21, ui->search_active ? "Search*" : "Search/", 1,
                    ui->search_active ? pal->on_act : pal->on_chip, 9);

  fill_rect(ui->pixels, 380, 14, 76, 22, pal->chip);
  stroke_rect(ui->pixels, 380, 14, 76, 22, 1, pal->line);
  draw_text_clipped(ui->pixels, 388, 21, "Trophies", 1, pal->on_chip, 10);

  const char *tlbl = ui->theme_mode == DP_THEME_MODE_DARK ? "Dark (M)" : "Light (M)";
  fill_rect(ui->pixels, 462, 14, 72, 22, pal->chip);
  stroke_rect(ui->pixels, 462, 14, 72, 22, 1, pal->line);
  draw_text_clipped(ui->pixels, 470, 21, tlbl, 1, pal->on_chip, 9);

  fill_rect(ui->pixels, 540, 14, 84, 22, pal->chip);
  stroke_rect(ui->pixels, 540, 14, 84, 22, 1, pal->line);
  draw_text_clipped(ui->pixels, 548, 21, "Settings (S)", 1, pal->on_chip, 12);

  int vis[256];
  int vis_count = collect_visible_games(ui, cat, vis, 256);

  if (ui->pane == DP_CATALOG_VIEW_INSPECT && vis_count > 0) {
    render_inspect_view(ui, cat, pal);
  } else {
    if (ui->search_active || ui->search_query[0]) {
      fill_rect(ui->pixels, 18, 44, 604, 22, pal->paper);
      stroke_rect(ui->pixels, 18, 44, 604, 22, ui->search_active ? 2 : 1,
                  ui->search_active ? pal->focus : pal->line);
      char sbuf[128];
      snprintf(sbuf, sizeof sbuf, "Filter: %s%s", ui->search_query, ui->search_active ? "_" : "");
      draw_text_clipped(ui->pixels, 26, 51, sbuf, 1, pal->ink, 74);
      char rbuf[32];
      snprintf(rbuf, sizeof rbuf, "%d found", vis_count);
      draw_text_clipped(ui->pixels, 546, 51, rbuf, 1, pal->dim, 12);
    }

    if (vis_count == 0) {
      fill_rect(ui->pixels, 120, 108, 400, 114, pal->card);
      stroke_rect(ui->pixels, 120, 108, 400, 114, 1, pal->line);
      draw_text_clipped(ui->pixels, 150, 128,
                        (!cat || cat->count == 0u) ? "No games found in modules folder." : "No games match the active filter.",
                        1, pal->ink, 52);
      draw_text_clipped(ui->pixels, 150, 148,
                        "Download signed Dreamports (no account needed) or place modules locally.",
                        1, pal->dim, 60);
      fill_rect(ui->pixels, 240, 178, 160, 26, pal->act);
      stroke_rect(ui->pixels, 240, 178, 160, 26, 1, pal->focus);
      draw_text_clipped(ui->pixels, 274, 187, "Get games (G)", 1, pal->on_act, 16);
    } else {
      int vpos = find_visible_pos(vis, vis_count, ui->selected);
      if (ui->motion == DP_MOTION_CALM && !(ui->drag_active && ui->drag_moved)) {
        ui->cam_x = (float)vpos * (float)ROW_CARD_STEP;
      }

      int center_x = (DP_CATALOG_WIDTH - ROW_CARD_W) / 2;
      int row_y = (ui->search_active || ui->search_query[0]) ? 84 : 76;

      /* Render horizontal card row centered on camera position */
      for (int pass = 0; pass < 2; pass++) {
        for (int vi = 0; vi < vis_count; vi++) {
          int is_foc = (vi == vpos);
          if ((pass == 0 && is_foc) || (pass == 1 && !is_foc)) continue;
          const dp_catalog_game *g = &cat->games[vis[vi]];
          int cx = center_x + (int)((float)vi * (float)ROW_CARD_STEP - ui->cam_x);
          int cy = is_foc ? (row_y - 4) : (row_y + 4);
          if (cx + ROW_CARD_W < -32 || cx > DP_CATALOG_WIDTH + 32) continue;

          draw_card_preview_box(ui, ui->pixels, pal, g, cx, cy, ROW_CARD_W, ROW_CARD_H, is_foc,
                                ui->motion, ui->anim_ms, ui->theme_mode);
          if (is_foc) {
            ui->card_rect_x = cx;
            ui->card_rect_y = cy;
            ui->card_rect_w = ROW_CARD_W;
            ui->card_rect_h = ROW_CARD_H;
            draw_corner_cursor(ui->pixels, pal, cx, cy, ROW_CARD_W, ROW_CARD_H,
                               ui->motion, ui->anim_ms);
          }
        }
      }

      /* Nameplate cleanly centered below the focused card */
      const dp_catalog_game *sg = &cat->games[vis[vpos]];
      int np_x = 64;
      int np_y = row_y + ROW_CARD_H + 14;
      int np_w = DP_CATALOG_WIDTH - 128;
      int np_h = 84;
      fill_rect(ui->pixels, np_x, np_y, np_w, np_h, pal->paper);
      stroke_rect(ui->pixels, np_x, np_y, np_w, np_h, 1, pal->line);

      draw_text_clipped(ui->pixels, np_x + 14, np_y + 10, sg->title, 1, pal->ink, 74);
      char det[512];
      if (sg->year[0] && sg->developer[0]) {
        snprintf(det, sizeof det, "%s  |  %s  |  %s", sg->platform, sg->year, sg->developer);
      } else if (sg->year[0]) {
        snprintf(det, sizeof det, "%s  |  %s", sg->platform, sg->year);
      } else {
        snprintf(det, sizeof det, "%s", sg->platform);
      }
      draw_text_clipped(ui->pixels, np_x + 14, np_y + 26, det, 1, pal->dim, 74);

      char num[128];
      if (sg->achievement_count > 0u) {
        const char *st = sg->achievement_status == DP_GAME_STATUS_MASTERED
          ? "  Mastered"
          : (sg->achievement_status == DP_GAME_STATUS_BEATEN ? "  Beaten" : "");
        snprintf(num, sizeof num, "Trophies %u/%u%s",
                 (unsigned)sg->achievements_earned, (unsigned)sg->achievement_count, st);
        draw_text_clipped(ui->pixels, np_x + 14, np_y + 42, num, 1,
                          sg->achievement_status != DP_GAME_STATUS_NONE ? pal->ok : pal->blue, 40);
      }

      draw_text_clipped(ui->pixels, np_x + 14, np_y + 58,
                        sg->copies_ready ? "Ready to play" : "Needs your own copy (setup)",
                        1, sg->copies_ready ? pal->ok : pal->warn, 42);
      fill_rect(ui->pixels, np_x + np_w - 154, np_y + 48, 66, 24, sg->copies_ready ? pal->act : pal->chip);
      stroke_rect(ui->pixels, np_x + np_w - 154, np_y + 48, 66, 24, 1, pal->line);
      draw_text_clipped(ui->pixels, np_x + np_w - 138, np_y + 56, sg->copies_ready ? "Play" : "Setup", 1,
                        sg->copies_ready ? pal->on_act : pal->on_chip, 8);
      fill_rect(ui->pixels, np_x + np_w - 82, np_y + 48, 68, 24, pal->chip);
      stroke_rect(ui->pixels, np_x + np_w - 82, np_y + 48, 68, 24, 1, pal->line);
      draw_text_clipped(ui->pixels, np_x + np_w - 64, np_y + 56, "Card", 1, pal->on_chip, 8);
    }
  }

  if (ui->note[0]) {
    draw_text_clipped(ui->pixels, 18, 358, ui->note, 1, ui->note_is_error ? pal->err : pal->ok, 98);
  } else if (cat && cat->warning_count > 0u) {
    char wline[256];
    snprintf(wline, sizeof wline, "Note: %.200s", cat->warnings[0]);
    draw_text_clipped(ui->pixels, 18, 358, wline, 1, pal->warn, 98);
  }

  draw_text_clipped(
    ui->pixels,
    18,
    378,
    ui->pane == DP_CATALOG_VIEW_INSPECT
      ? "Left/Right: Action  Up/Down: Extras  Enter/A: Select  P: Play  B/Esc: Back to row"
      : "Left/Right: Card  Enter/A: Inspect  P: Play  Tab: System  /: Search  S: Settings  Esc: Quit",
    1,
    pal->dim,
    98
  );

  if (out_frame) {
    out_frame->pixels = ui->pixels;
    out_frame->width = DP_CATALOG_WIDTH;
    out_frame->height = DP_CATALOG_HEIGHT;
    out_frame->stride_pixels = DP_CATALOG_WIDTH;
  }
}

static void toggle_extra_action(
  dp_catalog_ui *ui,
  dp_catalog_game *g,
  int extra_idx,
  dp_profile *profile
) {
  if (!g || extra_idx < 0 || (uint32_t)extra_idx >= g->extra_count) return;
  char msg[256];
  if (dp_catalog_toggle_extra(g, (uint32_t)extra_idx, profile, msg, sizeof msg)) {
    snprintf(msg, sizeof msg, "%s: %s", g->extras[extra_idx].name,
             g->extras[extra_idx].enabled ? "ON" : "OFF");
    dp_catalog_ui_set_note(ui, msg, 0);
    ui->last_sound = DP_UI_SND_TOGGLE;
  } else {
    dp_catalog_ui_set_note(ui, msg[0] ? msg : "Extra unavailable.", 1);
  }
}

static void cycle_console_filter(dp_catalog_ui *ui, const dp_catalog *cat) {
  char filters[MAX_FILTER_CONSOLES][24];
  int fcount = build_console_filters(cat, ui->early_dreamports, filters);
  if (fcount <= 1) {
    ui->filter_idx = 0;
    ui->filter_console[0] = '\0';
    return;
  }
  ui->filter_idx = (ui->filter_idx + 1) % fcount;
  if (ui->filter_idx == 0) ui->filter_console[0] = '\0';
  else snprintf(ui->filter_console, sizeof ui->filter_console, "%.23s", filters[ui->filter_idx]);
  clamp_state(ui, cat);
  ui->last_sound = DP_UI_SND_MOVE;
}

int dp_catalog_ui_step_input(
  dp_catalog_ui *ui,
  dp_catalog *cat,
  dp_profile *profile,
  uint32_t ui_keys,
  int mouse_x,
  int mouse_y,
  int mouse_clicked,
  int *out_game_index
) {
  if (!ui) return DP_CATALOG_ACT_NONE;
  if (out_game_index) *out_game_index = -1;
  ui->last_sound = -1;

  clamp_state(ui, cat);

  int vis[256];
  int vis_count = collect_visible_games(ui, cat, vis, 256);

  /* Close search bar cleanly on Back before leaving row or screen. */
  if (ui->search_active && (ui_keys & DP_UI_BACK)) {
    ui->search_active = 0;
    ui->search_query[0] = '\0';
    clamp_state(ui, cat);
    ui->last_sound = DP_UI_SND_BACK;
    return DP_CATALOG_ACT_NONE;
  }

  /* Ignore global letter shortcuts while typing a search filter (except arrows/Enter/Esc/Mouse). */
  if (ui->search_active && (ui_keys & DP_UI_ACTIVATE)) {
    ui->search_active = 0;
    if (vis_count > 0) {
      ui->pane = DP_CATALOG_VIEW_INSPECT;
      ui->detail_item = 0;
      ui->last_sound = DP_UI_SND_SELECT;
    }
    if (out_game_index && vis_count > 0) *out_game_index = ui->selected;
    return DP_CATALOG_ACT_NONE;
  }

  if (ui_keys & DP_UI_SEARCH) {
    ui->search_active = !ui->search_active;
    if (!ui->search_active) ui->search_query[0] = '\0';
    ui->pane = DP_CATALOG_VIEW_ROW;
    clamp_state(ui, cat);
    ui->last_sound = DP_UI_SND_TOGGLE;
    return DP_CATALOG_ACT_NONE;
  }

  if (ui->search_active) {
    if (vis_count > 0) {
      int vpos = find_visible_pos(vis, vis_count, ui->selected);
      if (ui_keys & (DP_UI_LEFT | DP_UI_UP)) {
        vpos = (vpos + vis_count - 1) % vis_count;
        ui->selected = vis[vpos];
        ui->last_sound = DP_UI_SND_MOVE;
      } else if (ui_keys & (DP_UI_RIGHT | DP_UI_DOWN)) {
        vpos = (vpos + 1) % vis_count;
        ui->selected = vis[vpos];
        ui->last_sound = DP_UI_SND_MOVE;
      }
      if (out_game_index) *out_game_index = ui->selected;
    }
    return DP_CATALOG_ACT_NONE;
  }

  if (ui_keys & DP_UI_SETTINGS) {
    ui->last_sound = DP_UI_SND_SELECT;
    if (vis_count > 0 && out_game_index) *out_game_index = ui->selected;
    return DP_CATALOG_ACT_SETTINGS;
  }
  if (ui_keys & DP_UI_GET_GAMES) {
    ui->last_sound = DP_UI_SND_SELECT;
    return DP_CATALOG_ACT_GET_GAMES;
  }
  if (ui_keys & DP_UI_THEME) {
    ui->last_sound = DP_UI_SND_TOGGLE;
    return DP_CATALOG_ACT_THEME;
  }
  if (ui_keys & DP_UI_TROPHIES) {
    if (vis_count > 0) {
      if (out_game_index) *out_game_index = ui->selected;
      ui->last_sound = DP_UI_SND_SELECT;
      return DP_CATALOG_ACT_ACHIEVEMENTS;
    }
    return DP_CATALOG_ACT_NONE;
  }
  if (ui_keys & DP_UI_REPORT) {
    if (out_game_index && vis_count > 0) *out_game_index = ui->selected;
    ui->last_sound = DP_UI_SND_SELECT;
    return DP_CATALOG_ACT_REPORT;
  }
  if (ui_keys & DP_UI_VIEWER) {
    if (vis_count > 0) {
      if (out_game_index) *out_game_index = ui->selected;
      ui->last_sound = DP_UI_SND_SELECT;
      return DP_CATALOG_ACT_VIEWER;
    }
    return DP_CATALOG_ACT_NONE;
  }

  if (mouse_clicked) {
    if (point_in_box(mouse_x, mouse_y, 254, 14, 44, 22)) {
      ui->last_sound = DP_UI_SND_SELECT;
      return DP_CATALOG_ACT_GET_GAMES;
    }
    if (vis_count == 0 && point_in_box(mouse_x, mouse_y, 240, 178, 160, 26)) {
      ui->last_sound = DP_UI_SND_SELECT;
      return DP_CATALOG_ACT_GET_GAMES;
    }
    if (point_in_box(mouse_x, mouse_y, 306, 14, 68, 22)) {
      ui->search_active = !ui->search_active;
      ui->pane = DP_CATALOG_VIEW_ROW;
      ui->last_sound = DP_UI_SND_TOGGLE;
      return DP_CATALOG_ACT_NONE;
    }
    if (point_in_box(mouse_x, mouse_y, 380, 14, 76, 22) && vis_count > 0) {
      if (out_game_index) *out_game_index = ui->selected;
      ui->last_sound = DP_UI_SND_SELECT;
      return DP_CATALOG_ACT_ACHIEVEMENTS;
    }
    if (point_in_box(mouse_x, mouse_y, 462, 14, 72, 22)) {
      ui->last_sound = DP_UI_SND_TOGGLE;
      return DP_CATALOG_ACT_THEME;
    }
    if (point_in_box(mouse_x, mouse_y, 540, 14, 84, 22)) {
      if (out_game_index && vis_count > 0) *out_game_index = ui->selected;
      ui->last_sound = DP_UI_SND_SELECT;
      return DP_CATALOG_ACT_SETTINGS;
    }
    char filters[MAX_FILTER_CONSOLES][24];
    int fcount = build_console_filters(cat, ui->early_dreamports, filters);
    int px_x = 122;
    for (int f = 0; f < fcount && px_x < 246; f++) {
      int len = (int)strlen(filters[f]);
      int pw = len * 6 + 12;
      if (px_x + pw > 250) break;
      if (point_in_box(mouse_x, mouse_y, px_x, 14, pw, 22)) {
        ui->filter_idx = f;
        if (f == 0) ui->filter_console[0] = '\0';
        else snprintf(ui->filter_console, sizeof ui->filter_console, "%.23s", filters[f]);
        ui->pane = DP_CATALOG_VIEW_ROW;
        clamp_state(ui, cat);
        ui->last_sound = DP_UI_SND_MOVE;
        return DP_CATALOG_ACT_NONE;
      }
      px_x += pw + 4;
    }
  }

  if (vis_count == 0) {
    if (ui_keys & DP_UI_BACK) return DP_CATALOG_ACT_QUIT;
    return DP_CATALOG_ACT_NONE;
  }

  int vpos = find_visible_pos(vis, vis_count, ui->selected);
  dp_catalog_game *g = &cat->games[ui->selected];
  if (out_game_index) *out_game_index = ui->selected;

  if (ui->pane == DP_CATALOG_VIEW_ROW) {
    if (ui_keys & DP_UI_NEXT_PANE) {
      cycle_console_filter(ui, cat);
      return DP_CATALOG_ACT_NONE;
    }

    if (mouse_clicked) {
      int np_x = 64;
      int row_y = (ui->search_active || ui->search_query[0]) ? 84 : 76;
      int np_y = row_y + ROW_CARD_H + 14;
      int np_w = DP_CATALOG_WIDTH - 128;
      if (point_in_box(mouse_x, mouse_y, np_x + np_w - 154, np_y + 48, 66, 24)) {
        ui->last_sound = DP_UI_SND_SELECT;
        return g->copies_ready ? DP_CATALOG_ACT_PLAY : DP_CATALOG_ACT_SETUP_TO_PLAY;
      }
      if (point_in_box(mouse_x, mouse_y, np_x + np_w - 82, np_y + 48, 68, 24)) {
        ui->pane = DP_CATALOG_VIEW_INSPECT;
        ui->detail_item = 0;
        ui->extra_scroll = 0;
        ui->last_sound = DP_UI_SND_SELECT;
        return DP_CATALOG_ACT_NONE;
      }
      int center_x = (DP_CATALOG_WIDTH - ROW_CARD_W) / 2;
      for (int vi = 0; vi < vis_count; vi++) {
        int cx = center_x + (int)((float)vi * (float)ROW_CARD_STEP - ui->cam_x);
        int cy = (vi == vpos) ? (row_y - 4) : (row_y + 4);
        if (point_in_box(mouse_x, mouse_y, cx, cy, ROW_CARD_W, ROW_CARD_H)) {
          if (vi == vpos) {
            ui->pane = DP_CATALOG_VIEW_INSPECT;
            ui->detail_item = 0;
            ui->extra_scroll = 0;
            ui->last_sound = DP_UI_SND_SELECT;
          } else {
            ui->selected = vis[vi];
            ui->detail_item = 0;
            ui->extra_scroll = 0;
            dp_catalog_ui_set_note(ui, "", 0);
            ui->last_sound = DP_UI_SND_MOVE;
          }
          return DP_CATALOG_ACT_NONE;
        }
      }
    }

    if (ui_keys & DP_UI_BACK) {
      ui->last_sound = DP_UI_SND_BACK;
      return DP_CATALOG_ACT_QUIT;
    }
    if (ui_keys & (DP_UI_LEFT | DP_UI_UP)) {
      vpos = (vpos + vis_count - 1) % vis_count;
      ui->selected = vis[vpos];
      ui->detail_item = 0;
      ui->extra_scroll = 0;
      dp_catalog_ui_set_note(ui, "", 0);
      ui->last_sound = DP_UI_SND_MOVE;
      return DP_CATALOG_ACT_NONE;
    }
    if (ui_keys & (DP_UI_RIGHT | DP_UI_DOWN)) {
      vpos = (vpos + 1) % vis_count;
      ui->selected = vis[vpos];
      ui->detail_item = 0;
      ui->extra_scroll = 0;
      dp_catalog_ui_set_note(ui, "", 0);
      ui->last_sound = DP_UI_SND_MOVE;
      return DP_CATALOG_ACT_NONE;
    }
    if (ui_keys & DP_UI_ACTIVATE) {
      ui->pane = DP_CATALOG_VIEW_INSPECT;
      ui->detail_item = 0;
      ui->extra_scroll = 0;
      ui->last_sound = DP_UI_SND_SELECT;
      return DP_CATALOG_ACT_NONE;
    }
    if (ui_keys & DP_UI_SECONDARY) {
      ui->last_sound = DP_UI_SND_SELECT;
      return DP_CATALOG_ACT_COPIES;
    }
    if (ui_keys & DP_UI_PLAY) {
      ui->last_sound = DP_UI_SND_SELECT;
      return g->copies_ready ? DP_CATALOG_ACT_PLAY : DP_CATALOG_ACT_SETUP_TO_PLAY;
    }
    return DP_CATALOG_ACT_NONE;
  }

  /* DP_CATALOG_VIEW_INSPECT */
  if (mouse_clicked) {
    static const int BX[6] = { 30, 120, 224, 314, 412, 502 };
    static const int BW[6] = { 84, 98, 84, 92, 84, 108 };
    static const int BACT[6] = {
      DP_CATALOG_ACT_PLAY, DP_CATALOG_ACT_COPIES, DP_CATALOG_ACT_CONTROLS,
      DP_CATALOG_ACT_ACHIEVEMENTS, DP_CATALOG_ACT_VIEWER, DP_CATALOG_ACT_REPORT
    };
    for (int i = 0; i < 6; i++) {
      if (point_in_box(mouse_x, mouse_y, BX[i], 188, BW[i], 26)) {
        ui->detail_item = i;
        ui->last_sound = DP_UI_SND_SELECT;
        if (i == 0) return g->copies_ready ? DP_CATALOG_ACT_PLAY : DP_CATALOG_ACT_SETUP_TO_PLAY;
        return BACT[i];
      }
    }
    for (int row = 0; row < VISIBLE_EXTRAS; row++) {
      uint32_t eidx = (uint32_t)(ui->extra_scroll + row);
      if (eidx >= g->extra_count) break;
      int ey = 236 + row * 34;
      if (point_in_box(mouse_x, mouse_y, 30, ey, 580, 30)) {
        ui->detail_item = 6 + (int)eidx;
        toggle_extra_action(ui, g, (int)eidx, profile);
        clamp_state(ui, cat);
        return DP_CATALOG_ACT_NONE;
      }
    }
  }

  if (ui_keys & DP_UI_BACK) {
    ui->pane = DP_CATALOG_VIEW_ROW;
    ui->last_sound = DP_UI_SND_BACK;
    return DP_CATALOG_ACT_NONE;
  }

  int max_detail = 6 + (int)g->extra_count - 1;
  if (ui_keys & DP_UI_LEFT) {
    if (ui->detail_item > 0 && ui->detail_item <= 5) {
      ui->detail_item--;
      ui->last_sound = DP_UI_SND_MOVE;
    } else if (ui->detail_item == 0) {
      ui->pane = DP_CATALOG_VIEW_ROW;
      ui->last_sound = DP_UI_SND_BACK;
    }
    return DP_CATALOG_ACT_NONE;
  }
  if (ui_keys & DP_UI_RIGHT) {
    if (ui->detail_item < 5) {
      ui->detail_item++;
      ui->last_sound = DP_UI_SND_MOVE;
    }
    return DP_CATALOG_ACT_NONE;
  }
  if (ui_keys & DP_UI_UP) {
    if (ui->detail_item >= 6) {
      ui->detail_item--;
      if (ui->detail_item < 6) ui->detail_item = 0;
    } else if (g->extra_count > 0u) {
      ui->detail_item = max_detail;
    }
    clamp_state(ui, cat);
    ui->last_sound = DP_UI_SND_MOVE;
    return DP_CATALOG_ACT_NONE;
  }
  if (ui_keys & DP_UI_DOWN) {
    if (ui->detail_item < 6) {
      if (g->extra_count > 0u) ui->detail_item = 6;
    } else {
      ui->detail_item = (ui->detail_item >= max_detail) ? 0 : (ui->detail_item + 1);
    }
    clamp_state(ui, cat);
    ui->last_sound = DP_UI_SND_MOVE;
    return DP_CATALOG_ACT_NONE;
  }
  if (ui_keys & DP_UI_SECONDARY) {
    ui->last_sound = DP_UI_SND_SELECT;
    return DP_CATALOG_ACT_COPIES;
  }
  if (ui_keys & DP_UI_PLAY) {
    ui->last_sound = DP_UI_SND_SELECT;
    return g->copies_ready ? DP_CATALOG_ACT_PLAY : DP_CATALOG_ACT_SETUP_TO_PLAY;
  }
  if (ui_keys & DP_UI_ACTIVATE) {
    if (ui->detail_item == 0) {
      ui->last_sound = DP_UI_SND_SELECT;
      return g->copies_ready ? DP_CATALOG_ACT_PLAY : DP_CATALOG_ACT_SETUP_TO_PLAY;
    }
    if (ui->detail_item == 1) { ui->last_sound = DP_UI_SND_SELECT; return DP_CATALOG_ACT_COPIES; }
    if (ui->detail_item == 2) { ui->last_sound = DP_UI_SND_SELECT; return DP_CATALOG_ACT_CONTROLS; }
    if (ui->detail_item == 3) { ui->last_sound = DP_UI_SND_SELECT; return DP_CATALOG_ACT_ACHIEVEMENTS; }
    if (ui->detail_item == 4) { ui->last_sound = DP_UI_SND_SELECT; return DP_CATALOG_ACT_VIEWER; }
    if (ui->detail_item == 5) { ui->last_sound = DP_UI_SND_SELECT; return DP_CATALOG_ACT_REPORT; }
    toggle_extra_action(ui, g, ui->detail_item - 6, profile);
    clamp_state(ui, cat);
    return DP_CATALOG_ACT_NONE;
  }
  return DP_CATALOG_ACT_NONE;
}

int dp_catalog_ui_scroll_wheel(dp_catalog_ui *ui, const dp_catalog *cat, int wheel_y) {
  if (!ui || !cat || wheel_y == 0) return 0;
  int vis[256];
  int vis_count = collect_visible_games(ui, cat, vis, 256);
  if (vis_count <= 0) return 0;

  if (ui->pane == DP_CATALOG_VIEW_INSPECT) {
    const dp_catalog_game *g = &cat->games[ui->selected];
    if ((int)g->extra_count <= VISIBLE_EXTRAS) return 0;
    int old = ui->extra_scroll;
    int max_sc = (int)g->extra_count - VISIBLE_EXTRAS;
    ui->extra_scroll += (wheel_y > 0) ? -1 : 1;
    if (ui->extra_scroll < 0) ui->extra_scroll = 0;
    if (ui->extra_scroll > max_sc) ui->extra_scroll = max_sc;
    if (ui->extra_scroll != old) {
      ui->last_sound = DP_UI_SND_MOVE;
      return 1;
    }
    return 0;
  }

  if (vis_count <= 1) return 0;
  int vpos = find_visible_pos(vis, vis_count, ui->selected);
  if (vpos < 0) vpos = 0;
  int next = (wheel_y > 0) ? (vpos + vis_count - 1) % vis_count : (vpos + 1) % vis_count;
  if (next == vpos) return 0;
  ui->selected = vis[next];
  ui->detail_item = 0;
  ui->extra_scroll = 0;
  dp_catalog_ui_set_note(ui, "", 0);
  clamp_state(ui, cat);
  ui->last_sound = DP_UI_SND_MOVE;
  return 1;
}

int dp_catalog_ui_drag(
  dp_catalog_ui *ui,
  const dp_catalog *cat,
  int mouse_x,
  int mouse_y,
  int mouse_down,
  int *out_suppress_click
) {
  if (out_suppress_click) *out_suppress_click = 0;
  if (!ui || !cat || ui->pane != DP_CATALOG_VIEW_ROW) {
    if (ui) {
      ui->drag_active = 0;
      ui->drag_moved = 0;
    }
    return 0;
  }

  int vis[256];
  int vis_count = collect_visible_games(ui, cat, vis, 256);
  if (vis_count <= 1) {
    ui->drag_active = 0;
    ui->drag_moved = 0;
    return 0;
  }

  int row_y = (ui->search_active || ui->search_query[0]) ? 84 : 76;
  if (mouse_down) {
    if (!ui->drag_active) {
      if (mouse_y >= row_y - 8 && mouse_y <= row_y + ROW_CARD_H + 8) {
        ui->drag_active = 1;
        ui->drag_moved = 0;
        ui->drag_start_x = mouse_x;
        ui->drag_last_x = mouse_x;
        ui->drag_start_cam_x = ui->cam_x;
      }
      return 0;
    }
    int total_dx = mouse_x - ui->drag_start_x;
    if (total_dx < 0) total_dx = -total_dx;
    if (total_dx > 8) ui->drag_moved = 1;
    if (ui->drag_moved) {
      float max_cam = (float)(vis_count - 1) * (float)ROW_CARD_STEP;
      float next_cam = ui->drag_start_cam_x - (float)(mouse_x - ui->drag_start_x);
      if (next_cam < 0.0f) next_cam = 0.0f;
      if (next_cam > max_cam) next_cam = max_cam;
      ui->cam_x = next_cam;
      ui->drag_last_x = mouse_x;

      int nearest = (int)((next_cam + (float)ROW_CARD_STEP * 0.5f) / (float)ROW_CARD_STEP);
      if (nearest < 0) nearest = 0;
      if (nearest >= vis_count) nearest = vis_count - 1;
      if (ui->selected != vis[nearest]) {
        ui->selected = vis[nearest];
        ui->detail_item = 0;
        ui->extra_scroll = 0;
        dp_catalog_ui_set_note(ui, "", 0);
        ui->last_sound = DP_UI_SND_MOVE;
      }
      return 1;
    }
    return 0;
  }

  if (ui->drag_active) {
    int was_drag = ui->drag_moved;
    ui->drag_active = 0;
    ui->drag_moved = 0;
    if (was_drag && out_suppress_click) *out_suppress_click = 1;
  }
  return 0;
}
