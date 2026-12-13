/*
 * Web-matching in-game pause/Settings overlay sheet for the Dreamports native
 * launcher (kit/gba/ui/settings.js, sheet.js, quit-view.js, styles/kit.css).
 * Zero SDL3 dependencies; MIT licensed.
 *
 * SPDX-License-Identifier: MIT
 */

#include "pause_ui.h"
#include "font.h"
#include "tokens.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
  COL_LEFT = 0,
  COL_RIGHT = 1
};

enum {
  STOP_RESUME = 0,
  STOP_OPEN_QUIT = 1,
  STOP_ACHIEVEMENTS = 2,
  STOP_CONTROLS = 3,
  STOP_VIEWER = 4,
  STOP_REPORT = 5,
  STOP_EXTRA = 6,
  STOP_SOUND = 7,
  STOP_INT_SCALE = 8,
  STOP_OPACITY = 9,
  STOP_LAUNCHER_SETTINGS = 10,
  STOP_QUIT_BACK = 11,
  STOP_QUIT_CONFIRM = 12,
  STOP_HEADER_BACK = 13,
  STOP_HEADER_CLOSE = 14
};

#define MAX_PAUSE_STOPS (16 + (int)DP_CATALOG_MAX_EXTRAS)

typedef struct pause_stop {
  int kind;
  int extra_idx;
  int col;
  int x, y, w, h; /* content-space coordinates */
} pause_stop;

typedef struct pause_layout {
  int w, h;
  int sheet_x, sheet_y, sheet_w, sheet_h;
  int head_h, foot_h;
  int body_x, body_y, body_w, body_h;
  int two_col;
  int left_x, left_w, right_x, right_w;
  int back_x, back_y, back_w, back_h;
  int close_x, close_y, close_w, close_h;
  int slider_x, slider_y, slider_w, slider_h;
  int content_h;
  int max_scroll;
  pause_stop stops[MAX_PAUSE_STOPS];
  int stop_count;
} pause_layout;

static int pt_in(int x, int y, int rx, int ry, int rw, int rh) {
  return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

static uint32_t blend_argb(uint32_t dst, uint32_t src, uint8_t alpha) {
  if (alpha == 0u) return dst;
  if (alpha == 255u) return src | 0xFF000000u;
  uint32_t dr = dst & 0xFFu;
  uint32_t dg = (dst >> 8) & 0xFFu;
  uint32_t db = (dst >> 16) & 0xFFu;
  uint32_t sr = src & 0xFFu;
  uint32_t sg = (src >> 8) & 0xFFu;
  uint32_t sb = (src >> 16) & 0xFFu;
  uint32_t inv = 255u - (uint32_t)alpha;
  uint32_t rr = (sr * (uint32_t)alpha + dr * inv) / 255u;
  uint32_t rg = (sg * (uint32_t)alpha + dg * inv) / 255u;
  uint32_t rb = (sb * (uint32_t)alpha + db * inv) / 255u;
  return 0xFF000000u | (rb << 16) | (rg << 8) | rr;
}

static uint32_t *pause_fb(dp_pause_ui *ui, int *out_w, int *out_h) {
  int w = (ui->vp_w > 0) ? ui->vp_w : DP_PAUSE_WIDTH;
  int h = (ui->vp_h > 0) ? ui->vp_h : DP_PAUSE_HEIGHT;
  if (w == DP_PAUSE_WIDTH && h == DP_PAUSE_HEIGHT) {
    *out_w = w;
    *out_h = h;
    return ui->pixels;
  }
  int need = w * h;
  if (!ui->dyn_pixels || ui->dyn_cap < need) {
    uint32_t *nbuf = (uint32_t *)realloc(ui->dyn_pixels, (size_t)need * sizeof(uint32_t));
    if (!nbuf) {
      *out_w = DP_PAUSE_WIDTH;
      *out_h = DP_PAUSE_HEIGHT;
      return ui->pixels;
    }
    ui->dyn_pixels = nbuf;
    ui->dyn_cap = need;
  }
  *out_w = w;
  *out_h = h;
  return ui->dyn_pixels;
}

static void add_stop(pause_layout *L, int kind, int extra_idx, int col, int x, int y, int w, int h) {
  if (L->stop_count >= MAX_PAUSE_STOPS) return;
  pause_stop *s = &L->stops[L->stop_count++];
  s->kind = kind;
  s->extra_idx = extra_idx;
  s->col = col;
  s->x = x;
  s->y = y;
  s->w = w;
  s->h = h;
}

static void compute_layout(const dp_pause_ui *ui, pause_layout *L) {
  memset(L, 0, sizeof *L);
  L->w = (ui->vp_w > 0) ? ui->vp_w : DP_PAUSE_WIDTH;
  L->h = (ui->vp_h > 0) ? ui->vp_h : DP_PAUSE_HEIGHT;

  int pad_x = L->w >= 760 ? 32 : 14;
  int pad_y = L->h >= 500 ? 28 : 12;
  int max_sw = (ui->view == DP_PAUSE_VIEW_QUIT) ? 540 : 820;
  L->sheet_w = L->w - pad_x * 2;
  if (L->sheet_w > max_sw) L->sheet_w = max_sw;
  if (L->sheet_w < 280) L->sheet_w = L->w > 280 ? 280 : L->w;

  L->head_h = L->h >= 460 ? 54 : 46;
  L->foot_h = (ui->input_mode == DP_UI_INPUT_TOUCH) ? 14 : 38;

  L->two_col = (ui->view == DP_PAUSE_VIEW_SETTINGS && L->sheet_w >= 620) ? 1 : 0;
  int body_pad = L->sheet_w >= 560 ? 20 : 14;
  L->body_x = body_pad;
  L->body_w = L->sheet_w - body_pad * 2;

  if (ui->view == DP_PAUSE_VIEW_QUIT) {
    int y = 16;
    char note[256] = "We advise saving your progress in the game first, if you haven't already. Anything not saved will be lost.";
    (void)note;
    int warn_lines = L->body_w >= 380 ? 3 : 4;
    int warn_h = warn_lines * dp_font_line_height(DP_FONT_14) + (warn_lines - 1) * 4;
    y += warn_h + 16;
    add_stop(L, STOP_QUIT_BACK, -1, COL_LEFT, L->body_x, y, L->body_w, 42);
    y += 42 + 10;
    add_stop(L, STOP_QUIT_CONFIRM, -1, COL_LEFT, L->body_x, y, L->body_w, 42);
    y += 42 + 16;
    L->content_h = y;
  } else {
    int col_gap = 20;
    if (L->two_col) {
      L->left_w = (L->body_w - col_gap) / 2;
      L->right_w = L->body_w - col_gap - L->left_w;
      L->left_x = L->body_x;
      L->right_x = L->body_x + L->left_w + col_gap;
    } else {
      L->left_x = L->body_x;
      L->left_w = L->body_w;
      L->right_x = L->body_x;
      L->right_w = L->body_w;
    }

    int ly = 16;
    add_stop(L, STOP_RESUME, -1, COL_LEFT, L->left_x, ly, L->left_w, 42);
    ly += 42 + 10;
    add_stop(L, STOP_OPEN_QUIT, -1, COL_LEFT, L->left_x, ly, L->left_w, 42);
    ly += 42 + 12;

    if (ui->has_achievements) {
      add_stop(L, STOP_ACHIEVEMENTS, -1, COL_LEFT, L->left_x, ly, L->left_w, 48);
      ly += 48 + 10;
    }

    int row_h = 44;
    add_stop(L, STOP_CONTROLS, -1, COL_LEFT, L->left_x, ly, L->left_w, row_h);
    ly += row_h + 6;
    if (ui->has_viewer) {
      add_stop(L, STOP_VIEWER, -1, COL_LEFT, L->left_x, ly, L->left_w, row_h);
      ly += row_h + 6;
    }
    add_stop(L, STOP_REPORT, -1, COL_LEFT, L->left_x, ly, L->left_w, row_h);
    ly += row_h + 16;

    int ry = L->two_col ? 16 : ly;
    if (ui->extra_count > 0u) {
      ry += dp_font_line_height(DP_FONT_SM) + 8;
      for (uint32_t i = 0u; i < ui->extra_count; i++) {
        int eh = ui->extras[i].description[0] ? 52 : 42;
        add_stop(L, STOP_EXTRA, (int)i, COL_RIGHT, L->right_x, ry, L->right_w, eh);
        ry += eh + 6;
      }
      ry += 8;
    }

    ry += dp_font_line_height(DP_FONT_SM) + 8;
    add_stop(L, STOP_SOUND, -1, COL_RIGHT, L->right_x, ry, L->right_w, 42);
    ry += 42 + 6;
    add_stop(L, STOP_INT_SCALE, -1, COL_RIGHT, L->right_x, ry, L->right_w, 42);
    ry += 42 + 6;

    int op_h = 48;
    add_stop(L, STOP_OPACITY, -1, COL_RIGHT, L->right_x, ry, L->right_w, op_h);
    L->slider_w = 84;
    if (L->slider_w > L->right_w / 3) L->slider_w = L->right_w / 3;
    L->slider_h = 20;
    L->slider_x = L->right_x + L->right_w - 12 - L->slider_w;
    L->slider_y = ry + (op_h - L->slider_h) / 2;
    ry += op_h + 6;

    add_stop(L, STOP_LAUNCHER_SETTINGS, -1, COL_RIGHT, L->right_x, ry, L->right_w, 42);
    ry += 42 + 16;

    if (ui->note[0]) {
      ry += 24;
      if (!L->two_col) ly = ry;
    }

    L->content_h = (L->two_col && ly > ry) ? ly : ry;
  }

  int max_sh = L->h - pad_y * 2;
  int want_sh = L->head_h + L->content_h + L->foot_h;
  L->sheet_h = want_sh < max_sh ? want_sh : max_sh;
  if (L->sheet_h < L->head_h + L->foot_h + 80) L->sheet_h = L->head_h + L->foot_h + 80;
  if (L->sheet_h > L->h - 8) L->sheet_h = L->h - 8;

  L->sheet_x = (L->w - L->sheet_w) / 2;
  L->sheet_y = (L->h - L->sheet_h) / 2;
  L->body_y = L->sheet_y + L->head_h;
  L->body_h = L->sheet_h - L->head_h - L->foot_h;
  if (L->body_h < 40) L->body_h = 40;

  L->max_scroll = L->content_h > L->body_h ? (L->content_h - L->body_h) : 0;

  int hb_sz = 28;
  L->back_w = (ui->view == DP_PAUSE_VIEW_QUIT) ? hb_sz : 0;
  L->back_h = hb_sz;
  L->back_x = L->sheet_x + 14;
  L->back_y = L->sheet_y + (L->head_h - hb_sz) / 2;

  L->close_w = hb_sz;
  L->close_h = hb_sz;
  L->close_x = L->sheet_x + L->sheet_w - 14 - hb_sz;
  L->close_y = L->sheet_y + (L->head_h - hb_sz) / 2;
}

static void ensure_focus_visible(dp_pause_ui *ui, const pause_layout *L) {
  if (L->max_scroll <= 0 || ui->focus < 0 || ui->focus >= L->stop_count) {
    ui->scroll_top = 0;
    return;
  }
  const pause_stop *s = &L->stops[ui->focus];
  if (s->y - 8 < ui->scroll_top) {
    ui->scroll_top = s->y - 8;
  } else if (s->y + s->h + 8 > ui->scroll_top + L->body_h) {
    ui->scroll_top = s->y + s->h + 8 - L->body_h;
  }
  if (ui->scroll_top < 0) ui->scroll_top = 0;
  if (ui->scroll_top > L->max_scroll) ui->scroll_top = L->max_scroll;
}

static int box_blur_rgba(uint32_t *buf, int w, int h, int radius) {
  if (!buf || w <= 0 || h <= 0 || radius <= 0) return 1;
  uint32_t *tmp = (uint32_t *)malloc((size_t)w * (size_t)h * sizeof(uint32_t));
  if (!tmp) return 0;

  /* Horizontal pass */
  for (int y = 0; y < h; y++) {
    uint32_t *src = buf + (size_t)y * (size_t)w;
    uint32_t *dst = tmp + (size_t)y * (size_t)w;
    for (int x = 0; x < w; x++) {
      int x0 = x - radius;
      int x1 = x + radius;
      if (x0 < 0) x0 = 0;
      if (x1 >= w) x1 = w - 1;
      uint32_t sr = 0u, sg = 0u, sb = 0u;
      uint32_t cnt = (uint32_t)(x1 - x0 + 1);
      for (int sx = x0; sx <= x1; sx++) {
        uint32_t p = src[sx];
        sr += p & 0xFFu;
        sg += (p >> 8) & 0xFFu;
        sb += (p >> 16) & 0xFFu;
      }
      dst[x] = 0xFF000000u | ((sb / cnt) << 16) | ((sg / cnt) << 8) | (sr / cnt);
    }
  }

  /* Vertical pass */
  for (int x = 0; x < w; x++) {
    for (int y = 0; y < h; y++) {
      int y0 = y - radius;
      int y1 = y + radius;
      if (y0 < 0) y0 = 0;
      if (y1 >= h) y1 = h - 1;
      uint32_t sr = 0u, sg = 0u, sb = 0u;
      uint32_t cnt = (uint32_t)(y1 - y0 + 1);
      for (int sy = y0; sy <= y1; sy++) {
        uint32_t p = tmp[(size_t)sy * (size_t)w + (size_t)x];
        sr += p & 0xFFu;
        sg += (p >> 8) & 0xFFu;
        sb += (p >> 16) & 0xFFu;
      }
      buf[(size_t)y * (size_t)w + (size_t)x] =
        0xFF000000u | ((sb / cnt) << 16) | ((sg / cnt) << 8) | (sr / cnt);
    }
  }

  free(tmp);
  return 1;
}

static void ensure_backdrop(dp_pause_ui *ui, int w, int h, const dp_theme_palette *pal) {
  int need = w * h;
  if (ui->bg_valid && ui->bg_cache && ui->bg_w == w && ui->bg_h == h &&
      ui->bg_mode == (int)ui->theme_mode && ui->bg_int_scale == ui->integer_scale) {
    return;
  }
  if (!ui->bg_cache || ui->bg_w * ui->bg_h < need) {
    uint32_t *nbuf = (uint32_t *)realloc(ui->bg_cache, (size_t)need * sizeof(uint32_t));
    if (!nbuf) return;
    ui->bg_cache = nbuf;
  }
  ui->bg_w = w;
  ui->bg_h = h;
  ui->bg_mode = (int)ui->theme_mode;
  ui->bg_int_scale = ui->integer_scale;
  ui->bg_valid = 1;

  for (int i = 0; i < need; i++) ui->bg_cache[i] = pal->page;

  if (ui->game_bg && ui->game_w > 0 && ui->game_h > 0) {
    float sx = (float)w / (float)ui->game_w;
    float sy = (float)h / (float)ui->game_h;
    float k = sx < sy ? sx : sy;
    if (ui->integer_scale && k >= 1.0f) k = (float)(int)k;
    int dw = (int)((float)ui->game_w * k);
    int dh = (int)((float)ui->game_h * k);
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;
    int dx0 = (w - dw) / 2;
    int dy0 = (h - dh) / 2;

    for (int py = 0; py < h; py++) {
      for (int px = 0; px < w; px++) {
        uint32_t p = 0xFF000000u;
        if (px >= dx0 && px < dx0 + dw && py >= dy0 && py < dy0 + dh) {
          int gx = (int)(((long long)(px - dx0) * (long long)ui->game_w) / (long long)dw);
          int gy = (int)(((long long)(py - dy0) * (long long)ui->game_h) / (long long)dh);
          if (gx < 0) gx = 0;
          if (gx >= ui->game_w) gx = ui->game_w - 1;
          if (gy < 0) gy = 0;
          if (gy >= ui->game_h) gy = ui->game_h - 1;
          p = ui->game_bg[(size_t)gy * (size_t)ui->game_w + (size_t)gx];
        }
        /* Match filter: brightness(.7) before blurring */
        uint32_t r = ((p & 0xFFu) * 7u) / 10u;
        uint32_t g = (((p >> 8) & 0xFFu) * 7u) / 10u;
        uint32_t b = (((p >> 16) & 0xFFu) * 7u) / 10u;
        ui->bg_cache[(size_t)py * (size_t)w + (size_t)px] = 0xFF000000u | (b << 16) | (g << 8) | r;
      }
    }

    (void)box_blur_rgba(ui->bg_cache, w, h, 4);
    (void)box_blur_rgba(ui->bg_cache, w, h, 3);
    uint8_t veil_a = (ui->theme_mode == DP_THEME_MODE_DARK) ? 105u : 64u;
    for (int i = 0; i < need; i++) {
      ui->bg_cache[i] = blend_argb(ui->bg_cache[i], pal->page, veil_a);
    }
  }
}

void dp_pause_ui_init(dp_pause_ui *ui) {
  if (!ui) return;
  memset(ui, 0, sizeof *ui);
  ui->hover_x = -1;
  ui->hover_y = -1;
  ui->sound_on = 1;
  ui->touch_opacity = DP_TOUCH_OPACITY_DEFAULT;
  ui->theme_pref = DP_THEME_SYSTEM;
  ui->theme_mode = DP_THEME_MODE_LIGHT;
  ui->input_mode = DP_UI_INPUT_KEYS;
}

void dp_pause_ui_free(dp_pause_ui *ui) {
  if (!ui) return;
  free(ui->dyn_pixels);
  free(ui->game_bg);
  free(ui->bg_cache);
  ui->dyn_pixels = NULL;
  ui->dyn_cap = 0;
  ui->game_bg = NULL;
  ui->bg_cache = NULL;
  ui->game_w = 0;
  ui->game_h = 0;
  ui->bg_w = 0;
  ui->bg_h = 0;
  ui->bg_valid = 0;
}

void dp_pause_ui_set_viewport(dp_pause_ui *ui, int w, int h) {
  if (!ui) return;
  if (w < 320) w = 320;
  if (w > 3840) w = 3840;
  if (h < 240) h = 240;
  if (h > 2160) h = 2160;
  if (ui->vp_w != w || ui->vp_h != h) {
    ui->vp_w = w;
    ui->vp_h = h;
    ui->bg_valid = 0;
  }
}

void dp_pause_ui_set_game_frame(dp_pause_ui *ui, const uint32_t *pixels, int width, int height, int stride_pixels) {
  if (!ui || !pixels || width <= 0 || height <= 0) return;
  int stride = stride_pixels > 0 ? stride_pixels : width;
  size_t need = (size_t)width * (size_t)height;
  uint32_t *cp = (uint32_t *)realloc(ui->game_bg, need * sizeof(uint32_t));
  if (!cp) return;
  ui->game_bg = cp;
  ui->game_w = width;
  ui->game_h = height;
  for (int y = 0; y < height; y++) {
    memcpy(ui->game_bg + (size_t)y * (size_t)width, pixels + (size_t)y * (size_t)stride,
           (size_t)width * sizeof(uint32_t));
  }
  ui->bg_valid = 0;
}

void dp_pause_ui_set_extras(dp_pause_ui *ui, const dp_module_info *info, const dp_copies_state *copies) {
  if (!ui) return;
  ui->extra_count = 0u;
  if (!copies) return;
  const dp_module_info *mi = info ? info : copies->info;
  if (!mi || !mi->extras) return;
  uint32_t n = copies->extra_count;
  if (mi->extra_count < n) n = mi->extra_count;
  if (n > DP_CATALOG_MAX_EXTRAS) n = DP_CATALOG_MAX_EXTRAS;
  if (n > DP_COPIES_MAX_EXTRAS) n = DP_COPIES_MAX_EXTRAS;
  for (uint32_t i = 0u; i < n; i++) {
    const dp_extra_desc *ed = &mi->extras[i];
    dp_pause_extra_item *dst = &ui->extras[ui->extra_count++];
    const char *eid = (ed->id && ed->id[0]) ? ed->id : "";
    const char *ename = (ed->name && ed->name[0]) ? ed->name : eid;
    snprintf(dst->id, sizeof dst->id, "%s", eid);
    snprintf(dst->name, sizeof dst->name, "%s", ename);
    snprintf(dst->description, sizeof dst->description, "%s",
             (ed->description && ed->description[0]) ? ed->description : "");
    dst->available = dp_copies_extra_available(copies, i) ? 1 : 0;
    dst->enabled = copies->extra_enabled[i] ? 1 : 0;
  }
}

void dp_pause_ui_set_theme(dp_pause_ui *ui, dp_theme_pref pref, dp_theme_mode mode) {
  if (!ui) return;
  ui->theme_pref = pref;
  if (ui->theme_mode != mode) {
    ui->theme_mode = mode;
    ui->bg_valid = 0;
  }
}

void dp_pause_ui_set_input_mode(dp_pause_ui *ui, dp_ui_input_mode mode, int pad_connected) {
  if (!ui) return;
  ui->input_mode = mode;
  ui->pad_connected = pad_connected ? 1 : 0;
}

void dp_pause_ui_set_note(dp_pause_ui *ui, const char *note, int is_error) {
  if (!ui) return;
  snprintf(ui->note, sizeof ui->note, "%s", note ? note : "");
  ui->note_is_error = is_error ? 1 : 0;
  ui->note_ms = (note && note[0]) ? 4000u : 0u;
}

void dp_pause_ui_set_mouse(dp_pause_ui *ui, int mouse_x, int mouse_y, int mouse_down) {
  if (!ui) return;
  ui->hover_x = mouse_x;
  ui->hover_y = mouse_y;
  ui->mouse_down = mouse_down ? 1 : 0;
}

void dp_pause_ui_tick(dp_pause_ui *ui, uint32_t dt_ms) {
  if (!ui) return;
  if (ui->note[0] && ui->note_ms > 0u) {
    if (dt_ms >= ui->note_ms) {
      ui->note[0] = '\0';
      ui->note_ms = 0u;
    } else {
      ui->note_ms -= dt_ms;
    }
  }
}

int dp_pause_ui_scroll_wheel(dp_pause_ui *ui, int wheel_y) {
  if (!ui || wheel_y == 0) return 0;
  pause_layout L;
  compute_layout(ui, &L);
  if (L.max_scroll <= 0) return 0;
  int next = ui->scroll_top + (wheel_y < 0 ? 48 : -48);
  if (next < 0) next = 0;
  if (next > L.max_scroll) next = L.max_scroll;
  if (next == ui->scroll_top) return 0;
  ui->scroll_top = next;
  return 1;
}

static int activate_stop(dp_pause_ui *ui, const pause_stop *s, int *out_extra_idx) {
  switch (s->kind) {
    case STOP_RESUME: return DP_PAUSE_ACT_RESUME;
    case STOP_OPEN_QUIT:
      ui->return_focus = ui->focus;
      ui->view = DP_PAUSE_VIEW_QUIT;
      ui->focus = 0;
      ui->scroll_top = 0;
      return DP_PAUSE_ACT_NONE;
    case STOP_ACHIEVEMENTS: return DP_PAUSE_ACT_ACHIEVEMENTS;
    case STOP_CONTROLS: return DP_PAUSE_ACT_CONTROLS;
    case STOP_VIEWER: return DP_PAUSE_ACT_VIEWER;
    case STOP_REPORT: return DP_PAUSE_ACT_REPORT;
    case STOP_LAUNCHER_SETTINGS: return DP_PAUSE_ACT_LAUNCHER_SETTINGS;
    case STOP_EXTRA:
      if (out_extra_idx) *out_extra_idx = s->extra_idx;
      return DP_PAUSE_ACT_TOGGLE_EXTRA;
    case STOP_SOUND: return DP_PAUSE_ACT_TOGGLE_SOUND;
    case STOP_INT_SCALE: return DP_PAUSE_ACT_TOGGLE_INT_SCALE;
    case STOP_QUIT_BACK: return DP_PAUSE_ACT_RESUME;
    case STOP_QUIT_CONFIRM: return DP_PAUSE_ACT_QUIT;
    default: return DP_PAUSE_ACT_NONE;
  }
}

static int nearest_in_column(const pause_layout *L, int from_idx, int target_col) {
  const pause_stop *from = &L->stops[from_idx];
  int from_cy = from->y + from->h / 2;
  int best = -1;
  int best_dist = 0x7FFFFFFF;
  for (int i = 0; i < L->stop_count; i++) {
    if (L->stops[i].col != target_col) continue;
    int cy = L->stops[i].y + L->stops[i].h / 2;
    int d = cy >= from_cy ? (cy - from_cy) : (from_cy - cy);
    if (d < best_dist) {
      best_dist = d;
      best = i;
    }
  }
  return best;
}

int dp_pause_ui_step_input(
  dp_pause_ui *ui,
  uint32_t ui_keys,
  int sheet_toggle,
  int mouse_x,
  int mouse_y,
  int mouse_clicked,
  int *out_extra_idx
) {
  if (out_extra_idx) *out_extra_idx = -1;
  if (!ui) return DP_PAUSE_ACT_NONE;

  if (sheet_toggle) return DP_PAUSE_ACT_RESUME;

  pause_layout L;
  compute_layout(ui, &L);
  if (ui->focus < 0) ui->focus = 0;
  if (ui->focus >= L.stop_count) ui->focus = L.stop_count > 0 ? L.stop_count - 1 : 0;

  if (mouse_clicked) {
    ui->keyed = 0;
    if (!pt_in(mouse_x, mouse_y, L.sheet_x, L.sheet_y, L.sheet_w, L.sheet_h)) {
      return DP_PAUSE_ACT_RESUME;
    }
    if (pt_in(mouse_x, mouse_y, L.close_x, L.close_y, L.close_w, L.close_h)) {
      return DP_PAUSE_ACT_RESUME;
    }
    if (ui->view == DP_PAUSE_VIEW_QUIT && L.back_w > 0 &&
        pt_in(mouse_x, mouse_y, L.back_x, L.back_y, L.back_w, L.back_h)) {
      ui->view = DP_PAUSE_VIEW_SETTINGS;
      ui->focus = ui->return_focus;
      ui->scroll_top = 0;
      return DP_PAUSE_ACT_NONE;
    }
    if (mouse_x >= L.sheet_x && mouse_x < L.sheet_x + L.sheet_w &&
        mouse_y >= L.body_y && mouse_y < L.body_y + L.body_h) {
      int rel_x = mouse_x - L.sheet_x;
      int rel_y = mouse_y - L.body_y + ui->scroll_top;
      for (int i = 0; i < L.stop_count; i++) {
        const pause_stop *s = &L.stops[i];
        if (pt_in(rel_x, rel_y, s->x, s->y, s->w, s->h)) {
          ui->focus = i;
          if (s->kind == STOP_OPACITY) {
            int tx = L.slider_x;
            int tw = L.slider_w > 1 ? L.slider_w : 1;
            int rx = rel_x - tx;
            if (rx < 0) rx = 0;
            if (rx > tw) rx = tw;
            int pct = DP_TOUCH_OPACITY_MIN +
              ((rx * (DP_TOUCH_OPACITY_MAX - DP_TOUCH_OPACITY_MIN) + tw / 2) / tw);
            pct = ((pct + 2) / DP_TOUCH_OPACITY_STEP) * DP_TOUCH_OPACITY_STEP;
            pct = dp_touch_clamp_opacity(pct);
            if (pct != ui->touch_opacity) {
              ui->touch_opacity = pct;
              return DP_PAUSE_ACT_OPACITY;
            }
            return DP_PAUSE_ACT_NONE;
          }
          return activate_stop(ui, s, out_extra_idx);
        }
      }
    }
    return DP_PAUSE_ACT_NONE;
  }

  if (ui_keys != 0u) ui->keyed = 1;

  if (ui_keys & DP_UI_BACK) {
    if (ui->view == DP_PAUSE_VIEW_QUIT) {
      ui->view = DP_PAUSE_VIEW_SETTINGS;
      ui->focus = ui->return_focus;
      ui->scroll_top = 0;
      return DP_PAUSE_ACT_NONE;
    }
    return DP_PAUSE_ACT_RESUME;
  }

  if (L.stop_count <= 0) return DP_PAUSE_ACT_NONE;

  if (ui_keys & DP_UI_UP) {
    ui->focus = (ui->focus - 1 + L.stop_count) % L.stop_count;
    ensure_focus_visible(ui, &L);
    return DP_PAUSE_ACT_NONE;
  }
  if (ui_keys & DP_UI_DOWN) {
    ui->focus = (ui->focus + 1) % L.stop_count;
    ensure_focus_visible(ui, &L);
    return DP_PAUSE_ACT_NONE;
  }

  const pause_stop *cur = &L.stops[ui->focus];
  if (ui_keys & (DP_UI_LEFT | DP_UI_RIGHT)) {
    int delta = (ui_keys & DP_UI_LEFT) ? -1 : 1;
    if (cur->kind == STOP_OPACITY) {
      int next = dp_touch_clamp_opacity(ui->touch_opacity + delta * DP_TOUCH_OPACITY_STEP);
      if (next != ui->touch_opacity) {
        ui->touch_opacity = next;
        return DP_PAUSE_ACT_OPACITY;
      }
      return DP_PAUSE_ACT_NONE;
    }
    if (L.two_col) {
      int want_col = (delta > 0) ? COL_RIGHT : COL_LEFT;
      if (cur->col != want_col) {
        int nb = nearest_in_column(&L, ui->focus, want_col);
        if (nb >= 0) {
          ui->focus = nb;
          ensure_focus_visible(ui, &L);
        }
      }
    }
    return DP_PAUSE_ACT_NONE;
  }

  if (ui_keys & (DP_UI_ACTIVATE | DP_UI_ZOOM)) {
    if (cur->kind == STOP_OPACITY) return DP_PAUSE_ACT_NONE;
    return activate_stop(ui, cur, out_extra_idx);
  }

  return DP_PAUSE_ACT_NONE;
}

static void draw_play_triangle(uint32_t *fb, int w, int h, int x, int y, uint32_t rgba) {
  for (int col = 0; col < 5; col++) {
    int height = 9 - col * 2;
    if (height < 1) break;
    dp_ui_fill_rect(fb, w, h, x + col, y + col, 1, height, rgba);
  }
}

static void draw_leave_arrow(uint32_t *fb, int w, int h, int x, int y, uint32_t rgba) {
  static const uint8_t ROWS[9][9] = {
    { 0,0,0,0,0,0,0,0,0 },
    { 0,0,0,0,1,0,0,0,0 },
    { 0,0,0,1,0,0,0,0,0 },
    { 0,0,1,0,0,0,0,0,0 },
    { 0,1,1,1,1,1,1,1,0 },
    { 0,0,1,0,0,0,0,0,0 },
    { 0,0,0,1,0,0,0,0,0 },
    { 0,0,0,0,1,0,0,0,0 },
    { 0,0,0,0,0,0,0,0,0 }
  };
  for (int ry = 0; ry < 9; ry++) {
    for (int rx = 0; rx < 9; rx++) {
      if (ROWS[ry][rx]) dp_ui_fill_rect(fb, w, h, x + rx * 2, y + ry * 2, 2, 2, rgba);
    }
  }
}

static void draw_chevron(uint32_t *fb, int w, int h, int x, int y, uint32_t rgba) {
  dp_ui_fill_rect(fb, w, h, x, y, 2, 2, rgba);
  dp_ui_fill_rect(fb, w, h, x + 2, y + 2, 2, 2, rgba);
  dp_ui_fill_rect(fb, w, h, x + 4, y + 4, 2, 2, rgba);
  dp_ui_fill_rect(fb, w, h, x + 2, y + 6, 2, 2, rgba);
  dp_ui_fill_rect(fb, w, h, x, y + 8, 2, 2, rgba);
}

static void draw_paused_badge(uint32_t *fb, int w, int h, int right_x, int head_mid_y, const dp_theme_palette *pal) {
  const char *lbl = "Paused";
  int tw = dp_font_measure(DP_FONT_SM, lbl);
  int bw = 10 + 10 + 6 + tw + 10;
  int bh = 26;
  int bx = right_x - bw;
  int by = head_mid_y - bh / 2;
  dp_ui_draw_notched_box(fb, w, h, bx, by, bw, bh, pal->paper, pal->line, 2);
  dp_ui_fill_rect(fb, w, h, bx + 10, by + 8, 2, 10, pal->dim);
  dp_ui_fill_rect(fb, w, h, bx + 15, by + 8, 2, 10, pal->dim);
  int ty = by + (bh - dp_font_line_height(DP_FONT_SM)) / 2;
  dp_font_draw(fb, w, h, bx + 23, ty, DP_FONT_SM, pal->dim, lbl);
}

static void draw_footer(const dp_pause_ui *ui, const pause_layout *L, uint32_t *fb, const dp_theme_palette *pal) {
  int fy = L->sheet_y + L->sheet_h - L->foot_h;
  dp_ui_fill_rect(fb, L->w, L->h, L->sheet_x + 2, fy, L->sheet_w - 4, 2, pal->line);
  if (ui->input_mode == DP_UI_INPUT_TOUCH || L->foot_h < 28) return;

  typedef struct { const char *k; const char *label; } fhint;
  static const fhint KEY_HINTS[] = {
    { "Arrows", "Move" }, { "Z", "Pick" }, { "Esc", "Back" }, { "H", "Close" }
  };
  static const fhint PAD_HINTS[] = {
    { "D-pad", "Move" }, { "A", "Pick" }, { "B", "Back" }, { "View+Menu", "Close" }
  };
  const fhint *hints = (ui->input_mode == DP_UI_INPUT_PAD) ? PAD_HINTS : KEY_HINTS;
  int x = L->sheet_x + 16;
  int row_mid = fy + 2 + (L->foot_h - 2) / 2;
  int lh = dp_font_line_height(DP_FONT_SM);
  for (int i = 0; i < 4; i++) {
    int kw = dp_ui_key_width(hints[i].k);
    int lw = dp_font_measure(DP_FONT_SM, hints[i].label);
    if (x + kw + 6 + lw > L->sheet_x + L->sheet_w - 14) break;
    int ky = row_mid - 11;
    (void)dp_ui_draw_keycap(fb, L->w, L->h, x, ky, hints[i].k, pal, 0);
    x += kw + 6;
    dp_font_draw(fb, L->w, L->h, x, row_mid - lh / 2, DP_FONT_SM, pal->dim, hints[i].label);
    x += lw + 16;
  }
}

void dp_pause_ui_render(dp_pause_ui *ui, dp_frame *out_frame) {
  if (!ui || !out_frame) return;
  int w = 0, h = 0;
  uint32_t *fb = pause_fb(ui, &w, &h);
  const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);

  pause_layout L;
  compute_layout(ui, &L);
  if (ui->focus >= L.stop_count) ui->focus = L.stop_count > 0 ? L.stop_count - 1 : 0;

  ensure_backdrop(ui, w, h, pal);
  if (ui->bg_valid && ui->bg_cache && ui->bg_w == w && ui->bg_h == h) {
    memcpy(fb, ui->bg_cache, (size_t)w * (size_t)h * sizeof(uint32_t));
  } else {
    dp_ui_fill_rect(fb, w, h, 0, 0, w, h, pal->page);
  }

  /* Sheet container */
  dp_ui_draw_notched_box(fb, w, h, L.sheet_x, L.sheet_y, L.sheet_w, L.sheet_h, pal->paper, pal->line, 2);

  /* Header */
  dp_ui_fill_rect(fb, w, h, L.sheet_x + 2, L.sheet_y + L.head_h - 2, L.sheet_w - 4, 2, pal->line);
  int head_mid = L.sheet_y + (L.head_h - 2) / 2;
  int title_x = L.sheet_x + 18;
  if (ui->view == DP_PAUSE_VIEW_QUIT) {
    int bhov = pt_in(ui->hover_x, ui->hover_y, L.back_x, L.back_y, L.back_w, L.back_h);
    dp_ui_draw_notched_box(fb, w, h, L.back_x, L.back_y, L.back_w, L.back_h,
                           bhov ? pal->hover : pal->paper, bhov ? pal->sky : pal->line, 2);
    dp_ui_draw_pixel_icon_fit(fb, w, h, L.back_x + 7, L.back_y + 7, 14, 14, DP_ICON_BACK, pal->ink);
    title_x = L.back_x + L.back_w + 12;
  }

  const char *title = (ui->view == DP_PAUSE_VIEW_QUIT) ? "Are you sure you want to quit?" : "Settings";
  dp_font_style tstyle = (L.w >= 520 && dp_font_measure(DP_FONT_16, title) <= L.sheet_w - 200) ? DP_FONT_16 : DP_FONT_14;
  int chov = pt_in(ui->hover_x, ui->hover_y, L.close_x, L.close_y, L.close_w, L.close_h);
  dp_ui_draw_notched_box(fb, w, h, L.close_x, L.close_y, L.close_w, L.close_h,
                         chov ? pal->hover : pal->paper, chov ? pal->sky : pal->line, 2);
  dp_ui_draw_pixel_icon_fit(fb, w, h, L.close_x + 8, L.close_y + 8, 12, 12, DP_ICON_CLOSE, pal->ink);

  draw_paused_badge(fb, w, h, L.close_x - 10, head_mid, pal);
  int title_max = L.close_x - 105 - title_x;
  if (title_max > 24) {
    dp_font_draw_clipped(fb, w, h, title_x, head_mid - dp_font_line_height(tstyle) / 2,
                         title_max, tstyle, pal->ink, title);
  }

  /* Body */
  int clip_top = L.body_y;
  int clip_bot = L.body_y + L.body_h;

  if (ui->view == DP_PAUSE_VIEW_QUIT) {
    const char *warn = "We advise saving your progress in the game first, if you haven't already. Anything not saved will be lost.";
    int wy = L.body_y + 16 - ui->scroll_top;
    if (wy + 40 >= clip_top && wy < clip_bot) {
      (void)dp_font_draw_wrapped(fb, w, h, L.sheet_x + L.body_x, wy, L.body_w, 4, 4, DP_FONT_14, pal->dim, warn);
    }
  } else {
    if (ui->extra_count > 0u) {
      int lx = L.sheet_x + L.right_x;
      int ly = L.body_y + L.stops[0].y;
      /* Find first STOP_EXTRA y */
      for (int i = 0; i < L.stop_count; i++) {
        if (L.stops[i].kind == STOP_EXTRA) {
          ly = L.body_y + L.stops[i].y - dp_font_line_height(DP_FONT_SM) - 8 - ui->scroll_top;
          break;
        }
      }
      if (ly >= clip_top && ly + dp_font_line_height(DP_FONT_SM) <= clip_bot) {
        dp_font_draw(fb, w, h, lx, ly, DP_FONT_SM, pal->dim, "Extras");
      }
    }
    for (int i = 0; i < L.stop_count; i++) {
      if (L.stops[i].kind == STOP_SOUND) {
        int sy = L.body_y + L.stops[i].y - dp_font_line_height(DP_FONT_SM) - 8 - ui->scroll_top;
        if (sy >= clip_top && sy + dp_font_line_height(DP_FONT_SM) <= clip_bot) {
          dp_font_draw(fb, w, h, L.sheet_x + L.right_x, sy, DP_FONT_SM, pal->dim, "Display & Sound");
        }
        break;
      }
    }
  }

  for (int i = 0; i < L.stop_count; i++) {
    const pause_stop *s = &L.stops[i];
    int sx = L.sheet_x + s->x;
    int sy = L.body_y + s->y - ui->scroll_top;
    if (sy + s->h <= clip_top || sy >= clip_bot) continue;

    int hov = pt_in(ui->hover_x, ui->hover_y, sx, sy, s->w, s->h);
    int focused = (ui->keyed && ui->focus == i);

    if (s->kind == STOP_RESUME || s->kind == STOP_QUIT_BACK) {
      uint32_t bg = hov ? pal->act : pal->sky;
      uint32_t ink = hov ? pal->on_act : DP_TOK_RGBA(DP_TOK_LIGHT_INK);
      dp_ui_draw_notched_box(fb, w, h, sx, sy, s->w, s->h, bg, bg, 2);
      const char *lbl = "Back to the game";
      int tw = dp_font_measure(DP_FONT_15, lbl);
      int cx = sx + (s->w - (6 + 10 + tw)) / 2;
      draw_play_triangle(fb, w, h, cx, sy + (s->h - 9) / 2, ink);
      dp_font_draw(fb, w, h, cx + 16, sy + dp_font_line_top(DP_FONT_15, s->h), DP_FONT_15, ink, lbl);
    } else if (s->kind == STOP_OPEN_QUIT || s->kind == STOP_QUIT_CONFIRM) {
      dp_ui_draw_notched_box(fb, w, h, sx, sy, s->w, s->h, hov ? pal->hover : pal->paper,
                             hov ? pal->sky : pal->line, 2);
      const char *lbl = "Quit the game";
      int tw = dp_font_measure(DP_FONT_15, lbl);
      int cx = sx + (s->w - (18 + 10 + tw)) / 2;
      draw_leave_arrow(fb, w, h, cx, sy + (s->h - 18) / 2, pal->ink);
      dp_font_draw(fb, w, h, cx + 28, sy + dp_font_line_top(DP_FONT_15, s->h), DP_FONT_15, pal->ink, lbl);
    } else if (s->kind == STOP_ACHIEVEMENTS) {
      dp_ui_draw_notched_box(fb, w, h, sx, sy, s->w, s->h, hov ? pal->hover : pal->paper,
                             hov ? pal->sky : pal->line, 2);
      dp_ui_draw_trophy(fb, w, h, sx + 12, sy + (s->h - 20) / 2, 2, ui->earned_achievements > 0);
      dp_font_draw(fb, w, h, sx + 44, sy + dp_font_line_top(DP_FONT_15, s->h), DP_FONT_15, pal->ink, "Achievements");
      char cnt_buf[32];
      snprintf(cnt_buf, sizeof cnt_buf, "%d / %d", ui->earned_achievements, ui->total_achievements);
      int cw = dp_font_measure(DP_FONT_13_5, cnt_buf);
      dp_font_draw(fb, w, h, sx + s->w - 26 - cw, sy + dp_font_line_top(DP_FONT_13_5, s->h), DP_FONT_13_5, pal->dim, cnt_buf);
      draw_chevron(fb, w, h, sx + s->w - 18, sy + (s->h - 10) / 2, pal->dim);
    } else if (s->kind == STOP_CONTROLS || s->kind == STOP_VIEWER ||
               s->kind == STOP_REPORT || s->kind == STOP_LAUNCHER_SETTINGS) {
      dp_ui_draw_notched_box(fb, w, h, sx, sy, s->w, s->h, hov ? pal->hover : pal->paper,
                             hov ? pal->sky : pal->line, 2);
      const char *lbl = "Controls";
      dp_ui_icon_id icon = DP_ICON_PAD;
      if (s->kind == STOP_VIEWER) {
        lbl = "Asset viewer";
        icon = DP_ICON_SEARCH;
      } else if (s->kind == STOP_REPORT) {
        lbl = "Report a problem";
        icon = DP_ICON_INFO;
      } else if (s->kind == STOP_LAUNCHER_SETTINGS) {
        lbl = "Launcher settings";
        icon = DP_ICON_SETTINGS;
      }
      dp_ui_draw_pixel_icon_fit(fb, w, h, sx + 12, sy + (s->h - 16) / 2, 16, 16, icon, pal->ink);
      dp_font_draw_clipped(fb, w, h, sx + 38, sy + dp_font_line_top(DP_FONT_15, s->h),
                           s->w - 62, DP_FONT_15, pal->ink, lbl);
      draw_chevron(fb, w, h, sx + s->w - 18, sy + (s->h - 10) / 2, pal->dim);
    } else if (s->kind == STOP_EXTRA && s->extra_idx >= 0 && (uint32_t)s->extra_idx < ui->extra_count) {
      const dp_pause_extra_item *ex = &ui->extras[s->extra_idx];
      int avail = ex->available;
      dp_ui_draw_notched_box(fb, w, h, sx, sy, s->w, s->h,
                             (hov && avail) ? pal->hover : pal->paper,
                             (hov && avail) ? pal->sky : pal->line, 2);
      int sw_x = sx + s->w - 12 - 32;
      int sw_y = sy + (s->h - 16) / 2;
      dp_ui_draw_switch(fb, w, h, sw_x, sw_y, avail && ex->enabled, pal);
      int tw_max = sw_x - (sx + 12) - 8;
      if (ex->description[0]) {
        dp_font_draw_clipped(fb, w, h, sx + 12, sy + 7, tw_max, DP_FONT_14, avail ? pal->ink : pal->faint, ex->name);
        dp_font_draw_clipped(fb, w, h, sx + 12, sy + 27, tw_max, DP_FONT_SM,
                             avail ? pal->dim : pal->faint,
                             avail ? ex->description : "Requires optional copy");
      } else {
        dp_font_draw_clipped(fb, w, h, sx + 12, sy + dp_font_line_top(DP_FONT_14, s->h),
                             tw_max, DP_FONT_14, avail ? pal->ink : pal->faint, ex->name);
      }
    } else if (s->kind == STOP_SOUND || s->kind == STOP_INT_SCALE) {
      int on = (s->kind == STOP_SOUND) ? ui->sound_on : ui->integer_scale;
      const char *lbl = (s->kind == STOP_SOUND) ? "Sound" : "Integer scaling";
      dp_ui_draw_notched_box(fb, w, h, sx, sy, s->w, s->h, hov ? pal->hover : pal->paper,
                             hov ? pal->sky : pal->line, 2);
      int sw_x = sx + s->w - 12 - 32;
      int sw_y = sy + (s->h - 16) / 2;
      dp_ui_draw_switch(fb, w, h, sw_x, sw_y, on, pal);
      dp_font_draw_clipped(fb, w, h, sx + 12, sy + dp_font_line_top(DP_FONT_14, s->h),
                           sw_x - sx - 20, DP_FONT_14, pal->ink, lbl);
    } else if (s->kind == STOP_OPACITY) {
      dp_ui_draw_notched_box(fb, w, h, sx, sy, s->w, s->h, hov ? pal->hover : pal->paper,
                             hov ? pal->sky : pal->line, 2);
      int tx = L.sheet_x + L.slider_x;
      int ty = L.body_y + L.slider_y - ui->scroll_top;
      char pct_buf[16];
      snprintf(pct_buf, sizeof pct_buf, "%d%%", ui->touch_opacity);
      int pw = dp_font_measure(DP_FONT_SM, pct_buf);
      dp_font_draw(fb, w, h, tx - pw - 8, sy + dp_font_line_top(DP_FONT_SM, s->h), DP_FONT_SM, pal->dim, pct_buf);
      dp_font_draw_clipped(fb, w, h, sx + 12, sy + dp_font_line_top(DP_FONT_14, s->h),
                           tx - pw - 16 - (sx + 12), DP_FONT_14, pal->ink, "Button opacity");
      dp_ui_draw_notched_box(fb, w, h, tx, ty + 6, L.slider_w, 8, pal->hover, pal->line, 2);
      int fill_w = ((ui->touch_opacity - DP_TOUCH_OPACITY_MIN) * (L.slider_w - 4)) /
                   (DP_TOUCH_OPACITY_MAX - DP_TOUCH_OPACITY_MIN);
      if (fill_w > 0) dp_ui_fill_rect(fb, w, h, tx + 2, ty + 8, fill_w, 4, pal->sky);
      int kx = tx + 2 + fill_w - 5;
      if (kx < tx) kx = tx;
      if (kx > tx + L.slider_w - 10) kx = tx + L.slider_w - 10;
      dp_ui_draw_notched_box(fb, w, h, kx, ty + 2, 10, 16, pal->blue, pal->blue, 2);
    }

    if (focused) {
      dp_ui_draw_outline(fb, w, h, sx, sy, s->w, s->h, 2, 2, pal->blue);
    }
  }

  if (ui->view == DP_PAUSE_VIEW_SETTINGS && ui->note[0]) {
    int ny = L.sheet_y + L.sheet_h - L.foot_h - 24;
    if (ny >= L.body_y) {
      dp_font_draw_clipped(fb, w, h, L.sheet_x + L.body_x, ny, L.body_w, DP_FONT_SM,
                           ui->note_is_error ? pal->err : pal->dim, ui->note);
    }
  }

  draw_footer(ui, &L, fb, pal);

  out_frame->pixels = fb;
  out_frame->width = w;
  out_frame->height = h;
  out_frame->stride_pixels = w;
}
