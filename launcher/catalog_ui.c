/*
 * Native-resolution Game Catalog screen matching dreamports.net
 * (drifting pixel-art labels background, 3-column 56px carousel top bar,
 * two-level Systems -> Games stage row, radial game glow, 2px notched frames,
 * Monocraft typography, WebP stills, corner cursor brackets, auto-width
 * nameplate, and quiet bottom corner buttons). Zero SDL3 headers.
 *
 * SPDX-License-Identifier: MIT
 */

#include "catalog_ui.h"
#include "font.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VISIBLE_EXTRAS 4
#define MAX_FILTER_CONSOLES 16
#define DP_NAVY_INK 0xFF38170Au /* #0a1738 in RGBA32 */

typedef struct console_entry {
  char id[24];
  char name[64];
  int count;
  int first_game_idx;
} console_entry;

typedef struct catalog_layout {
  int w, h;
  int top_h, bot_h;
  int card_w, card_h, bz, rise, cg, ca, card_step;
  int row_y, center_x;
  double d1, dn; /* how far the first neighbour's centre is from the middle, and each one after it */

  int btn_l_x, btn_l_y, btn_l_w, btn_l_h;
  int btn_r_x, btn_r_y, btn_r_w, btn_r_h;
  int tab0_x, tab0_y, tab0_w, tab0_h;
  int tab1_x, tab1_y, tab1_w, tab1_h;
  int tabs_x, tabs_y, tabs_w, tabs_h, tabs_step, tabs_fade;
  double tabs_ch;

  int search_x, search_y, search_w, search_h;
  int search_end_x, search_end_y, search_end_w, search_end_h;
  int btn_sound_x, btn_sound_y, btn_sound_w, btn_sound_h;
  int sound_key, pad_x, pad_w; /* whether the sound's key is drawn, and the controller's icon, 0 wide when not */

  int np_x, np_y, np_w, np_h;
  int np_key_w, np_text_x, np_text_y, np_text_w;
  int corner_y, corner_h;
  int btn_back_x, btn_back_w, show_back;
  int btn_set_x, btn_set_w;
  int btn_get_x, btn_get_w;
  int btn_troph_x, btn_troph_w, show_troph;
  int btn_find_x, btn_find_w;

  /* Inspect card action row geometry */
  int insp_x, insp_y, insp_w, insp_h;
  int insp_bx[6], insp_bw[6], insp_by, insp_bh;
  int insp_ex_x, insp_ex_y, insp_ex_w, insp_ex_step, insp_ex_h;
} catalog_layout;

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

static int ci_cmp_s(const char *a, const char *b) {
  const unsigned char *pa = (const unsigned char *)(a ? a : "");
  const unsigned char *pb = (const unsigned char *)(b ? b : "");
  while (*pa && *pb) {
    int ca = tolower(*pa);
    int cb = tolower(*pb);
    if (ca != cb) return ca - cb;
    pa++;
    pb++;
  }
  return (int)*pa - (int)*pb;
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

static const char *canonical_console_name(const char *id, const char *fallback) {
  if (id && id[0]) {
    if (ci_eq_s(id, "nes")) return "NES";
    if (ci_eq_s(id, "snes")) return "Super NES";
    if (ci_eq_s(id, "gb")) return "Game Boy";
    if (ci_eq_s(id, "gbc")) return "Game Boy Color";
    if (ci_eq_s(id, "gba")) return "Game Boy Advance";
    if (ci_eq_s(id, "nds")) return "Nintendo DS";
    if (ci_eq_s(id, "md")) return "Mega Drive";
    if (ci_eq_s(id, "n64")) return "Nintendo 64";
    if (ci_eq_s(id, "gamecube")) return "GameCube";
    if (ci_eq_s(id, "ps1")) return "PlayStation";
    if (ci_eq_s(id, "ps2")) return "PlayStation 2";
    if (ci_eq_s(id, "psp")) return "PSP";
  }
  if (fallback && fallback[0]) return fallback;
  return (id && id[0]) ? id : "Console";
}

static int collect_systems(
  const dp_catalog *cat,
  int early_on,
  console_entry out[MAX_FILTER_CONSOLES]
) {
  int n = 0;
  if (!cat) return 0;
  for (uint32_t i = 0u; i < cat->count; i++) {
    const dp_catalog_game *g = &cat->games[i];
    if (g->is_early && !early_on) continue;
    const char *cid = g->console_id[0] ? g->console_id : g->platform;
    if (!cid || !cid[0]) cid = "other";

    int found = -1;
    for (int j = 0; j < n; j++) {
      if (ci_eq_s(out[j].id, cid)) {
        found = j;
        break;
      }
    }
    if (found >= 0) {
      out[found].count++;
    } else if (n < MAX_FILTER_CONSOLES) {
      memset(&out[n], 0, sizeof out[n]);
      snprintf(out[n].id, sizeof out[n].id, "%.23s", cid);
      const char *disp = canonical_console_name(cid, g->platform);
      snprintf(out[n].name, sizeof out[n].name, "%.63s", disp);
      out[n].count = 1;
      out[n].first_game_idx = (int)i;
      n++;
    }
  }
  for (int i = 0; i < n; i++) {
    for (int j = i + 1; j < n; j++) {
      if (ci_cmp_s(out[j].name, out[i].name) < 0) {
        console_entry tmp = out[i];
        out[i] = out[j];
        out[j] = tmp;
      }
    }
  }
  return n;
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
    if (ui->tab_idx == 0 && !ui->search_query[0] && ui->filter_console[0] &&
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

static int is_at_systems_level(
  const dp_catalog_ui *ui,
  const dp_catalog *cat,
  console_entry systems[MAX_FILTER_CONSOLES],
  int *out_sys_count
) {
  int sc = collect_systems(cat, ui->early_dreamports, systems);
  if (out_sys_count) *out_sys_count = sc;
  return ui->pane == DP_CATALOG_VIEW_ROW &&
         ui->tab_idx == 0 &&
         !ui->in_system_view &&
         sc >= 2 &&
         !ui->search_active &&
         !ui->search_query[0] &&
         !ui->filter_console[0];
}

static void canvas_dims(const dp_catalog_ui *ui, uint32_t **out_fb, int *out_w, int *out_h) {
  int use_dyn = (ui && ui->dyn_pixels && ui->canvas_w > 0 && ui->canvas_h > 0);
  if (out_fb) *out_fb = use_dyn ? ui->dyn_pixels : ((dp_catalog_ui *)ui)->pixels;
  if (out_w) *out_w = use_dyn ? ui->canvas_w : DP_CATALOG_WIDTH;
  if (out_h) *out_h = use_dyn ? ui->canvas_h : DP_CATALOG_HEIGHT;
}

static void format_nameplate_text(
  const dp_catalog_ui *ui,
  const dp_catalog *cat,
  const console_entry *systems,
  int sys_count,
  int at_sys,
  const int *vis,
  int vis_count,
  char *l1, size_t l1_sz,
  char *l2, size_t l2_sz,
  char *l3, size_t l3_sz
) {
  l1[0] = '\0';
  l2[0] = '\0';
  l3[0] = '\0';

  if (at_sys && sys_count > 0) {
    int idx = ui->sys_sel;
    if (idx < 0 || idx >= sys_count) idx = 0;
    snprintf(l1, l1_sz, "%s", systems[idx].name);
    snprintf(l2, l2_sz, "%d Dreamport%s", systems[idx].count, systems[idx].count == 1 ? "" : "s");
    return;
  }
  if (vis_count <= 0 || !cat) {
    snprintf(l1, l1_sz, "%s", (!cat || cat->count == 0u) ? "Get Dreamports" : "No matches");
    return;
  }
  int vpos = find_visible_pos(vis, vis_count, ui->selected);
  const dp_catalog_game *g = &cat->games[vis[vpos]];
  snprintf(l1, l1_sz, "%.150s", g->title);
  if (g->year[0]) {
    snprintf(l2, l2_sz, "%.110s \xC2\xB7 %.31s", g->platform, g->year);
  } else {
    snprintf(l2, l2_sz, "%.150s", g->platform);
  }
  if (g->achievement_count > 0u) {
    const char *st = (g->achievement_status == DP_GAME_STATUS_MASTERED)
      ? " \xC2\xB7 Mastered"
      : ((g->achievement_status == DP_GAME_STATUS_BEATEN) ? " \xC2\xB7 Beaten" : "");
    snprintf(l3, l3_sz, "Trophies %u/%u%s",
             (unsigned)g->achievements_earned, (unsigned)g->achievement_count, st);
  }
}

/* A neighbour is drawn at this much of the chosen card's size (K in the site's launcher). */
#define SLOT_K 0.6

/* Math.round, as the site's launcher rounds its measures. */
static int js_round(double v) {
  double f = v + 0.5;
  int n = (int)f;
  return ((double)n > f) ? n - 1 : n;
}

/* bezel() and tileH() of the site's launcher: a tile is a 16:10 picture inside a frame. */
static int tile_bezel(double s) {
  int b = js_round(s * 0.028);
  return b < 4 ? 4 : b;
}

static int tile_height(double s) {
  int b = tile_bezel(s);
  return js_round((s - (double)(b * 2)) * 0.625 + (double)(b * 2));
}

/*
 * A corner button with no word on it, as wide as the site's (.corner.no-label): a 2px margin, 6px of
 * padding, its key, an 8px gap and a 15px icon.
 */
/* A key with its 2px margin each side (.key): 11px letters, 4px of padding each side, at least 20 wide. */
static int key_width(const char *key) {
  int kw = dp_font_measure(DP_FONT_11, key) + 8;
  if (kw < 20) kw = 20;
  return kw + 4;
}

#define CORNER_ICON 15

static int corner_width(const char *key) {
  return 2 + 6 + key_width(key) + 8 + CORNER_ICON + 6 + 2;
}

/* the sound's and the controller's icons, 13 high and as wide as their drawings make them (.status svg) */
#define SOUND_ICON_W 16
#define PAD_ICON_W 21
#define STATUS_ICON_H 13
/* the label's lines (.np-name, .np-detail) */
#define NP_NAME_LINE 18
#define NP_DETAIL_LINE 14

typedef struct slot_box {
  int x, y, w, h, bz;
} slot_box;

static void compute_layout(
  const dp_catalog_ui *ui,
  const dp_catalog *cat,
  catalog_layout *lay
) {
  memset(lay, 0, sizeof *lay);
  int w = 0, h = 0;
  canvas_dims(ui, NULL, &w, &h);
  lay->w = w;
  lay->h = h;
  /* The rows' measures: layout() of the site's launcher, one to one. */
  int narrow = w < 560;
  int phone = w < 640;
  lay->top_h = narrow ? 50 : 56;
  lay->bot_h = narrow ? 60 : 68;
  int stage_h = h - lay->top_h - lay->bot_h;
  double s = (double)w * (phone ? 0.68 : 0.34);
  /* a system's name stands over its Dreamports, so every row leaves that room over it */
  const int head = 28;
  while (s > 120.0 && tile_height(s) > stage_h - 110 - head) s -= 4.0;
  if (s < 120.0) s = 120.0;
  if (s > 560.0) s = 560.0;
  int cw = js_round(s);
  int ch = tile_height((double)cw);
  int bz = tile_bezel((double)cw);
  int cg = js_round((double)cw * 0.03);
  if (cg < 8) cg = 8;
  int ca = js_round((double)cw * 0.07);
  if (ca < 12) ca = 12;

  lay->card_w = cw;
  lay->card_h = ch;
  lay->bz = bz;
  lay->rise = js_round((double)cw * 0.02);
  lay->cg = cg;
  lay->ca = ca;
  double side = (double)cw * 0.06;
  if (side < 18.0) side = 18.0;
  double next = (double)cw * 0.05;
  if (next < 14.0) next = 14.0;
  lay->d1 = (double)cw / 2.0 + (double)cg + side + (SLOT_K * (double)cw) / 2.0;
  lay->dn = SLOT_K * (double)cw + next;
  /* the row's place is kept in pixels of one step to the first neighbour */
  lay->card_step = js_round(lay->d1);
  /* the cursor, the tile and the label under it, centred between the bars */
  int block = head + ch + cg * 2 + 16 + 42;
  lay->row_y = js_round((double)lay->top_h + (double)(stage_h - block) / 2.0 + (double)head + (double)cg +
                        (double)ch / 2.0 + (double)lay->rise);
  lay->center_x = (w - cw) / 2;

  /* Top bar geometry */
  int cx = w / 2;
  /*
   * The tabs stand on a ring measured in the width of one letter, as the font is monospaced (.tabs in the
   * site's styles): the ring, the step from one tab to the next, and how far in its outer edge fades.
   */
  double chw = dp_font_ch(DP_FONT_13_5);
  if (chw < 1.0) chw = 1.0;
  double ring = 35.0, step = 12.0, fade = 7.5;
  if (w <= 315) { ring = 27.0; step = 10.0; fade = 5.5; }
  else if (w <= 387) { ring = 31.0; step = 10.5; fade = 6.5; }
  lay->tabs_ch = chw;
  lay->tabs_w = js_round(ring * chw);
  lay->tabs_h = 44;
  lay->tabs_step = js_round(step * chw);
  lay->tabs_fade = js_round(fade * chw);
  lay->tabs_x = cx - lay->tabs_w / 2;
  lay->tabs_y = (lay->top_h - lay->tabs_h) / 2;

  lay->btn_l_w = 32;
  lay->btn_l_h = 26;
  lay->btn_l_x = lay->tabs_x - 8 - lay->btn_l_w;
  lay->btn_l_y = (lay->top_h - lay->btn_l_h) / 2;

  lay->btn_r_w = 32;
  lay->btn_r_h = 26;
  lay->btn_r_x = lay->tabs_x + lay->tabs_w + 8;
  lay->btn_r_y = lay->btn_l_y;

  int t0_w = dp_font_measure(DP_FONT_13_5_BOLD, "Dreamports") + 14;
  int t1_w = dp_font_measure(DP_FONT_13_5_BOLD, "All games") + 14;
  float slide = ui->tab_anim_offset;
  int shift = (int)(((float)(-ui->tab_idx) + slide) * (float)lay->tabs_step);
  lay->tab0_w = t0_w;
  lay->tab0_h = 34;
  lay->tab0_x = cx + shift - t0_w / 2;
  lay->tab0_y = lay->tabs_y + 5;

  lay->tab1_w = t1_w;
  lay->tab1_h = 34;
  lay->tab1_x = cx + shift + lay->tabs_step - t1_w / 2;
  lay->tab1_y = lay->tabs_y + 5;

  lay->search_w = w - 260;
  if (lay->search_w < 240) lay->search_w = 240;
  if (lay->search_w > 420) lay->search_w = 420;
  lay->search_h = 34;
  lay->search_x = cx - lay->search_w / 2;
  lay->search_y = (lay->top_h - lay->search_h) / 2;
  /* .search-end: its key, a 6px gap and an 11px cross, with 6px each side, 3px in from the field's edge */
  lay->search_end_w = 6 + key_width("Esc") + 6 + 11 + 6;
  lay->search_end_h = 24;
  lay->search_end_x = lay->search_x + lay->search_w - 2 - 3 - lay->search_end_w;
  lay->search_end_y = lay->search_y + (lay->search_h - lay->search_end_h) / 2;

  /*
   * .status: the sound's key, a 6px gap and its icon 13 high, with 8px each side, reaching 6px into the bar's
   * 18px of padding. With little room the key goes first, sooner beside a controller's icon, and then that icon.
   */
  lay->sound_key = !(w <= 519) && !(ui->pad_connected && w <= 619);
  lay->btn_sound_w = 8 + (lay->sound_key ? key_width("M") + 6 : 0) + SOUND_ICON_W + 8;
  lay->btn_sound_h = 30;
  lay->btn_sound_x = w - 12 - lay->btn_sound_w;
  lay->btn_sound_y = (lay->top_h - lay->btn_sound_h) / 2;
  lay->pad_w = (ui->pad_connected && w > 437) ? PAD_ICON_W : 0;
  lay->pad_x = lay->btn_sound_x - 4 - lay->pad_w;

  /* Auto-width Nameplate */
  console_entry systems[MAX_FILTER_CONSOLES];
  int sys_count = 0;
  int at_sys = is_at_systems_level(ui, cat, systems, &sys_count);
  int vis[256];
  int vis_count = collect_visible_games(ui, cat, vis, 256);

  char l1[160], l2[160], l3[160];
  format_nameplate_text(ui, cat, systems, sys_count, at_sys, vis, vis_count,
                      l1, sizeof l1, l2, sizeof l2, l3, sizeof l3);

  /*
   * .nameplate: as wide as what it holds and no wider than the window less 36, at least 42 high, with 5px over
   * and under, 8px before its key and 14px after its text, and 10px between the two. The name is 14px on an
   * 18px line and each line under it 11.5px on a 14px line, 1px apart. With nothing to open there is no key and
   * the text starts 14px in. Its frame is 2px outside all of that, as every frame is.
   */
  int tw1 = l1[0] ? dp_font_measure(DP_FONT_14, l1) : 0;
  int tw2 = l2[0] ? dp_font_measure(DP_FONT_11_5, l2) : 0;
  int tw3 = l3[0] ? dp_font_measure(DP_FONT_11_5, l3) : 0;
  int max_tw = tw1;
  if (tw2 > max_tw) max_tw = tw2;
  if (tw3 > max_tw) max_tw = tw3;

  int key_w = (!at_sys && vis_count == 0) ? 0 : key_width("Enter");
  int before = key_w ? 8 + key_w + 10 : 14;
  int box_w = before + max_tw + 14;
  if (box_w > w - 36) box_w = w - 36;
  int text_h = (l1[0] ? NP_NAME_LINE : 0);
  if (l2[0]) text_h += (text_h ? 1 : 0) + NP_DETAIL_LINE;
  if (l3[0]) text_h += (text_h ? 1 : 0) + NP_DETAIL_LINE;
  int box_h = 5 + text_h + 5;
  if (box_h < 42) box_h = 42;

  lay->np_w = box_w + 4;
  lay->np_h = box_h + 4;
  lay->np_x = cx - lay->np_w / 2;
  /* 16 under the cursor, which is its gap under the card's own bottom edge */
  lay->np_y = (lay->row_y - lay->rise - ch / 2) + ch + lay->cg + 16 - 2;
  lay->np_key_w = key_w;
  lay->np_text_x = lay->np_x + 2 + before;
  lay->np_text_y = lay->np_y + 2 + (box_h - text_h) / 2;
  lay->np_text_w = box_w - before - 14;

  /* Bottom corner buttons */
  lay->corner_h = 38;
  lay->corner_y = h - lay->bot_h + (lay->bot_h - lay->corner_h) / 2;
  lay->show_back = (ui->pane == DP_CATALOG_VIEW_INSPECT) ||
    (ui->pane == DP_CATALOG_VIEW_ROW && ui->tab_idx == 0 && sys_count >= 2 && ui->filter_console[0] != '\0' && !ui->search_active);
  int lx = 18;
  if (lay->show_back) {
    lay->btn_back_x = lx;
    lay->btn_back_w = corner_width("Esc");
    lx += lay->btn_back_w + 10;
  }
  lay->btn_set_x = lx;
  lay->btn_set_w = corner_width("S");
  lx += lay->btn_set_w + 10;
  lay->btn_get_x = lx;
  lay->btn_get_w = corner_width("G");

  int rx = w - 18;
  if (!ui->search_active) {
    lay->btn_find_w = corner_width("/");
    lay->btn_find_x = rx - lay->btn_find_w;
    rx -= lay->btn_find_w + 10;
  }
  lay->show_troph = (ui->pane == DP_CATALOG_VIEW_ROW && !at_sys && vis_count > 0);
  if (lay->show_troph) {
    lay->btn_troph_w = corner_width("T");
    lay->btn_troph_x = rx - lay->btn_troph_w;
  }

  /* Inspect card responsive geometry */
  int iw = (w >= 960) ? 840 : (w - 36);
  int ih = (h >= 580) ? 460 : (h - lay->top_h - lay->bot_h - 16);
  if (iw < 580) iw = w - 24;
  if (ih < 280) ih = h - lay->top_h - lay->bot_h - 8;
  lay->insp_w = iw;
  lay->insp_h = ih;
  lay->insp_x = (w - iw) / 2;
  lay->insp_y = lay->top_h + (h - lay->top_h - lay->bot_h - ih) / 2;
  int pad = 20;
  int thumb_h = (w >= 900) ? 150 : 114;
  lay->insp_by = lay->insp_y + pad + thumb_h + 16;
  lay->insp_bh = (w >= 900) ? 32 : 26;
  int b_gap = 8;
  int avail_w = iw - pad * 2 - b_gap * 5;
  int bw = avail_w / 6;
  for (int i = 0; i < 6; i++) {
    lay->insp_bx[i] = lay->insp_x + pad + i * (bw + b_gap);
    lay->insp_bw[i] = bw;
  }
  lay->insp_ex_x = lay->insp_x + pad;
  lay->insp_ex_w = iw - pad * 2;
  lay->insp_ex_y = lay->insp_by + lay->insp_bh + 32;
  lay->insp_ex_h = (w >= 900) ? 40 : 30;
  lay->insp_ex_step = lay->insp_ex_h + 6;
}

/*
 * Where slot `i` of a row is and how big, with the row's place at `cam_x`: place() and slotX() of the
 * site's launcher. The chosen one is whole and raised; a neighbour shrinks to SLOT_K as it leaves the middle.
 */
static void slot_place(const catalog_layout *lay, int i, float cam_x, slot_box *out) {
  double d = (double)i - (lay->card_step > 0 ? (double)cam_x / (double)lay->card_step : 0.0);
  double a = d < 0.0 ? -d : d;
  double sign = d < 0.0 ? -1.0 : 1.0;
  double x = a <= 1.0 ? sign * a * lay->d1 : sign * (lay->d1 + (a - 1.0) * lay->dn);
  double near = a < 1.0 ? a : 1.0;
  double k = 1.0 - (1.0 - SLOT_K) * near;
  double y = -(double)lay->rise * (1.0 - near);
  out->w = js_round((double)lay->card_w * k);
  out->h = js_round((double)lay->card_h * k);
  out->bz = js_round((double)lay->bz * k);
  if (out->bz < 2) out->bz = 2;
  /* the middle of the window is at w / 2, as the chosen card's own left edge has it */
  out->x = lay->center_x + js_round(x + (double)(lay->card_w - out->w) / 2.0);
  out->y = js_round((double)lay->row_y + y - (double)out->h / 2.0);
}

static void clamp_state(dp_catalog_ui *ui, const dp_catalog *cat) {
  console_entry systems[MAX_FILTER_CONSOLES];
  int sys_count = collect_systems(cat, ui->early_dreamports, systems);
  if (ui->sys_sel < 0) ui->sys_sel = 0;
  if (sys_count > 0 && ui->sys_sel >= sys_count) ui->sys_sel = 0;

  if (ui->in_system_view && ui->filter_console[0]) {
    int still_exists = 0;
    for (int i = 0; i < sys_count; i++) {
      if (ci_eq_s(systems[i].id, ui->filter_console)) {
        still_exists = 1;
        break;
      }
    }
    if (!still_exists) {
      ui->in_system_view = 0;
      ui->filter_console[0] = '\0';
    }
  }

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
  int vpos = find_visible_pos(vis, vis_count, ui->selected);
  ui->selected = vis[vpos];
  ui->list_scroll = vpos;

  int max_detail = 5 + (int)cat->games[ui->selected].extra_count;
  if (ui->detail_item < 0) ui->detail_item = 0;
  if (ui->detail_item > max_detail) ui->detail_item = max_detail;

  int max_ex_scroll = (int)cat->games[ui->selected].extra_count - VISIBLE_EXTRAS;
  if (max_ex_scroll < 0) max_ex_scroll = 0;
  if (ui->extra_scroll < 0) ui->extra_scroll = 0;
  if (ui->extra_scroll > max_ex_scroll) ui->extra_scroll = max_ex_scroll;
}

static uint32_t blend_over(uint32_t bg, uint32_t fg, uint8_t a) {
  if (a == 0u) return bg;
  if (a == 255u) return fg;
  uint32_t inv = 255u - (uint32_t)a;
  uint32_t r = (((fg & 0xFFu) * a) + ((bg & 0xFFu) * inv)) / 255u;
  uint32_t g = ((((fg >> 8) & 0xFFu) * a) + (((bg >> 8) & 0xFFu) * inv)) / 255u;
  uint32_t b = ((((fg >> 16) & 0xFFu) * a) + (((bg >> 16) & 0xFFu) * inv)) / 255u;
  return 0xFF000000u | (b << 16) | (g << 8) | r;
}

static uint32_t rgba_with_alpha(uint32_t rgba, uint8_t alpha) {
  uint32_t a = ((rgba >> 24) & 0xFFu) * (uint32_t)alpha / 255u;
  return (a << 24) | (rgba & 0x00FFFFFFu);
}

static int edge_opacity(int px, int w, int base_alpha) {
  /* the row fades away at the window's sides: 14% of it, 6% on a narrow one (.row's mask) */
  int fade = (w * (w <= 640 ? 6 : 14)) / 100;
  if (fade <= 1) return base_alpha;
  int dist = px < (w - 1 - px) ? px : (w - 1 - px);
  if (dist >= fade) return base_alpha;
  if (dist <= 0) return 0;
  return (base_alpha * dist) / fade;
}

static void draw_glow_halo(
  dp_catalog_ui *ui,
  uint32_t *fb,
  int w,
  int h,
  int cx,
  int cy,
  int rx,
  int ry,
  uint32_t glow_col,
  int max_alpha
) {
  if (rx <= 0 || ry <= 0 || max_alpha <= 0) return;
  if (rx * 2 + 1 > DP_CATALOG_GLOW_MAX_W) rx = (DP_CATALOG_GLOW_MAX_W - 1) / 2;
  if (ry * 2 + 1 > DP_CATALOG_GLOW_MAX_H) ry = (DP_CATALOG_GLOW_MAX_H - 1) / 2;
  int gw = rx * 2 + 1;
  int x0 = cx - rx; if (x0 < 0) x0 = 0;
  int y0 = cy - ry; if (y0 < 0) y0 = 0;
  int x1 = cx + rx; if (x1 >= w) x1 = w - 1;
  int y1 = cy + ry; if (y1 >= h) y1 = h - 1;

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
          float fall = 1.0f - d2;
          int a = (int)(fall * fall * (float)max_alpha);
          arow[ox + rx] = a > 0 ? (uint8_t)a : 0u;
        }
      }
    }
  }
  for (int y = y0; y <= y1; y++) {
    const uint8_t *arow = slot->alpha + (size_t)(y - (cy - ry)) * (size_t)gw;
    uint32_t *row = fb + (size_t)y * (size_t)w;
    for (int x = x0; x <= x1; x++) {
      uint8_t a = arow[x - (cx - rx)];
      if (a > 0u) row[x] = blend_over(row[x], glow_col, a);
    }
  }
}

static const dp_catalog_thumb_slot *get_cached_thumb(
  dp_catalog_ui *ui,
  const dp_media_frame *src,
  int dw,
  int dh
) {
  if (!ui || !src || !src->pixels || dw <= 0 || dh <= 0 ||
      dw > DP_CATALOG_THUMB_MAX_W || dh > DP_CATALOG_THUMB_MAX_H) {
    return NULL;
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
        cand->corner_radius == 0) {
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
    slot->corner_radius = 0;
    for (int ry = 0; ry < dh; ry++) {
      int sy = (ry * src->height) / dh;
      if (sy >= src->height) sy = src->height - 1;
      const uint32_t *srow = src->pixels + (size_t)sy * (size_t)src->width;
      uint32_t *trow = slot->pixels + (size_t)ry * (size_t)dw;
      for (int rx = 0; rx < dw; rx++) {
        int sx = (rx * src->width) / dw;
        if (sx >= src->width) sx = src->width - 1;
        trow[rx] = srow[sx];
      }
    }
  }
  slot->last_used = ui->cache_tick;
  return slot;
}

static void blit_thumb_opacity(
  dp_catalog_ui *ui,
  uint32_t *fb,
  int fb_w,
  int fb_h,
  int dx,
  int dy,
  int dw,
  int dh,
  const dp_media_frame *src,
  int opacity
) {
  const dp_catalog_thumb_slot *slot = get_cached_thumb(ui, src, dw, dh);
  if (!slot) {
    dp_media_blit_scaled(fb, fb_w, fb_h, dx, dy, dw, dh, src, 0);
    return;
  }
  int x0 = dx < 0 ? 0 : dx;
  int y0 = dy < 0 ? 0 : dy;
  int x1 = dx + dw > fb_w ? fb_w : dx + dw;
  int y1 = dy + dh > fb_h ? fb_h : dy + dh;
  for (int y = y0; y < y1; y++) {
    const uint32_t *srow = slot->pixels + (size_t)(y - dy) * (size_t)dw;
    uint32_t *drow = fb + (size_t)y * (size_t)fb_w;
    for (int x = x0; x < x1; x++) {
      uint32_t sp = srow[x - dx];
      int eff_a = ((int)(sp >> 24) * opacity) / 255;
      if (eff_a <= 0) continue;
      if (eff_a >= 255) drow[x] = sp | 0xFF000000u;
      else drow[x] = blend_over(drow[x], sp, (uint8_t)eff_a);
    }
  }
}

static void draw_emblem_screen(
  uint32_t *fb,
  int fb_w,
  int fb_h,
  int sx,
  int sy,
  int sw,
  int sh,
  int opacity
) {
  /* Tile.astro .emblem gradient #bfe5ff -> #ecf7ff + centered pixel star. */
  for (int row = 0; row < sh; row++) {
    int ry = sy + row;
    if (ry < 0 || ry >= fb_h) continue;
    float t = (sh > 1) ? (float)row / (float)(sh - 1) : 0.0f;
    uint8_t r = (uint8_t)(191.0f + (236.0f - 191.0f) * t + 0.5f);
    uint8_t g = (uint8_t)(229.0f + (247.0f - 229.0f) * t + 0.5f);
    uint8_t b = 255u;
    uint32_t c = ((uint32_t)opacity << 24) | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
    dp_ui_blend_rect(fb, fb_w, fb_h, sx, ry, sw, 1, c);
  }
  static const uint8_t STAR_W[9] = { 1, 1, 3, 9, 7, 5, 7, 3, 1 };
  int scale = sw / 45;
  if (scale < 2) scale = 2;
  int cx = sx + sw / 2;
  int cy = sy + sh / 2 - (9 * scale) / 2;
  uint32_t sc = ((uint32_t)opacity << 24) | 0x00FFFFFFu;
  for (int row = 0; row < 9; row++) {
    int wpx = STAR_W[row] * scale;
    dp_ui_blend_rect(fb, fb_w, fb_h, cx - wpx / 2, cy + row * scale, wpx, scale, sc);
  }
}

static void draw_game_tile(
  dp_catalog_ui *ui,
  uint32_t *fb,
  const catalog_layout *lay,
  const dp_theme_palette *pal,
  const dp_catalog_game *g,
  const slot_box *box,
  int is_focused,
  int opacity
) {
  int cx = box->x;
  int cy = box->y;
  if (is_focused) {
    uint32_t accent = g->has_glow ? g->glow_rgba : pal->sky;
    int max_a = (int)(pal->glow_o * 255.0f + 0.5f);
    draw_glow_halo(ui, fb, lay->w, lay->h,
                   cx + box->w / 2, cy + box->h / 2,
                   (box->w * 4) / 5, (box->h * 4) / 5,
                   accent, max_a);
  }

  /* a neighbour is seen through, as the site's is: what is behind it shows */
  uint32_t border = rgba_with_alpha(pal->line, (uint8_t)opacity);
  uint32_t fill = rgba_with_alpha(pal->paper, (uint8_t)opacity);
  dp_ui_draw_notched_box(fb, lay->w, lay->h, cx, cy, box->w, box->h, fill, border, 2);

  int sx = cx + box->bz;
  int sy = cy + box->bz;
  int sw = box->w - box->bz * 2;
  int sh = box->h - box->bz * 2;

  if (g->preview.frame_count > 0u) {
    uint32_t fi = 0u;
    if (is_focused && ui->motion == DP_MOTION_FULL && g->preview.frame_count > 1u) {
      uint32_t d = g->preview.frame_delay_ms ? g->preview.frame_delay_ms : 110u;
      fi = (uint32_t)((ui->anim_ms / (uint64_t)d) % (uint64_t)g->preview.frame_count);
    }
    blit_thumb_opacity(ui, fb, lay->w, lay->h, sx, sy, sw, sh, &g->preview.frames[fi], opacity);

    if (is_focused && ui->motion == DP_MOTION_FULL && ui->wake_ms > 0u && ui->wake_ms < 420u) {
      float p = (float)ui->wake_ms / 420.0f;
      int band_h = sh / 5;
      int band_y = sy - band_h + (int)((float)(sh + band_h) * p);
      if (band_y + band_h > sy && band_y < sy + sh) {
        int y0 = band_y < sy ? sy : band_y;
        int y1 = band_y + band_h > sy + sh ? sy + sh : band_y + band_h;
        dp_ui_blend_rect(fb, lay->w, lay->h, sx, y0, sw, y1 - y0, 0x3CFFFFFFu);
      }
    }
  } else {
    draw_emblem_screen(fb, lay->w, lay->h, sx, sy, sw, sh, opacity);
  }
}

static void draw_system_tile(
  uint32_t *fb,
  const catalog_layout *lay,
  const dp_theme_palette *pal,
  const console_entry *sys,
  const slot_box *box,
  int opacity
) {
  int cx = box->x;
  int cy = box->y;
  uint32_t border = rgba_with_alpha(pal->line, (uint8_t)opacity);
  uint32_t fill = rgba_with_alpha(pal->paper, (uint8_t)opacity);
  dp_ui_draw_notched_box(fb, lay->w, lay->h, cx, cy, box->w, box->h, fill, border, 2);

  int sx = cx + box->bz;
  int sy = cy + box->bz;
  int sw = box->w - box->bz * 2;
  int sh = box->h - box->bz * 2;
  dp_ui_blend_rect(fb, lay->w, lay->h, sx, sy, sw, sh, rgba_with_alpha(pal->hollow, (uint8_t)opacity));

  int icon_sz = (sh * 78) / 100;
  int ix = sx + (sw - icon_sz) / 2;
  int iy = sy + (sh - icon_sz) / 2;
  if (!dp_ui_draw_system_icon_opacity(fb, lay->w, lay->h, ix, iy, icon_sz, sys->id, pal, opacity)) {
    int tw = dp_font_measure(DP_FONT_LG_BOLD, sys->name);
    dp_font_draw(fb, lay->w, lay->h, sx + (sw - tw) / 2, sy + (sh - dp_font_line_height(DP_FONT_LG_BOLD)) / 2,
                 DP_FONT_LG_BOLD, rgba_with_alpha(pal->blue, (uint8_t)opacity), sys->name);
  }
}

static void draw_corner_cursor(
  uint32_t *fb,
  int w,
  int h,
  const catalog_layout *lay,
  const dp_theme_palette *pal,
  dp_motion_pref motion,
  uint64_t anim_ms
) {
  int gap = lay->cg;
  if (motion == DP_MOTION_FULL && ((anim_ms / 1000u) & 1u)) gap += 2;
  int cx0 = lay->center_x - gap;
  int cy0 = (lay->row_y - lay->rise - lay->card_h / 2) - gap;
  int cw = lay->card_w + gap * 2;
  int ch = lay->card_h + gap * 2;
  int arm = lay->ca;
  int th = 4;
  uint32_t c = pal->blue;

  dp_ui_fill_rect(fb, w, h, cx0, cy0, arm, th, c);
  dp_ui_fill_rect(fb, w, h, cx0, cy0, th, arm, c);

  dp_ui_fill_rect(fb, w, h, cx0 + cw - arm, cy0, arm, th, c);
  dp_ui_fill_rect(fb, w, h, cx0 + cw - th, cy0, th, arm, c);

  dp_ui_fill_rect(fb, w, h, cx0, cy0 + ch - th, arm, th, c);
  dp_ui_fill_rect(fb, w, h, cx0, cy0 + ch - arm, th, arm, c);

  dp_ui_fill_rect(fb, w, h, cx0 + cw - arm, cy0 + ch - th, arm, th, c);
  dp_ui_fill_rect(fb, w, h, cx0 + cw - th, cy0 + ch - arm, th, arm, c);
}

/* A corner button's icon, 15 by 15 (.corner .c-icon), in the middle of the button's height. */
static void corner_icon(uint32_t *fb, const catalog_layout *lay, int x, dp_ui_icon_id icon, uint32_t col) {
  dp_ui_draw_pixel_icon_fit(fb, lay->w, lay->h, x, lay->corner_y + (lay->corner_h - CORNER_ICON) / 2,
                            CORNER_ICON, CORNER_ICON, icon, col);
}

static void render_topbar(
  const dp_catalog_ui *ui,
  const catalog_layout *lay,
  const dp_theme_palette *pal,
  uint32_t *fb
) {
  int mark_sz = 26;
  dp_mark_draw(fb, lay->w, lay->h, 20, (lay->top_h - mark_sz) / 2, mark_sz,
               ui->logo_pose, ui->logo_colour, ui->theme_mode, 1);

  if (ui->search_active) {
    dp_ui_draw_notched_box(fb, lay->w, lay->h, lay->search_x, lay->search_y,
                           lay->search_w, lay->search_h, pal->paper, pal->blue, 2);
    /* .search: 10px, a 13px glass, 8px, then the words at 13.5px */
    dp_ui_draw_pixel_icon_fit(fb, lay->w, lay->h, lay->search_x + 2 + 10,
                              lay->search_y + (lay->search_h - 13) / 2, 13, 13, DP_ICON_SEARCH, pal->dim);

    char qbuf[96];
    int has_q = ui->search_query[0] != '\0';
    if (has_q) {
      int blink = (ui->motion == DP_MOTION_CALM) || (((ui->anim_ms / 500u) & 1u) == 0u);
      snprintf(qbuf, sizeof qbuf, "%s%s", ui->search_query, blink ? "|" : "");
    } else {
      snprintf(qbuf, sizeof qbuf, "Search %s", ui->tab_idx == 1 ? "All games" : "Dreamports");
    }
    int ty = lay->search_y + (lay->search_h - dp_font_line_height(DP_FONT_13_5)) / 2;
    int qx = lay->search_x + 2 + 10 + 13 + 8;
    int max_qw = lay->search_end_x - qx - 8;
    dp_font_draw_clipped(fb, lay->w, lay->h, qx, ty, max_qw,
                         DP_FONT_13_5, has_q ? pal->ink : pal->dim, qbuf);

    int end_hov = point_in_box(ui->hover_x, ui->hover_y, lay->search_end_x, lay->search_end_y,
                               lay->search_end_w, lay->search_end_h);
    if (end_hov) {
      dp_ui_fill_rect(fb, lay->w, lay->h, lay->search_end_x, lay->search_end_y,
                      lay->search_end_w, lay->search_end_h, pal->hover);
    }
    int kw = dp_ui_draw_keycap(fb, lay->w, lay->h, lay->search_end_x + 6,
                               lay->search_end_y + (lay->search_end_h - 22) / 2, "Esc", pal, 0);
    dp_ui_draw_pixel_icon_fit(fb, lay->w, lay->h, lay->search_end_x + 6 + kw + 6,
                              lay->search_end_y + (lay->search_end_h - 11) / 2, 11, 11, DP_ICON_CLOSE,
                              end_hov ? pal->ink : pal->dim);
  } else {
    int l_hov = point_in_box(ui->hover_x, ui->hover_y, lay->btn_l_x, lay->btn_l_y, lay->btn_l_w, lay->btn_l_h);
    dp_ui_draw_notched_box(fb, lay->w, lay->h, lay->btn_l_x + 2, lay->btn_l_y + 2,
                           lay->btn_l_w - 4, lay->btn_l_h - 4,
                           l_hov ? pal->sky : pal->chip,
                           l_hov ? pal->sky : pal->chip, 2);
    int lw = dp_font_measure(DP_FONT_12_BOLD, "L");
    dp_font_draw(fb, lay->w, lay->h, lay->btn_l_x + (lay->btn_l_w - lw) / 2,
                 lay->btn_l_y + (lay->btn_l_h - dp_font_line_height(DP_FONT_12_BOLD)) / 2,
                 DP_FONT_12_BOLD, l_hov ? DP_NAVY_INK : pal->on_chip, "L");

    int r_hov = point_in_box(ui->hover_x, ui->hover_y, lay->btn_r_x, lay->btn_r_y, lay->btn_r_w, lay->btn_r_h);
    dp_ui_draw_notched_box(fb, lay->w, lay->h, lay->btn_r_x + 2, lay->btn_r_y + 2,
                           lay->btn_r_w - 4, lay->btn_r_h - 4,
                           r_hov ? pal->sky : pal->chip,
                           r_hov ? pal->sky : pal->chip, 2);
    int rw = dp_font_measure(DP_FONT_12_BOLD, "R");
    dp_font_draw(fb, lay->w, lay->h, lay->btn_r_x + (lay->btn_r_w - rw) / 2,
                 lay->btn_r_y + (lay->btn_r_h - dp_font_line_height(DP_FONT_12_BOLD)) / 2,
                 DP_FONT_12_BOLD, r_hov ? DP_NAVY_INK : pal->on_chip, "R");

    static const char *const TAB_NAMES[2] = { "Dreamports", "All games" };
    int tx[2] = { lay->tab0_x, lay->tab1_x };
    int tw_arr[2] = { lay->tab0_w, lay->tab1_w };
    int ty_arr[2] = { lay->tab0_y, lay->tab1_y };
    int th_arr[2] = { lay->tab0_h, lay->tab1_h };

    /* a tab fades letter by letter toward the ring's outer edge, and is gone past it (.tabs' mask) */
    int ring_l = lay->w / 2 - lay->tabs_w / 2;
    int ring_r = ring_l + lay->tabs_w;
    for (int t = 0; t < 2; t++) {
      int sel = (ui->tab_idx == t);
      dp_font_style fst = sel ? DP_FONT_13_5_BOLD : DP_FONT_13_5;
      int lbl_w = dp_font_measure(fst, TAB_NAMES[t]);
      int cx_t = tx[t] + tw_arr[t] / 2;
      int hov = point_in_box(ui->hover_x, ui->hover_y, tx[t], ty_arr[t], tw_arr[t], th_arr[t]);
      uint32_t ink = (sel || hov) ? pal->ink : pal->dim;
      int gx = cx_t - lbl_w / 2;
      int gy = ty_arr[t] + (th_arr[t] - dp_font_line_height(fst)) / 2;
      for (const char *c = TAB_NAMES[t]; *c; c++) {
        char one[2] = { *c, '\0' };
        int gw = dp_font_measure(fst, one);
        int mid = gx + gw / 2;
        int in = (mid - ring_l) < (ring_r - mid) ? (mid - ring_l) : (ring_r - mid);
        if (in > 0) {
          int alpha = (lay->tabs_fade > 0 && in < lay->tabs_fade) ? (255 * in) / lay->tabs_fade : 255;
          if (alpha > 0) dp_font_draw(fb, lay->w, lay->h, gx, gy, fst, rgba_with_alpha(ink, (uint8_t)alpha), one);
        }
        gx += gw;
      }
    }

    int mark_w = js_round((double)strlen(TAB_NAMES[ui->tab_idx]) * lay->tabs_ch) + 14;
    dp_ui_fill_rect(fb, lay->w, lay->h, lay->w / 2 - mark_w / 2, lay->tabs_y + lay->tabs_h - 11, mark_w, 4, pal->sky);
  }

  /* Right status: optional connected gamepad + [M speaker] menu sounds toggle */
  int snd_hov = point_in_box(ui->hover_x, ui->hover_y, lay->btn_sound_x, lay->btn_sound_y,
                             lay->btn_sound_w, lay->btn_sound_h);
  if (snd_hov) {
    dp_ui_fill_rect(fb, lay->w, lay->h, lay->btn_sound_x, lay->btn_sound_y,
                    lay->btn_sound_w, lay->btn_sound_h, pal->hover);
  }
  int sx = lay->btn_sound_x + 8;
  if (lay->sound_key) {
    sx += dp_ui_draw_keycap(fb, lay->w, lay->h, sx, lay->btn_sound_y + (lay->btn_sound_h - 22) / 2, "M", pal,
                            ui->sound_on) + 6;
  }
  dp_ui_draw_pixel_icon_fit(fb, lay->w, lay->h, sx, lay->btn_sound_y + (lay->btn_sound_h - STATUS_ICON_H) / 2,
                            SOUND_ICON_W, STATUS_ICON_H,
                            ui->sound_on ? DP_ICON_SOUND_ON : DP_ICON_SOUND_OFF,
                            ui->sound_on ? pal->ink : pal->dim);

  if (lay->pad_w > 0) {
    dp_ui_draw_pixel_icon_fit(fb, lay->w, lay->h, lay->pad_x, (lay->top_h - STATUS_ICON_H) / 2,
                              lay->pad_w, STATUS_ICON_H, DP_ICON_PAD, pal->ink);
  }
}

static void render_corners(
  const dp_catalog_ui *ui,
  const catalog_layout *lay,
  const dp_theme_palette *pal,
  uint32_t *fb
) {
  int ch = lay->corner_h;
  int cy = lay->corner_y;

  if (lay->show_back) {
    int hov = point_in_box(ui->hover_x, ui->hover_y, lay->btn_back_x, cy, lay->btn_back_w, ch);
    dp_ui_draw_notched_box(fb, lay->w, lay->h, lay->btn_back_x + 2, cy + 2,
                           lay->btn_back_w - 4, ch - 4, hov ? pal->hover : pal->paper, pal->line, 2);
    int kw = dp_ui_draw_keycap(fb, lay->w, lay->h, lay->btn_back_x + 8, cy + (ch - 22) / 2, "Esc", pal, 0);
    corner_icon(fb, lay, lay->btn_back_x + 8 + kw + 8, DP_ICON_BACK, pal->ink);
  }

  if (ui->pane == DP_CATALOG_VIEW_ROW) {
    {
      int hov = point_in_box(ui->hover_x, ui->hover_y, lay->btn_set_x, cy, lay->btn_set_w, ch);
      dp_ui_draw_notched_box(fb, lay->w, lay->h, lay->btn_set_x + 2, cy + 2,
                             lay->btn_set_w - 4, ch - 4, hov ? pal->hover : pal->paper, pal->line, 2);
      int kw = dp_ui_draw_keycap(fb, lay->w, lay->h, lay->btn_set_x + 8, cy + (ch - 22) / 2, "S", pal, 0);
      corner_icon(fb, lay, lay->btn_set_x + 8 + kw + 8, DP_ICON_SETTINGS, pal->ink);
    }

    {
      int hov = point_in_box(ui->hover_x, ui->hover_y, lay->btn_get_x, cy, lay->btn_get_w, ch);
      dp_ui_draw_notched_box(fb, lay->w, lay->h, lay->btn_get_x + 2, cy + 2,
                             lay->btn_get_w - 4, ch - 4, hov ? pal->hover : pal->paper, pal->line, 2);
      int kw = dp_ui_draw_keycap(fb, lay->w, lay->h, lay->btn_get_x + 8, cy + (ch - 22) / 2, "G", pal, 0);
      corner_icon(fb, lay, lay->btn_get_x + 8 + kw + 8, DP_ICON_GET, pal->ink);
    }

    if (lay->show_troph) {
      int hov = point_in_box(ui->hover_x, ui->hover_y, lay->btn_troph_x, cy, lay->btn_troph_w, ch);
      dp_ui_draw_notched_box(fb, lay->w, lay->h, lay->btn_troph_x + 2, cy + 2,
                             lay->btn_troph_w - 4, ch - 4, hov ? pal->hover : pal->paper, pal->line, 2);
      int kw = dp_ui_draw_keycap(fb, lay->w, lay->h, lay->btn_troph_x + 8, cy + (ch - 22) / 2, "T", pal, 0);
      corner_icon(fb, lay, lay->btn_troph_x + 8 + kw + 8, DP_ICON_TROPHY, pal->blue);
    }

    if (!ui->search_active && lay->btn_find_w > 0) {
      int hov = point_in_box(ui->hover_x, ui->hover_y, lay->btn_find_x, cy, lay->btn_find_w, ch);
      dp_ui_draw_notched_box(fb, lay->w, lay->h, lay->btn_find_x + 2, cy + 2,
                             lay->btn_find_w - 4, ch - 4, hov ? pal->hover : pal->paper, pal->line, 2);
      int kw = dp_ui_draw_keycap(fb, lay->w, lay->h, lay->btn_find_x + 8, cy + (ch - 22) / 2, "/", pal, 0);
      corner_icon(fb, lay, lay->btn_find_x + 8 + kw + 8, DP_ICON_SEARCH, pal->ink);
    }
  }
}

static void render_inspect_view(
  dp_catalog_ui *ui,
  const dp_catalog *cat,
  const catalog_layout *lay,
  const dp_theme_palette *pal,
  uint32_t *fb
) {
  const dp_catalog_game *g = &cat->games[ui->selected];
  dp_ui_draw_notched_box(fb, lay->w, lay->h, lay->insp_x, lay->insp_y,
                         lay->insp_w, lay->insp_h, pal->card, pal->line, 2);

  int pad = 20;
  int tw = (lay->w >= 900) ? 240 : 182;
  int th = (lay->w >= 900) ? 150 : 114;
  int tx = lay->insp_x + pad;
  int ty = lay->insp_y + pad;

  ui->card_rect_x = tx;
  ui->card_rect_y = ty;
  ui->card_rect_w = tw;
  ui->card_rect_h = th;

  dp_ui_draw_notched_box(fb, lay->w, lay->h, tx, ty, tw, th, pal->paper, pal->line, 2);
  if (g->preview.frame_count > 0u) {
    blit_thumb_opacity(ui, fb, lay->w, lay->h, tx + 4, ty + 4, tw - 8, th - 8,
                       &g->preview.frames[0], 255);
  } else {
    draw_emblem_screen(fb, lay->w, lay->h, tx + 4, ty + 4, tw - 8, th - 8, 255);
  }

  int mx = tx + tw + 20;
  int mw = lay->insp_x + lay->insp_w - pad - mx;
  int cy = ty;
  dp_font_draw_clipped(fb, lay->w, lay->h, mx, cy, mw, DP_FONT_LG_BOLD, pal->ink, g->title);
  cy += dp_font_line_height(DP_FONT_LG_BOLD) + 4;

  char meta[512];
  if (g->year[0] && g->developer[0]) {
    snprintf(meta, sizeof meta, "%s \xC2\xB7 %s \xC2\xB7 %s", g->platform, g->year, g->developer);
  } else if (g->year[0]) {
    snprintf(meta, sizeof meta, "%s \xC2\xB7 %s", g->platform, g->year);
  } else {
    snprintf(meta, sizeof meta, "%s", g->platform);
  }
  dp_font_draw_clipped(fb, lay->w, lay->h, mx, cy, mw, DP_FONT_SM, pal->dim, meta);
  cy += dp_font_line_height(DP_FONT_SM) + 8;

  if (g->summary[0]) {
    int used = dp_font_draw_wrapped(fb, lay->w, lay->h, mx, cy, mw, 2, 2, DP_FONT_MD, pal->ink, g->summary);
    cy += used + 8;
  }

  char copy_line[300];
  if (g->copies_ready) {
    snprintf(copy_line, sizeof copy_line, "Ready: %s", g->own_copy_confirm);
    dp_font_draw_clipped(fb, lay->w, lay->h, mx, cy, mw, DP_FONT_SM, pal->ok, copy_line);
  } else if (g->missing_copies[0]) {
    snprintf(copy_line, sizeof copy_line, "Copy needed: %s", g->missing_copies);
    dp_font_draw_clipped(fb, lay->w, lay->h, mx, cy, mw, DP_FONT_SM, pal->warn, copy_line);
  } else if (g->needs[0]) {
    snprintf(copy_line, sizeof copy_line, "Needs: %s", g->needs);
    dp_font_draw_clipped(fb, lay->w, lay->h, mx, cy, mw, DP_FONT_SM, pal->warn, copy_line);
  }
  cy += dp_font_line_height(DP_FONT_SM) + 4;

  if (g->achievement_count > 0u) {
    const char *st = (g->achievement_status == DP_GAME_STATUS_MASTERED)
      ? " (Mastered)"
      : ((g->achievement_status == DP_GAME_STATUS_BEATEN) ? " (Beaten)" : "");
    char tline[128];
    snprintf(tline, sizeof tline, "Trophies %u/%u%s",
             (unsigned)g->achievements_earned, (unsigned)g->achievement_count, st);
    dp_font_draw_clipped(fb, lay->w, lay->h, mx, cy, mw, DP_FONT_SM,
                         g->achievement_status != DP_GAME_STATUS_NONE ? pal->ok : pal->blue, tline);
  }

  const char *BLABELS[6] = {
    g->copies_ready ? "Play" : "Setup",
    "Copies",
    "Controls",
    "Trophies",
    "Assets",
    "Report"
  };
  for (int i = 0; i < 6; i++) {
    int foc = (ui->detail_item == i);
    int hov = point_in_box(ui->hover_x, ui->hover_y, lay->insp_bx[i], lay->insp_by, lay->insp_bw[i], lay->insp_bh);
    uint32_t bg = (i == 0 && g->copies_ready) ? pal->act : (hov ? pal->hover : pal->chip);
    uint32_t fg = (i == 0 && g->copies_ready) ? pal->on_act : pal->on_chip;
    uint32_t bd = foc ? pal->focus : ((i == 0 && g->copies_ready) ? pal->act : (hov ? pal->blue : pal->line));
    dp_ui_draw_notched_box(fb, lay->w, lay->h, lay->insp_bx[i], lay->insp_by,
                           lay->insp_bw[i], lay->insp_bh, bg, bd, 2);
    int btw = dp_font_measure(DP_FONT_SM, BLABELS[i]);
    int btx = lay->insp_bx[i] + (lay->insp_bw[i] - btw) / 2;
    if (btx < lay->insp_bx[i] + 4) btx = lay->insp_bx[i] + 4;
    dp_font_draw_clipped(fb, lay->w, lay->h, btx,
                         lay->insp_by + (lay->insp_bh - dp_font_line_height(DP_FONT_SM)) / 2,
                         lay->insp_bw[i] - 8, DP_FONT_SM, fg, BLABELS[i]);
  }

  dp_font_draw(fb, lay->w, lay->h, lay->insp_ex_x, lay->insp_by + lay->insp_bh + 12,
               DP_FONT_SM, pal->dim, "Extras");
  if (g->extra_count == 0u) {
    dp_font_draw(fb, lay->w, lay->h, lay->insp_ex_x, lay->insp_ex_y + 4,
                 DP_FONT_MD, pal->dim, "No extras available");
  } else {
    for (int row = 0; row < VISIBLE_EXTRAS; row++) {
      uint32_t eidx = (uint32_t)(ui->extra_scroll + row);
      if (eidx >= g->extra_count) break;
      int ey = lay->insp_ex_y + row * lay->insp_ex_step;
      if (ey + lay->insp_ex_h > lay->insp_y + lay->insp_h - 10) break;
      const dp_catalog_extra *ex = &g->extras[eidx];
      int foc = (ui->detail_item == 6 + (int)eidx);
      int hov = point_in_box(ui->hover_x, ui->hover_y, lay->insp_ex_x, ey, lay->insp_ex_w, lay->insp_ex_h);
      dp_ui_draw_notched_box(fb, lay->w, lay->h, lay->insp_ex_x, ey,
                             lay->insp_ex_w, lay->insp_ex_h,
                             ex->available ? (hov ? pal->hover : pal->paper) : pal->card_dim,
                             foc ? pal->focus : (hov ? pal->blue : pal->line), 2);
      dp_font_draw_clipped(fb, lay->w, lay->h, lay->insp_ex_x + 12, ey + 5,
                           lay->insp_ex_w - 84, DP_FONT_MD, pal->ink, ex->name);
      if (lay->insp_ex_h >= 36) {
        if (!ex->available && ex->needs_copy_label[0]) {
          char req[128];
          snprintf(req, sizeof req, "Needs %s", ex->needs_copy_label);
          dp_font_draw_clipped(fb, lay->w, lay->h, lay->insp_ex_x + 12, ey + 21,
                               lay->insp_ex_w - 84, DP_FONT_SM, pal->warn, req);
        } else if (ex->description[0]) {
          dp_font_draw_clipped(fb, lay->w, lay->h, lay->insp_ex_x + 12, ey + 21,
                               lay->insp_ex_w - 84, DP_FONT_SM, pal->dim, ex->description);
        }
      }
      int sw_x = lay->insp_ex_x + lay->insp_ex_w - 48;
      int sw_y = ey + (lay->insp_ex_h - 20) / 2;
      if (!ex->available) {
        dp_ui_draw_pixel_icon(fb, lay->w, lay->h, sw_x + 14, sw_y + 3, 2, DP_ICON_LOCK, pal->warn);
      } else {
        dp_ui_draw_switch(fb, lay->w, lay->h, sw_x, sw_y, ex->enabled, pal);
      }
    }
  }
}

void dp_catalog_ui_init(dp_catalog_ui *ui, const dp_catalog *cat) {
  if (!ui) return;
  memset(ui, 0, sizeof *ui);
  ui->prev_mouse_x = -1;
  ui->prev_mouse_y = -1;
  ui->hover_x = -1;
  ui->hover_y = -1;
  ui->last_sound = -1;
  ui->theme_pref = DP_THEME_SYSTEM;
  ui->theme_mode = DP_THEME_MODE_LIGHT;
  ui->motion = DP_MOTION_FULL;
  ui->logo_pose = DP_LOGO_POSE_LEAP;
  ui->logo_colour = DP_LOGO_COLOUR_DEEP;
  ui->canvas_w = DP_CATALOG_WIDTH;
  ui->canvas_h = DP_CATALOG_HEIGHT;
  ui->card_rect_x = (DP_CATALOG_WIDTH - 196) / 2;
  ui->card_rect_y = 64;
  ui->card_rect_w = 196;
  ui->card_rect_h = 126;
  clamp_state(ui, cat);
}

void dp_catalog_ui_free(dp_catalog_ui *ui) {
  if (!ui) return;
  free(ui->dyn_pixels);
  ui->dyn_pixels = NULL;
  ui->dyn_cap_px = 0;
  dp_ui_bg_cache_free(&ui->bg_cache);
  dp_labels_bg_destroy(ui->labels_bg);
  ui->labels_bg = NULL;
  ui->managed_allocs = 0;
}

void dp_catalog_ui_set_size(dp_catalog_ui *ui, int width, int height) {
  if (!ui) return;
  if (width < 320) width = 320;
  if (width > 3840) width = 3840;
  if (height < 240) height = 240;
  if (height > 2160) height = 2160;
  ui->managed_allocs = 1;
  if (ui->canvas_w == width && ui->canvas_h == height && (ui->dyn_pixels || (width == DP_CATALOG_WIDTH && height == DP_CATALOG_HEIGHT))) {
    return;
  }
  size_t need = (size_t)width * (size_t)height;
  if (width == DP_CATALOG_WIDTH && height == DP_CATALOG_HEIGHT && !ui->dyn_pixels) {
    ui->canvas_w = width;
    ui->canvas_h = height;
    return;
  }
  if ((int)need > ui->dyn_cap_px) {
    uint32_t *nbuf = (uint32_t *)realloc(ui->dyn_pixels, need * sizeof(uint32_t));
    if (!nbuf) return;
    ui->dyn_pixels = nbuf;
    ui->dyn_cap_px = (int)need;
  }
  ui->canvas_w = width;
  ui->canvas_h = height;
}

void dp_catalog_ui_set_status(dp_catalog_ui *ui, int sound_on, int pad_connected) {
  if (!ui) return;
  ui->sound_on = sound_on ? 1 : 0;
  ui->pad_connected = pad_connected ? 1 : 0;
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
    ui->tab_anim_offset = 0.0f;
  }
}

void dp_catalog_ui_tick(dp_catalog_ui *ui, const dp_catalog *cat, uint32_t dt_ms) {
  if (!ui) return;
  ui->anim_ms += (uint64_t)dt_ms;
  if (ui->wake_ms > 0u) {
    ui->wake_ms += dt_ms;
    if (ui->wake_ms >= 420u) ui->wake_ms = 0u;
  }
  if (ui->note[0] && ui->note_ms > 0u) {
    if (dt_ms >= ui->note_ms) {
      ui->note[0] = '\0';
      ui->note_ms = 0u;
    } else {
      ui->note_ms -= dt_ms;
    }
  }
  if (ui->tab_anim_offset != 0.0f) {
    if (ui->motion == DP_MOTION_CALM) {
      ui->tab_anim_offset = 0.0f;
    } else {
      float decay = 1.0f - (float)(dt_ms > 0u ? dt_ms : 16u) * 0.015f;
      if (decay < 0.0f) decay = 0.0f;
      ui->tab_anim_offset *= decay;
      if (ui->tab_anim_offset > -0.01f && ui->tab_anim_offset < 0.01f) ui->tab_anim_offset = 0.0f;
    }
  }

  if (ui->drag_active && ui->drag_moved) return;

  catalog_layout lay;
  compute_layout(ui, cat, &lay);
  console_entry systems[MAX_FILTER_CONSOLES];
  int sys_count = 0;
  int at_sys = is_at_systems_level(ui, cat, systems, &sys_count);
  int vpos = 0;
  if (at_sys) {
    vpos = (ui->sys_sel >= 0 && ui->sys_sel < sys_count) ? ui->sys_sel : 0;
  } else {
    int vis[256];
    int vis_count = collect_visible_games(ui, cat, vis, 256);
    vpos = find_visible_pos(vis, vis_count, ui->selected);
    if (vpos < 0) vpos = 0;
  }
  float target = (float)vpos * (float)lay.card_step;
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
  ui->note_ms = (note && note[0]) ? 3200u : 0u;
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

void dp_catalog_ui_render(dp_catalog_ui *ui, const dp_catalog *cat, dp_frame *out_frame) {
  if (!ui) return;
  clamp_state(ui, cat);

  uint32_t *fb = NULL;
  int W = 0, H = 0;
  canvas_dims(ui, &fb, &W, &H);

  catalog_layout lay;
  compute_layout(ui, cat, &lay);
  const dp_theme_palette *pal = dp_theme_palette_for(ui->theme_mode);

  if (ui->managed_allocs && !ui->labels_bg) {
    ui->labels_bg = dp_labels_bg_create();
  }
  if (ui->managed_allocs) {
    dp_labels_bg_draw(ui->labels_bg, fb, W, H, lay.card_w, pal, ui->theme_mode,
                      ui->motion, ui->anim_ms, ui->pane == DP_CATALOG_VIEW_ROW, &ui->bg_cache);
  } else {
    dp_ui_draw_page_bg(fb, W, H, pal, ui->theme_mode, NULL);
  }

  render_topbar(ui, &lay, pal, fb);

  console_entry systems[MAX_FILTER_CONSOLES];
  int sys_count = 0;
  int at_sys = is_at_systems_level(ui, cat, systems, &sys_count);
  int vis[256];
  int vis_count = collect_visible_games(ui, cat, vis, 256);

  if (ui->pane == DP_CATALOG_VIEW_INSPECT && vis_count > 0) {
    render_inspect_view(ui, cat, &lay, pal, fb);
  } else if (at_sys) {
    if (ui->motion == DP_MOTION_CALM && !(ui->drag_active && ui->drag_moved)) {
      ui->cam_x = (float)ui->sys_sel * (float)lay.card_step;
    }
    for (int pass = 0; pass < 2; pass++) {
      for (int si = 0; si < sys_count; si++) {
        int is_foc = (si == ui->sys_sel);
        if ((pass == 0 && is_foc) || (pass == 1 && !is_foc)) continue;
        slot_box box;
        slot_place(&lay, si, ui->cam_x, &box);
        if (box.x + box.w < -32 || box.x > W + 32) continue;
        int op = is_foc ? 255 : edge_opacity(box.x + box.w / 2, W, 140);
        if (op <= 0) continue;
        draw_system_tile(fb, &lay, pal, &systems[si], &box, op);
        if (is_foc) {
          ui->card_rect_x = box.x;
          ui->card_rect_y = box.y;
          ui->card_rect_w = box.w;
          ui->card_rect_h = box.h;
          draw_corner_cursor(fb, W, H, &lay, pal, ui->motion, ui->anim_ms);
        }
      }
    }
  } else if (vis_count == 0) {
    int cx = lay.center_x;
    int cy = lay.row_y - lay.rise - lay.card_h / 2;
    dp_ui_blend_rect(fb, W, H, cx, cy, lay.card_w, lay.card_h, pal->hollow);
    dp_ui_draw_dashed_rect(fb, W, H, cx, cy, lay.card_w, lay.card_h, 2, 6, pal->line);
    const char *msg = (!cat || cat->count == 0u) ? "No Dreamports yet" : "No matches";
    int mtw = dp_font_measure(DP_FONT_MD, msg);
    dp_font_draw(fb, W, H, cx + (lay.card_w - mtw) / 2,
                 cy + (lay.card_h - dp_font_line_height(DP_FONT_MD)) / 2,
                 DP_FONT_MD, pal->dim, msg);
    ui->card_rect_x = cx;
    ui->card_rect_y = cy;
    ui->card_rect_w = lay.card_w;
    ui->card_rect_h = lay.card_h;
  } else {
    int vpos = find_visible_pos(vis, vis_count, ui->selected);
    if (ui->motion == DP_MOTION_CALM && !(ui->drag_active && ui->drag_moved)) {
      ui->cam_x = (float)vpos * (float)lay.card_step;
    }

    if (ui->tab_idx == 0 && !ui->search_query[0]) {
      const char *hdr_cid = ui->filter_console[0] ? ui->filter_console
        : (sys_count > 0 ? systems[0].id : cat->games[vis[vpos]].console_id);
      const char *hdr_name = canonical_console_name(hdr_cid, cat->games[vis[vpos]].platform);
      int tw = dp_font_measure(DP_FONT_14_BOLD, hdr_name);
      int icon_sz = 22;
      int has_ico = dp_ui_has_system_icon(hdr_cid);
      int total_w = (has_ico ? icon_sz + 8 : 0) + tw;
      int hx = (W - total_w) / 2;
      int cur_top = lay.row_y - lay.rise - lay.card_h / 2 - lay.cg;
      int hy = cur_top - 8 - icon_sz;
      if (has_ico) {
        dp_ui_draw_system_icon(fb, W, H, hx, hy, icon_sz, hdr_cid, pal);
        hx += icon_sz + 8;
      }
      dp_font_draw(fb, W, H, hx, hy + (icon_sz - dp_font_line_height(DP_FONT_14_BOLD)) / 2,
                   DP_FONT_14_BOLD, pal->ink, hdr_name);
    }

    for (int pass = 0; pass < 2; pass++) {
      for (int vi = 0; vi < vis_count; vi++) {
        int is_foc = (vi == vpos);
        if ((pass == 0 && is_foc) || (pass == 1 && !is_foc)) continue;
        const dp_catalog_game *g = &cat->games[vis[vi]];
        slot_box box;
        slot_place(&lay, vi, ui->cam_x, &box);
        if (box.x + box.w < -32 || box.x > W + 32) continue;
        int op = is_foc ? 255 : edge_opacity(box.x + box.w / 2, W, 140);
        if (op <= 0) continue;
        draw_game_tile(ui, fb, &lay, pal, g, &box, is_foc, op);
        if (is_foc) {
          ui->card_rect_x = box.x;
          ui->card_rect_y = box.y;
          ui->card_rect_w = box.w;
          ui->card_rect_h = box.h;
          draw_corner_cursor(fb, W, H, &lay, pal, ui->motion, ui->anim_ms);
        }
      }
    }
  }

  /* Auto-width Nameplate under stage row */
  if (ui->pane == DP_CATALOG_VIEW_ROW) {
    char l1[160], l2[160], l3[160];
    format_nameplate_text(ui, cat, systems, sys_count, at_sys, vis, vis_count,
                          l1, sizeof l1, l2, sizeof l2, l3, sizeof l3);
    int hov = point_in_box(ui->hover_x, ui->hover_y, lay.np_x, lay.np_y, lay.np_w, lay.np_h);
    dp_ui_draw_notched_box(fb, W, H, lay.np_x + 2, lay.np_y + 2, lay.np_w - 4, lay.np_h - 4,
                           hov ? pal->hover : pal->paper, pal->line, 2);
    if (lay.np_key_w > 0) {
      dp_ui_draw_keycap(fb, W, H, lay.np_x + 2 + 8, lay.np_y + (lay.np_h - 22) / 2, "Enter", pal, 0);
    }
    /* each line's letters stand in the middle of its line's height */
    int tx = lay.np_text_x;
    int ty = lay.np_text_y;
    int max_np_tw = lay.np_text_w;
    if (l1[0]) {
      dp_font_draw_clipped(fb, W, H, tx, ty + (NP_NAME_LINE - dp_font_line_height(DP_FONT_14)) / 2, max_np_tw,
                           DP_FONT_14, lay.np_key_w > 0 ? pal->ink : pal->dim, l1);
      ty += NP_NAME_LINE + 1;
    }
    if (l2[0]) {
      dp_font_draw_clipped(fb, W, H, tx, ty + (NP_DETAIL_LINE - dp_font_line_height(DP_FONT_11_5)) / 2, max_np_tw,
                           DP_FONT_11_5, pal->dim, l2);
      ty += NP_DETAIL_LINE + 1;
    }
    if (l3[0]) {
      dp_font_draw_clipped(fb, W, H, tx, ty + (NP_DETAIL_LINE - dp_font_line_height(DP_FONT_11_5)) / 2, max_np_tw,
                           DP_FONT_11_5, pal->blue, l3);
    }
  }

  /* Quiet centered status note pill near top bar if active */
  const char *note_str = ui->note[0] ? ui->note : (cat && cat->warning_count > 0u ? cat->warnings[0] : "");
  int note_warn = (!ui->note[0] && cat && cat->warning_count > 0u);
  if (note_str[0]) {
    int ntw = dp_font_measure(DP_FONT_SM, note_str);
    int pw = ntw + 20;
    if (pw > W - 40) pw = W - 40;
    int ph = 24;
    int px = (W - pw) / 2;
    int py = lay.top_h + 6;
    uint32_t bd = ui->note_is_error ? pal->err : (note_warn ? pal->warn : pal->line);
    uint32_t fg = ui->note_is_error ? pal->err : (note_warn ? pal->warn : pal->ink);
    dp_ui_draw_notched_box(fb, W, H, px + 2, py + 2, pw - 4, ph - 4, pal->paper, bd, 2);
    dp_font_draw_clipped(fb, W, H, px + 10, py + (ph - dp_font_line_height(DP_FONT_SM)) / 2,
                         pw - 20, DP_FONT_SM, fg, note_str);
  }

  render_corners(ui, &lay, pal, fb);

  if (out_frame) {
    out_frame->pixels = fb;
    out_frame->width = W;
    out_frame->height = H;
    out_frame->stride_pixels = W;
  }
}

static void toggle_extra_action(
  dp_catalog_ui *ui,
  dp_catalog_game *g,
  int extra_idx,
  dp_profile *profile
) {
  if (!ui || !g || extra_idx < 0 || (uint32_t)extra_idx >= g->extra_count) return;
  char msg[256];
  if (dp_catalog_toggle_extra(g, (uint32_t)extra_idx, profile, msg, sizeof msg)) {
    ui->last_sound = DP_UI_SND_TOGGLE;
    dp_catalog_ui_set_note(ui, msg, 0);
  } else {
    ui->last_sound = DP_UI_SND_BACK;
    dp_catalog_ui_set_note(ui, msg[0] ? msg : "Extra unavailable.", 1);
  }
}

static void switch_carousel_tab(dp_catalog_ui *ui, const dp_catalog *cat, int next_tab) {
  if (next_tab == ui->tab_idx) return;
  int old = ui->tab_idx;
  ui->tab_idx = next_tab ? 1 : 0;
  ui->tab_anim_offset = (next_tab > old) ? 1.0f : -1.0f;
  ui->filter_idx = ui->tab_idx;
  ui->in_system_view = 0;
  ui->filter_console[0] = '\0';
  ui->pane = DP_CATALOG_VIEW_ROW;
  ui->cam_x = 0.0f;
  clamp_state(ui, cat);
  ui->last_sound = DP_UI_SND_MOVE;
}

static void cycle_tab_or_console(dp_catalog_ui *ui, const dp_catalog *cat) {
  console_entry systems[MAX_FILTER_CONSOLES];
  int sc = collect_systems(cat, ui->early_dreamports, systems);
  if (sc <= 0) {
    ui->filter_idx = 0;
    ui->in_system_view = 0;
    ui->filter_console[0] = '\0';
    return;
  }
  ui->tab_idx = 0;
  ui->filter_idx = (ui->filter_idx + 1) % (sc + 1);
  if (ui->filter_idx == 0) {
    ui->in_system_view = 0;
    ui->filter_console[0] = '\0';
  } else {
    ui->in_system_view = 1;
    snprintf(ui->filter_console, sizeof ui->filter_console, "%.23s", systems[ui->filter_idx - 1].id);
    ui->selected = systems[ui->filter_idx - 1].first_game_idx;
  }
  ui->pane = DP_CATALOG_VIEW_ROW;
  ui->cam_x = 0.0f;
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
  if (mouse_x >= 0 && mouse_y >= 0) {
    ui->hover_x = mouse_x;
    ui->hover_y = mouse_y;
  }

  clamp_state(ui, cat);
  catalog_layout lay;
  compute_layout(ui, cat, &lay);

  console_entry systems[MAX_FILTER_CONSOLES];
  int sys_count = 0;
  int at_sys = is_at_systems_level(ui, cat, systems, &sys_count);
  int vis[256];
  int vis_count = collect_visible_games(ui, cat, vis, 256);

  if (ui->search_active && (ui_keys & DP_UI_BACK)) {
    ui->search_active = 0;
    ui->search_query[0] = '\0';
    clamp_state(ui, cat);
    ui->last_sound = DP_UI_SND_BACK;
    return DP_CATALOG_ACT_NONE;
  }

  if (ui->search_active && (ui_keys & DP_UI_ACTIVATE)) {
    ui->search_active = 0;
    if (vis_count > 0) {
      ui->pane = DP_CATALOG_VIEW_INSPECT;
      ui->detail_item = 0;
      ui->last_sound = DP_UI_SND_SELECT;
      if (out_game_index) *out_game_index = ui->selected;
    }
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

  if (mouse_clicked && ui->search_active &&
      point_in_box(mouse_x, mouse_y, lay.search_end_x, lay.search_end_y, lay.search_end_w, lay.search_end_h)) {
    ui->search_active = 0;
    ui->search_query[0] = '\0';
    clamp_state(ui, cat);
    ui->last_sound = DP_UI_SND_BACK;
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
    if (!mouse_clicked) return DP_CATALOG_ACT_NONE;
  }

  /* Global shortcuts & top-bar/corner clicks */
  if (ui_keys & DP_UI_SOUND) {
    ui->last_sound = DP_UI_SND_TOGGLE;
    return DP_CATALOG_ACT_TOGGLE_SOUND;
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
    if (point_in_box(mouse_x, mouse_y, lay.btn_sound_x, lay.btn_sound_y, lay.btn_sound_w, lay.btn_sound_h)) {
      ui->last_sound = DP_UI_SND_TOGGLE;
      return DP_CATALOG_ACT_TOGGLE_SOUND;
    }
    if (!ui->search_active) {
      if (point_in_box(mouse_x, mouse_y, lay.btn_l_x, lay.btn_l_y, lay.btn_l_w, lay.btn_l_h)) {
        switch_carousel_tab(ui, cat, (ui->tab_idx + 1) % 2);
        return DP_CATALOG_ACT_NONE;
      }
      if (point_in_box(mouse_x, mouse_y, lay.btn_r_x, lay.btn_r_y, lay.btn_r_w, lay.btn_r_h)) {
        switch_carousel_tab(ui, cat, (ui->tab_idx + 1) % 2);
        return DP_CATALOG_ACT_NONE;
      }
      if (point_in_box(mouse_x, mouse_y, lay.tab0_x, lay.tab0_y, lay.tab0_w, lay.tab0_h)) {
        switch_carousel_tab(ui, cat, 0);
        return DP_CATALOG_ACT_NONE;
      }
      if (point_in_box(mouse_x, mouse_y, lay.tab1_x, lay.tab1_y, lay.tab1_w, lay.tab1_h)) {
        switch_carousel_tab(ui, cat, 1);
        return DP_CATALOG_ACT_NONE;
      }
    }

    if (lay.show_back && point_in_box(mouse_x, mouse_y, lay.btn_back_x, lay.corner_y, lay.btn_back_w, lay.corner_h)) {
      if (ui->pane == DP_CATALOG_VIEW_INSPECT) {
        ui->pane = DP_CATALOG_VIEW_ROW;
        dp_catalog_ui_set_note(ui, "", 0);
      } else {
        ui->in_system_view = 0;
        ui->filter_console[0] = '\0';
        ui->filter_idx = 0;
        ui->cam_x = (float)ui->sys_sel * (float)lay.card_step;
      }
      ui->last_sound = DP_UI_SND_BACK;
      return DP_CATALOG_ACT_NONE;
    }
    if (ui->pane == DP_CATALOG_VIEW_ROW) {
      if (point_in_box(mouse_x, mouse_y, lay.btn_set_x, lay.corner_y, lay.btn_set_w, lay.corner_h)) {
        if (vis_count > 0 && out_game_index) *out_game_index = ui->selected;
        ui->last_sound = DP_UI_SND_SELECT;
        return DP_CATALOG_ACT_SETTINGS;
      }
      if (point_in_box(mouse_x, mouse_y, lay.btn_get_x, lay.corner_y, lay.btn_get_w, lay.corner_h)) {
        ui->last_sound = DP_UI_SND_SELECT;
        return DP_CATALOG_ACT_GET_GAMES;
      }
      if (lay.show_troph && vis_count > 0 &&
          point_in_box(mouse_x, mouse_y, lay.btn_troph_x, lay.corner_y, lay.btn_troph_w, lay.corner_h)) {
        if (out_game_index) *out_game_index = ui->selected;
        ui->last_sound = DP_UI_SND_SELECT;
        return DP_CATALOG_ACT_ACHIEVEMENTS;
      }
      if (!ui->search_active && lay.btn_find_w > 0 &&
          point_in_box(mouse_x, mouse_y, lay.btn_find_x, lay.corner_y, lay.btn_find_w, lay.corner_h)) {
        ui->search_active = 1;
        ui->pane = DP_CATALOG_VIEW_ROW;
        ui->last_sound = DP_UI_SND_TOGGLE;
        return DP_CATALOG_ACT_NONE;
      }
    }
  }

  /* Two-level Systems row interaction */
  if (at_sys) {
    if (ui_keys & (DP_UI_PREV_PART | DP_UI_NEXT_PART)) {
      switch_carousel_tab(ui, cat, (ui->tab_idx + 1) % 2);
      return DP_CATALOG_ACT_NONE;
    }
    if (ui_keys & DP_UI_NEXT_PANE) {
      cycle_tab_or_console(ui, cat);
      return DP_CATALOG_ACT_NONE;
    }
    if (ui_keys & DP_UI_BACK) {
      ui->last_sound = DP_UI_SND_BACK;
      return DP_CATALOG_ACT_QUIT;
    }
    if (ui_keys & (DP_UI_LEFT | DP_UI_UP)) {
      ui->sys_sel = (ui->sys_sel + sys_count - 1) % sys_count;
      ui->selected = systems[ui->sys_sel].first_game_idx;
      ui->last_sound = DP_UI_SND_MOVE;
      return DP_CATALOG_ACT_NONE;
    }
    if (ui_keys & (DP_UI_RIGHT | DP_UI_DOWN)) {
      ui->sys_sel = (ui->sys_sel + 1) % sys_count;
      ui->selected = systems[ui->sys_sel].first_game_idx;
      ui->last_sound = DP_UI_SND_MOVE;
      return DP_CATALOG_ACT_NONE;
    }
    if (ui_keys & DP_UI_ACTIVATE) {
      ui->in_system_view = 1;
      snprintf(ui->filter_console, sizeof ui->filter_console, "%.23s", systems[ui->sys_sel].id);
      ui->selected = systems[ui->sys_sel].first_game_idx;
      ui->cam_x = 0.0f;
      ui->wake_ms = 1u;
      clamp_state(ui, cat);
      ui->last_sound = DP_UI_SND_SELECT;
      return DP_CATALOG_ACT_NONE;
    }
    if (mouse_clicked) {
      if (point_in_box(mouse_x, mouse_y, lay.np_x, lay.np_y, lay.np_w, lay.np_h)) {
        ui->in_system_view = 1;
        snprintf(ui->filter_console, sizeof ui->filter_console, "%.23s", systems[ui->sys_sel].id);
        ui->selected = systems[ui->sys_sel].first_game_idx;
        ui->cam_x = 0.0f;
        ui->wake_ms = 1u;
        clamp_state(ui, cat);
        ui->last_sound = DP_UI_SND_SELECT;
        return DP_CATALOG_ACT_NONE;
      }
      for (int si = 0; si < sys_count; si++) {
        slot_box box;
        slot_place(&lay, si, ui->cam_x, &box);
        if (point_in_box(mouse_x, mouse_y, box.x, box.y, box.w, box.h)) {
          if (si == ui->sys_sel) {
            ui->in_system_view = 1;
            snprintf(ui->filter_console, sizeof ui->filter_console, "%.23s", systems[si].id);
            ui->selected = systems[si].first_game_idx;
            ui->cam_x = 0.0f;
            ui->wake_ms = 1u;
            clamp_state(ui, cat);
            ui->last_sound = DP_UI_SND_SELECT;
          } else {
            ui->sys_sel = si;
            ui->selected = systems[si].first_game_idx;
            ui->last_sound = DP_UI_SND_MOVE;
          }
          return DP_CATALOG_ACT_NONE;
        }
      }
    }
    return DP_CATALOG_ACT_NONE;
  }

  if (vis_count == 0) {
    if (mouse_clicked &&
        (point_in_box(mouse_x, mouse_y, lay.center_x, lay.row_y - lay.rise - lay.card_h / 2, lay.card_w, lay.card_h) ||
         point_in_box(mouse_x, mouse_y, lay.np_x, lay.np_y, lay.np_w, lay.np_h))) {
      ui->last_sound = DP_UI_SND_SELECT;
      return DP_CATALOG_ACT_GET_GAMES;
    }
    if (ui_keys & (DP_UI_PREV_PART | DP_UI_NEXT_PART)) {
      switch_carousel_tab(ui, cat, (ui->tab_idx + 1) % 2);
      return DP_CATALOG_ACT_NONE;
    }
    if (ui_keys & DP_UI_BACK) return DP_CATALOG_ACT_QUIT;
    return DP_CATALOG_ACT_NONE;
  }

  int vpos = find_visible_pos(vis, vis_count, ui->selected);
  dp_catalog_game *g = &cat->games[ui->selected];
  if (out_game_index) *out_game_index = ui->selected;

  if (ui->pane == DP_CATALOG_VIEW_ROW) {
    if (ui_keys & (DP_UI_PREV_PART | DP_UI_NEXT_PART)) {
      switch_carousel_tab(ui, cat, (ui->tab_idx + 1) % 2);
      return DP_CATALOG_ACT_NONE;
    }
    if (ui_keys & DP_UI_NEXT_PANE) {
      cycle_tab_or_console(ui, cat);
      return DP_CATALOG_ACT_NONE;
    }

    if (mouse_clicked) {
      if (point_in_box(mouse_x, mouse_y, lay.np_x, lay.np_y, lay.np_w, lay.np_h)) {
        ui->pane = DP_CATALOG_VIEW_INSPECT;
        ui->detail_item = 0;
        ui->extra_scroll = 0;
        ui->last_sound = DP_UI_SND_SELECT;
        return DP_CATALOG_ACT_NONE;
      }
      for (int vi = 0; vi < vis_count; vi++) {
        slot_box box;
        slot_place(&lay, vi, ui->cam_x, &box);
        if (point_in_box(mouse_x, mouse_y, box.x, box.y, box.w, box.h)) {
          if (vi == vpos) {
            ui->pane = DP_CATALOG_VIEW_INSPECT;
            ui->detail_item = 0;
            ui->extra_scroll = 0;
            ui->last_sound = DP_UI_SND_SELECT;
          } else {
            ui->selected = vis[vi];
            ui->detail_item = 0;
            ui->extra_scroll = 0;
            ui->wake_ms = 1u;
            dp_catalog_ui_set_note(ui, "", 0);
            ui->last_sound = DP_UI_SND_MOVE;
          }
          return DP_CATALOG_ACT_NONE;
        }
      }
    }

    if (ui_keys & DP_UI_BACK) {
      if (ui->tab_idx == 0 && ui->in_system_view && sys_count >= 2) {
        ui->in_system_view = 0;
        ui->filter_console[0] = '\0';
        ui->filter_idx = 0;
        ui->cam_x = (float)ui->sys_sel * (float)lay.card_step;
        ui->last_sound = DP_UI_SND_BACK;
        return DP_CATALOG_ACT_NONE;
      }
      ui->last_sound = DP_UI_SND_BACK;
      return DP_CATALOG_ACT_QUIT;
    }
    if (ui_keys & (DP_UI_LEFT | DP_UI_UP)) {
      vpos = (vpos + vis_count - 1) % vis_count;
      ui->selected = vis[vpos];
      ui->detail_item = 0;
      ui->extra_scroll = 0;
      ui->wake_ms = 1u;
      dp_catalog_ui_set_note(ui, "", 0);
      ui->last_sound = DP_UI_SND_MOVE;
      return DP_CATALOG_ACT_NONE;
    }
    if (ui_keys & (DP_UI_RIGHT | DP_UI_DOWN)) {
      vpos = (vpos + 1) % vis_count;
      ui->selected = vis[vpos];
      ui->detail_item = 0;
      ui->extra_scroll = 0;
      ui->wake_ms = 1u;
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

  /* Inspect View interactions */
  if (mouse_clicked) {
    static const int B_ACTS[6] = {
      DP_CATALOG_ACT_PLAY, DP_CATALOG_ACT_COPIES, DP_CATALOG_ACT_CONTROLS,
      DP_CATALOG_ACT_ACHIEVEMENTS, DP_CATALOG_ACT_VIEWER, DP_CATALOG_ACT_REPORT
    };
    for (int i = 0; i < 6; i++) {
      if (point_in_box(mouse_x, mouse_y, lay.insp_bx[i], lay.insp_by, lay.insp_bw[i], lay.insp_bh)) {
        ui->detail_item = i;
        ui->last_sound = DP_UI_SND_SELECT;
        if (i == 0) return g->copies_ready ? DP_CATALOG_ACT_PLAY : DP_CATALOG_ACT_SETUP_TO_PLAY;
        return B_ACTS[i];
      }
    }
    for (int row = 0; row < VISIBLE_EXTRAS; row++) {
      uint32_t eidx = (uint32_t)(ui->extra_scroll + row);
      if (eidx >= g->extra_count) break;
      int ey = lay.insp_ex_y + row * lay.insp_ex_step;
      if (point_in_box(mouse_x, mouse_y, lay.insp_ex_x, ey, lay.insp_ex_w, lay.insp_ex_h)) {
        ui->detail_item = 6 + (int)eidx;
        toggle_extra_action(ui, g, (int)eidx, profile);
        return DP_CATALOG_ACT_NONE;
      }
    }
  }

  if (ui_keys & DP_UI_BACK) {
    ui->pane = DP_CATALOG_VIEW_ROW;
    dp_catalog_ui_set_note(ui, "", 0);
    ui->last_sound = DP_UI_SND_BACK;
    return DP_CATALOG_ACT_NONE;
  }
  int max_detail = 5 + (int)g->extra_count;
  if (ui_keys & DP_UI_LEFT) {
    if (ui->detail_item <= 5) ui->detail_item = (ui->detail_item + 5) % 6;
    else ui->detail_item = 0;
    ui->last_sound = DP_UI_SND_MOVE;
    return DP_CATALOG_ACT_NONE;
  }
  if (ui_keys & DP_UI_RIGHT) {
    if (ui->detail_item <= 5) ui->detail_item = (ui->detail_item + 1) % 6;
    else ui->detail_item = 5;
    ui->last_sound = DP_UI_SND_MOVE;
    return DP_CATALOG_ACT_NONE;
  }
  if (ui_keys & DP_UI_UP) {
    if (ui->detail_item <= 5) ui->detail_item = max_detail;
    else ui->detail_item--;
    if (ui->detail_item >= 6) {
      int ex = ui->detail_item - 6;
      if (ex < ui->extra_scroll) ui->extra_scroll = ex;
    }
    ui->last_sound = DP_UI_SND_MOVE;
    return DP_CATALOG_ACT_NONE;
  }
  if (ui_keys & DP_UI_DOWN) {
    if (ui->detail_item <= 5) ui->detail_item = (g->extra_count > 0u) ? 6 : 0;
    else if (ui->detail_item < max_detail) ui->detail_item++;
    else ui->detail_item = 0;
    if (ui->detail_item >= 6) {
      int ex = ui->detail_item - 6;
      if (ex >= ui->extra_scroll + VISIBLE_EXTRAS) ui->extra_scroll = ex - VISIBLE_EXTRAS + 1;
    }
    ui->last_sound = DP_UI_SND_MOVE;
    return DP_CATALOG_ACT_NONE;
  }
  if (ui_keys & DP_UI_PLAY) {
    ui->last_sound = DP_UI_SND_SELECT;
    return g->copies_ready ? DP_CATALOG_ACT_PLAY : DP_CATALOG_ACT_SETUP_TO_PLAY;
  }
  if (ui_keys & DP_UI_SECONDARY) {
    ui->last_sound = DP_UI_SND_SELECT;
    return DP_CATALOG_ACT_COPIES;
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
    return DP_CATALOG_ACT_NONE;
  }
  return DP_CATALOG_ACT_NONE;
}

int dp_catalog_ui_scroll_wheel(dp_catalog_ui *ui, const dp_catalog *cat, int wheel_y) {
  if (!ui || wheel_y == 0 || !cat) return 0;
  ui->last_sound = -1;
  clamp_state(ui, cat);

  console_entry systems[MAX_FILTER_CONSOLES];
  int sys_count = 0;
  int at_sys = is_at_systems_level(ui, cat, systems, &sys_count);

  if (at_sys) {
    if (sys_count <= 1) return 0;
    int delta = wheel_y < 0 ? 1 : -1;
    ui->sys_sel = (ui->sys_sel + delta + sys_count) % sys_count;
    ui->selected = systems[ui->sys_sel].first_game_idx;
    ui->last_sound = DP_UI_SND_MOVE;
    return 1;
  }

  int vis[256];
  int vis_count = collect_visible_games(ui, cat, vis, 256);
  if (vis_count <= 0) return 0;

  if (ui->pane == DP_CATALOG_VIEW_INSPECT) {
    dp_catalog_game *g = &((dp_catalog *)cat)->games[ui->selected];
    int max_ex = (int)g->extra_count - VISIBLE_EXTRAS;
    if (max_ex <= 0) return 0;
    int next = ui->extra_scroll + (wheel_y < 0 ? 1 : -1);
    if (next < 0) next = 0;
    if (next > max_ex) next = max_ex;
    if (next == ui->extra_scroll) return 0;
    ui->extra_scroll = next;
    ui->last_sound = DP_UI_SND_MOVE;
    return 1;
  }

  if (vis_count <= 1) return 0;
  int vpos = find_visible_pos(vis, vis_count, ui->selected);
  int next = (vpos + (wheel_y < 0 ? 1 : -1) + vis_count) % vis_count;
  ui->selected = vis[next];
  ui->detail_item = 0;
  ui->extra_scroll = 0;
  ui->wake_ms = 1u;
  dp_catalog_ui_set_note(ui, "", 0);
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
  if (!ui) return 0;
  ui->hover_x = mouse_x;
  ui->hover_y = mouse_y;
  if (!cat || ui->pane != DP_CATALOG_VIEW_ROW || ui->search_active) {
    ui->drag_active = 0;
    ui->drag_moved = 0;
    return 0;
  }

  catalog_layout lay;
  compute_layout(ui, cat, &lay);
  console_entry systems[MAX_FILTER_CONSOLES];
  int sys_count = 0;
  int at_sys = is_at_systems_level(ui, cat, systems, &sys_count);
  int vis[256];
  int vis_count = collect_visible_games(ui, cat, vis, 256);
  int count = at_sys ? sys_count : vis_count;
  if (count <= 1) {
    ui->drag_active = 0;
    ui->drag_moved = 0;
    return 0;
  }

  if (mouse_down) {
    if (!ui->drag_active) {
      if (mouse_y >= lay.top_h && mouse_y < lay.h - lay.bot_h && mouse_x >= 0 && mouse_x < lay.w) {
        ui->drag_active = 1;
        ui->drag_moved = 0;
        ui->drag_start_x = mouse_x;
        ui->drag_last_x = mouse_x;
        ui->drag_start_cam_x = ui->cam_x;
      }
      return 0;
    }
    int dx = mouse_x - ui->drag_start_x;
    if (!ui->drag_moved && (dx >= 8 || dx <= -8)) ui->drag_moved = 1;
    if (ui->drag_moved) {
      ui->drag_last_x = mouse_x;
      float next_cam = ui->drag_start_cam_x - (float)dx;
      float max_cam = (float)(count - 1) * (float)lay.card_step;
      if (next_cam < 0.0f) next_cam = 0.0f;
      if (next_cam > max_cam) next_cam = max_cam;
      ui->cam_x = next_cam;
      int nearest = (int)((ui->cam_x + (float)lay.card_step * 0.5f) / (float)lay.card_step);
      if (nearest < 0) nearest = 0;
      if (nearest >= count) nearest = count - 1;
      if (at_sys) {
        if (ui->sys_sel != nearest) {
          ui->sys_sel = nearest;
          ui->selected = systems[nearest].first_game_idx;
        }
      } else if (ui->selected != vis[nearest]) {
        ui->selected = vis[nearest];
        ui->detail_item = 0;
        ui->extra_scroll = 0;
        ui->wake_ms = 1u;
        dp_catalog_ui_set_note(ui, "", 0);
      }
      return 1;
    }
    return 0;
  }

  if (ui->drag_active) {
    int was_moved = ui->drag_moved;
    ui->drag_active = 0;
    ui->drag_moved = 0;
    if (was_moved && out_suppress_click) *out_suppress_click = 1;
  }
  return 0;
}
